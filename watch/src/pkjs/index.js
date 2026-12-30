// Phone-side wiring: the Clay settings page and its message to the watch.
// The logic is in settings.js, clay-config.js, habits-page.js, page-frame.js, backup-link.js,
// backup-text.js, backup-copies.js and restore.js; the page's look is in page-style.js.
var Clay = require('@rebble/clay');
var keys = require('message_keys');
var settings = require('./settings');
var buildConfig = require('./clay-config').buildConfig;
var page = require('./habits-page');
var frame = require('./page-frame');
var PAGE_CSS = require('./page-style').PAGE_CSS;
var readBackup = require('./backup-text').readBackup;
var missingLines = require('./backup-text').missingLines;
var createLink = require('./backup-link').createLink;
var NO_ANSWER = require('./backup-link').NO_ANSWER;
var createCopies = require('./backup-copies').createCopies;
var createRestore = require('./restore').createRestore;

var PAGE_WAIT_MS = 6000; // the phone app gives up on a page that isn't there within 10 s
var BACKUP_DELAY_MS = 1000; // the watch app has started by then, or loaded the restored habits

var clay = new Clay(buildConfig(settings.SLOT_COLORS, settings.PALETTE, settings.NAME_MAX), page.habitsPage, {
  autoHandleEvents: false
});

var sender = settings.createSender({
  send: send,
  schedule: schedule,
  storage: localStorage
});

var link = createLink({
  send: send,
  schedule: schedule,
  now: now,
  keys: keys
});

var copies = createCopies({ storage: localStorage, now: now });

var restore = createRestore({
  storage: localStorage,
  link: link,
  sender: sender,
  now: now,
  makeBackupDue: copies.makeDue,
  settled: backUpSoon
});

function now() {
  return new Date();
}

function send(msg, onAck, onNack) {
  Pebble.sendAppMessage(msg, onAck, onNack);
}

// Not setTimeout itself: called as a property of another object, a browser refuses it.
function schedule(run, ms) {
  setTimeout(run, ms);
}

Pebble.addEventListener('ready', function () {
  // A save that waits stays where it is meanwhile (restore.js).
  if (restore.isWaiting()) restore.resume();
  else sender.resendPending();
  backUpSoon();
});

// Keeps a backup when one is due. Not while the watch is asked for something else: a page that waits
// for its own backup would never open, and that one is kept too. And not while a restore waits: it
// comes here again when it has ended.
function backUpSoon() {
  schedule(function () {
    if (!copies.isDue() || restore.isWaiting() || link.isBusy()) return;
    link.exportAll(function (error, text, backup) {
      if (error) console.log('No backup: ' + error);
      else copies.keep(text, backup);
    });
  }, BACKUP_DELAY_MS);
}

Pebble.addEventListener('appmessage', function (e) {
  link.received(e.payload);
});

// The page can't get anything once it is open, so the backup is made first. Of two taps on
// Settings only the last one opens a page.
var opening = 0; // which wait counts
var hasForm = true; // whether the page that is open has one
var report = null; // what the watch shows (backup-records.js, readShown), once it told this opening
var lastSave = null; // the last Save, when the report can be from before it

Pebble.addEventListener('showConfiguration', function () {
  var own = ++opening;
  report = null;
  lastSave = sender.pending();
  if (restore.isWaiting()) {
    if (!restore.isBusy()) restore.resume();
    openPage('', [], false);
    return;
  }
  askWatch();
  schedule(function () {
    if (own !== opening) return;
    if (!restore.isBusy()) link.stop();
    openPage('', [], copies.isDue());
    backUpSoon(); // the page can have taken the place of one that was being made
  }, PAGE_WAIT_MS);
});

// Its functions aren't called after stop(), or after a second exportAll().
function askWatch() {
  link.exportAll(function (error, text, backup) {
    if (error) console.log('No backup: ' + error);
    // Only then: this morning's still has a habit that was removed by mistake this afternoon.
    else if (copies.isDue()) copies.keep(text, backup);
    if (error === NO_ANSWER && !report) return askWatch(); // it can still be starting: until the wait is over
    opening++; // ends the wait
    openPage(text || '', backup ? missingLines(backup) : [], copies.isDue() && !isWithoutHabits(backup));
    if (error) backUpSoon();
  }, function (head) { report = head.shown; });
}

// There is nothing to save then. Not so when it has habits that can't be read, or that it couldn't save.
function isWithoutHabits(backup) {
  return Boolean(backup) && backup.habits.length + backup.missing.length === 0 && !backup.unsaved;
}

// backup: its text, or '' without one. missing: a line for each thing it lacks. notSavedToday: whether the
// phone should have kept one today and hasn't. While a backup goes back to the watch the page only says so:
// what it shows would be the habits from before.
function openPage(backup, missing, notSavedToday) {
  var isRestoring = restore.isWaiting();
  hasForm = !isRestoring && report !== null;
  // Set here, not as a Clay option: that is copied once.
  clay.meta.userData = {
    css: PAGE_CSS,
    createFrame: frame.createFrame,
    createChanges: frame.createChanges,
    weekStrip: frame.weekStrip,
    createHabitSlots: page.createHabitSlots,
    habits: hasForm ? shownHabits() : '',
    leaveOut: settings.LEAVE_OUT,
    backup: encodeURIComponent(backup), // Clay's String.replace and a "</script>" would break it
    backupMissing: missing,
    copies: isRestoring ? [] : copies.list().map(encoded),
    notSavedToday: !isRestoring && notSavedToday,
    readBackup: readBackup,
    missingLines: missingLines,
    describeBackup: page.describeBackup,
    restoring: isRestoring,
    restoreFailed: hasForm ? restore.takeFailure() : '',
    watch: connectedWatch()
  };
  Pebble.openURL(clay.generateUrl());
}

// The page's values, which places are taken and which habits can't be read. Encoded for the same reason as
// the backup.
function shownHabits() {
  var shown = settings.withSave(report, lastSave, keys);
  return encodeURIComponent(JSON.stringify({
    values: settings.pageValues(shown),
    used: shown.used,
    unreadable: shown.unreadable
  }));
}

// Its platform: 'gabbro' for the Round 2, 'emery' for the Time 2, or '' when the phone doesn't tell.
// Asked for each page: Clay does it only once, at the start.
function connectedWatch() {
  var info = Pebble.getActiveWatchInfo ? Pebble.getActiveWatchInfo() : null;
  return (info && info.platform) || '';
}

function encoded(copy) {
  return { title: copy.title, kind: copy.kind, text: encodeURIComponent(copy.text) };
}

Pebble.addEventListener('webviewclosed', function (e) {
  var answer = settings.readAnswer(e && e.response);
  if (!answer) return;
  if (typeof answer.Import === 'string') {
    report = null; // of the habits that are replaced now
    hasForm = false; // nor may a page that is open save its old ones
    return restore.start(answer.Import);
  }
  if (!hasForm || restore.isWaiting()) return;
  lastSave = settings.toMessage(answer, keys);
  sender.save(lastSave);
});
