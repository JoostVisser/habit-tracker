// The backups that the phone keeps by itself, in its own storage: the newest one, and the last one from
// before other habits or missing days. A complete one there isn't replaced by an incomplete one. Pure
// CommonJS with no Pebble globals, like settings.js. The rules are in docs/architecture.md, Saved backups.
var readBackup = require('./backup-text').readBackup;
var missingLines = require('./backup-text').missingLines;

// Each {id: of the habits on the watch (backup-records.js, readHead), text}.
var NEWEST = 'habity-backup-newest';
var PREVIOUS = 'habity-backup-previous';
var DAY_KEY = 'habity-backup-day'; // the day of the last one, '2026-12-28'
var DAY_START = 4; // o'clock, as on the watch
var MONTHS = ['January', 'February', 'March', 'April', 'May', 'June', 'July', 'August', 'September',
  'October', 'November', 'December'];

// storage: localStorage. now(): the time, a Date.
function createCopies(deps) {
  function isDue() {
    return deps.storage.getItem(DAY_KEY) !== today() || read(NEWEST) === null;
  }

  // Also when today has one: the watch has other habits now.
  function makeDue() {
    deps.storage.removeItem(DAY_KEY);
  }

  // text, backup: what backup-link.js, exportAll gives. A cut-off text, or one without habits, changes
  // nothing. The app can close after any of these writes, and each can fail: a newest that is put
  // aside is so before it is replaced, and the day goes last, so that it is done again.
  function keep(text, backup) {
    var made = readBackup(text).backup;
    if (!made || made.habits.length === 0) return;
    try {
      var newest = read(NEWEST);
      var isOther = newest && newest.id !== backup.id;
      // After a reset whose writes fail they have another id at the next start, which would count as a second
      // reset. It stays due until the watch has saved them.
      if (isOther && made.unsaved) return;
      var isFirstIncomplete = newest && isComplete(newest.backup) && !isComplete(made);
      var previous = read(PREVIOUS);
      // Such as after a fresh start and a restore of the incomplete one: the complete one still has more.
      var keepsPrevious = newest && !isComplete(newest.backup) && previous && isComplete(previous.backup);
      if ((isOther && !keepsPrevious) || isFirstIncomplete) write(PREVIOUS, newest.id, newest.text);
      write(NEWEST, backup.id, text);
      deps.storage.setItem(DAY_KEY, today());
    } catch (e) {
      console.log('Backup not kept: ' + e.message);
    }
  }

  // For the page: {title, kind, text} each, and one that is there twice only once.
  function list() {
    var newest = read(NEWEST);
    var previous = read(PREVIOUS);
    var copies = [];
    if (newest) copies.push(shown(newest, 'Newest, ', ''));
    if (previous && !(newest && newest.text === previous.text)) {
      copies.push(shown(previous, 'Previous, ', ': from before a reset, a restore or missing days'));
    }
    return copies;
  }

  function write(key, id, text) {
    deps.storage.setItem(key, JSON.stringify({ id: id, text: text }));
  }

  // {id, text, backup}, or null without one that can be read.
  function read(key) {
    try {
      var copy = JSON.parse(deps.storage.getItem(key));
      copy.backup = readBackup(copy.text).backup;
      return copy.backup ? copy : null;
    } catch (e) {
      return null;
    }
  }

  function today() {
    var now = deps.now();
    var early = now.getHours() < DAY_START ? 1 : 0;
    var day = new Date(now.getFullYear(), now.getMonth(), now.getDate() - early, 12);
    return day.getFullYear() + '-' + two(day.getMonth() + 1) + '-' + two(day.getDate());
  }

  return { isDue: isDue, makeDue: makeDue, keep: keep, list: list };
}

function isComplete(backup) {
  return missingLines(backup).length === 0;
}

function shown(copy, name, from) {
  var state = isComplete(copy.backup) ? 'complete' : 'incomplete';
  return { title: titleOf(copy.backup.made), kind: name + state + from, text: copy.text };
}

// '2026-12-28 09:14' as '28 December 2026, 09:14'.
function titleOf(made) {
  return Number(made.slice(8, 10)) + ' ' + MONTHS[Number(made.slice(5, 7)) - 1] + ' ' + made.slice(0, 4) +
    ', ' + made.slice(11);
}

function two(number) {
  return (number < 10 ? '0' : '') + number;
}

module.exports = { createCopies: createCopies };
