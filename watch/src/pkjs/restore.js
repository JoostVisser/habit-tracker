// Puts a backup back on the watch, and makes the settings page tell the same. The app can close at any
// moment, so the backup is stored from before its first message until its last step on the phone, and
// goes on at the next `ready`. Pure CommonJS with no Pebble globals, like settings.js. The rules are in
// docs/architecture.md, Putting a backup back.
var readBackup = require('./backup-text').readBackup;
var settings = require('./settings');
var NO_ANSWER = require('./backup-link').NO_ANSWER;

var IMPORT_KEY = 'habity-import'; // {id, time, text}
var FAILED_KEY = 'habity-import-failed'; // until a page has told it
var LATE = 'late';
var REFUSED = 'refused';
var KEEP_MS = 120000; // an older one would replace days that the user has set since
var ID_MAX = 2147483647;

// storage: localStorage. link: backup-link.js. sender: settings.js, createSender. setSettings: Clay's.
// now(): the time, a Date. makeBackupDue(): backup-copies.js, makeDue. settled(): called when a restore
// has ended, well or not, and nothing of it is left to do here.
function createRestore(deps) {
  var busy = false; // waiting for the watch

  // text: a backup that the page has checked.
  function start(text) {
    var backup = readBackup(text).backup;
    if (!backup) return;
    var time = deps.now().getTime();
    var stored = { id: 1 + Math.floor(time / 1000) % ID_MAX, time: time, text: text };
    deps.storage.setItem(IMPORT_KEY, JSON.stringify(stored));
    // A Save that still waits belongs to the habits that are replaced now.
    deps.sender.rest();
    send(stored.id, backup);
  }

  // The app has started, or the page opens. The watch may have the backup already, when only its last
  // answer got lost, so its head comes first. Without an answer the backup stays, for a next time.
  function resume() {
    var stored = read();
    if (!stored) return;
    busy = true;
    deps.link.readHead(function (error, head) {
      busy = false;
      if (error) return;
      var age = deps.now().getTime() - stored.time;
      if (head.id === stored.id) arrived(stored.backup);
      else if (age >= 0 && age < KEEP_MS) send(stored.id, stored.backup);
      else failed(stored.id, LATE);
    });
  }

  function send(id, backup) {
    busy = true;
    deps.link.importAll(id, backup, function (error) {
      busy = false;
      if (!error) arrived(backup);
      else if (error !== NO_ANSWER) failed(id, REFUSED);
    });
  }

  // Each step can be done again: when the app stops halfway, the next start does them all. So what tells
  // it to goes last.
  function arrived(backup) {
    deps.storage.removeItem(FAILED_KEY);
    deps.sender.dropPending();
    settings.setUsedSlots(deps.storage, backup.habits.map(function (habit) { return habit.slot; }));
    deps.setSettings(settings.pageValues(backup));
    deps.makeBackupDue();
    deps.storage.removeItem(IMPORT_KEY);
    deps.settled();
  }

  // The watch still has the habits from before, and a Save was meant for those. It is always told: it can
  // have said so already, but not when it had forgotten the restore, or still waits for its next part.
  function failed(id, reason) {
    deps.storage.setItem(FAILED_KEY, reason);
    deps.link.giveUp(id);
    deps.storage.removeItem(IMPORT_KEY);
    deps.sender.resendPending();
    deps.settled();
  }

  // A stored backup that isn't on the watch yet, as far as the phone knows.
  function isWaiting() {
    return read() !== null;
  }

  // {id, time, text, backup}, or null. One that can't be read is dropped: it could never be sent.
  function read() {
    var text = deps.storage.getItem(IMPORT_KEY);
    if (!text) return null;
    try {
      var stored = JSON.parse(text);
      stored.backup = readBackup(stored.text).backup;
      if (stored.backup) return stored;
    } catch (e) {
      // As below.
    }
    deps.storage.removeItem(IMPORT_KEY);
    return null;
  }

  // Why the last restore failed, once: 'late', 'refused' or ''.
  function takeFailure() {
    var reason = deps.storage.getItem(FAILED_KEY) || '';
    deps.storage.removeItem(FAILED_KEY);
    return reason;
  }

  return {
    start: start,
    resume: resume,
    isWaiting: isWaiting,
    isBusy: function () { return busy; },
    takeFailure: takeFailure
  };
}

// The backup's text in a webviewclosed response, or null for any other. The phone gives the response
// decoded, the emulator doesn't (Clay's getSettings has the same rule).
function restoredText(response) {
  if (!response) return null;
  try {
    var values = JSON.parse(response.charAt(0) === '{' ? response : decodeURIComponent(response));
    return typeof values.Import === 'string' ? values.Import : null;
  } catch (e) {
    return null;
  }
}

module.exports = { createRestore: createRestore, restoredText: restoredText };
