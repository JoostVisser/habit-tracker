// Turns the bytes of the watch's answers into a backup (backup-text.js), and a backup into the bytes to
// put back. The bytes are those of the watch's storage (src/c/store.h, src/c/backup.h);
// test/fixtures/backup-records.json holds them to it.

var HABIT = 1;
var BLOCK = 2;
var NO_HABIT = 3;
var NO_BLOCK = 4;
var SHOWN = 5;

var SLOTS = 10;

var PART_BYTES = 560; // the most that a message holds

var HEAD_VERSION = 2;
var HEAD_BYTES = 20; // then the habits on the screen
var HABIT_VERSION = 3;
var NAME_AT = 103; // in a habit's bytes, after its days
var DAYS_AT = 11;
var RING_DAYS = 368; // days in a block and places in a habit's days: day d is in place d % 368
var WINDOW_DAYS = 365;
var COLOR_UNKNOWN = 'grey';
var COLOR_UNKNOWN_BYTE = 255;
var COUNT_MAX = 65535; // of days in a streak, in two bytes

// The first answer: the header above the watch's list, which slots have a habit (a bit each) and which
// can't be read, the id of what is stored, whether something isn't saved, the weekday that a week starts
// on, the list's days and the text size: all as stored. shown: what is on the watch's screen, for the
// settings page. Throws when it can't be right. palette: settings.js, PALETTE.
function readHead(head, palette) {
  if (head.length < HEAD_BYTES || head[0] !== HEAD_VERSION) throw new Error('unknown head');
  return {
    header: headerOf(head[1]),
    habits: u16(head, 4),
    missing: u16(head, 6),
    id: u16(head, 8) + 65536 * u16(head, 10),
    unsaved: head[12] !== 0,
    weekStart: head[13],
    listDays: head[14],
    textSize: head[15],
    shown: readShown(head, palette)
  };
}

// used: for each slot whether it is taken: also by a habit that can't be read, isn't saved yet or is only
// half removed. unreadable: the slots with a habit that can't be read.
function readShown(head, palette) {
  var habits = readRecords(head.slice(HEAD_BYTES)).map(function (record) {
    if (record.kind !== SHOWN || record.slot >= SLOTS) throw new Error('unknown record in the head');
    return {
      slot: record.slot,
      name: textOf(record.bytes.slice(2)),
      color: palette[record.bytes[0]] || COLOR_UNKNOWN,
      maxLevel: record.bytes[1]
    };
  });
  var onScreen = bitsOf(habits.map(function (habit) { return habit.slot; }));
  var missing = u16(head, 6);
  var used = [];
  var unreadable = [];
  for (var slot = 0; slot < SLOTS; slot++) {
    var bit = 1 << slot;
    used.push(((u16(head, 4) | missing | onScreen) & bit) !== 0);
    if (missing & ~onScreen & bit) unreadable.push(slot);
  }
  return {
    habits: habits,
    header: headerOf(head[16]),
    weekStart: head[17],
    listDays: head[18],
    textSize: head[19],
    used: used,
    unreadable: unreadable
  };
}

function headerOf(byte) {
  return byte === 1 ? 'none' : 'dots';
}

// An answer's records: [{kind, slot, bytes}, ...]. Throws when one is cut off.
function readRecords(data) {
  var records = [];
  for (var at = 0; at < data.length; at += 3 + data[at + 2]) {
    var bytes = data.slice(at + 3, at + 3 + data[at + 2]);
    if (bytes.length !== data[at + 2]) throw new Error('record cut off');
    records.push({ kind: data[at], slot: data[at + 1], bytes: bytes });
  }
  return records;
}

