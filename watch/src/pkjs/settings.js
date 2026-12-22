// Settings: turns the Clay page's values into the AppMessage the watch applies, and sends it
// with retries. Pure CommonJS with no Pebble globals, so Node tests it (test/settings.test.js).
// The message format and the watch's rules are in docs/architecture.md, Settings.

// The hue names of ADR 0008, in its order.
var PALETTE = ['red', 'orange', 'yellow', 'green', 'teal', 'blue', 'purple', 'pink'];

// The eight slots on first launch: the design canvas's sample habits, then two empty slots.
var SEED = [
  { name: 'Read', color: 'purple', maxLevel: 2 },
  { name: 'Meditate', color: 'teal', maxLevel: 2 },
  { name: 'Stretch', color: 'orange', maxLevel: 2 },
  { name: 'Journal', color: 'blue', maxLevel: 2 },
  { name: 'No social media', color: 'pink', maxLevel: 1 },
  { name: 'Water', color: 'yellow', maxLevel: 1 },
  { name: '', color: 'red', maxLevel: 1 },
  { name: '', color: 'green', maxLevel: 1 }
];

var SLOTS = SEED.length;
var NAME_MAX = 24; // characters, on the page and in the message
var NAME_MAX_BYTES = 48; // UTF-8, as the watch stores it
var FORMAT = 1;
var PENDING_KEY = 'habitz-pending';
var USED_KEY = 'habitz-used-slots';
var CLAY_KEY = 'clay-settings'; // where Clay keeps the last saved values
var TRIES = 3;
var RETRY_MS = 1000;

// values: Clay's getSettings(response, false), {"Name[0]": {value: "Read"}, ...}.
// keys: the build's message_keys, {Name: 10000, Color: 10008, ...}.
// Returns {10000: "Read", ..., 10024: 1}. Never sets Reset or Probe (test hooks only).
// A slot is all or nothing: without its Name[i] its three keys are left out, so the watch
// keeps the slot as it is.
function toMessage(values, keys) {
  var msg = {};
  for (var i = 0; i < SLOTS; i++) {
    var name = valueOf(values, 'Name[' + i + ']');
    if (name === undefined) continue;
    msg[keys.Name + i] = cleanName(name);
    msg[keys.Color + i] = cleanColor(valueOf(values, 'Color[' + i + ']'), SEED[i].color);
    msg[keys.MaxLevel + i] = cleanMaxLevel(valueOf(values, 'MaxLevel[' + i + ']'));
  }
  msg[keys.Format] = FORMAT;
  return msg;
}

// The message for a webviewclosed response, or null when the page was closed without saving.
// getSettings: clay.getSettings bound to the Clay instance.
function messageFromResponse(response, getSettings, keys) {
  if (!response) return null;
  return toMessage(getSettings(response, false), keys);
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

// Per slot, whether the watch may hold a habit there: it was named in the last save the watch
// acknowledged, or in one sent since. Before any save the watch has the seed habits; after a
// save without a record (an older build made it), any slot may be used.
function usedSlots(storage) {
  try {
    var used = JSON.parse(storage.getItem(USED_KEY));
    if (Array.isArray(used) && used.length === SLOTS) return used;
  } catch (e) {
    // Unreadable: as if never stored.
  }
  var saved = storage.getItem(CLAY_KEY) !== null;
  return SEED.map(function (habit) { return saved || habit.name !== ''; });
}

// Stores what usedSlots says now, for when Clay's storage no longer tells.
function keepUsedSlots(storage) {
  storage.setItem(USED_KEY, JSON.stringify(usedSlots(storage)));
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
    var stored = deps.storage.getItem(PENDING_KEY);
    if (!stored) return;
    var msg;
    try {
      msg = JSON.parse(stored);
    } catch (e) {
      deps.storage.removeItem(PENDING_KEY);
      return;
    }
    save(msg);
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

  return { save: save, resendPending: resendPending };
}

function valueOf(values, key) {
  var v = values ? values[key] : undefined;
  if (v !== null && typeof v === 'object') v = v.value;
  return v === null ? undefined : v;
}

// Trimmed, then at most 24 characters and 48 UTF-8 bytes, cut at a character boundary.
function cleanName(name) {
  var out = '';
  var bytes = 0;
  var chars = Array.from(String(name).trim()).slice(0, NAME_MAX);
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
  SEED: SEED,
  NAME_MAX: NAME_MAX,
  PENDING_KEY: PENDING_KEY,
  toMessage: toMessage,
  messageFromResponse: messageFromResponse,
  sentNames: sentNames,
  usedSlots: usedSlots,
  keepUsedSlots: keepUsedSlots,
  createSender: createSender
};
