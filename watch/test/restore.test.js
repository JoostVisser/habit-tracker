// Putting a backup back (src/pkjs/restore.js, with backup-link.js and the sender of settings.js): what is
// sent, what the phone has afterwards, and how it goes on when the app closes halfway. The watch here
// follows backup.c's rules for the messages; what it stores is tested in backup_host.c.
const test = require('node:test');
const assert = require('node:assert/strict');
const { createLink } = require('../src/pkjs/backup-link');
const { createRestore, restoredText } = require('../src/pkjs/restore');
const { createSender, usedSlots, SLOT_COLORS, PALETTE } = require('../src/pkjs/settings');
const { readBackup } = require('../src/pkjs/backup-text');
const { toRecords } = require('../src/pkjs/backup-records');
const { messageKeys } = require('../package.json').pebble;

const READ = 1;
const BEGIN = 2;
const PART = 3;
const END = 4;
const GIVE_UP = 5;
const MINUTE = 60000;
const NOW = Date.parse('2026-12-28T09:14:00Z');
const BACKUP = `Habity backup 1
Made: 2026-12-20 09:14
Header: none
Week starts on: Sunday
List: this week
Text size: larger

Habit 2: Read $' more
Colour: green
Steps: 2
Added: 2023-01-01
2023-01 1.... ..... ..... ..... ..... ..... .
2024-02 1.... ..... ..... ..... ..... ....
2025-03 1.... ..... ..... ..... ..... ..... .
2026-12 11111 11111 11111 11111 ..... ..... .

Habit 9: Swim
Colour: grey
Steps: 1
Added: 2024-12-18
2024-12 ..... ..... ..... ..111 ..... ..... .
2026-12 ..... ..... ..... ..1.. ..... ..... .

Missing: habit 3
End of backup, 2 habits, 21 lines`;

test('a restore sends begin, the parts from 0 and the end, and the page then has the backup\'s habits', () => {
  const phone = start({ 'habity-used-slots': JSON.stringify(Array(10).fill(true)), 'clay-settings': '{"Name[0]":"Old"}' });
  phone.restore.start(BACKUP);
  assert.deepEqual(phone.steps(), [[BEGIN, 0], [PART, 0], [PART, 1], [END, 2]]);
  assert.equal(new Set(phone.asked.map(({ BackupRun }) => BackupRun)).size, 1);
  assert.ok(phone.asked.every(({ BackupData = [] }) => BackupData.length <= 560));
  assert.deepEqual(phone.watch.records, bytesOf(BACKUP));
  assert.equal(phone.watch.header, 1);
  assert.equal(phone.watch.weekStart, 6);
  assert.equal(phone.watch.listDays, 1);
  assert.equal(phone.watch.textSize, 3);

  assert.deepEqual(phone.used(), [1, 8]);
  const page = phone.stored('clay-settings');
  assert.deepEqual([page['Name[1]'], page['Color[1]'], page['MaxLevel[1]']], ["Read $' more", 'green', '2']);
  assert.deepEqual([page['Name[8]'], page['Color[8]'], page['MaxLevel[8]']], ['Swim', SLOT_COLORS[8], '1']);
  assert.deepEqual([page['Name[0]'], page['Color[0]'], page['MaxLevel[0]']], ['', SLOT_COLORS[0], '1']);
  assert.equal(page['Name[2]'], ''); // the missing one
  assert.equal(Object.keys(page).length, 34);
  assert.equal(page.Header, '1');
  assert.equal(page.WeekStart, '6');
  assert.equal(page.ListDays, '1');
  assert.equal(page.TextSize, '3');
  assert.equal(phone.storage.getItem('habity-import'), null);
  assert.equal(phone.restore.takeFailure(), '');
});

test('a text with the date as header, from an earlier build, gives none on the watch and on the page', () => {
  const phone = start();
  phone.restore.start(BACKUP.replace('Header: none', 'Header: date'));
  assert.equal(phone.watch.header, 1);
  assert.equal(phone.stored('clay-settings').Header, '1');
});

test('a text from before these choices gives Monday, the last 7 days and Auto, on the watch and on the page', () => {
  const phone = start({ 'clay-settings': '{"WeekStart":"6","ListDays":"1","TextSize":"3"}' });
  Object.assign(phone.watch, { weekStart: 6, listDays: 1, textSize: 3 });
  phone.restore.start(BACKUP.replace('Week starts on: Sunday\nList: this week\nText size: larger\n', '').replace('21 lines', '18 lines'));
  assert.deepEqual([phone.watch.weekStart, phone.watch.listDays, phone.watch.textSize], [0, 0, 0]);
  assert.equal(phone.stored('clay-settings').WeekStart, '0');
  assert.equal(phone.stored('clay-settings').ListDays, '0');
  assert.equal(phone.stored('clay-settings').TextSize, '0');
});

