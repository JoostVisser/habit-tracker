// A backup back into the watch's records (src/pkjs/backup-records.js, toRecords). The other way is in
// backup-link.test.js; both read the bytes made in C (fixtures/backup-records.json).
const test = require('node:test');
const assert = require('node:assert/strict');
const { readHead, toRecords, toHabits, readRecords } = require('../src/pkjs/backup-records');
const { readBackup, writeBackup } = require('../src/pkjs/backup-text');
const { PALETTE } = require('../src/pkjs/settings');
const shared = require('./fixtures/backup-records.json');

const HABIT = 1;
const BLOCK = 2;

test('the records of the watch\'s own habits are byte for byte the ones it sent', () => {
  const bytes = [...Buffer.from(shared.recordsAnswer, 'hex')];
  assert.deepEqual(flat(roundTrip(readRecords(bytes))), bytes);
});

test('days added by hand after the last year move the window, and the days that leave count', () => {
  const [habit, block, ...more] = recordsOf({
    streak: ['2025-12-19', 12, 40],
    done: [...days('2025-12-19', '2025-12-25'), '2026-12-25']
  });
  assert.deepEqual(numbers(habit), { anchor: '2026-12-25', start: '2025-01-01', carry: 19, best: 40 });
  assert.deepEqual(levels(habit.bytes.slice(11, 103), '2025-12-26', '2026-12-25'), { '2026-12-25': 1 });
  assert.equal(block.bytes[0], 55);
  assert.deepEqual(Object.keys(levels(block.bytes.slice(1), '2025-06-01', '2026-06-03')),
    days('2025-12-19', '2025-12-25'));
  assert.deepEqual(more, []);
});

test('without its Streak line a habit\'s streak comes from the days', () => {
  const [habit] = recordsOf({ done: [...days('2025-12-10', '2025-12-18'), '2026-12-18'] });
  assert.deepEqual(numbers(habit), { anchor: '2026-12-18', start: '2025-01-01', carry: 9, best: 9 });
  const [paused] = recordsOf({ done: [...days('2025-12-10', '2025-12-15'), '2025-12-18', '2026-12-18'] });
  assert.deepEqual([numbers(paused).carry, numbers(paused).best], [1, 6]);
});

test('at the Streak line the longer of its streak and the days\' counts', () => {
  const done = days('2025-12-10', '2025-12-18');
  const kept = (carry, best) => {
    const { carry: run, best: longest } = numbers(recordsOf({ streak: ['2025-12-19', carry, best], done })[0]);
    return [run, longest];
  };
  assert.deepEqual(kept(3, 5), [9, 9]); // filled in by hand
  assert.deepEqual(kept(20, 30), [20, 30]);
  assert.deepEqual(kept(20, 5), [20, 20]);
});

test('a streak longer than two bytes hold stays at the most', () => {
  const [habit] = recordsOf({ streak: ['2025-12-19', 65535, 65535], done: ['2025-12-19', '2026-12-25'] });
  assert.deepEqual([numbers(habit).carry, numbers(habit).best], [0, 65535]);
  const [longer] = recordsOf({ streak: ['2025-12-19', 65535, 65535], done: ['2025-12-19', '2026-12-18', '2026-12-19'] });
  assert.equal(numbers(longer).carry, 65535);
});

test('a done day before the day it was added becomes the start once it is over a year ago', () => {
  const early = { added: '2026-12-01', done: ['2024-06-03', '2026-12-18'] };
  const [habit, block] = recordsOf(early);
  assert.equal(numbers(habit).start, '2024-06-03');
  assert.deepEqual([block.kind, block.bytes[0]], [BLOCK, 54]);
  const [recent] = recordsOf({ added: '2026-12-01', done: ['2026-11-03', '2026-12-18'] });
  assert.equal(numbers(recent).start, '2026-12-01');
});

