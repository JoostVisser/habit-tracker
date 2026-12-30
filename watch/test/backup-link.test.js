// Reading the watch's habits for a backup (src/pkjs/backup-link.js and backup-records.js): asked a
// message at a time, asked again when an answer is lost, and turned into the backup's text. The watch
// here is a list of answers; its side is tested in backup_host.c, on the same bytes
// (fixtures/backup-records.json).
const test = require('node:test');
const assert = require('node:assert/strict');
const { readFileSync } = require('node:fs');
const { join } = require('node:path');
const { createLink } = require('../src/pkjs/backup-link');
const { readBackup } = require('../src/pkjs/backup-text');
const { messageKeys } = require('../package.json').pebble;
const shared = require('./fixtures/backup-records.json');

const BLOCK_54 = 19872; // 2024-05-29 to 2025-05-31
const FIRST_DAY = 20441; // 2025-12-19, of the window that ends on 2026-12-18

test('the bytes the watch makes become its habits and days', () => {
  const { link, asked, results } = start();
  link.received(answer(asked[0], { data: hex(shared.headAnswer), next: 1 }));
  link.received(answer(asked[1], { data: hex(shared.recordsAnswer) }));
  assert.equal(asked.length, 2);
  const { backup } = readBackup(results[0].text);
  assert.equal(backup.made, '2026-12-28 09:04');
  assert.equal(backup.header, shared.header);
  assert.equal(backup.weekStart, shared.weekStart);
  assert.equal(backup.listDays, shared.listDays);
  assert.equal(backup.textSize, shared.textSize);
  assert.deepEqual(backup.missing, []);
  assert.equal(backup.habits.length, shared.habits.length);
  shared.habits.forEach((stored, i) => {
    const habit = backup.habits[i];
    for (const field of ['slot', 'name', 'color', 'maxLevel', 'carry']) assert.equal(habit[field], stored[field]);
    assert.equal(habit.best, stored.longestBefore);
    assert.equal(habit.start, day(stored.start));
    assert.equal(habit.window, day(stored.anchor) - 364);
    const days = { ...stored.days, ...(stored.slot === shared.block.slot ? shared.block.days : {}) };
    assert.deepEqual(doneDays(habit), days);
    assert.equal(habit.first + habit.marks.length - 1, day(stored.anchor));
  });
});

test('payload fields can come by their number, and bytes as signed ones', () => {
  const { link, asked, results } = start();
  const byNumber = (payload) => Object.fromEntries(
    Object.entries(payload).map(([name, value]) => [messageKeys[name], value]));
  link.received(byNumber(answer(asked[0], { data: hex(shared.headAnswer).map((b) => (b << 24) >> 24), next: 1 })));
  link.received(byNumber(answer(asked[1], { data: hex(shared.recordsAnswer).map((b) => (b << 24) >> 24) })));
  assert.equal(readBackup(results[0].text).backup.habits[1].name, 'Café 🏃');
});

test('a lost answer is asked again after 3 s; the late one then changes nothing', () => {
  const { link, asked, results, wait } = start();
  wait(2999);
  assert.equal(asked.length, 1);
  wait(1);
  assert.equal(asked.length, 2);
  assert.deepEqual(asked[1], asked[0]);
  link.received(answer(asked[1], { data: head(), next: 1 }));
  assert.equal(asked.length, 3);
  link.received(answer(asked[0], { data: head(), next: 1 }));
  assert.equal(asked.length, 3);
  link.received(answer(asked[2], { data: habit(0) }));
  link.received(answer(asked[2], { data: habit(0) }));
  assert.equal(results.length, 1);
  assert.equal(readBackup(results[0].text).backup.habits.length, 1);
  wait(20000);
  assert.equal(asked.length, 3);
});

test('answers of another run, step or cursor are ignored', () => {
  const { link, asked } = start();
  for (const other of [{ BackupRun: 1 }, { BackupStep: 4 }, { BackupAt: 1 }]) {
    link.received({ ...answer(asked[0], { data: head(), next: 1 }), ...other });
  }
  link.received({ Header: 1 });
  assert.equal(asked.length, 1);
});

