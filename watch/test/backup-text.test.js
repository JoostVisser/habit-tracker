// The backup's text (src/pkjs/backup-text.js): what is written reads back the same, and what isn't
// right is refused with its line. The format is in docs/architecture.md, Backup.
const test = require('node:test');
const assert = require('node:assert/strict');
const { writeBackup, readBackup, missingLines } = require('../src/pkjs/backup-text');

const EXAMPLE = `Habity backup 1
Made: 2026-12-28 09:14
Header: dots
Week starts on: Monday
List: last 7 days
Text size: auto

Habit 1: Read
Colour: purple
Steps: 2
Added: 2026-12-12
Streak before 2025-12-29: 0, best 0
2026-12 ..... ..... .2122 02112 21202 221.. .

Missing: habit 3
# Habit 3 can't be read on the watch.
End of backup, 1 habit, 13 lines`;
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
  assert.deepEqual(readBackup(writeBackup(backup)), { backup });
});

test('both headers come back the same, and the date of earlier texts reads as none', () => {
  for (const header of ['dots', 'none']) {
    const backup = { ...backupOf([]), header };
    const text = writeBackup(backup);
    assert.ok(text.includes(`\nHeader: ${header}\nWeek starts on: Monday\n`));
    assert.deepEqual(readBackup(text), { backup });
  }
  assert.equal(readBackup(LINES.with(2, 'Header: date').join('\n')).backup.header, 'none');
});

test('each week start comes back the same, and counts as a line', () => {
  for (const [weekStart, name] of [[0, 'Monday'], [5, 'Saturday'], [6, 'Sunday']]) {
    const backup = { ...backupOf([]), weekStart };
    const text = writeBackup(backup);
    assert.ok(text.includes(`\nHeader: dots\nWeek starts on: ${name}\nList: last 7 days\n`));
    assert.match(text, /, 6 lines$/);
    assert.deepEqual(readBackup(text), { backup });
  }
});

test('both choices for the list come back the same, and count as a line', () => {
  for (const [listDays, name] of [[0, 'last 7 days'], [1, 'this week']]) {
    const backup = { ...backupOf([]), listDays };
    const text = writeBackup(backup);
    assert.ok(text.includes(`\nWeek starts on: Monday\nList: ${name}\n`));
    assert.match(text, /, 6 lines$/);
    assert.deepEqual(readBackup(text), { backup });
  }
});

test('each text size comes back the same, right below the list, and counts as a line', () => {
  for (const [textSize, name] of [[0, 'auto'], [1, 'smaller'], [2, 'regular'], [3, 'larger']]) {
    const backup = { ...backupOf([]), textSize };
    const text = writeBackup(backup);
    assert.ok(text.includes(`\nList: last 7 days\nText size: ${name}\n`));
    assert.match(text, /, 6 lines$/);
    assert.deepEqual(readBackup(text), { backup });
  }
});

test('a text from before one of these choices gives Monday, the last 7 days and the watch\'s text size', () => {
  const noSize = LINES.toSpliced(5, 1).with(-1, 'End of backup, 1 habit, 12 lines');
  assert.deepEqual(readBackup(noSize.join('\n')), readBackup(EXAMPLE));
  assert.equal(readBackup(noSize.join('\n')).backup.textSize, 0);
  const noList = LINES.toSpliced(4, 2).with(-1, 'End of backup, 1 habit, 11 lines');
  assert.deepEqual(readBackup(noList.join('\n')), readBackup(EXAMPLE));
  const neither = LINES.toSpliced(3, 3).with(-1, 'End of backup, 1 habit, 10 lines');
  assert.deepEqual(readBackup(neither.join('\n')), readBackup(EXAMPLE));
});