test('the backup is stored before its first message', () => {
  const phone = start();
  phone.watch.onMessage = () => assert.equal(phone.stored('habity-import').text, BACKUP);
  phone.restore.start(BACKUP);
  assert.equal(phone.asked.length, 4);
});

test('a lost answer: the same message again after 3 s, and after 8 s for the last one', () => {
  for (const [step, ms] of [[BEGIN, 3000], [PART, 3000], [END, 8000]]) {
    const phone = start();
    phone.watch.loseAnswers = ({ BackupStep }, count) => BackupStep === step && count === 1;
    phone.restore.start(BACKUP);
    const count = phone.asked.length;
    phone.wait(ms - 1);
    assert.equal(phone.asked.length, count);
    phone.wait(1);
    assert.deepEqual(phone.asked[count], phone.asked[count - 1]);
    assert.deepEqual(phone.watch.records, bytesOf(BACKUP));
    assert.equal(phone.restore.isWaiting(), false);
    assert.equal(phone.restore.takeFailure(), ''); // the watch says "done before" the second time
  }
});

test('the app closes at part 1: a start within 2 minutes begins again, a later one drops it and tells it once, here and on the watch', () => {
  const closed = () => {
    const phone = start();
    phone.watch.loseAnswers = ({ BackupStep, BackupAt }) => BackupStep === PART && BackupAt === 1;
    phone.restore.start(BACKUP);
    assert.deepEqual(phone.steps(), [[BEGIN, 0], [PART, 0], [PART, 1]]);
    delete phone.watch.loseAnswers;
    return phone;
  };
  for (const minutes of [1, 1.99]) {
    const again = closed().reopen(minutes * MINUTE);
    again.ready();
    assert.deepEqual(again.steps(), [[READ, 0], [BEGIN, 0], [PART, 0], [PART, 1], [END, 2]]);
    assert.deepEqual(again.watch.records, bytesOf(BACKUP));
    assert.equal(again.restore.isWaiting(), false);
  }
  for (const minutes of [2, 3, -1]) {
    const late = closed().reopen(minutes * MINUTE);
    late.ready();
    assert.deepEqual(late.steps(), [[READ, 0], [GIVE_UP, 0]]);
    assert.deepEqual(late.watch.notices, ['not restored']);
    late.wait(60000);
    assert.equal(late.asked.length, 2);
    assert.deepEqual(late.watch.records, ['old']);
    assert.equal(late.restore.isWaiting(), false);
    assert.equal(late.restore.takeFailure(), 'late');
    assert.equal(late.restore.takeFailure(), '');
    assert.equal(late.stored('clay-settings'), null);
  }
});

test('the last answer is lost and the app closes: the watch\'s id tells that it arrived, however late', () => {
  const phone = start();
  phone.watch.loseAnswers = ({ BackupStep }) => BackupStep === END;
  phone.restore.start(BACKUP);
  phone.wait(24000);
  assert.equal(phone.steps().filter(([step]) => step === END).length, 3);
  assert.equal(phone.restore.isWaiting(), true);
  const again = phone.reopen(60 * MINUTE);
  again.ready();
  assert.deepEqual(again.steps(), [[READ, 0]]);
  assert.deepEqual(again.used(), [1, 8]);
  assert.equal(again.stored('clay-settings')['Name[8]'], 'Swim');
  assert.equal(again.restore.isWaiting(), false);
});

test('a watch that doesn\'t answer: the backup waits, and nothing is told or changed', () => {
  const phone = start();
  phone.watch.loseAnswers = () => true;
  phone.restore.start(BACKUP);
  assert.equal(phone.restore.isBusy(), true);
  phone.wait(20000);
  assert.deepEqual(phone.steps(), [[BEGIN, 0], [BEGIN, 0], [BEGIN, 0]]);
  assert.equal(phone.restore.isBusy(), false);
  const later = phone.reopen(20 * MINUTE);
  later.ready();
  later.wait(20000);
  assert.equal(later.restore.isWaiting(), true);
  assert.equal(later.restore.takeFailure(), '');
  assert.equal(later.stored('clay-settings'), null);
});