test('after three tries without an answer there is no text', () => {
  const { asked, results, wait } = start();
  wait(8999);
  assert.deepEqual([asked.length, results.length], [3, 0]);
  wait(1);
  assert.deepEqual(results, [{ error: 'no answer', text: undefined }]);
  wait(20000);
  assert.deepEqual([asked.length, results.length], [3, 1]);
});

test('a message that can\'t be delivered is sent again 1 s later', () => {
  const { link, asked, nack, results, wait } = start();
  nack(0);
  wait(999);
  assert.equal(asked.length, 1);
  wait(1);
  assert.equal(asked.length, 2);
  wait(2000); // the first try's 3 s: over, and not a try of its own
  assert.equal(asked.length, 2);
  link.received(answer(asked[1], { data: head(), next: 1 }));
  nack(1);
  wait(1500); // nor does this one ask twice
  assert.equal(asked.length, 3);
  assert.equal(results.length, 0);
});

test('when the habits change meanwhile it starts over, three times at most', () => {
  const { link, asked, results } = start();
  for (const run of [0, 1, 2]) {
    assert.equal(asked.length, 1 + 3 * run);
    link.received(answer(asked.at(-1), { data: head(), next: 1, state: run }));
    link.received(answer(asked.at(-1), { data: habit(0), next: 257, state: run }));
    assert.equal(asked.at(-1).BackupAt, 257);
    link.received(answer(asked.at(-1), { data: habit(1), next: 513, state: run + 1 }));
  }
  assert.equal(asked.length, 9);
  assert.equal(new Set(asked.map((message) => message.BackupRun)).size, 3);
  assert.deepEqual(results, [{ error: 'changed', text: undefined }]);
});

test('a run that starts over keeps nothing of the first', () => {
  const { link, asked, results } = start();
  link.received(answer(asked[0], { data: head(), next: 1, state: 5 }));
  link.received(answer(asked[1], { data: habit(3), next: 1025, state: 5 }));
  link.received(answer(asked[2], { data: [], state: 6 }));
  assert.equal(asked[3].BackupAt, 0);
  link.received(answer(asked[3], { data: head({ slots: [1] }), next: 1, state: 6 }));
  link.received(answer(asked[4], { data: habit(1), state: 6 }));
  assert.deepEqual(readBackup(results[0].text).backup.habits.map(({ slot }) => slot), [1]);
});

test('each run gives its head before it asks for the records, and one that makes no sense isn\'t given', () => {
  const { link, asked, heads } = start();
  link.received(answer(asked[0], { data: hex(shared.headAnswer), next: 1, state: 5 }));
  assert.deepEqual(heads.map(({ shown }) => shown.habits.map(({ name }) => name)), [['Read', 'Café 🏃']]);
  link.received(answer(asked[1], { data: [], state: 6 })); // changed meanwhile
  assert.equal(heads.length, 1);
  link.received(answer(asked[2], { data: head(), next: 1, state: 6 }));
  assert.deepEqual(heads.map(({ shown }) => shown.habits.length), [2, 0]);

  const wrong = start();
  wrong.link.received(answer(wrong.asked[0], { data: head().slice(1), next: 1 }));
  assert.deepEqual([wrong.heads.length, wrong.results.length], [0, 1]);
});

