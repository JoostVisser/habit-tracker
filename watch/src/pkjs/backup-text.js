// A backup as text: the habits with all their days, to keep outside the watch and to change by hand.
// The format is in docs/architecture.md, Backup; it can't change for texts that people have.
//
// A backup: {made: '2026-12-28 09:14', header: 'dots' or 'none', weekStart: 0 for Monday, 5 for
// Saturday or 6 for Sunday, listDays: 0 for the last 7 days or 1 for this week, textSize: 0 for auto,
// 1 for smaller, 2 for regular or 3 for larger, habits: [...], missing: [slots of the habits that can't
// be read], unsaved: whether the watch has changes that aren't in here}. A habit:
// {slot, name, color: a hue name or 'grey', maxLevel, start: the day it was added, first: the day of the
// first mark, marks: '0', '1', '2', '?' (can't be read) or '.' (no day) per day, window: the first day of
// its last year, carry and best: the run that ends just before that day, and the longest one up to
// there}. Days are day numbers.

var DAY_MS = 86400000;
var WEEK_STARTS = { 0: 'Monday', 5: 'Saturday', 6: 'Sunday' };
var LISTS = ['last 7 days', 'this week'];
var TEXT_SIZES = ['auto', 'smaller', 'regular', 'larger'];

function writeBackup(backup) {
  var parts = [['Habitz backup 1', 'Made: ' + backup.made, 'Header: ' + backup.header,
    'Week starts on: ' + WEEK_STARTS[backup.weekStart], 'List: ' + LISTS[backup.listDays],
    'Text size: ' + TEXT_SIZES[backup.textSize]]];
  if (backup.unsaved) {
    parts[0].push('Last changes: not saved', '# The watch couldn\'t save them, so they aren\'t in here.');
  }
  backup.habits.forEach(function (habit) { parts.push(habitLines(habit)); });
  var end = [];
  backup.missing.forEach(function (slot) {
    end.push('Missing: habit ' + (slot + 1));
    end.push('# Habit ' + (slot + 1) + ' can\'t be read on the watch.');
  });
  parts.push(end);
  end.push('End of backup, ' + many(backup.habits.length, 'habit') + ', ' + many(countLines(parts), 'line'));
  return parts.map(function (lines) { return lines.join('\n'); }).join('\n\n');
}

// As the reader counts them: without those for people.
function countLines(parts) {
  return [].concat.apply([], parts).filter(function (line) { return line.charAt(0) !== '#'; }).length;
}

function many(count, thing) {
  return count + ' ' + thing + (count === 1 ? '' : 's');
}

function habitLines(habit) {
  return [
    'Habit ' + (habit.slot + 1) + ': ' + habit.name.replace(/\r\n|\r|\n/g, ' '),
    'Colour: ' + habit.color,
    'Steps: ' + habit.maxLevel,
    'Added: ' + isoDate(habit.start),
    'Streak before ' + isoDate(habit.window) + ': ' + habit.carry + ', best ' + habit.best
  ].concat(monthLines(habit));
}

// From the first mark's month to the last one's. A run of days that can't be read is named above the
// month it starts in.
function monthLines(habit) {
  var lines = [];
  var end = habit.first + habit.marks.length;
  var month = monthOf(habit.first);
  while (month.first < end) {
    var next = monthOf(month.first + 31); // at most 3 days into the next one
    var marks = '';
    for (var day = month.first; day < next.first; day++) {
      if (markOn(habit, day) === '?' && markOn(habit, day - 1) !== '?') {
        lines.push('# Can\'t be read: ' + isoDate(day) + ' to ' + isoDate(lastUnread(habit, day)) + '.');
        lines.push('# Replace each ? with 0, 1 or 2.');
      }
      marks += markOn(habit, day);
    }
    lines.push(month.name + ' ' + marks.match(/.{1,5}/g).join(' '));
    month = next;
  }
  return lines;
}

function lastUnread(habit, day) {
  while (markOn(habit, day + 1) === '?') day++;
  return day;
}

