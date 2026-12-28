// The backup's text (src/pkjs/backup-text.js): what is written reads back the same, and what isn't
// right is refused with its line. The format is in docs/architecture.md, Backup.
const test = require('node:test');
const assert = require('node:assert/strict');
const { writeBackup, readBackup } = require('../src/pkjs/backup-text');

const EXAMPLE = `Habitz backup 1
Made: 2026-12-28 09:14
Header: dots

Habit 1: Read
Colour: purple
Steps: 2
Added: 2026-12-12
Streak before 2025-12-29: 0, best 0
2026-12 ..... ..... .2122 02112 21202 221.. .

Missing: habit 3
# Habit 3 can't be read on the watch.
End of backup, 1 habit`;
const LINES = EXAMPLE.split('\n');

test('a text as the documentation shows it', () => {
  const backup = backupOf([{ first: day('2026-12-12'), marks: '21220211221202221' }], [2]);
  assert.equal(writeBackup(backup), EXAMPLE);
  assert.deepEqual(readBackup(EXAMPLE), { backup });
});

test('six habits come back the same', () => {
  const backup = backupOf([
    {},
    { slot: 1, name: 'Meditate', color: 'teal', start: day('2023-02-27'), first: day('2023-02-27'),
      marks: '0120'.repeat(350), window: day('2025-12-28'), carry: 17, best: 401 },
    { slot: 2, name: 'Stretch', color: 'grey', maxLevel: 1, marks: '2' }, // a 2, though it has one step
    { slot: 4, name: 'No social media', color: 'pink', start: day('2026-03-01'), first: day('2026-02-10'),
      marks: '1' + '0'.repeat(300) }, // a day before the one it was added on
    { slot: 7, name: 'Water', color: 'yellow', carry: 65535, best: 65535 },
    { slot: 9, name: 'Journal', color: 'blue', maxLevel: 1 }
  ], [3, 5]);
  backup.header = 'date';
  assert.deepEqual(readBackup(writeBackup(backup)), { backup });
});

test('a backup without habits comes back the same', () => {
  const backup = backupOf([]);
  assert.match(writeBackup(backup), /\nEnd of backup, 0 habits$/);
  assert.deepEqual(readBackup(writeBackup(backup)), { backup });
});

test('a month has a mark for each of its days, in fives', () => {
  const text = writeBackup(backupOf([{ first: day('2026-12-01'), marks: '1'.repeat(31) }]));
  assert.ok(text.includes('\n2026-12 11111 11111 11111 11111 11111 11111 1\n'));
  const leap = writeBackup(backupOf([{ first: day('2028-02-01'), marks: '1'.repeat(29) }]));
  assert.ok(leap.includes('\n2028-02 11111 11111 11111 11111 11111 1111\n'));
});

test('every month is written, also one without a done day', () => {
  const text = writeBackup(backupOf([{ first: day('2026-01-31'), marks: '1' + '0'.repeat(58) + '1' }]));
  assert.deepEqual(text.match(/^20\d\d-\d\d /gm), ['2026-01 ', '2026-02 ', '2026-03 ']);
  assert.ok(text.includes('\n2026-02 00000 00000 00000 00000 00000 000\n'));
});

test('line ends, spaces, empty lines and lines for people make no difference', () => {
  const loose = [
    '\ufeff', '# from my phone', ...LINES.map((line) => `  ${line}\t`), '', '# the end', ''
  ].join('\r\n').replace('.2122 02112', '.2122   021 12').replace('# Habit 3', '#Habit 3');
  assert.deepEqual(readBackup(loose), readBackup(EXAMPLE));
  assert.deepEqual(readBackup(EXAMPLE.replaceAll('\n', '\r')), readBackup(EXAMPLE));
  const spread = EXAMPLE.replaceAll('\n', '\n\n');
  assert.deepEqual(readBackup(spread), readBackup(EXAMPLE));
});

test('a mistake is refused with its line', () => {
  const month = LINES[9];
  refused(10, 'a day too few', LINES.with(9, month.slice(0, -2)));
  refused(10, 'a level that is none', LINES.with(9, month.replace('2122', '3122')));
  refused(10, 'month 13', LINES.with(9, month.replace('2026-12', '2026-13')));
  refused(10, 'month 0', LINES.with(9, month.replace('2026-12', '2026-00')));
  refused(11, 'the month twice', LINES.toSpliced(10, 0, month));
  refused(11, 'the habit twice', LINES.toSpliced(10, 0, 'Habit 1: Read'));
  refused(5, 'habit 11', LINES.with(4, 'Habit 11: Read'));
  refused(5, 'habit 0', LINES.with(4, 'Habit 0: Read'));
  refused(12, 'missing habit 11', LINES.with(11, 'Missing: habit 11'));
  refused(12, 'a habit that is there is missing', LINES.with(11, 'Missing: habit 1'));
  refused(6, 'an unknown colour', LINES.with(5, 'Colour: mauve'));
  refused(7, 'Steps 3', LINES.with(6, 'Steps: 3'));
  refused(5, 'no name', LINES.with(4, 'Habit 1: '));
  refused(5, 'a habit without its colour', LINES.toSpliced(5, 1));
  refused(5, 'a habit without its day', LINES.toSpliced(7, 1));
  refused(7, 'the colour twice', LINES.toSpliced(6, 0, 'Colour: red'));
  refused(8, 'a day that is none', LINES.with(7, 'Added: 2026-02-29'));
  refused(9, 'too long a streak', LINES.with(8, 'Streak before 2025-12-29: 65536, best 65536'));
  refused(3, 'an unknown header', LINES.with(2, 'Header: values'));
  refused(1, 'no header', LINES.toSpliced(2, 1));
  refused(4, 'a colour without a habit', LINES.with(3, 'Colour: red'));
  refused(4, 'a line that means nothing', LINES.with(3, 'Habitz backup 1'));
  assert.equal(readBackup(LINES.with(9, month.slice(0, -2)).join('\n')).error,
    '2026-12 has 31 days, and this line has 30 marks.');
});

