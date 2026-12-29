// The backups that the phone keeps by itself, in its own storage: the newest one and the last complete one,
// and those two from before an app update, a restore or a fresh start. Pure CommonJS with no Pebble
// globals, like settings.js. The rules are in docs/architecture.md, Saved backups.
var readBackup = require('./backup-text').readBackup;
var missingLines = require('./backup-text').missingLines;

var APP_VERSION = '1.0.0'; // package.json's
// Each {number: 1 more than of the copy made before it, version: the app's, id: of the habits on the watch
// (backup-records.js, readHead), text}. Only the number tells which copy is later: the times in the texts
// can be equal, and go back with the phone's clock.
var NEWEST = 'habitz-backup-newest';
var COMPLETE = 'habitz-backup-complete';
var BEFORE = 'habitz-backup-before';
var BEFORE_COMPLETE = 'habitz-backup-before-complete'; // only when `before` is incomplete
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
  // nothing. The app can close after any of these writes, and each can fail: the copies of other habits
  // are put aside before anything takes their place, and the day goes last, so that it is done again.
  function keep(text, backup) {
    var made = readBackup(text).backup;
    if (!made || made.habits.length === 0) return;
    try {
      var copy = { number: nextNumber(), version: APP_VERSION, id: backup.id, text: text };
      putAside(copy);
      if (isComplete(made)) write(COMPLETE, copy);
      else keepComplete(copy);
      write(NEWEST, copy);
      deps.storage.setItem(DAY_KEY, today());
    } catch (e) {
      console.log('Backup not kept: ' + e.message);
    }
  }

  // Before an incomplete one takes the place of the newest: without a last complete one that can be read, the
  // newest can be the only one. One of other habits is put aside already.
  function keepComplete(next) {
    var newest = read(NEWEST);
    if (!newest || isOther(newest, next) || !isComplete(newest.backup)) return;
    if (!read(COMPLETE)) write(COMPLETE, newest);
  }

  // Before the first backup of another version or of other habits: moves the last ones to "from before".
  // An incomplete one there never costs a complete one. Done again after a stop it gives the same.
  function putAside(next) {
    var newest = read(NEWEST);
    var complete = read(COMPLETE);
    var last = isLater(complete, newest) ? complete : newest; // `complete` when the write of the newest failed
    if (!last || !isOther(last, next)) return; // nothing there, or done already
    var before = read(BEFORE);
    // Without a newest, `complete` can be of long ago, and must not push out what is beside it.
    if (!newest && [before, read(BEFORE_COMPLETE)].some(hasTextOf(complete))) return;

    if (isComplete(last.backup)) {
      write(BEFORE, last);
      deps.storage.removeItem(BEFORE_COMPLETE);
      return;
    }
    if (!complete && before && isComplete(before.backup)) complete = before;
    if (complete) write(BEFORE_COMPLETE, complete);
    write(BEFORE, last);
  }

  // For the page: {title, kind, text} each, and one that is there twice only once.
  function list() {
    var newest = read(NEWEST);
    var complete = read(COMPLETE);
    // When only the write of the newest failed.
    var isOld = newest && isLater(complete, newest);
    var before = read(BEFORE);
    var from = ', from before an update, a restore or a fresh start';
    var copies = [
      [isOld ? complete : newest, 'Newest, ' + stateOf(isOld ? complete : newest).toLowerCase()],
      [complete, 'Last complete one'],
      [before, stateOf(before) + from],
      [read(BEFORE_COMPLETE), 'Complete' + from],
      [newest, 'Older, ' + stateOf(newest).toLowerCase()]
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

  function nextNumber() {
    return 1 + Math.max.apply(null, [NEWEST, COMPLETE, BEFORE, BEFORE_COMPLETE].map(function (key) {
      return numberOf(read(key));
    }));
  }

  function write(key, copy) {
    deps.storage.setItem(key, JSON.stringify({
      number: numberOf(copy),
      version: copy.version,
      id: copy.id,
      text: copy.text
    }));
  }

  // {number, version, id, text, backup}, or null without one that can be read.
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
  return copy && isComplete(copy.backup) ? 'Complete' : 'Incomplete';
}

function isOther(copy, next) {
  return copy.version !== next.version || copy.id !== next.id;
}

// Each a copy, or null.
function isLater(copy, than) {
  return copy !== null && (than === null || numberOf(copy) > numberOf(than));
}

// 0 for no copy, or for one of a build that didn't number them.
function numberOf(copy) {
  return copy !== null && typeof copy.number === 'number' ? copy.number : 0;
}

function hasTextOf(copy) {
  return function (other) { return other !== null && other.text === copy.text; };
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