test('the watch refuses it or can\'t save it: it is dropped, and the page tells it', () => {
  for (const result of [3, 4]) {
    for (const step of [BEGIN, PART, END]) {
      const phone = start();
      phone.watch.fail = { step, result };
      phone.restore.start(BACKUP);
      assert.deepEqual(phone.steps().slice(-2).map(([asked]) => asked), [step, GIVE_UP]);
      assert.equal(phone.asked.at(-1).BackupRun, phone.asked[0].BackupRun);
      assert.equal(phone.restore.isWaiting(), false);
      assert.equal(phone.restore.takeFailure(), 'refused');
      assert.equal(phone.stored('clay-settings'), null);
      assert.equal(phone.stored('habity-used-slots'), null);
      phone.wait(60000);
      assert.equal(phone.steps().at(-1)[0], GIVE_UP); // and nothing after it
    }
  }
});

test('a watch that never hears that a restore was dropped: the page still tells it', () => {
  const phone = start();
  phone.watch.loseAnswers = () => true;
  phone.restore.start(BACKUP);
  const late = phone.reopen(3 * MINUTE);
  phone.watch.loseAnswers = ({ BackupStep }) => BackupStep === GIVE_UP;
  late.ready();
  late.wait(60000);
  assert.deepEqual(late.steps(), [[READ, 0], [GIVE_UP, 0], [GIVE_UP, 0], [GIVE_UP, 0]]);
  assert.equal(late.asked[1].BackupRun, phone.asked[0].BackupRun);
  assert.equal(late.restore.isWaiting(), false);
  assert.equal(late.restore.takeFailure(), 'late');
});

test('a watch that has no part of a restore any more: it is told there too', () => {
  const phone = start();
  phone.watch.onMessage = ({ BackupStep }) => { if (BackupStep === PART) phone.watch.import = null; };
  phone.restore.start(BACKUP);
  assert.deepEqual(phone.steps(), [[BEGIN, 0], [PART, 0], [GIVE_UP, 0]]);
  assert.deepEqual(phone.watch.notices, ['not restored']);
  assert.equal(phone.restore.takeFailure(), 'refused');
});

test('a failure isn\'t told any more once a later restore went well', () => {
  const phone = start();
  phone.watch.fail = { step: BEGIN, result: 4 };
  phone.restore.start(BACKUP);
  delete phone.watch.fail;
  phone.wait(1000);
  phone.restore.start(BACKUP);
  assert.deepEqual(phone.watch.records, bytesOf(BACKUP));
  assert.equal(phone.restore.takeFailure(), '');
});

test('a Save that waits is never sent once the backup arrived', () => {
  const phone = start();
  phone.watch.offline = true;
  phone.sender.save({ [messageKeys.Name]: 'Renamed' });
  assert.equal(phone.saves.length, 1);
  phone.watch.offline = false;
  phone.restore.start(BACKUP);
  phone.wait(60000);
  phone.reopen(MINUTE).ready();
  assert.equal(phone.saves.length, 1);
  assert.equal(phone.storage.getItem('habity-pending'), null);
  assert.deepEqual(phone.used(), [1, 8]);
});

test('a Save that was being sent isn\'t tried again while a restore goes on', () => {
  const phone = start();
  phone.watch.offline = true;
  phone.sender.save({ [messageKeys.Name]: 'Renamed' });
  phone.watch.offline = false;
  phone.watch.loseAnswers = () => true;
  phone.restore.start(BACKUP);
  phone.wait(2500);
  assert.equal(phone.restore.isBusy(), true);
  assert.equal(phone.saves.length, 1);
});

test('a Save that waits is sent once the restore failed, and not before', () => {
  const save = { [messageKeys.Name]: 'Renamed' };
  const failed = start({ 'habity-pending': JSON.stringify(save) });
  failed.watch.fail = { step: END, result: 4 };
  failed.watch.onMessage = ({ BackupStep }) => {
    if (BackupStep !== GIVE_UP) assert.equal(failed.saves.length, 0);
  };
  failed.restore.start(BACKUP);
  assert.deepEqual(failed.saves, [save]);

  const phone = start({ 'habity-pending': JSON.stringify(save) });
  phone.watch.loseAnswers = () => true;
  phone.restore.start(BACKUP);
  const late = phone.reopen(3 * MINUTE);
  late.ready();
  late.wait(20000); // no answer yet: it may have arrived
  assert.deepEqual(late.saves, []);
  delete late.watch.loseAnswers;
  late.reopen(MINUTE).ready();
  assert.deepEqual(late.saves, [save]);
});