test('a backup without habits comes back the same', () => {
  const backup = backupOf([]);
  assert.match(writeBackup(backup), /\nEnd of backup, 0 habits, 6 lines$/);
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
  const month = LINES[12];
  refused(13, 'a day too few', LINES.with(12, month.slice(0, -2)));
  refused(13, 'a level that is none', LINES.with(12, month.replace('2122', '3122')));
  refused(13, 'month 13', LINES.with(12, month.replace('2026-12', '2026-13')));
  refused(13, 'month 0', LINES.with(12, month.replace('2026-12', '2026-00')));
  refused(14, 'the month twice', LINES.toSpliced(13, 0, month));
  refused(14, 'the habit twice', LINES.toSpliced(13, 0, 'Habit 1: Read'));
  refused(8, 'habit 11', LINES.with(7, 'Habit 11: Read'));
  refused(8, 'habit 0', LINES.with(7, 'Habit 0: Read'));
  refused(15, 'missing habit 11', LINES.with(14, 'Missing: habit 11'));
  refused(15, 'a habit that is there is missing', LINES.with(14, 'Missing: habit 1'));
  refused(9, 'an unknown colour', LINES.with(8, 'Colour: mauve'));
  refused(10, 'Steps 3', LINES.with(9, 'Steps: 3'));
  refused(8, 'no name', LINES.with(7, 'Habit 1: '));
  refused(8, 'a habit without its colour', LINES.toSpliced(8, 1));
  refused(8, 'a habit without its day', LINES.toSpliced(10, 1));
  refused(10, 'the colour twice', LINES.toSpliced(9, 0, 'Colour: red'));
  refused(11, 'a day that is none', LINES.with(10, 'Added: 2026-02-29'));
  refused(12, 'too long a streak', LINES.with(11, 'Streak before 2025-12-29: 65536, best 65536'));
  for (const header of ['nothing', 'None', '1', '']) refused(3, header, LINES.with(2, `Header: ${header}`));
  refused(4, 'the header twice', LINES.toSpliced(3, 0, 'Header: date'));
  for (const start of ['Tuesday', 'sunday', '6', '', 'toString']) refused(4, start, LINES.with(3, `Week starts on: ${start}`));
  refused(7, 'the week start twice', LINES.toSpliced(6, 0, 'Week starts on: Monday'));
  for (const list of ['Last 7 days', 'week', '1', '', 'toString']) refused(5, list, LINES.with(4, `List: ${list}`));
  refused(7, 'the list twice', LINES.toSpliced(6, 0, 'List: this week'));
  for (const size of ['huge', 'Larger', '3', '', 'toString']) refused(6, size, LINES.with(5, `Text size: ${size}`));
  assert.equal(readBackup(LINES.with(5, 'Text size: huge').join('\n')).error,
    'The text size is auto, smaller, regular or larger.');
  refused(7, 'the text size twice', LINES.toSpliced(6, 0, 'Text size: larger'));
  refused(1, 'no header', LINES.toSpliced(2, 1));
  refused(7, 'a colour without a habit', LINES.with(6, 'Colour: red'));
  refused(7, 'a line that means nothing', LINES.with(6, 'Habity backup 1'));
  for (const time of ['99:99', '24:00', '09:60']) refused(2, time, LINES.with(1, `Made: 2026-12-28 ${time}`));
  for (const value of ['saved', 'Not saved', '']) refused(7, value, LINES.with(6, `Last changes: ${value}`));
  refused(8, 'the last changes twice', LINES.toSpliced(6, 1, 'Last changes: not saved', 'Last changes: not saved'));
  assert.equal(readBackup(LINES.with(12, month.slice(0, -2)).join('\n')).error,
    '2026-12 has 31 days, and this line has 30 marks.');
});

test('a text that is cut off, newer or something else says so', () => {
  const incomplete = { error: 'This text isn\'t complete. Copy all of it.' };
  assert.deepEqual(readBackup(LINES.slice(0, -1).join('\n')), incomplete);
  assert.deepEqual(readBackup(EXAMPLE.slice(0, -40)), incomplete);
  assert.deepEqual(readBackup(EXAMPLE.replace(', 13 lines', '')), incomplete);
  assert.deepEqual(readBackup(EXAMPLE.replace(', 1 habit', '')), incomplete);
  assert.deepEqual(readBackup(EXAMPLE.replace('backup 1', 'backup 2')),
    { error: 'This backup was made by a newer version of the app. Update the app first.' });
  const others = ['Habitz backup 1', 'Habitz backup 2', 'habity backup 1', 'Habitica backup 1', 'Habity backup', 'Hello']
    .map((line) => LINES.with(0, line).join('\n'));
  for (const text of ['', ' \n', 'Hello', '{"habits":[]}', LINES.slice(1).join('\n'), ...others]) {
    assert.deepEqual(readBackup(text), { error: 'This isn\'t a Habity backup. Paste a text from "Copy backup".' });
  }
});

