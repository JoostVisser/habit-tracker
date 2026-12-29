// The backups that the phone keeps by itself, in its own storage: the newest one, the last complete one,
// and the last one from before an app update, a restore or a fresh start. Pure CommonJS with no Pebble
// globals, like settings.js. The rules are in docs/architecture.md, Saved backups.
var readBackup = require('./backup-text').readBackup;
var missingLines = require('./backup-text').missingLines;

var APP_VERSION = '1.0.0'; // package.json's
// Each {version: the app's, id: of the habits on the watch (backup-records.js, readHead), text}.
var NEWEST = 'habitz-backup-newest';
var COMPLETE = 'habitz-backup-complete';
var BEFORE = 'habitz-backup-before';
var DAY_KEY = 'habitz-backup-day'; // the day of the last one, '2026-12-28'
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
  // nothing. The app can close after any of these writes, and each can fail: the copy of other habits is
  // put aside before anything takes its place, and the day goes last, so that it is done again.
  function keep(text, backup) {
    var made = readBackup(text).backup;
    if (!made || made.habits.length === 0) return;
    var copy = { version: APP_VERSION, id: backup.id, text: text };
    var last = lastGood();
    try {
      if (last && (last.version !== copy.version || last.id !== copy.id) && isWorthBefore(last)) {
        write(BEFORE, last);
      }
      if (isComplete(made)) write(COMPLETE, copy);
      write(NEWEST, copy);
      deps.storage.setItem(DAY_KEY, today());
    } catch (e) {
      console.log('Backup not kept: ' + e.message);
    }
  }

  // The one worth keeping of those before: an incomplete one only when there is no other.
  function lastGood() {
    var newest = read(NEWEST);
    return newest && isComplete(newest.backup) ? newest : read(COMPLETE) || newest;
  }

  // An incomplete one never takes the place of a complete one from before.
  function isWorthBefore(copy) {
    var before = read(BEFORE);
    return isComplete(copy.backup) || !before || !isComplete(before.backup);
  }

  // For the page: {title, kind, text} each, and one that is there twice only once.
  function list() {
    var newest = read(NEWEST);
    var complete = read(COMPLETE);
    // When only the write of the newest failed.
    var isOld = newest && complete && complete.backup.made > newest.backup.made;
    var copies = [
      [isOld ? complete : newest, 'Newest, ' + stateOf(isOld ? complete : newest)],
      [complete, 'Last complete one'],
      [read(BEFORE), 'From before an update, a restore or a fresh start'],
      [newest, 'Older, ' + stateOf(newest)]
    ];
    var texts = [];
    return copies.filter(function (one) {
      if (!one[0] || texts.indexOf(one[0].text) >= 0) return false;
      texts.push(one[0].text);
      return true;
    }).map(function (one) {
      return { title: titleOf(one[0].backup.made), kind: one[1], text: one[0].text };
    });
  }

  function write(key, copy) {
    deps.storage.setItem(key, JSON.stringify({ version: copy.version, id: copy.id, text: copy.text }));
  }

  // {version, id, text, backup}, or null without one that can be read.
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

function stateOf(copy) {
  return copy && isComplete(copy.backup) ? 'complete' : 'incomplete';
}

// '2026-12-28 09:14' as '28 December 2026, 09:14'.
function titleOf(made) {
  return Number(made.slice(8, 10)) + ' ' + MONTHS[Number(made.slice(5, 7)) - 1] + ' ' + made.slice(0, 4) +
    ', ' + made.slice(11);
}

function two(number) {
  return (number < 10 ? '0' : '') + number;
}

module.exports = { createCopies: createCopies, APP_VERSION: APP_VERSION };