test('the phone app stops at any of its writes: the next start ends the same', () => {
  const save = JSON.stringify({ [messageKeys.Name]: 'Renamed' });
  const stored = { 'habity-pending': save, 'habity-backup-day': '2026-12-28' };
  const whole = start(stored);
  whole.restore.start(BACKUP);
  const expected = whole.all();
  assert.ok(!('habity-backup-day' in expected));
  let stops = 0;
  for (let writes = 1; ; writes++, stops++) {
    const phone = start(stored);
    phone.stopAfter(writes);
    try {
      phone.restore.start(BACKUP);
      break; // it needs no more than this
    } catch (e) {
      assert.match(e.message, /stopped/);
    }
    const again = phone.reopen(MINUTE);
    again.ready();
    assert.deepEqual(again.all(), expected, `after ${writes} writes`);
    assert.deepEqual(again.saves, []);
  }
  assert.ok(stops >= 6, `${stops}`);
});

test('the phone app stops at any of its writes while it drops a restore: the page still tells it', () => {
  let stops = 0;
  for (let writes = 1; ; writes++, stops++) {
    const first = start();
    first.watch.loseAnswers = () => true;
    first.restore.start(BACKUP);
    const phone = first.reopen(3 * MINUTE);
    phone.watch.loseAnswers = null;
    phone.stopAfter(writes);
    try {
      phone.ready();
      break;
    } catch (e) {
      assert.match(e.message, /stopped/);
    }
    const again = phone.reopen(MINUTE);
    again.ready();
    assert.equal(again.restore.isWaiting(), false, `after ${writes} writes`);
    assert.equal(again.restore.takeFailure(), 'late', `after ${writes} writes`);
    assert.deepEqual(again.watch.records, ['old']);
  }
  assert.ok(stops >= 2, `${stops}`);
});

test('a stored backup that can\'t be read is dropped', () => {
  for (const stored of ['{', '{}', 'null', '{"id":1,"time":1,"text":"no backup"}']) {
    const phone = start({ 'habity-import': stored });
    assert.equal(phone.restore.isWaiting(), false);
    assert.equal(phone.storage.getItem('habity-import'), null);
  }
});

test('a restore that arrived makes a backup due before it is done; one that failed doesn\'t', () => {
  const day = { 'habity-backup-day': '2026-12-28' };
  const arrived = start(day);
  arrived.restore.start(BACKUP);
  assert.deepEqual([arrived.ended, arrived.storage.getItem('habity-backup-day')], [[false], null]);

  const failed = start(day);
  failed.watch.fail = { step: BEGIN, result: 4 };
  failed.restore.start(BACKUP);
  assert.deepEqual([failed.ended, failed.storage.getItem('habity-backup-day')], [[false], '2026-12-28']);

  const waiting = start(day);
  waiting.watch.loseAnswers = () => true;
  waiting.restore.start(BACKUP);
  waiting.wait(60000);
  assert.deepEqual([waiting.ended, waiting.storage.getItem('habity-backup-day')], [[], '2026-12-28']);
});

test('the page\'s answer with a backup, decoded or not, and no other', () => {
  const response = JSON.stringify({ Import: '100% %41\n' });
  assert.equal(restoredText(response), '100% %41\n');
  assert.equal(restoredText(encodeURIComponent(response)), '100% %41\n');
  for (const other of ['', undefined, null, '{"Name[0]":{"value":"Import"}}', '%', 'CANCELLED', 'null']) {
    assert.equal(restoredText(other), null);
  }
});