// Each of these is a good text by itself, but for the numbers in its last line.
test('a text that lost a line in the middle is refused, and so is one with a line more', () => {
  const whole = writeBackup(backupOf([
    { marks: '2'.repeat(400) },
    { slot: 1, name: 'Run', marks: '1'.repeat(400) }
  ], [4])).split('\n');
  assert.equal(whole.at(-1), 'End of backup, 2 habits, 45 lines');
  const months = whole.flatMap((line, i) => (/^\d{4}-/.test(line) ? [i] : []));
  assert.equal(months.length, 28);
  const lost = {
    'six months in the middle': months.slice(4, 10),
    'the last months of a habit': months.slice(11, 14),
    'all months of a habit': months.slice(14),
    'a streak': [whole.findIndex((line) => line.startsWith('Streak'))],
    'a missing habit': [whole.indexOf('Missing: habit 5')]
  };
  for (const [what, indexes] of Object.entries(lost)) {
    const lines = whole.filter((_, i) => !indexes.includes(i));
    refused(lines.length, what, lines);
    assert.equal(readBackup(lines.join('\n')).error, `The last line says "2 habits, 45 lines", but this text has 2 ` +
      `and ${45 - indexes.length}: a line is missing or was added.`);
    assert.ok(readBackup(lines.join('\n').replace('45 lines', `${45 - indexes.length} lines`)).backup, what);
  }

  const more = whole.toSpliced(-1, 0, 'Missing: habit 6');
  refused(more.length, 'a line more', more);
  const fewer = whole.with(-1, 'End of backup, 1 habit, 45 lines');
  refused(fewer.length, 'another number of habits', fewer);
  const run = whole.toSpliced(whole.indexOf('Habit 2: Run'), 19);
  assert.match(readBackup(run.join('\n')).error, /but this text has 1 and 26:/);
});

test('another mark, and lines for people, change no number', () => {
  const text = EXAMPLE.replace('.2122', '.0?22').replace('Missing', '# mine\n\n#\nMissing');
  assert.equal(readBackup(text).backup.habits[0].marks.slice(0, 4), '0?22');
});

test('any name comes back the same; a line break in it becomes a space', () => {
  for (const name of ['a: b', '# x', "$'", '</script>', '🏃', 'a  b', 'x\u2028y', 'Colour: red', 'End of backup, 1 habit, 12 lines']) {
    assert.equal(readBackup(writeBackup(backupOf([{ name }]))).backup.habits[0].name, name);
  }
  assert.equal(readBackup(writeBackup(backupOf([{ name: 'a\r\nb\nc' }]))).backup.habits[0].name, 'a b c');
});