function markOn(habit, day) {
  return habit.marks.charAt(day - habit.first) || '.';
}

function monthOf(day) {
  var name = isoDate(day).slice(0, 7);
  return { name: name, first: Date.parse(name + '-01T00:00:00Z') / DAY_MS };
}

function isoDate(day) {
  return new Date(day * DAY_MS).toISOString().slice(0, 10);
}

// What a backup lacks, for people: a line for each thing, none for a whole backup. Takes a backup as it is
// written and as readBackup gives it. The settings page gets a copy by toString(), so readBackup's rules
// hold here too.
function missingLines(backup) {
  var lines = [];
  var habits = backup.missing.map(function (slot) { return slot + 1; });
  if (habits.length === 1) lines.push('Habit ' + habits[0] + ' can\'t be read and isn\'t in this backup.');
  if (habits.length > 1) {
    lines.push('Habits ' + habits.slice(0, -1).join(', ') + ' and ' + habits[habits.length - 1] +
      ' can\'t be read and aren\'t in this backup.');
  }
  var days = backup.habits.reduce(function (sum, habit) {
    return sum + habit.marks.split('?').length - 1;
  }, 0);
  if (days === 1) lines.push('1 day can\'t be read and is empty in this backup.');
  if (days > 1) lines.push(days + ' days can\'t be read and are empty in this backup.');
  if (backup.unsaved) lines.push('The last changes couldn\'t be saved and may be missing from this backup.');
  return lines;
}

