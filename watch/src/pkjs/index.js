// Phone-side wiring: the Clay settings page and its message to the watch.
// The logic is in settings.js, clay-config.js and habits-page.js.
var Clay = require('@rebble/clay');
var keys = require('message_keys');
var settings = require('./settings');
var buildConfig = require('./clay-config').buildConfig;
var page = require('./habits-page');

var clay = new Clay(buildConfig(settings.SEED, settings.PALETTE, settings.NAME_MAX), page.habitsPage, {
  autoHandleEvents: false
});

var sender = settings.createSender({
  send: function (msg, onAck, onNack) {
    Pebble.sendAppMessage(msg, onAck, onNack);
  },
  schedule: setTimeout,
  storage: localStorage,
  keys: keys
});

Pebble.addEventListener('ready', function () {
  sender.resendPending();
});

Pebble.addEventListener('showConfiguration', function () {
  // Set here, not as a Clay option: that is copied once, and usedSlots changes with each save.
  clay.meta.userData = {
    createHabitSlots: page.createHabitSlots,
    usedSlots: settings.usedSlots(localStorage)
  };
  Pebble.openURL(pageUrl());
});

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
  // Before getSettings and setSettings write Clay's storage: with no record of the used slots,
  // usedSlots takes that for an older build's save.
  settings.keepUsedSlots(localStorage);
  var used = settings.usedSlots(localStorage);
  var getSettings = clay.getSettings.bind(clay);
  var msg = settings.messageFromResponse(e && e.response, getSettings, keys, used);
  if (!msg) return;
  clay.setSettings(settings.sentNames(msg, keys));
  sender.save(msg);
});