test('copied into the page by its source, it reads the same', () => {
  const source = readBackup.toString();
  assert.doesNotMatch(source, /\$[$&`'"]/); // Clay would take these for a pattern
  const copied = new Function(`return ${source}`)();
  assert.deepEqual(copied(EXAMPLE), readBackup(EXAMPLE));
  assert.deepEqual(copied(LINES.with(8, 'Colour: mauve').join('\n')), readBackup(LINES.with(8, 'Colour: mauve').join('\n')));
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
  const later = LINES.toSpliced(12, 0, '2026-10 ..... ..... ..... ..... ..... ..... 1');
  const { habits } = readBackup(later.with(-1, 'End of backup, 1 habit, 14 lines').join('\n')).backup;
  assert.equal(habits[0].first, day('2026-10-31'));
  assert.equal(habits[0].marks, '1' + '.'.repeat(41) + '21220211221202221');
  const fewer = LINES.toSpliced(11, 2).with(-1, 'End of backup, 1 habit, 11 lines');
  const none = readBackup(fewer.join('\n')).backup.habits[0];
  assert.deepEqual(none, { slot: 0, name: 'Read', color: 'purple', maxLevel: 2, start: day('2026-12-12'),
    first: day('2026-12-12'), marks: '' });
});

test('changes that the watch couldn\'t save are told, and read the same', () => {
  const backup = { ...backupOf([{}]), unsaved: true };
  const text = writeBackup(backup);
  assert.ok(text.includes('\nHeader: dots\nWeek starts on: Monday\nList: last 7 days\nText size: auto\nLast changes: not saved\n# The watch couldn\'t save them, so they aren\'t in here.\n'));
  assert.deepEqual(readBackup(text), { backup });
});

test('a whole backup has nothing to warn about', () => {
  assert.deepEqual(missingLines(backupOf([{}, { slot: 4, marks: '0120' }])), []);
  assert.deepEqual(missingLines(backupOf([])), []);
});

test('habits that can\'t be read are named by their place', () => {
  const lines = (missing) => missingLines(backupOf([{}], missing));
  assert.deepEqual(lines([2]), ['Habit 3 can\'t be read and isn\'t in this backup.']);
  assert.deepEqual(lines([2, 4]), ['Habits 3 and 5 can\'t be read and aren\'t in this backup.']);
  assert.deepEqual(lines([2, 4, 9]), ['Habits 3, 5 and 10 can\'t be read and aren\'t in this backup.']);
});

test('days that can\'t be read are counted over all habits', () => {
  const lines = (...marks) => missingLines(backupOf(marks.map((m, slot) => ({ slot, marks: m }))));
  assert.deepEqual(lines('012', '1?0'), ['1 day can\'t be read and is empty in this backup.']);
  assert.deepEqual(lines('?12?', '012', '1?0'), ['3 days can\'t be read and are empty in this backup.']);
});

test('changes that weren\'t saved may be missing', () => {
  assert.deepEqual(missingLines({ ...backupOf([{}]), unsaved: true }),
    ['The last changes couldn\'t be saved and may be missing from this backup.']);
});

test('all that is missing has a line each, the same for a text that is read back and in the page', () => {
  const backup = { ...backupOf([{ marks: '1??' }], [2, 4]), unsaved: true };
  const lines = [
    'Habits 3 and 5 can\'t be read and aren\'t in this backup.',
    '2 days can\'t be read and are empty in this backup.',
    'The last changes couldn\'t be saved and may be missing from this backup.'
  ];
  assert.deepEqual(missingLines(backup), lines);
  const inPage = new Function(`return ${missingLines.toString()}`)();
  assert.deepEqual(inPage(readBackup(writeBackup(backup)).backup), lines);
  assert.doesNotMatch(missingLines.toString(), /\$[$&`'"]/); // Clay's String.replace
});

// Mail that wraps would leave a line without its "#".
test('no line of a text is over 72 characters', () => {
  const backup = backupOf([{ slot: 9, name: 'x'.repeat(24), carry: 65535, best: 65535, marks: '??1' }], [2]);
  const lines = writeBackup({ ...backup, unsaved: true }).split('\n');
  assert.ok(Math.max(...lines.map((line) => line.length)) <= 72);
});

test('a name that the watch can\'t hold is refused with its line', () => {
  const named = (name) => LINES.with(7, `Habit 1: ${name}`);
  assert.equal(readBackup(named('\u{1F3C3}'.repeat(12)).join('\n')).backup.habits[0].name, '\u{1F3C3}'.repeat(12));
  refused(8, '49 bytes', named('\u{1F3C3}'.repeat(12) + 'x'));
  refused(8, 'half an emoji', named('x\ud83c'));
  refused(8, 'a NUL character', named('Re\0ad'));
});

// A watch whose clock is wrong can write any day that two bytes hold, and its last year starts 364
// days before one.
test('a date is refused only when the watch can\'t hold it', () => {
  const read = (at, line) => readBackup(LINES.with(at, line).join('\n'));
  for (const date of ['1970-01-01', '2149-06-06']) assert.ok(read(10, `Added: ${date}`).backup, date);
  for (const date of ['1969-12-31', '2149-06-07']) refused(11, date, LINES.with(10, `Added: ${date}`));
  for (const date of ['1969-01-02', '2148-06-07']) assert.ok(read(11, `Streak before ${date}: 0, best 0`).backup, date);
  for (const date of ['1969-01-01', '2148-06-08']) refused(12, date, LINES.with(11, `Streak before ${date}: 0, best 0`));
  const month = (name, days, done) => `${name} ${'.'.repeat(done - 1)}1${'.'.repeat(days - done)}`;
  assert.ok(read(12, month('2149-06', 30, 6)).backup);
  refused(13, 'a day done too late', LINES.with(12, month('2149-06', 30, 7)));
  refused(13, 'a day done too early', LINES.with(12, month('1969-12', 31, 31)));
  assert.ok(read(1, 'Made: 2200-01-01 09:14').backup);
});

test('a text made on the first and the last day the watch can hold reads back the same', () => {
  for (const date of [0, 65535]) {
    const backup = backupOf([{ start: date, first: date, window: date - 364 }]);
    assert.deepEqual(readBackup(writeBackup(backup)), { backup });
  }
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
    weekStart: 0,
    listDays: 0,
    textSize: 0,
    unsaved: false,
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
