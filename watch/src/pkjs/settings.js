// Settings: turns the Clay page's values into the AppMessage the watch applies, and sends it
// with retries. Pure CommonJS with no Pebble globals, so Node tests it (test/settings.test.js).
// The message format and the watch's rules are in docs/architecture.md, Settings.

// The hue names of ADR 0008, in its order.
var PALETTE = ['red', 'orange', 'yellow', 'green', 'teal', 'blue', 'purple', 'pink'];

// The colour of each slot until its habit has one, as in the watch's store.c.
var SLOT_COLORS = ['purple', 'teal', 'orange', 'blue', 'pink', 'yellow', 'red', 'green', 'purple', 'teal'];

var SLOTS = SLOT_COLORS.length;
var NAME_MAX = 24; // characters, on the page and in the message
var NAME_MAX_BYTES = 48; // UTF-8, as the watch stores it
var FORMAT = 1;
var WEEK_STARTS = ['0', '5', '6']; // Monday, Saturday and Sunday, as the watch numbers them
var TEXT_SIZES = ['0', '1', '2', '3']; // Auto, Smaller, Regular and Larger, as in store.h
var PENDING_KEY = 'habity-pending';
var USED_KEY = 'habity-used-slots';
var CLAY_KEY = 'clay-settings'; // where Clay keeps the last saved values
// In place of a name that Save must leave out: "" would delete a habit that the page didn't show.
var LEAVE_OUT = '\u0002';
var TRIES = 3;
var RETRY_MS = 1000;

// The page's answer in a webviewclosed response: Clay's {"Name[0]": {value: "Read"}, ...}, or {Import: text}
// for a backup to put back; null when it was closed without either. The phone gives the response decoded,
// the emulator doesn't.
function readAnswer(response) {
  if (!response) return null;
  try {
    return JSON.parse(response.charAt(0) === '{' ? response : decodeURIComponent(response));
  } catch (e) {
    return null;
  }
}

// values: the page's answer (readAnswer). keys: the build's message_keys, {Name: 10100, Color: 10116, ...}.
// Returns {10100: "Read", ..., 10148: 1, 10149: 0, 10158: 0, 10159: 0, 10160: 0}.
// A slot is all or nothing: without its Name[i] its three keys are left out, so the watch
// keeps the slot as it is. The same with LEAVE_OUT, or a name of which nothing can be sent. "" empties it.
function toMessage(values, keys) {
  var msg = {};
  for (var i = 0; i < SLOTS; i++) {
    var typed = valueOf(values, 'Name[' + i + ']');
    if (typed === undefined || typed === LEAVE_OUT) continue;
    var name = cleanName(typed);
    if (name === '' && String(typed).trim() !== '') continue;
    msg[keys.Name + i] = name;
    msg[keys.Color + i] = cleanColor(valueOf(values, 'Color[' + i + ']'), SLOT_COLORS[i]);
    msg[keys.MaxLevel + i] = cleanMaxLevel(valueOf(values, 'MaxLevel[' + i + ']'));
  }
  var header = String(valueOf(values, 'Header'));
  if (header === '0' || header === '1') msg[keys.Header] = Number(header);
  var weekStart = String(valueOf(values, 'WeekStart'));
  if (WEEK_STARTS.indexOf(weekStart) >= 0) msg[keys.WeekStart] = Number(weekStart);
  var listDays = String(valueOf(values, 'ListDays'));
  if (listDays === '0' || listDays === '1') msg[keys.ListDays] = Number(listDays);
  var textSize = String(valueOf(values, 'TextSize'));
  if (TEXT_SIZES.indexOf(textSize) >= 0) msg[keys.TextSize] = Number(textSize);
  msg[keys.Format] = FORMAT;
  return msg;
}