test('a refusal or bytes that make no sense give no text', () => {
  const refusal = start();
  refusal.link.received(answer(refusal.asked[0], { result: 3 }));
  assert.equal(refusal.results[0].error, 'refused');
  const noResult = start(); // the watch leaves it out when its records didn't fit
  const { BackupResult, ...without } = answer(noResult.asked[0], { next: 1 });
  noResult.link.received(without);
  assert.equal(noResult.results[0].error, 'refused');
  const heads = {
    'another version': [3, ...head().slice(1)],
    'a byte short': head().slice(0, 19)
  };
  for (const [name, data] of Object.entries(heads)) {
    const other = start();
    other.link.received(answer(other.asked[0], { data, next: 1 }));
    assert.ok(other.results[0]?.error, name);
  }
  const cut = start();
  cut.link.received(answer(cut.asked[0], { data: head(), next: 1 }));
  cut.link.received(answer(cut.asked[1], { data: habit(0).slice(0, -1) }));
  assert.ok(cut.results[0].error);
  assert.equal(cut.results.length, 1);
});

test('the days of a block that can\'t be read are named, and those of the next block are there', () => {
  const start2024 = day('2024-05-01');
  const text = exported([
    ...habit(0, { start: start2024 }),
    ...block(0, 53, { [start2024]: 1 }),
    4, 0, 1, 54,
    ...block(0, 55, { [day('2025-06-01')]: 2 })
  ]);
  assert.ok(text.includes('\n# Can\'t be read: 2024-05-29 to 2025-05-31.\n# Replace each ? with 0, 1 or 2.\n2024-05 '));
  const read = readBackup(text).backup.habits[0];
  const marks = (from, to) => read.marks.slice(from - read.first, to - read.first + 1);
  assert.equal(marks(start2024, BLOCK_54 - 1), '1' + '0'.repeat(27));
  assert.equal(marks(BLOCK_54, BLOCK_54 + 367), '?'.repeat(368));
  assert.equal(marks(BLOCK_54 + 368, BLOCK_54 + 369), '20');
});

test('a block that didn\'t come has no done day', () => {
  const read = readBackup(exported(habit(0, { start: FIRST_DAY - 3 }))).backup.habits[0];
  assert.equal(read.first, FIRST_DAY - 3);
  assert.equal(read.marks.slice(0, 4), '0000');
});

test('a day that is in the record and in a block has the record\'s level', () => {
  const days = { [FIRST_DAY]: 1 };
  const text = exported([
    ...habit(0, { start: FIRST_DAY - 1, days }),
    ...block(0, 55, { [FIRST_DAY - 2]: 2, [FIRST_DAY - 1]: 2, [FIRST_DAY]: 2, [FIRST_DAY + 1]: 2 })
  ]);
  const read = readBackup(text).backup.habits[0];
  assert.equal(read.first, FIRST_DAY - 1); // a day before the habit's first one isn't its own
  assert.equal(read.marks.slice(0, 3), '210');
});

test('a done day before the habit was added is its first', () => {
  const start = day('2026-12-12');
  const read = readBackup(exported(habit(0, { start, days: { [start - 9]: 1 } }))).backup.habits[0];
  assert.equal(read.start, start);
  assert.equal(read.first, start - 9);
});

test('a habit that can\'t be read is missing', () => {
  const { backup } = readBackup(exported([3, 2, 0, ...habit(4)], { slots: [4], missing: [2] }));
  assert.deepEqual(backup.missing, [2]);
  assert.deepEqual(backup.habits.map(({ slot }) => slot), [4]);
});

test('a backup without a habit that the watch has is never given: it starts over', () => {
  for (const stored of [{ slots: [0, 1] }, { slots: [0], missing: [3] }, { slots: [] }]) {
    const { link, asked, results } = start();
    for (let run = 0; run < 3; run++) {
      link.received(answer(asked.at(-1), { data: head(stored), next: 1 }));
      link.received(answer(asked.at(-1), { data: habit(0) }));
    }
    assert.equal(asked.length, 6);
    assert.deepEqual(results, [{ error: 'changed', text: undefined }]);
  }
});