test('a habit without days starts and ends on the day it was added, and has no blocks', () => {
  const records = recordsOf({ added: '2026-12-12', done: [] });
  assert.equal(records.length, 1);
  assert.deepEqual(numbers(records[0]), { anchor: '2026-12-12', start: '2026-12-12', carry: 0, best: 0 });
});

test('only blocks with a done day are sent, after their habit', () => {
  const records = recordsOf({ added: '2023-05-27', done: ['2023-05-28', '2025-06-02', '2026-12-18'] });
  assert.deepEqual(records.map(({ kind, bytes }) => [kind, kind === BLOCK && bytes[0]]),
    [[HABIT, false], [BLOCK, 53], [BLOCK, 55]]);
});

test('a day that can\'t be read isn\'t done', () => {
  const day = number('2026-12-18');
  const [habit] = toRecords({ habits: [habitWith({ start: day - 3, first: day - 3, marks: '?2?1' })] }, PALETTE);
  assert.deepEqual(levels(habit.bytes.slice(11, 103), '2026-12-15', '2026-12-18'),
    { '2026-12-16': 2, '2026-12-18': 1 });
});

test('the first and the last day that a record holds', () => {
  const [first] = recordsOf({ added: '1970-01-01', done: ['1970-01-01'] });
  assert.deepEqual([numbers(first).anchor, numbers(first).start], ['1970-01-01', '1970-01-01']);
  assert.deepEqual(levels(first.bytes.slice(11, 103), '1970-01-01', '1970-01-02'), { '1970-01-01': 1 });
  const last = recordsOf({ added: '2148-01-01', done: ['2148-01-01', '2149-06-06'] });
  assert.equal(numbers(last[0]).anchor, '2149-06-06');
  assert.deepEqual([last.length, last[1].bytes[0]], [2, 176]);
});

test('a grey habit, a name of 48 bytes and steps stay as they are', () => {
  const name = 'é'.repeat(24);
  const [habit] = toRecords({ habits: [habitWith({ slot: 9, name, color: 'grey', maxLevel: 1 })] }, PALETTE);
  assert.equal(habit.slot, 9);
  assert.deepEqual(habit.bytes.slice(0, 3), [3, 255, 1]);
  assert.equal(Buffer.from(habit.bytes.slice(103)).toString(), name);
});

// Through the text, as a restore goes.
function roundTrip(records) {
  const { habits, missing } = toHabits(records, PALETTE);
  const { backup } = readBackup(writeBackup({ made: '2026-12-28 09:14', header: 'dots', weekStart: 0, listDays: 0, textSize: 0, habits, missing }));
  return toRecords(backup, PALETTE);
}

function flat(records) {
  return records.flatMap(({ kind, slot, bytes }) => [kind, slot, bytes.length, ...bytes]);
}

test('the head tells what the watch shows, and which slots are in use', () => {
  const { shown } = readHead([...Buffer.from(shared.headAnswer, 'hex')], PALETTE);
  assert.deepEqual(shown, {
    habits: shared.habits.map(({ slot, name, color, maxLevel }) => ({ slot, name, color, maxLevel })),
    header: shared.header,
    weekStart: shared.weekStart,
    listDays: shared.listDays,
    textSize: shared.textSize,
    used: slots(0, 3),
    unreadable: []
  });
});

test('the settings shown are those on the screen, also when others are stored', () => {
  const head = readHead(headBytes({ stored: [1, 5, 1, 3], shown: [0, 6, 0, 2] }), PALETTE);
  assert.deepEqual([head.header, head.weekStart, head.listDays, head.textSize], ['none', 5, 1, 3]);
  const { header, weekStart, listDays, textSize } = head.shown;
  assert.deepEqual([header, weekStart, listDays, textSize], ['dots', 6, 0, 2]);
});

