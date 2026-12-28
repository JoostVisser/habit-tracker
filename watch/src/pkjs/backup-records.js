// Turns the bytes of the watch's answers into a backup (backup-text.js). The bytes are those of the
// watch's storage (src/c/store.h, src/c/backup.h); test/fixtures/backup-records.json holds them to it.

var HABIT = 1;
var BLOCK = 2;
var NO_HABIT = 3;
var NO_BLOCK = 4;

var HEAD_VERSION = 1;
var HEAD_BYTES = 13;
var HABIT_VERSION = 3;
var NAME_AT = 103; // in a habit's bytes, after its days
var DAYS_AT = 11;
var RING_DAYS = 368; // days in a block and places in a habit's days: day d is in place d % 368
var WINDOW_DAYS = 365;
var COLOR_UNKNOWN = 'grey';

// The first answer: the header above the watch's list, which slots have a habit (a bit each) and which
// can't be read, and whether something isn't saved. Throws when it can't be right.
function readHead(head) {
  if (head.length !== HEAD_BYTES || head[0] !== HEAD_VERSION) throw new Error('unknown head');
  return {
    header: head[1] === 1 ? 'date' : 'dots',
    habits: u16(head, 4),
    missing: u16(head, 6),
    unsaved: head[12] !== 0
  };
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
  function bits(slots) {
    return slots.reduce(function (mask, slot) { return mask | (1 << slot); }, 0);
  }
  return bits(backup.habits.map(function (habit) { return habit.slot; })) === head.habits &&
    bits(backup.missing) === head.missing;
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
  matchesHead: matchesHead
};