// All answers' records, in slot order: a habit before its blocks. palette: settings.js, PALETTE.
function toHabits(records, palette) {
  var habits = [];
  var missing = [];
  var blocks = {}; // of the last habit
  records.forEach(function (record) {
    if (record.kind === HABIT) {
      blocks = {};
      habits.push({ record: record, blocks: blocks });
    } else if (record.kind === BLOCK) {
      blocks[record.bytes[0]] = record.bytes.slice(1);
    } else if (record.kind === NO_BLOCK) {
      blocks[record.bytes[0]] = null;
    } else if (record.kind === NO_HABIT) {
      missing.push(record.slot);
    }
  });
  return {
    habits: habits.map(function (read) { return toHabit(read.record, read.blocks, palette); }),
    missing: missing
  };
}

// Whether these are all the habits that the head names, and no others.
function matchesHead(backup, head) {
  return bitsOf(backup.habits.map(function (habit) { return habit.slot; })) === head.habits &&
    bitsOf(backup.missing) === head.missing;
}

function bitsOf(slots) {
  return slots.reduce(function (mask, slot) { return mask | (1 << slot); }, 0);
}

function toHabit(record, blocks, palette) {
  var bytes = record.bytes;
  if (bytes[0] !== HABIT_VERSION || bytes.length <= NAME_AT) throw new Error('unknown habit');
  var anchor = u16(bytes, 3);
  var start = u16(bytes, 5);
  var window = anchor - WINDOW_DAYS + 1;
  var days = bytes.slice(DAYS_AT, NAME_AT);
  var first = firstDay(days, window, start);
  var marks = '';
  for (var day = first; day <= anchor; day++) {
    marks += day >= window ? levelIn(days, day) : archivedMark(blocks, day);
  }
  return {
    slot: record.slot,
    name: textOf(bytes.slice(NAME_AT)),
    color: palette[bytes[1]] || COLOR_UNKNOWN,
    maxLevel: bytes[2],
    start: start,
    window: window,
    carry: u16(bytes, 7),
    best: u16(bytes, 9),
    first: first,
    marks: marks
  };
}

// As the watch works it out (habit_since): the first done day of the window when that is before the
// day it was added.
function firstDay(days, window, start) {
  for (var day = window; day < start; day++) {
    if (levelIn(days, day) !== 0) return day;
  }
  return start;
}

// A block that didn't come has no done day.
function archivedMark(blocks, day) {
  var number = Math.floor(day / RING_DAYS);
  if (!(number in blocks)) return 0;
  return blocks[number] ? levelIn(blocks[number], day) : '?';
}

// 0 to 2, or '?' for the 3 that only a damaged record has.
function levelIn(ring, day) {
  var place = ((day % RING_DAYS) + RING_DAYS) % RING_DAYS;
  var level = (ring[place >> 2] >> (2 * (place & 3))) & 3;
  return level === 3 ? '?' : level;
}

// What readBackup gives, as records to import: a habit before its blocks. A day that can't be read isn't
// done, and neither is one without a mark.
function toRecords(backup, palette) {
  return [].concat.apply([], backup.habits.map(function (habit) { return habitRecords(habit, palette); }));
}

// The records as the bytes of an import's messages, in the same order: as many in each as fit.
function toParts(records) {
  var parts = [];
  records.forEach(function (record) {
    var bytes = [record.kind, record.slot, record.bytes.length].concat(record.bytes);
    var last = parts.length - 1;
    if (last >= 0 && parts[last].length + bytes.length <= PART_BYTES) parts[last] = parts[last].concat(bytes);
    else parts.push(bytes);
  });
  return parts;
}

// The bytes of its last message, by which the watch checks what came: the header, the slots, the number
// of records, the week start, the list's days and the text size. backup: what readBackup gives.
function toEnd(backup, records) {
  var slots = records.reduce(function (mask, record) { return mask | (1 << record.slot); }, 0);
  return [backup.header === 'none' ? 1 : 0].concat(bytesOf(slots), bytesOf(records.length), backup.weekStart,
    backup.listDays, backup.textSize);
}