// Returns {backup: ...}, or {error: what is wrong, line: its number, when it is one line}. The
// settings page gets a copy by toString(), so this uses nothing from outside itself, is ES5, and
// follows habits-page.js's rule on "$".
function readBackup(text) {
  var COLORS = ['red', 'orange', 'yellow', 'green', 'teal', 'blue', 'purple', 'pink', 'grey'];
  var WEEK_STARTS = { Monday: 0, Saturday: 5, Sunday: 6 };
  var LISTS = ['last 7 days', 'this week'];
  var TEXT_SIZES = ['auto', 'smaller', 'regular', 'larger'];
  var SLOTS = 10;
  var COUNT_MAX = 65535; // the watch keeps a streak in two bytes
  var DAY_MAX = 65535; // and a day: 1970-01-01 to 2149-06-06
  var LAST_YEAR = 364; // from the first day of a habit's last year to its last one
  var NAME_MAX_BYTES = 48;
  var TOO_FAR = 'The watch can\'t hold this date: it has 1970-01-01 to 2149-06-06.';
  var backup = { habits: [], missing: [] };
  var taken = {}; // the slots that have had a line
  var habit = null; // the one whose lines these are
  var lines = [];
  String(text).split(/\r\n|\r|\n/).forEach(function (line, i) {
    var trimmed = line.trim();
    if (trimmed !== '' && trimmed.charAt(0) !== '#') lines.push({ text: trimmed, number: i + 1 });
  });

  var version = lines.length > 0 && lines[0].text.match(/^Habitz backup ([1-9]\d*)$/);
  if (!version) return { error: 'This isn\'t a Habitz backup. Paste a text from "Copy backup".' };
  if (version[1] !== '1') return { error: 'This backup was made by a newer version of the app. Update the app first.' };
  var incomplete = { error: 'This text isn\'t complete. Copy all of it.' };
  var last = lines[lines.length - 1];
  var end = last.text.match(/^End of backup, ((\d+) habits?, (\d+) lines?)$/);
  if (!end) return incomplete;

  var count = lines.length - 1; // without the last one
  for (var i = 1; i < count; i++) {
    var error = readLine(lines[i].text, lines[i].number);
    if (error) return { error: error, line: lines[i].number };
  }
  if (!backup.made) return { error: 'The backup has no "Made" line.', line: lines[0].number };
  if (!backup.header) return { error: 'The backup has no "Header" line.', line: lines[0].number };
  if (!('weekStart' in backup)) backup.weekStart = WEEK_STARTS.Monday; // an older text
  if (!('listDays' in backup)) backup.listDays = 0; // and here
  if (!('textSize' in backup)) backup.textSize = 0; // and here
  for (var k = 0; k < backup.habits.length; k++) {
    var lacking = lacks(backup.habits[k]);
    if (lacking) return { error: 'This habit has no "' + lacking + '" line.', line: backup.habits[k].line };
  }
  if (Number(end[2]) !== backup.habits.length || Number(end[3]) !== count) {
    return { error: 'The last line says "' + end[1] + '", but this text has ' + backup.habits.length +
      ' and ' + count + ': a line is missing or was added.', line: last.number };
  }
  backup.unsaved = 'unsaved' in backup;
  backup.habits = backup.habits.map(withMarks).sort(function (a, b) { return a.slot - b.slot; });
  backup.missing.sort(function (a, b) { return a - b; });
  return { backup: backup };

  // Each returns what is wrong with the line, or nothing.
  function readLine(line, number) {
    var match;
    if ((match = line.match(/^Made: (\d{4}-\d\d-\d\d) (\d\d:\d\d)$/))) {
      if (dayOf(match[1]) === null) return 'There is no such date.';
      if (!/^([01]\d|2[0-3]):[0-5]\d$/.test(match[2])) return 'There is no such time.';
      return set(backup, 'made', match[1] + ' ' + match[2]);
    }
    // The date was a header until it gave way to none.
    if ((match = line.match(/^Header: (dots|none|date)$/))) {
      return set(backup, 'header', match[1] === 'date' ? 'none' : match[1]);
    }
    if ((match = line.match(/^Week starts on:(.*)$/))) return readWeekStart(match[1].trim());
    if ((match = line.match(/^List:(.*)$/))) return readList(match[1].trim());
    if ((match = line.match(/^Text size:(.*)$/))) return readTextSize(match[1].trim());
    if ((match = line.match(/^Last changes:(.*)$/))) return readUnsaved(match[1].trim());
    if ((match = line.match(/^Missing: habit (\d+)$/))) return readMissing(Number(match[1]));
    if ((match = line.match(/^Habit (\d+):/))) {
      return startHabit(Number(match[1]), line.slice(match[0].length).trim(), number);
    }
    if (!habit) return 'This line isn\'t part of a backup, or it belongs below a habit.';
    if ((match = line.match(/^(\d{4}-\d\d)(\s.*)?$/))) {
      return readMonth(match[1], (match[2] || '').replace(/\s/g, ''));
    }
    if ((match = line.match(/^Colour: (.*)$/))) return readColor(match[1]);
    if ((match = line.match(/^Steps: (.*)$/))) return readSteps(match[1]);
    if ((match = line.match(/^Added: (.*)$/))) return readDay('start', match[1]);
    if ((match = line.match(/^Streak before (.*): (\d+), best (\d+)$/))) {
      return readStreak(match[1], Number(match[2]), Number(match[3]));
    }
    return 'This line isn\'t part of a backup.';
  }

  function readWeekStart(day) {
    if (!WEEK_STARTS.hasOwnProperty(day)) return 'The week starts on Monday, Saturday or Sunday.';
    return set(backup, 'weekStart', WEEK_STARTS[day]);
  }

  function readList(days) {
    if (LISTS.indexOf(days) < 0) return 'The list has the "last 7 days" or "this week".';
    return set(backup, 'listDays', LISTS.indexOf(days));
  }

  function readTextSize(size) {
    if (TEXT_SIZES.indexOf(size) < 0) return 'The text size is auto, smaller, regular or larger.';
    return set(backup, 'textSize', TEXT_SIZES.indexOf(size));
  }

  function readUnsaved(value) {
    if (value !== 'not saved') return 'This line says "not saved", or it isn\'t there.';
    return set(backup, 'unsaved', true);
  }

  function readMissing(n) {
    habit = null;
    return take(n) || void backup.missing.push(n - 1);
  }

  function startHabit(n, name, number) {
    var wrong = take(n);
    if (wrong) return wrong;
    if (name === '') return 'This habit has no name.';
    if (!(utf8Length(name) <= NAME_MAX_BYTES) || name.indexOf('\u0000') >= 0) return 'The watch can\'t hold this name.';
    habit = { slot: n - 1, name: name, months: {}, line: number };
    backup.habits.push(habit);
  }

  function take(n) {
    if (n < 1 || n > SLOTS) return 'There is no habit ' + n + ': a backup has habits 1 to ' + SLOTS + '.';
    if (taken[n]) return 'Habit ' + n + ' is in this text twice.';
    taken[n] = true;
  }

  function readColor(color) {
    if (COLORS.indexOf(color) < 0) return 'The colour is one of ' + COLORS.join(', ') + '.';
    return set(habit, 'color', color);
  }

  function readSteps(steps) {
    if (steps !== '1' && steps !== '2') return 'Steps is 1 or 2.';
    return set(habit, 'maxLevel', Number(steps));
  }

  function readDay(field, date) {
    var day = dayOf(date);
    if (day === null) return 'There is no such date.';
    if (!canHold(field === 'window' ? day + LAST_YEAR : day)) return TOO_FAR;
    return set(habit, field, day);
  }

  function readStreak(date, carry, best) {
    if (carry > COUNT_MAX || best > COUNT_MAX) return 'A streak is at most ' + COUNT_MAX + ' days.';
    var wrong = readDay('window', date);
    if (wrong) return wrong;
    habit.carry = carry;
    habit.best = best;
  }

  function readMonth(month, marks) {
    var first = dayOf(month + '-01');
    if (first === null) return 'There is no month ' + month + '.';
    if (/[^012.?]/.test(marks)) return 'A day is 0, 1, 2, . or ?.';
    var days = 28;
    while (dayOf(month + '-' + (days + 1)) !== null) days++;
    if (marks.length !== days) {
      return month + ' has ' + days + ' days, and this line has ' + marks.length + ' marks.';
    }
    for (var i = 0; i < days; i++) {
      if (/[12]/.test(marks.charAt(i)) && !canHold(first + i)) return TOO_FAR;
    }
    return set(habit.months, first, marks) && month + ' is in this habit twice.';
  }

  function set(target, field, value) {
    if (field in target) return 'This line is here twice.';
    target[field] = value;
  }

  function canHold(day) {
    return day >= 0 && day <= DAY_MAX;
  }

  // NaN for half an emoji, which has no UTF-8.
  function utf8Length(name) {
    try {
      return encodeURIComponent(name).replace(/%../g, 'x').length;
    } catch (e) {
      return NaN;
    }
  }

  // Null when there is no such day.
  function dayOf(date) {
    if (!/^\d{4}-\d\d-\d\d$/.test(date)) return null;
    var time = Date.parse(date + 'T00:00:00Z');
    return isNaN(time) || new Date(time).toISOString().slice(0, 10) !== date ? null : time / 86400000;
  }

  function lacks(read) {
    if (!('color' in read)) return 'Colour';
    if (!('maxLevel' in read)) return 'Steps';
    return 'start' in read ? '' : 'Added';
  }

  // The habit with its months as one row of marks, from its first day to its last.
  function withMarks(read) {
    var firsts = Object.keys(read.months).map(Number).sort(function (a, b) { return a - b; });
    var row = [];
    firsts.forEach(function (first) {
      for (var day = firsts[0] + row.length; day < first; day++) row.push('.');
      row = row.concat(read.months[first].split(''));
    });
    var marks = row.join('');
    var before = marks.match(/^\.*/)[0].length;
    marks = marks.slice(before).replace(/\.+$/, '');
    var whole = { slot: read.slot, name: read.name, color: read.color, maxLevel: read.maxLevel };
    whole.start = read.start;
    if ('window' in read) {
      whole.window = read.window;
      whole.carry = read.carry;
      whole.best = read.best;
    }
    whole.first = marks === '' ? read.start : firsts[0] + before;
    whole.marks = marks;
    return whole;
  }
}

module.exports = { writeBackup: writeBackup, readBackup: readBackup, missingLines: missingLines };
