// Phone-side wiring: the Clay settings page and its message to the watch.
// The logic is in settings.js, clay-config.js, habits-page.js, backup-link.js and backup-text.js.
var Clay = require('@rebble/clay');
var keys = require('message_keys');
var settings = require('./settings');
var buildConfig = require('./clay-config').buildConfig;
var page = require('./habits-page');
var createLink = require('./backup-link').createLink;
var missingLines = require('./backup-text').missingLines;

var PAGE_WAIT_MS = 6000; // the phone app gives up on a page that isn't there within 10 s

var clay = new Clay(buildConfig(settings.SEED, settings.PALETTE, settings.NAME_MAX), page.habitsPage, {
  autoHandleEvents: false
});

var sender = settings.createSender({
  send: send,
  schedule: schedule,
  storage: localStorage,
  keys: keys
});

var link = createLink({
  send: send,
  schedule: schedule,
  now: function () { return new Date(); },
  keys: keys
});

function send(msg, onAck, onNack) {
  Pebble.sendAppMessage(msg, onAck, onNack);
}

// Not setTimeout itself: called as a property of another object, a browser refuses it.
function schedule(run, ms) {
  setTimeout(run, ms);
}

Pebble.addEventListener('ready', function () {
  sender.resendPending();
});

Pebble.addEventListener('appmessage', function (e) {
  link.received(e.payload);
});

// The page can't get anything once it is open, so the backup is made first. Of two taps on
// Settings only the last one opens a page.
var opening = 0; // which wait counts

Pebble.addEventListener('showConfiguration', function () {
  var own = ++opening;
  // Its `done` isn't called after stop(), or after a second exportAll().
  link.exportAll(function (error, text, backup) {
    if (error) console.log('No backup: ' + error);
    opening++; // ends the wait below
    openPage(text || '', backup ? missingLines(backup) : []);
  });
  schedule(function () {
    if (own !== opening) return;
    link.stop();
    openPage('', []);
  }, PAGE_WAIT_MS);
});

// backup: its text, or '' without one. missing: a line for each thing it lacks.
function openPage(backup, missing) {
  // Set here, not as a Clay option: that is copied once, and usedSlots changes with each save.
  clay.meta.userData = {
    createHabitSlots: page.createHabitSlots,
    usedSlots: settings.usedSlots(localStorage),
    backup: encodeURIComponent(backup), // Clay's String.replace and a "</script>" would break it
    backupMissing: missing
  };
  Pebble.openURL(pageUrl());
}

// Clay reads its stored values while it makes the page: the names are escaped only for that moment.
function pageUrl() {
  var names = settings.oddNames(localStorage);
  var odd = Object.keys(names);
  if (odd.length === 0) return clay.generateUrl();
  var escaped = {};
  odd.forEach(function (key) { escaped[key] = settings.escapeName(names[key]); });
  try {
    clay.setSettings(escaped);
    return clay.generateUrl();
  } finally {
    clay.setSettings(names);
  }
}

Pebble.addEventListener('webviewclosed', function (e) {
  // Before getSettings and setSettings write Clay's storage: a habit removed on this page is still
  // named there.
  settings.keepUsedSlots(localStorage);
  var used = settings.usedSlots(localStorage);
  var getSettings = clay.getSettings.bind(clay);
  var msg = settings.messageFromResponse(e && e.response, getSettings, keys, used);
  if (!msg) return;
  clay.setSettings(settings.sentNames(msg, keys));
  sender.save(msg);
});