test('a slot is free only when nothing is stored, unreadable or shown there', () => {
  const used = (head) => readHead(headBytes(head), PALETTE).shown.used;
  assert.deepEqual(used({}), slots());
  assert.deepEqual(used({ habits: 1 << 2 }), slots(2)); // a removal that failed
  assert.deepEqual(used({ missing: 1 << 9 }), slots(9));
  assert.deepEqual(used({ records: shownRecord(7, 'Swim') }), slots(7)); // not saved yet
  assert.deepEqual(used({ habits: 0x3ff }), slots(0, 1, 2, 3, 4, 5, 6, 7, 8, 9));
});

test('a slot that can\'t be read is told, unless the watch shows a habit there', () => {
  const unreadable = (head) => readHead(headBytes(head), PALETTE).shown.unreadable;
  assert.deepEqual(unreadable({ missing: (1 << 2) | (1 << 8) }), [2, 8]);
  assert.deepEqual(unreadable({ missing: 1 << 2, records: shownRecord(2, 'Stretch') }), []);
});

test('a head that can\'t be right is refused, never read as half a list', () => {
  const good = headBytes({ records: [...shownRecord(0, 'Read'), ...shownRecord(1, 'Meditate')] });
  assert.equal(readHead(good, PALETTE).shown.habits.length, 2);
  const wrong = {
    'too short': good.slice(0, 19),
    'another version': [1, ...good.slice(1)],
    'cut off in a name': good.slice(0, -1),
    'cut off after a kind': [...good, 5],
    'another kind': [...good, 1, 2, 0],
    'a slot that isn\'t there': [...good, ...shownRecord(10, 'Swim')]
  };
  for (const [name, bytes] of Object.entries(wrong)) assert.throws(() => readHead(bytes, PALETTE), name);
});

// The head's bytes. habits, missing: a bit per slot. stored, shown: the header, week start, list's days
// and text size.
function headBytes({ habits = 0, missing = 0, stored = [0, 0, 0, 0], shown = [0, 0, 0, 0], records = [] }) {
  const [header, ...others] = stored;
  return [2, header, 69, 81, habits & 255, habits >> 8, missing & 255, missing >> 8, 0, 0, 0, 0, 0, ...others,
    ...shown, ...records];
}

function shownRecord(slot, name) {
  return [5, slot, 2 + name.length, 6, 2, ...Buffer.from(name)];
}

// Which of the ten are these.
function slots(...these) {
  return Array.from({ length: 10 }, (_, slot) => these.includes(slot));
}

// The records of one habit with these days done, each once.
function recordsOf({ added = '2025-01-01', streak, done }) {
  const start = number(added);
  const all = done.map(number);
  const first = Math.min(start, ...all);
  const marks = Array(Math.max(start, ...all) - first + 1).fill('0');
  all.forEach((day) => { marks[day - first] = '1'; });
  const line = streak ? { window: number(streak[0]), carry: streak[1], best: streak[2] } : {};
  return toRecords({ habits: [habitWith({ start, first, marks: marks.join(''), ...line })] }, PALETTE);
}

function habitWith(fields) {
  const day = number('2026-12-18');
  return { slot: 0, name: 'Read', color: 'purple', maxLevel: 2, start: day, first: day, marks: '', ...fields };
}

function numbers({ kind, bytes }) {
  assert.equal(kind, HABIT);
  const u16 = (at) => bytes[at] + 256 * bytes[at + 1];
  return { anchor: iso(u16(3)), start: iso(u16(5)), carry: u16(7), best: u16(9) };
}

// The done days of a ring between two dates.
function levels(ring, from, to) {
  assert.equal(ring.length, 92);
  const found = {};
  for (let day = number(from); day <= number(to); day++) {
    const place = day % 368;
    const level = (ring[place >> 2] >> (2 * (place & 3))) & 3;
    if (level) found[iso(day)] = level;
  }
  return found;
}

function days(from, to) {
  return Array.from({ length: number(to) - number(from) + 1 }, (_, i) => iso(number(from) + i));
}

function number(date) {
  return Date.parse(`${date}T00:00:00Z`) / 86400000;
}

function iso(day) {
  return new Date(day * 86400000).toISOString().slice(0, 10);
}