test('a text that is cut off, newer or something else says so', () => {
  const incomplete = { error: 'This text isn\'t complete. Copy all of it.' };
  assert.deepEqual(readBackup(LINES.slice(0, -1).join('\n')), incomplete);
  assert.deepEqual(readBackup(EXAMPLE.slice(0, -40)), incomplete);
  assert.deepEqual(readBackup(EXAMPLE.replace('1 habit', '2 habits')), incomplete);
  assert.deepEqual(readBackup(EXAMPLE.replace('backup 1', 'backup 2')),
    { error: 'This backup was made by a newer version of the app.' });
  for (const text of ['', ' \n', 'Hello', '{"habits":[]}', 'Habitz backup', LINES.slice(1).join('\n')]) {
    assert.deepEqual(readBackup(text), { error: 'This isn\'t a Habitz backup.' });
  }
});

test('any name comes back the same; a line break in it becomes a space', () => {
  for (const name of ['a: b', '# x', "$'", '</script>', '🏃', 'a  b', 'x\u2028y', 'Colour: red', 'End of backup, 1 habit']) {
    assert.equal(readBackup(writeBackup(backupOf([{ name }]))).backup.habits[0].name, name);
  }
  assert.equal(readBackup(writeBackup(backupOf([{ name: 'a\r\nb\nc' }]))).backup.habits[0].name, 'a b c');
});

test('copied into the page by its source, it reads the same', () => {
  const source = readBackup.toString();
  assert.doesNotMatch(source, /\$[$&`'"]/); // Clay would take these for a pattern
  const copied = new Function(`return ${source}`)();
  assert.deepEqual(copied(EXAMPLE), readBackup(EXAMPLE));
  assert.deepEqual(copied(LINES.with(5, 'Colour: mauve').join('\n')), readBackup(LINES.with(5, 'Colour: mauve').join('\n')));
});

test('days that can\'t be read are named above their first month, and read as missing', () => {
  const backup = backupOf([{ first: day('2026-10-30'), marks: '1????' + '0'.repeat(30) + '?' + '1' }]);
  const text = writeBackup(backup);
  assert.ok(text.includes('\n# Can\'t be read: 2026-10-31 to 2026-11-03.\n# Replace each ? with 0, 1 or 2.' +
    '\n2026-10 ..... ..... ..... ..... ..... ....1 ?\n2026-11 ???00 '));
  assert.equal(text.match(/^#/gm).length, 4);
  assert.deepEqual(readBackup(text), { backup });
});

test('a month that isn\'t there has no days, and neither has a habit without months', () => {
  const later = LINES.toSpliced(9, 0, '2026-10 ..... ..... ..... ..... ..... ..... 1');
  const { habits } = readBackup(later.join('\n')).backup;
  assert.equal(habits[0].first, day('2026-10-31'));
  assert.equal(habits[0].marks, '1' + '.'.repeat(41) + '21220211221202221');
  const none = readBackup(LINES.toSpliced(8, 2).join('\n')).backup.habits[0];
  assert.deepEqual(none, { slot: 0, name: 'Read', color: 'purple', maxLevel: 2, start: day('2026-12-12'),
    first: day('2026-12-12'), marks: '' });
});

test('changes that the watch couldn\'t save are told, and read the same', () => {
  const backup = backupOf([{}]);
  const text = writeBackup({ ...backup, unsaved: true });
  assert.ok(text.includes('\nHeader: dots\n# The watch couldn\'t save its last changes: they aren\'t in here.\n'));
  assert.deepEqual(readBackup(text), { backup });
});

// Mail that wraps would leave a line without its "#".
test('no line of a text is over 72 characters', () => {
  const backup = backupOf([{ slot: 9, name: 'x'.repeat(24), carry: 65535, best: 65535, marks: '??1' }], [2]);
  const lines = writeBackup({ ...backup, unsaved: true }).split('\n');
  assert.ok(Math.max(...lines.map((line) => line.length)) <= 72);
});

function refused(line, what, lines) {
  const read = readBackup(lines.join('\n'));
  assert.equal(read.line, line, what);
  assert.equal(typeof read.error, 'string', what);
  assert.equal(read.backup, undefined, what);
}

function backupOf(habits, missing = []) {
  return {
    made: '2026-12-28 09:14',
    header: 'dots',
    habits: habits.map((habit) => ({
      slot: 0, name: 'Read', color: 'purple', maxLevel: 2, start: day('2026-12-12'),
      window: day('2025-12-29'), carry: 0, best: 0, first: day('2026-12-12'), marks: '2', ...habit
    })),
    missing
  };
}

function day(date) {
  return Date.parse(`${date}T00:00:00Z`) / 86400000;
}