// As if the watch had set these days itself (store.c, habit_set_level): the last one, or the end of the
// window that the text gives, ends the habit's window, and the days before that window go to blocks.
function habitRecords(habit, palette) {
  var done = doneDays(habit);
  var anchor = Math.max(habit.start, done.length > 0 ? done[done.length - 1].day : 0);
  if ('window' in habit) anchor = Math.max(anchor, habit.window + WINDOW_DAYS - 1);
  var window = anchor - WINDOW_DAYS + 1;
  var days = emptyRing();
  var blocks = {};
  done.forEach(function (read) {
    var number = Math.floor(read.day / RING_DAYS);
    if (read.day < window && !blocks[number]) blocks[number] = emptyRing();
    setLevel(read.day < window ? blocks[number] : days, read.day, read.level);
  });
  // A done day before the start becomes it when it leaves the window.
  var start = done.length > 0 && done[0].day < window ? Math.min(habit.start, done[0].day) : habit.start;
  var streak = streakBefore(window, habit, done);
  var color = palette.indexOf(habit.color);
  var bytes = [HABIT_VERSION, color < 0 ? COLOR_UNKNOWN_BYTE : color, habit.maxLevel].concat(
    bytesOf(anchor), bytesOf(start), bytesOf(streak.carry), bytesOf(streak.best), days, utf8(habit.name));
  return [{ kind: HABIT, slot: habit.slot, bytes: bytes }].concat(
    Object.keys(blocks).map(Number).sort(function (a, b) { return a - b; }).map(function (number) {
      return { kind: BLOCK, slot: habit.slot, bytes: [number].concat(blocks[number]) };
    }));
}

// Oldest first: [{day, level}, ...].
function doneDays(habit) {
  var done = [];
  for (var i = 0; i < habit.marks.length; i++) {
    var level = Number(habit.marks.charAt(i)); // NaN for a mark that isn't a level
    if (level > 0) done.push({ day: habit.first + i, level: level });
  }
  return done;
}

// The run that ends just before the window, and the longest one up to there. The text's own numbers count
// at their date, where the days have to be longer to win: the text can lack older days.
function streakBefore(window, habit, done) {
  var isDone = {};
  done.forEach(function (read) { isDone[read.day] = true; });
  var carry = 0;
  var best = 0;
  var day = 'window' in habit ? Math.min(habit.first, habit.window) : habit.first;
  for (; day <= window; day++) {
    if (day === habit.window) {
      carry = Math.max(carry, habit.carry);
      best = Math.max(best, carry, habit.best);
    }
    if (day === window) break;
    carry = isDone[day] ? Math.min(carry + 1, COUNT_MAX) : 0;
    best = Math.max(best, carry);
  }
  return { carry: carry, best: best };
}

function emptyRing() {
  var ring = [];
  while (ring.length < NAME_AT - DAYS_AT) ring.push(0);
  return ring;
}

function setLevel(ring, day, level) {
  var place = day % RING_DAYS;
  ring[place >> 2] |= level << (2 * (place & 3));
}

function bytesOf(number) {
  return [number & 255, number >> 8];
}

function utf8(text) {
  return encodeURIComponent(text).match(/%..|[^]/g).map(function (part) {
    return part.length === 3 ? parseInt(part.slice(1), 16) : part.charCodeAt(0);
  });
}

function u16(bytes, at) {
  return bytes[at] | (bytes[at + 1] << 8);
}

// UTF-8. A name that isn't keeps its plain letters: it shouldn't cost the whole backup.
function textOf(bytes) {
  try {
    return decodeURIComponent(bytes.map(function (byte) {
      return '%' + (byte < 16 ? '0' : '') + byte.toString(16);
    }).join(''));
  } catch (e) {
    return bytes.map(function (byte) { return byte < 128 ? String.fromCharCode(byte) : '?'; }).join('');
  }
}

module.exports = {
  readHead: readHead,
  readRecords: readRecords,
  toHabits: toHabits,
  matchesHead: matchesHead,
  toRecords: toRecords,
  toParts: toParts,
  toEnd: toEnd
};