test('each week start, list and text size is in the text, and in the end of an import of it', () => {
  for (const [weekStart, listDays, textSize] of [[0, 0, 0], [5, 0, 1], [6, 0, 2], [0, 1, 3], [6, 1, 0]]) {
    const { backup } = readBackup(exported(habit(0), { weekStart, listDays, textSize }));
    assert.deepEqual([backup.weekStart, backup.listDays, backup.textSize], [weekStart, listDays, textSize]);
    const { link, asked } = start();
    link.importAll(5000, backup, () => {});
    link.received(answer(asked.at(-1), { next: 0 }));
    link.received(answer(asked.at(-1), { next: 1 }));
    assert.deepEqual(asked.at(-1).BackupData, [0, 1, 0, 1, 0, weekStart, listDays, textSize]);
  }
});

test('changes that the watch couldn\'t save are told in the text', () => {
  assert.equal(readBackup(exported(habit(0), { unsaved: 1 })).backup.unsaved, true);
  assert.equal(readBackup(exported(habit(0))).backup.unsaved, false);
});

test('a change during the read that the watch couldn\'t save is told by its last answer', () => {
  const { link, asked, results } = start();
  link.received(answer(asked[0], { data: head(), next: 1 }));
  link.received(answer(asked[1], { data: habit(0), next: -2 }));
  assert.equal(asked.length, 2);
  assert.equal(readBackup(results[0].text).backup.unsaved, true);
});

test('a level that can\'t be is a day that can\'t be read', () => {
  const start = FIRST_DAY - 1;
  const text = exported([...habit(0, { start, days: { [FIRST_DAY + 1]: 3 } }), ...block(0, 55, { [start]: 3 })]);
  assert.equal(readBackup(text).backup.habits[0].marks.slice(0, 4), '?0?0');
  const early = exported(habit(0, { days: { [FIRST_DAY + 5]: 3 } }));
  assert.equal(readBackup(early).backup.habits[0].first, FIRST_DAY + 5);
});