// What the watch shows (backup-records.js, readShown) once it has this Save too, which it may have already.
// msg: toMessage's, or null. A slot that the Save empties stays used until the watch says otherwise.
function withSave(shown, msg, keys) {
  if (!msg) return shown;
  var habits = [];
  var used = [];
  var unreadable = [];
  SLOT_COLORS.forEach(function (color, i) {
    var name = msg[keys.Name + i];
    used.push(shown.used[i] || name !== undefined);
    if (shown.unreadable.indexOf(i) >= 0) {
      if (name !== '') unreadable.push(i); // the watch ignores another name for it
    } else if (name === undefined) {
      habits = habits.concat(shown.habits.filter(function (habit) { return habit.slot === i; }));
    } else if (name !== '') {
      habits.push({ slot: i, name: name, color: msg[keys.Color + i], maxLevel: msg[keys.MaxLevel + i] });
    }
  });
  return {
    habits: habits,
    header: keys.Header in msg ? (msg[keys.Header] === 1 ? 'none' : 'dots') : shown.header,
    weekStart: keys.WeekStart in msg ? msg[keys.WeekStart] : shown.weekStart,
    listDays: keys.ListDays in msg ? msg[keys.ListDays] : shown.listDays,
    textSize: keys.TextSize in msg ? msg[keys.TextSize] : shown.textSize,
    used: used,
    unreadable: unreadable
  };
}

// The names as sent, {"Name[0]": "Read", ...}, for clay.setSettings: Clay stores them as typed,
// and the page should show what the watch got.
function sentNames(msg, keys) {
  var names = {};
  for (var i = 0; i < SLOTS; i++) {
    if (keys.Name + i in msg) names['Name[' + i + ']'] = msg[keys.Name + i];
  }
  return names;
}

// Clay pastes its stored values into the page's script with String.replace, so a "$" or "<" in a
// name can break the page or come back changed. These are the stored names that hold one, or the
// mark of an escaped name: {"Name[1]": "a$b", ...}.
function oddNames(storage) {
  var stored = storedValues(storage);
  var names = {};
  for (var i = 0; i < SLOTS; i++) {
    var key = 'Name[' + i + ']';
    if (/[$<\u0001]/.test(stored[key])) names[key] = stored[key];
  }
  return names;
}

// A name that can go through that; the page undoes it (habits-page.js, unescapeName).
function escapeName(name) {
  return /[$<\u0001]/.test(name) ? '\u0001' + name.replace(/[$<%]/g, encodeURIComponent) : name;
}

// Per slot, whether the watch may hold a habit there: it was named in the last save the watch
// acknowledged, or in one sent since. Without a record (no save yet) every slot is free.
// A shorter record is that of a build with fewer slots: the ones it lacks were never used.
function usedSlots(storage) {
  try {
    var used = JSON.parse(storage.getItem(USED_KEY));
    if (Array.isArray(used)) return SLOT_COLORS.map(function (color, i) { return used[i] === true; });
  } catch (e) {
    // Unreadable: as if never stored.
  }
  return SLOT_COLORS.map(function () { return false; });
}

// Stores what usedSlots says now, for when Clay's storage no longer tells. A slot with a stored name
// is used too: a build with fewer slots, run in between, shortens the record, not the names.
function keepUsedSlots(storage) {
  var stored = storedValues(storage);
  var used = usedSlots(storage).map(function (wasUsed, i) {
    return wasUsed || Boolean(stored['Name[' + i + ']']);
  });
  storage.setItem(USED_KEY, JSON.stringify(used));
}

// After a restore: the watch has a habit in these slots, and in no other.
function setUsedSlots(storage, slots) {
  storage.setItem(USED_KEY, JSON.stringify(SLOT_COLORS.map(function (color, i) { return slots.indexOf(i) >= 0; })));
}

// A backup's habits and choices (backup-text.js), or what the watch shows, as the page's values, all of them. A grey habit gets its slot's own colour: the page has no grey.
function pageValues(backup) {
  var values = {
    Header: backup.header === 'none' ? '1' : '0',
    WeekStart: String(backup.weekStart),
    ListDays: String(backup.listDays),
    TextSize: String(backup.textSize)
  };
  SLOT_COLORS.forEach(function (color, i) {
    var habit = backup.habits.filter(function (read) { return read.slot === i; })[0];
    values['Name[' + i + ']'] = habit ? habit.name : '';
    values['Color[' + i + ']'] = cleanColor(habit && habit.color, color);
    values['MaxLevel[' + i + ']'] = habit ? String(habit.maxLevel) : '1';
  });
  return values;
}