// A phone with this storage and a watch with other habits. watch: loseAnswers(message, count) says whether
// the answer to it gets lost, fail: {step, result} refuses one, offline delivers nothing. asked: the
// backup's messages by name; saves: the others; ended: at each `settled`, whether a restore still
// waits. reopen(ms) is the same phone and watch with the app started again that much later; its ready()
// does what index.js does.
function start(stored = {}, before = null) {
  const names = Object.fromEntries(Object.entries(messageKeys).map(([name, number]) => [number, name]));
  const store = before ? before.store : new Map(Object.entries(stored));
  const watch = before ? before.watch : { id: 77, records: ['old'], header: 0, weekStart: 0, listDays: 0, textSize: 0, notices: [] };
  const saves = before ? before.saves : [];
  const asked = [];
  const ended = [];
  let time = before ? before.time : NOW;
  let timers = [];
  let writesLeft = Infinity;
  let link = null;
  watch.import = null; // the app closed
  watch.notices = []; // what a message to give up shows

  const write = (change) => {
    change();
    if (--writesLeft === 0) throw new Error('stopped');
  };
  const storage = {
    getItem: (key) => (store.has(key) ? store.get(key) : null),
    setItem: (key, value) => write(() => store.set(key, String(value))),
    removeItem: (key) => write(() => store.delete(key))
  };
  const schedule = (run, ms) => timers.push({ run, due: time + ms });
  const now = () => new Date(time);

  function send(message, onAck, onNack) {
    if (!(messageKeys.BackupStep in message)) {
      saves.push(message);
      return watch.offline ? onNack() : onAck();
    }
    const next = Object.fromEntries(Object.entries(message).map(([key, value]) => [names[key], value]));
    // The answer to a message comes after the call that sent it.
    schedule(() => {
      asked.push(next);
      if (watch.onMessage) watch.onMessage(next);
      if (watch.offline) return;
      const answer = answerOf(watch, next);
      const count = asked.filter(({ BackupStep }) => BackupStep === next.BackupStep).length;
      if (!(watch.loseAnswers && watch.loseAnswers(next, count))) link.received(answer);
    }, 0);
    if (!running) run(0);
  }

  let running = false;
  function run(ms) {
    running = true;
    const end = time + ms;
    try {
      for (;;) {
        timers.sort((a, b) => a.due - b.due);
        if (timers.length === 0 || timers[0].due > end) break;
        const timer = timers.shift();
        time = timer.due;
        timer.run();
      }
    } finally {
      running = false;
    }
    time = end;
  }

  link = createLink({ send, schedule, now, keys: messageKeys });
  const sender = createSender({ send, schedule, storage, keys: messageKeys });
  const setSettings = (values) => {
    const old = JSON.parse(storage.getItem('clay-settings')) || {};
    storage.setItem('clay-settings', JSON.stringify({ ...old, ...values }));
  };
  const makeBackupDue = () => storage.removeItem('habity-backup-day');
  const settled = () => { ended.push(restore.isWaiting()); };
  const restore = createRestore({ storage, link, sender, setSettings, now, makeBackupDue, settled });
  return {
    restore,
    ended,
    sender,
    storage,
    watch,
    asked,
    saves,
    steps: () => asked.map(({ BackupStep, BackupAt }) => [BackupStep, BackupAt]),
    used: () => usedSlots(storage).flatMap((used, slot) => (used ? [slot] : [])),
    stored: (key) => JSON.parse(storage.getItem(key)),
    all: () => Object.fromEntries([...store].sort()),
    wait: run,
    ready: () => (restore.isWaiting() ? restore.resume() : sender.resendPending()),
    stopAfter: (writes) => { writesLeft = writes; },
    reopen: (ms) => start({}, { store, watch, saves, time: time + ms })
  };
}

// backup.c, answer_import and add_head.
function answerOf(watch, message) {
  const { BackupStep: step, BackupRun: run, BackupAt: at, BackupData: data = [] } = message;
  const answer = (result, next = -1, bytes) => ({ BackupStep: step, BackupRun: run, BackupAt: at,
    BackupNext: next, BackupState: 1, BackupResult: result, ...(bytes && { BackupData: bytes }) });
  if (step === READ) {
    return answer(1, 1, [2, watch.header, 0, 0, 0, 0, 0, 0, ...[0, 8, 16, 24].map((n) => (watch.id >> n) & 255), 0, watch.weekStart, watch.listDays, watch.textSize,
      watch.header, watch.weekStart, watch.listDays, watch.textSize]);
  }
  if (step !== PART && run === watch.id) return answer(2);
  if (step === GIVE_UP) {
    if (watch.import && watch.import.id !== run) return answer(3);
    watch.import = null;
    watch.notices.push('not restored');
    return answer(1);
  }
  if (step !== BEGIN) {
    if (!watch.import || watch.import.id !== run) return answer(3);
    if (step === PART && at === watch.import.next - 1) return answer(1, watch.import.next);
    if (at !== watch.import.next) return answer(3, watch.import.next);
  }
  if (watch.fail && watch.fail.step === step) {
    watch.import = null;
    return answer(watch.fail.result);
  }
  if (step === BEGIN) {
    watch.import = { id: run, next: 0, bytes: [] };
    return answer(1, 0);
  }
  if (step === PART) {
    watch.import.bytes.push(...data);
    return answer(1, ++watch.import.next);
  }
  let slots = 0;
  let count = 0;
  const { bytes } = watch.import;
  for (let i = 0; i < bytes.length; i += 3 + bytes[i + 2], count++) slots |= 1 << bytes[i + 1];
  if (data[1] + 256 * data[2] !== slots || data[3] + 256 * data[4] !== count) return answer(3);
  Object.assign(watch, { id: run, records: bytes, header: data[0], weekStart: data[5], listDays: data[6], textSize: data[7], import: null });
  return answer(1);
}

function bytesOf(text) {
  return toRecords(readBackup(text).backup, PALETTE)
    .flatMap(({ kind, slot, bytes }) => [kind, slot, bytes.length, ...bytes]);
}
