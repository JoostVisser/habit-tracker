// Reads the watch's habits for a backup, over AppMessage: this side asks and the watch only answers,
// so all timers and retries are here. Pure CommonJS with no Pebble globals, like settings.js. The
// messages are in docs/architecture.md, Backup.
var text = require('./backup-text');
var records = require('./backup-records');
var PALETTE = require('./settings').PALETTE;

var READ = 1; // BackupStep
var OK = 1; // BackupResult
var END_UNSAVED = -2; // BackupNext: the last answer, and the watch has a change it couldn't save
var TRIES = 3;
var ANSWER_MS = 3000;
var RESEND_MS = 1000; // after a message that wasn't delivered
var RUNS = 3;

// send(msg, onAck, onNack): Pebble.sendAppMessage. schedule(fn, ms): setTimeout. now(): the time, a
// Date. keys: the build's message_keys.
function createLink(deps) {
  var job = null; // the export that is going on
  var lastRun = 0;

  // done(error, text, backup), once; backup: what the text was made from. A second call takes the first
  // one's place, whose `done` is never called.
  function exportAll(done) {
    job = { done: done, runs: 0 };
    startRun();
  }

  // Gives the export up; its `done` isn't called.
  function stop() {
    job = null;
  }

  function startRun() {
    lastRun = Math.max(lastRun + 1, Math.floor(deps.now().getTime() / 1000));
    job.runs++;
    job.run = lastRun;
    job.head = null;
    job.records = [];
    ask(0);
  }

  function ask(at) {
    job.at = at;
    trySend(1);
  }

  function trySend(attempt) {
    var tried = job.tried = {}; // another object once this try is over
    var message = {};
    message[deps.keys.BackupStep] = READ;
    message[deps.keys.BackupRun] = job.run;
    message[deps.keys.BackupAt] = job.at;
    deps.send(message, function () {}, function () { deps.schedule(tryAgain, RESEND_MS); });
    deps.schedule(tryAgain, ANSWER_MS);

    function tryAgain() {
      if (!job || job.tried !== tried) return;
      if (attempt === TRIES) finish('no answer');
      else trySend(attempt + 1);
    }
  }

  // The app got a message.
  function received(payload) {
    if (!job || field(payload, 'BackupStep') !== READ || field(payload, 'BackupRun') !== job.run ||
        field(payload, 'BackupAt') !== job.at) return;
    if (field(payload, 'BackupResult') !== OK) return finish('refused');
    var state = field(payload, 'BackupState');
    if (job.at > 0 && state !== job.state) return startOver();
    job.state = state;
    var next = field(payload, 'BackupNext');
    var backup = null;
    try {
      keep((field(payload, 'BackupData') || []).map(function (byte) { return byte & 255; }));
      if (next === END_UNSAVED) job.head.unsaved = true; // since the head
      if (next < 0) backup = records.toHabits(job.records, PALETTE);
      if (next < 0 && records.matchesHead(backup, job.head)) backup.text = toText(backup);
    } catch (e) {
      return finish(e.message);
    }
    if (next >= 0) ask(next);
    else if (backup.text) finish(null, backup.text, backup);
    else startOver(); // a backup without some of the habits must not look like a whole one
  }

  function startOver() {
    if (job.runs === RUNS) finish('changed');
    else startRun();
  }

  function keep(data) {
    if (job.at === 0) job.head = records.readHead(data);
    else job.records = job.records.concat(records.readRecords(data));
  }

  function toText(backup) {
    backup.made = localTime(deps.now());
    backup.header = job.head.header;
    backup.unsaved = job.head.unsaved;
    return text.writeBackup(backup);
  }

  function finish(error, text, backup) {
    var done = job.done;
    job = null;
    done(error, text, backup);
  }

  // By name or by number: phone apps differ in what they give.
  function field(payload, name) {
    return name in payload ? payload[name] : payload[deps.keys[name]];
  }

  return { exportAll: exportAll, stop: stop, received: received };
}

function localTime(date) {
  return date.getFullYear() + '-' + two(date.getMonth() + 1) + '-' + two(date.getDate()) + ' ' +
    two(date.getHours()) + ':' + two(date.getMinutes());
}

function two(number) {
  return (number < 10 ? '0' : '') + number;
}

module.exports = { createLink: createLink };