function storedValues(storage) {
  try {
    return JSON.parse(storage.getItem(CLAY_KEY)) || {};
  } catch (e) {
    return {}; // Clay doesn't read it either
  }
}

// send(msg, onAck, onNack): Pebble.sendAppMessage. schedule(fn, ms): setTimeout.
// storage: localStorage. keys: the build's message_keys. A save is kept from its start until the watch acknowledges it, and
// resent on the next ready.
function createSender(deps) {
  var latest = null; // only the newest save is retried and may clear the pending message

  function save(msg) {
    if (!msg || Object.keys(msg).length === 0) return;
    latest = msg;
    // Stored before the first send: the phone app may stop during the retries.
    deps.storage.setItem(PENDING_KEY, JSON.stringify(msg));
    storeUsedSlots(msg, false);
    trySend(msg, 1);
  }

  function resendPending() {
    save(pending());
  }

  // The save that the watch hasn't acknowledged, or null.
  function pending() {
    try {
      return JSON.parse(deps.storage.getItem(PENDING_KEY));
    } catch (e) {
      return null;
    }
  }

  // While a backup goes to the watch: the save stays stored and isn't sent, until resendPending.
  function rest() {
    latest = null;
  }

  // For good: the habits it was meant for are gone.
  function dropPending() {
    rest();
    deps.storage.removeItem(PENDING_KEY);
  }

  function trySend(msg, attempt) {
    deps.send(
      msg,
      function () {
        if (msg !== latest) return;
        deps.storage.removeItem(PENDING_KEY);
        storeUsedSlots(msg, true);
      },
      function () {
        // A newer save takes over: no more retries of this one.
        if (msg === latest && attempt < TRIES) {
          deps.schedule(function () {
            if (msg === latest) trySend(msg, attempt + 1);
          }, RETRY_MS);
        }
      }
    );
  }

  // A slot named in msg is used from its first send, since an ack can get lost; a slot emptied
  // in msg is free only once the watch acknowledged it.
  function storeUsedSlots(msg, acknowledged) {
    var used = usedSlots(deps.storage).map(function (wasUsed, i) {
      var name = msg[deps.keys.Name + i];
      if (name === undefined) return wasUsed;
      return name !== '' || (wasUsed && !acknowledged);
    });
    deps.storage.setItem(USED_KEY, JSON.stringify(used));
  }

  return { save: save, pending: pending, resendPending: resendPending, rest: rest, dropPending: dropPending };
}

function valueOf(values, key) {
  var v = values ? values[key] : undefined;
  if (v !== null && typeof v === 'object') v = v.value;
  return v === null ? undefined : v;
}

// Without halves of an emoji (they have no UTF-8) and trimmed, then at most 24 characters and 48
// UTF-8 bytes, cut at a character boundary.
function cleanName(name) {
  var out = '';
  var bytes = 0;
  var whole = Array.from(String(name)).filter(function (c) { return !/^[\ud800-\udfff]$/.test(c); });
  var chars = Array.from(whole.join('').trim()).slice(0, NAME_MAX);
  for (var i = 0; i < chars.length; i++) {
    bytes += utf8Length(chars[i].codePointAt(0));
    if (bytes > NAME_MAX_BYTES) break;
    out += chars[i];
  }
  return out;
}

function utf8Length(codePoint) {
  if (codePoint < 0x80) return 1;
  if (codePoint < 0x800) return 2;
  if (codePoint < 0x10000) return 3;
  return 4;
}

function cleanColor(color, fallback) {
  return PALETTE.indexOf(color) >= 0 ? color : fallback;
}

function cleanMaxLevel(value) {
  return String(value) === '2' ? 2 : 1;
}

module.exports = {
  PALETTE: PALETTE,
  SLOT_COLORS: SLOT_COLORS,
  NAME_MAX: NAME_MAX,
  PENDING_KEY: PENDING_KEY,
  LEAVE_OUT: LEAVE_OUT,
  readAnswer: readAnswer,
  toMessage: toMessage,
  withSave: withSave,
  sentNames: sentNames,
  oddNames: oddNames,
  escapeName: escapeName,
  usedSlots: usedSlots,
  keepUsedSlots: keepUsedSlots,
  setUsedSlots: setUsedSlots,
  pageValues: pageValues,
  createSender: createSender
};
