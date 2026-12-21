// Phone-side wiring: the Clay settings page and its message to the watch.
// The logic is in settings.js and clay-config.js.
var Clay = require('@rebble/clay');
var keys = require('message_keys');
var settings = require('./settings');
var buildConfig = require('./clay-config').buildConfig;

var clay = new Clay(buildConfig(settings.SEED, settings.PALETTE, settings.NAME_MAX), null, {
  autoHandleEvents: false
});

var sender = settings.createSender({
  send: function (msg, onAck, onNack) {
    Pebble.sendAppMessage(msg, onAck, onNack);
  },
  schedule: setTimeout,
  storage: localStorage
});

Pebble.addEventListener('ready', function () {
  sender.resendPending();
});

Pebble.addEventListener('showConfiguration', function () {
  Pebble.openURL(clay.generateUrl());
});

Pebble.addEventListener('webviewclosed', function (e) {
  var getSettings = clay.getSettings.bind(clay);
  sender.save(settings.messageFromResponse(e && e.response, getSettings, keys));
});