// The watch then says that the restore was interrupted (main.c, on_quiet).
test('the watch waits longer for the next message of a restore than the phone can still be trying', () => {
  const main = readFileSync(join(__dirname, '../src/c/main.c'), 'utf8');
  const quiet = Number(main.match(/#define QUIET_MS (\d+)/)[1]);
  const { link, asked, now, wait } = start();
  let end;
  link.importAll(5000, readBackup(exported(habit(0))).backup, () => { end = now(); });
  link.received(answer(asked.at(-1), { next: 0 }));
  const part = now(); // comes at once, but its answer only just in time, and then nothing gets through
  assert.equal(asked.at(-1).BackupStep, 3);
  wait(8999);
  link.received(answer(asked.at(-1), { next: 1 }));
  assert.equal(asked.at(-1).BackupStep, 4);
  wait(60000);
  assert.equal(end - part, 32999);
  assert.ok(quiet > end - part, `${quiet}`);
});

test('an import that is given up is told to the watch, three times at most', () => {
  const { link, asked, wait } = start();
  const count = asked.length;
  link.giveUp(5000);
  assert.deepEqual(asked.at(-1), { BackupStep: 5, BackupRun: 5000, BackupAt: 0 });
  wait(60000);
  assert.equal(asked.length, count + 3);
  link.giveUp(5000);
  link.received(answer(asked.at(-1), {}));
  wait(60000);
  assert.equal(asked.length, count + 4);
});

test('a page that opens before the watch answered a give up: that goes on, and the habits come after it', () => {
  const givingUp = () => {
    const phone = start();
    phone.link.stop(); // the export that start() began
    phone.asked.length = 0;
    phone.link.giveUp(5000);
    const steps = () => phone.asked.map(({ BackupStep }) => BackupStep);
    return { ...phone, steps, exported: phone.link.exportAll((error) => phone.results.push(error), (head) => phone.heads.push(head)) };
  };

  const answered = givingUp();
  answered.wait(3000);
  assert.deepEqual(answered.steps(), [5, 5]);
  answered.link.received(answer(answered.asked.at(-1), {}));
  assert.deepEqual(answered.steps(), [5, 5, 1]);
  answered.link.received(answer(answered.asked.at(-1), { data: head(), next: 1 }));
  assert.equal(answered.heads.length, 1);

  const silent = givingUp();
  silent.wait(9000);
  assert.deepEqual(silent.steps(), [5, 5, 5, 1]);

  // The page doesn't wait that long: it opens without a backup, and stops only the export.
  const stopped = givingUp();
  stopped.link.stop();
  stopped.wait(60000);
  assert.deepEqual(stopped.steps(), [5, 5, 5]);
  assert.deepEqual(stopped.results, []);
});

// exportAll has asked for the head. asked: the messages sent, by name; nack(i): the ith wasn't
// delivered; results: what exportAll gave, and heads: before that; wait(ms) runs the timers.
function start() {
  const names = Object.fromEntries(Object.entries(messageKeys).map(([name, number]) => [number, name]));
  const asked = [];
  const nacks = [];
  const results = [];
  const heads = [];
  let timers = [];
  let time = 0;
  const link = createLink({
    send(message, onAck, onNack) {
      asked.push(Object.fromEntries(Object.entries(message).map(([key, value]) => [names[key], value])));
      nacks.push(onNack);
    },
    schedule(run, ms) { timers.push({ run, due: time + ms }); },
    now: () => new Date(2026, 11, 28, 9, 4),
    keys: messageKeys
  });
  link.exportAll((error, text) => results.push({ error, text }), (head) => heads.push(head));
  assert.deepEqual([asked[0].BackupStep, asked[0].BackupAt], [1, 0]);

  function wait(ms) {
    const end = time + ms;
    for (;;) {
      timers.sort((a, b) => a.due - b.due);
      if (timers.length === 0 || timers[0].due > end) break;
      const timer = timers.shift();
      time = timer.due;
      timer.run();
    }
    time = end;
  }
  return { link, asked, results, heads, wait, now: () => time, nack: (i) => nacks[i]() };
}

function exported(records, stored) {
  const { link, asked, results } = start();
  link.received(answer(asked[0], { data: head(stored), next: 1 }));
  link.received(answer(asked[1], { data: records }));
  return results[0].text;
}

function answer(message, { data, next = -1, state = 0, result = 1 }) {
  const payload = { ...message, BackupNext: next, BackupState: state, BackupResult: result };
  return data && data.length ? { ...payload, BackupData: data } : payload;
}

function head({ slots = [0], missing = [], unsaved = 0, weekStart = 0, listDays = 0, textSize = 0 } = {}) {
  const mask = (list) => list.reduce((bits, slot) => bits | (1 << slot), 0);
  const u16 = (value) => [value & 255, value >> 8];
  return [2, 0, 69, 81, ...u16(mask(slots)), ...u16(mask(missing)), 0, 0, 0, 0, unsaved, weekStart, listDays, textSize,
    0, weekStart, listDays, textSize];
}

// Its record, in a window that ends on 18 December 2026.
function habit(slot, { start = FIRST_DAY + 364, days = {} } = {}) {
  const u16 = (value) => [value & 255, value >> 8];
  const bytes = [3, 6, 2, ...u16(FIRST_DAY + 364), ...u16(start), ...u16(0), ...u16(0), ...ring(days), 82];
  return [1, slot, bytes.length, ...bytes];
}

function block(slot, number, days) {
  return [2, slot, 93, number, ...ring(days)];
}

function ring(days) {
  const bytes = Array(92).fill(0);
  for (const [date, level] of Object.entries(days)) {
    bytes[(date % 368) >> 2] |= level << (2 * (date % 368 % 4));
  }
  return bytes;
}

function doneDays(habit) {
  const days = [...habit.marks].map((mark, i) => [iso(habit.first + i), Number(mark)]);
  return Object.fromEntries(days.filter(([, level]) => level > 0));
}

function hex(text) {
  return text.match(/../g).map((byte) => parseInt(byte, 16));
}

function day(date) {
  return Date.parse(`${date}T00:00:00Z`) / 86400000;
}

function iso(number) {
  return new Date(number * 86400000).toISOString().slice(0, 10);
}
