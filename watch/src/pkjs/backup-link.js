// The backup messages, over AppMessage: reads the watch's habits for a backup, and sends the records of
// one to put back. This side asks and the watch only answers, so all timers and retries are here. Pure
// CommonJS with no Pebble globals, like settings.js. The messages are in docs/architecture.md, Backup.
var text = require('./backup-text');
var records = require('./backup-records');
var PALETTE = require('./settings').PALETTE;

var READ = 1; // BackupStep
var BEGIN = 2;
var PART = 3;
var END = 4;
var GIVE_UP = 5;
var OK = 1; // BackupResult
var DONE_BEFORE = 2;
var NOT_SAVED = 4;
var END_UNSAVED = -2; // BackupNext: the last answer, and the watch has a change it couldn't save
var TRIES = 3;
var ANSWER_MS = 3000;
var END_ANSWER_MS = 8000; // the watch loads the restored habits first
var RESEND_MS = 1000; // after a message that wasn't delivered
var RUNS = 3;
var NO_ANSWER = 'no answer';

// send(msg, onAck, onNack): Pebble.sendAppMessage. schedule(fn, ms): setTimeout. now(): the time, a
// Date. keys: the build's message_keys.
function createLink(deps) {
  // What is going on: {done, asked: the last question, tried: its last try, received: takes its answer}.
  // Only one thing at a time: a second call takes the first one's place, whose `done` is never called.
  // Only exportAll waits, for a give up.
  var job = null;
  var lastRun = 0;

  // done(error, text, backup), once; backup: what the text was made from, and id: the
  // head's. onHead(head), if any, before that: the head of each run, as soon as it is there.
  // A give up that isn't answered yet goes first, or the watch would never hear of it.
  function exportAll(done, onHead) {
    if (isGivingUp()) {
      job.done = function () { exportAll(done, onHead); };
      return;
    }
    job = { done: done, onHead: onHead, received: gotRecords, runs: 0 };
    startRun();
  }

  // done(error, head), once: backup-records.js, readHead.
  function readHead(done) {
    job = { done: done, received: gotHead };
    ask({ step: READ, run: nextRun(), at: 0 });
  }

  // Puts a backup on the watch, in place of all its habits. id: 1 to 2^31 - 1, another one for each
  // import. backup: what readBackup gives. done(error), once: without an error it is on the watch.
  // After NO_ANSWER only the head's id can tell; after any other error the old habits are still there.
  function importAll(id, backup, done) {
    var restored = records.toRecords(backup, PALETTE);
    job = {
      done: done,
      received: gotImportAnswer,
      parts: records.toParts(restored),
      end: records.toEnd(backup, restored)
    };
    ask({ step: BEGIN, run: id, at: 0 });
  }

  // Tells the watch, for a notice there, that import id won't go on. Nothing waits for it to arrive.
  function giveUp(id) {
    job = { done: function () {}, received: function () { finish(null); } };
    ask({ step: GIVE_UP, run: id, at: 0 });
  }

  // Ends what is going on, or what waits for a give up, which itself goes on; its `done` isn't called.
  function stop() {
    if (isGivingUp()) job.done = function () {};
    else job = null;
  }

  function isGivingUp() {
    return job !== null && job.asked.step === GIVE_UP;
  }

  function startRun() {
    job.runs++;
    job.run = nextRun();
    job.head = null;
    job.records = [];
    ask({ step: READ, run: job.run, at: 0 });
  }

  // Also another one than before within a second.
  function nextRun() {
    lastRun = Math.max(lastRun + 1, Math.floor(deps.now().getTime() / 1000));
    return lastRun;
  }

  // question: {step, run, at, data: bytes, if any}.
  function ask(question) {
    job.asked = question;
    trySend(1);
  }

  function trySend(attempt) {
    var tried = job.tried = {}; // another object once this try is over
    var asked = job.asked;
    var message = {};
    message[deps.keys.BackupStep] = asked.step;
    message[deps.keys.BackupRun] = asked.run;
    message[deps.keys.BackupAt] = asked.at;
    if (asked.data) message[deps.keys.BackupData] = asked.data;
    deps.send(message, function () {}, function () { deps.schedule(tryAgain, RESEND_MS); });
    deps.schedule(tryAgain, asked.step === END ? END_ANSWER_MS : ANSWER_MS);

    function tryAgain() {
      if (!job || job.tried !== tried) return;
      if (attempt === TRIES) finish(NO_ANSWER);
      else trySend(attempt + 1);
    }
  }

  // The app got a message.
  function received(payload) {
    if (!job || field(payload, 'BackupStep') !== job.asked.step ||
        field(payload, 'BackupRun') !== job.asked.run || field(payload, 'BackupAt') !== job.asked.at) return;
    job.received(payload);
  }

  function gotRecords(payload) {
    if (field(payload, 'BackupResult') !== OK) return finish('refused');
    var state = field(payload, 'BackupState');
    if (job.asked.at > 0 && state !== job.state) return startOver();
    job.state = state;
    var next = field(payload, 'BackupNext');
    var backup = null;
    try {
      keep(dataOf(payload));
      if (next === END_UNSAVED) job.head.unsaved = true; // since the head
      if (next < 0) backup = records.toHabits(job.records, PALETTE);
      if (next < 0 && records.matchesHead(backup, job.head)) backup.text = toText(backup);
    } catch (e) {
      return finish(e.message);
    }
    if (job.asked.at === 0 && job.onHead) job.onHead(job.head);
    if (next >= 0) ask({ step: READ, run: job.run, at: next });
    else if (backup.text) finish(null, backup.text, backup);
    else startOver(); // a backup without some of the habits must not look like a whole one
  }

  function gotHead(payload) {
    if (field(payload, 'BackupResult') !== OK) return finish('refused');
    var head;
    try {
      head = records.readHead(dataOf(payload), PALETTE);
    } catch (e) {
      return finish(e.message);
    }
    finish(null, head);
  }

  function gotImportAnswer(payload) {
    var asked = job.asked;
    var result = field(payload, 'BackupResult');
    if (result === DONE_BEFORE || (result === OK && asked.step === END)) return finish(null);
    if (result !== OK) return finish(result === NOT_SAVED ? 'not saved' : 'refused');
    var part = asked.step === BEGIN ? 0 : asked.at + 1;
    if (part < job.parts.length) ask({ step: PART, run: asked.run, at: part, data: job.parts[part] });
    else ask({ step: END, run: asked.run, at: part, data: job.end });
  }

  function dataOf(payload) {
    return (field(payload, 'BackupData') || []).map(function (byte) { return byte & 255; });
  }

  function startOver() {
    if (job.runs === RUNS) finish('changed');
    else startRun();
  }

  function keep(data) {
    if (job.asked.at === 0) job.head = records.readHead(data, PALETTE);
    else job.records = job.records.concat(records.readRecords(data));
  }

  function toText(backup) {
    backup.made = localTime(deps.now());
    backup.header = job.head.header;
    backup.weekStart = job.head.weekStart;
    backup.listDays = job.head.listDays;
    backup.textSize = job.head.textSize;
    backup.unsaved = job.head.unsaved;
    backup.id = job.head.id; // not in the text
    return text.writeBackup(backup);
  }

  function finish(error, result, backup) {
    var done = job.done;
    job = null;
    done(error, result, backup);
  }

  // By name or by number: phone apps differ in what they give.
  function field(payload, name) {
    return name in payload ? payload[name] : payload[deps.keys[name]];
  }

  return {
    exportAll: exportAll,
    readHead: readHead,
    importAll: importAll,
    giveUp: giveUp,
    stop: stop,
    isBusy: function () { return job !== null; },
    received: received
  };
}

function localTime(date) {
  return date.getFullYear() + '-' + two(date.getMonth() + 1) + '-' + two(date.getDate()) + ' ' +
    two(date.getHours()) + ':' + two(date.getMinutes());
}

function two(number) {
  return (number < 10 ? '0' : '') + number;
}

module.exports = { createLink: createLink, NO_ANSWER: NO_ANSWER };
