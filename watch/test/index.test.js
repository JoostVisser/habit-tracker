// The phone-side wiring (src/pkjs/index.js), run on stand-ins for Pebble and Clay: the order it
// reads and writes localStorage in. Clay's getSettings and setSettings both write
// clay-settings, as the real ones do.
const test = require('node:test');
const assert = require('node:assert/strict');
const Module = require('node:module');
const { execFileSync } = require('node:child_process');
const { readBackup, writeBackup } = require('../src/pkjs/backup-text');
const { messageKeys } = require('../package.json').pebble;
const shared = require('./fixtures/backup-records.json');

test('a fresh install: its first save, not yet acknowledged, leaves slots 7 to 10 free', () => {
  const phone = loadPhone();
  phone.open();
  phone.close({ 'Name[0]': { value: 'Read' } });
  assert.deepEqual(phone.open().usedSlots.slice(6), [false, false, false, false]);
});

test('without a record of the used slots, a habit the page has stored can still be removed', () => {
  const phone = loadPhone({ 'clay-settings': '{"Name[6]":"Swim"}' });
  phone.open();
  phone.close(names(['Read']));
  assert.equal(phone.sent[0][10106], '');
  assert.ok(!(10107 in phone.sent[0])); // never named
  assert.deepEqual(phone.open().usedSlots.slice(6), [true, false, false, false]); // until the ack
});

test('after the rename the phone still knows every habit, though nothing it kept under the old name', () => {
  const list = ['Read more', 'Meditate', '', 'Journal', 'No social media', 'Water', 'Swim', 'Floss', 'Draw'];
  const phone = loadPhone(beforeRename(list));
  phone.ready();
  assert.deepEqual(phone.sent, []); // the Save that waited
  phone.wait(1000);
  phone.answerExport(shared.recordsAnswer, 5);
  assert.equal(phone.steps().length, 2); // a backup, and no restore
  assert.match(phone.copy('newest').text, /^Habity backup 1\n/);
  assert.equal(phone.copy('previous'), null);

  const { usedSlots, createHabitSlots, copies } = phone.open();
  const slots = createHabitSlots([...list, ''], usedSlots);
  assert.equal(copies.length, 1);
  assert.equal(slots.add(), 9); // on no habit's days
  phone.close(names(list));
  assert.deepEqual(sentNames(phone), list);

  const other = loadPhone(beforeRename(list));
  other.open();
  other.close(names(list.slice(0, 8))); // its first Save removes Draw
  assert.deepEqual(sentNames(other), [...list.slice(0, 8), '']);

  function sentNames({ sent }) {
    assert.equal(sent.length, 1);
    assert.ok(!(10109 in sent[0])); // never named
    return list.map((_, i) => sent[0][10100 + i]);
  }
});

test('with every slot of the eight-slot page in use, Add takes the ninth and the tenth', () => {
  const phone = loadPhone({ 'habity-used-slots': JSON.stringify(Array(8).fill(true)) });
  const { usedSlots, createHabitSlots } = phone.open();
  const slots = createHabitSlots(['A', 'B', 'C', 'D', 'E', 'F', 'G', 'H', '', ''], usedSlots);
  assert.deepEqual([slots.addState(), slots.add(), slots.add(), slots.add()], ['add', 8, 9, -1]);
});

test('a phone that lost its storage sends nothing for slots 7 to 10', () => {
  const phone = loadPhone();
  phone.open();
  phone.close(names(['Read', 'Meditate', 'Stretch', 'Journal', 'No social media', 'Water']));
  const sent = Object.keys(phone.sent[0]).map(Number);
  const slots1To6 = (first) => Array.from({ length: 6 }, (_, i) => first + i);
  assert.deepEqual(sent, [...slots1To6(10100), ...slots1To6(10116), ...slots1To6(10132), 10148]);
});

test('a removed habit is sent as an empty slot', () => {
  const phone = loadPhone();
  phone.open();
  phone.close(names(['Read', '', '', '', '', '', '', '', '', 'Draw']));
  phone.close(names(['Read']));
  assert.equal(phone.sent[1][10109], '');
  assert.ok(!(10108 in phone.sent[1])); // never used
});

test('a name with $ or </script> comes back whole after a save, through the real Clay', () => {
  const plain = pageOf(['Read', 'x']);
  for (const name of ["a$'b", 'a$$b', '$$META$$', '</script>x', 'a$&b', 'a$`b', '100%', '\u0001x', '\u000150%']) {
    const phone = loadPhone({}, realClay);
    phone.open();
    phone.close(names(['Read', name]));
    assert.equal(phone.sent[0][10101], name);
    check(phone, name);
    // The same when an older build stored it.
    check(loadPhone({ 'clay-settings': JSON.stringify({ 'Name[0]': 'Read', 'Name[1]': name }) }, realClay), name);
  }

  function check(phone, name) {
    const page = phone.openPage();
    assert.equal(page.settings['Name[0]'], 'Read');
    const got = page.settings['Name[1]'];
    assert.equal(got[0] === '\u0001' ? decodeURIComponent(got.slice(1)) : got, name);
    assert.equal(page.scriptEnds, plain.scriptEnds);
    assert.equal(phone.stored()['Name[1]'], name); // kept as it is, for any build to read
  }
});

test('the page gets the platform of the watch that is connected when it opens, or none', () => {
  const phone = loadPhone();
  const watchOf = (getActiveWatchInfo) => {
    if (getActiveWatchInfo) Pebble.getActiveWatchInfo = getActiveWatchInfo;
    else delete Pebble.getActiveWatchInfo;
    return phone.open().watch;
  };
  assert.equal(watchOf(() => ({ platform: 'emery' })), 'emery');
  assert.equal(watchOf(() => ({ platform: 'gabbro' })), 'gabbro'); // another watch since
  assert.equal(watchOf(() => null), '');
  assert.equal(watchOf(() => ({})), '');
  assert.equal(watchOf(undefined), '');
});

test('names stay stored as typed when making the page fails', () => {
  const names = { 'Name[0]': 'Read', 'Name[1]': "a$'b" };
  const phone = loadPhone({ 'clay-settings': JSON.stringify(names) });
  phone.failPage();
  assert.throws(() => phone.open(), /no page/);
  assert.deepEqual(phone.stored(), names);
});

test('opening the page of a fresh install stores nothing', () => {
  const phone = loadPhone({}, realClay);
  phone.openPage();
  assert.deepEqual(phone.stored(), null);
});

test('the page opens once, when the watch has sent its habits', () => {
  const phone = loadPhone();
  phone.show();
  assert.equal(phone.opened(), 0);
  phone.answer(shared.headAnswer, 1);
  assert.equal(phone.opened(), 0);
  phone.answer(shared.recordsAnswer);
  assert.equal(phone.opened(), 1);
  assert.deepEqual(phone.backup().habits.map(({ name }) => name), shared.habits.map(({ name }) => name));
  phone.wait(20000);
  assert.equal(phone.opened(), 1);
});

test('the page gets a line for each thing that its backup lacks, and none for a whole one', () => {
  const phone = loadPhone({}, realClay);
  assert.deepEqual(phone.openPage(shared.recordsAnswer).backupMissing, []);

  const head = Buffer.from(shared.headAnswer, 'hex');
  head.writeUInt16LE(1 << 2, 6); // habit 3 can't be read
  const records = Buffer.from(shared.recordsAnswer, 'hex');
  records[3 + 11] = 255; // four days of the first habit
  phone.show();
  phone.answer(head.toString('hex'), 1);
  phone.answer(records.toString('hex') + '030200', -2); // and a change that wasn't saved
  const page = phone.page();
  assert.deepEqual(page.backupMissing, [
    'Habit 3 can\'t be read and isn\'t in this backup.',
    '4 days can\'t be read and are empty in this backup.',
    'The last changes couldn\'t be saved and may be missing from this backup.'
  ]);
  // The page itself says the same of that text when it is pasted.
  const pasted = page.readBackup(decodeURIComponent(page.backup)).backup;
  assert.deepEqual(page.missingLines(pasted), page.backupMissing);
});

test('without a watch the page opens after 6 s, without a backup, and a late answer changes nothing', () => {
  const phone = loadPhone();
  phone.show();
  phone.wait(5999);
  assert.equal(phone.opened(), 0);
  phone.wait(1);
  assert.equal(phone.opened(), 1);
  assert.equal(phone.asked.length, 2); // at 0 s and 3 s
  assert.equal(phone.userData().backup, '');
  assert.deepEqual(phone.userData().backupMissing, []);
  phone.answer(shared.headAnswer);
  phone.wait(20000);
  assert.equal(phone.opened(), 1);
});

test('when no message can be delivered the page opens without a backup', () => {
  const phone = loadPhone();
  phone.show();
  for (let i = 0; i < 3; i++) {
    assert.equal(phone.opened(), 0);
    phone.nack();
    phone.wait(1000);
  }
  assert.equal(phone.opened(), 1);
  assert.equal(phone.userData().backup, '');
  assert.equal(phone.asked.length, 3);
  phone.wait(20000);
  assert.equal(phone.opened(), 1);
});

test('a page that opens without its backup leaves the day\'s to the phone, which makes it 1 s later', () => {
  const slow = (phone) => phone.wait(6000);
  const undelivered = (phone) => {
    for (let i = 0; i < 3; i++) {
      phone.nack();
      phone.wait(1000);
    }
  };
  for (const fail of [slow, undelivered]) {
    const phone = loadPhone();
    phone.ready();
    phone.wait(1000); // the automatic backup runs, and the page's takes its place
    phone.show();
    fail(phone);
    assert.equal(phone.opened(), 1);
    phone.asked.length = 0;
    phone.wait(999);
    assert.deepEqual(phone.steps(), []);
    phone.wait(1);
    assert.deepEqual(phone.steps(), [1]);
    phone.answerExport(shared.recordsAnswer);
    assert.equal(readBackup(phone.copy('newest').text).backup.habits.length, 2);
    phone.asked.length = 0;
    phone.wait(60000);
    assert.deepEqual([phone.opened(), phone.steps()], [1, []]);
  }
});

test('with a copy of today, a page that opens without its backup asks nothing more', () => {
  const phone = loadPhone();
  phone.openPage(shared.recordsAnswer);
  phone.show();
  phone.wait(6000);
  phone.asked.length = 0;
  phone.wait(60000);
  assert.deepEqual(phone.steps(), []);
});

test('a second tap on Settings while the watch is still sending opens one page', () => {
  const phone = loadPhone();
  phone.show();
  phone.answer(shared.headAnswer, 1);
  phone.wait(4000);
  phone.show();
  phone.wait(2500); // past the first one's 6 s
  assert.equal(phone.opened(), 0);
  phone.answer(shared.headAnswer, 1);
  phone.answer(shared.recordsAnswer);
  assert.equal(phone.opened(), 1);
  phone.wait(20000);
  assert.equal(phone.opened(), 1);
});

test('a backup comes through the real Clay as it is, whatever a habit\'s name', () => {
  const name = "$'</script>";
  const phone = loadPhone({}, realClay);
  const page = phone.openPage(habitRecord(name));
  assert.equal(readBackup(decodeURIComponent(page.backup)).backup.habits[0].name, name);
  assert.equal(page.scriptEnds, loadPhone({}, realClay).openPage().scriptEnds);
});

test('a Save after a backup sends and stores what it did before', () => {
  const plain = loadPhone({}, realClay);
  plain.show();
  plain.wait(6000);
  plain.close(names(['Read']));
  const phone = loadPhone({}, realClay); // the two share their globals: one after the other
  phone.openPage(shared.recordsAnswer);
  phone.close(names(['Read']));
  assert.deepEqual(phone.sent, plain.sent);
  assert.deepEqual(phone.stored(), plain.stored());
  assert.ok(Object.keys(phone.stored()).every((key) => /^(Name|Color|MaxLevel)\[\d+\]$|^(Header|TextSize|WeekStart|ListDays)$/.test(key)));
});

test('the page\'s address stays under 1,000,000 characters, with ten habits, a backup of ten years and two copies', () => {
  const phone = loadPhone({}, realClay);
  phone.open();
  phone.close(names(Array(10).fill("$'</script>".repeat(2))));
  phone.openPage();
  const last = 20805; // 18 December 2026
  const habits = Array.from({ length: 10 }, (_, slot) => ({ slot, name: "$'</script>".repeat(2), color: 'purple',
    maxLevel: 2, start: last - 3652, first: last - 3652, marks: '2'.repeat(3653), window: last - 364, carry: 0, best: 0 }));
  const backup = writeBackup({ made: '2026-12-28 09:14', header: 'dots', weekStart: 0, listDays: 0, textSize: 0, habits,
    missing: [], unsaved: false });
  assert.equal(readBackup(backup).backup.habits.length, 10);
  assert.ok(backup.length > 50000);
  // Encoded twice: once as the page's own data, and once with the whole page.
  assert.ok(phone.address().length + 3 * encodeURIComponent(encodeURIComponent(backup)).length < 1000000);
});

test('what the settings page needs of the phone survives the real Clay', () => {
  const phone = loadPhone({}, realClay);
  phone.openPage(shared.recordsAnswer);
  const { userData } = phone.meta();
  const { PAGE_CSS } = require('../src/pkjs/page-style');
  const { createFrame, createChanges, weekStrip } = require('../src/pkjs/page-frame');
  assert.equal(userData.css, PAGE_CSS);
  assert.equal(userData.createFrame.toString(), createFrame.toString());
  assert.equal(userData.createChanges.toString(), createChanges.toString());
  assert.equal(userData.weekStrip.toString(), weekStrip.toString());
});

test('a Save that isn\'t delivered is sent again', () => {
  const phone = loadPhone();
  phone.open();
  phone.close(names(['Read']));
  phone.nack();
  phone.wait(60000);
  assert.ok(phone.sent.length > 1);
  assert.deepEqual(phone.sent[1], phone.sent[0]);
});

test('a restore goes to the watch, and through the real Clay leaves no text in its settings', () => {
  for (const encode of [(text) => text, encodeURIComponent]) { // the phone, the emulator
    const phone = loadPhone({}, realClay);
    phone.openPage(shared.recordsAnswer);
    phone.asked.length = 0;
    phone.closeWith(encode(JSON.stringify({ Import: phone.text() })));
    assert.deepEqual(phone.stored(), null);
    phone.answerAll();
    assert.deepEqual(phone.steps(), [2, 3, 4]);
    assert.deepEqual(phone.sent, []);
    assert.deepEqual(Object.keys(phone.stored()).length, 34);
    const page = phone.openPage(shared.recordsAnswer);
    assert.equal(page.settings['Name[3]'], shared.habits[1].name);
    assert.equal(page.settings['Name[1]'], '');
    assert.deepEqual(phone.userData().usedSlots, [0, 1, 2, 3, 4, 5, 6, 7, 8, 9].map((i) => i === 0 || i === 3));
  }
});

test('a page opened during a restore only says so, and a Save from it sends nothing', () => {
  const phone = loadPhone();
  phone.openPage(shared.recordsAnswer);
  phone.closeWith(JSON.stringify({ Import: phone.text() }));
  const asked = phone.asked.length;
  phone.show();
  assert.equal(phone.opened(), 2); // without a wait
  assert.equal(phone.asked.length, asked); // nor a question
  assert.equal(phone.userData().restoring, true);
  assert.deepEqual([phone.userData().backup, phone.userData().backupMissing], ['', []]);
  const stored = phone.stored();
  phone.close(names(['Read']));
  phone.answerAll();
  phone.show(); // it is done: an ordinary page
  assert.equal(phone.asked.at(-1)[messageKeys.BackupStep], 1);
  assert.deepEqual([phone.sent, stored], [[], null]);

  // Also when it was done before that Save.
  const later = loadPhone();
  later.openPage(shared.recordsAnswer);
  later.closeWith(JSON.stringify({ Import: later.text() }));
  later.show();
  later.answerAll();
  later.close(names(['Old']));
  assert.deepEqual(later.sent, []);
  assert.equal(later.stored()['Name[0]'], 'Read');
});

test('at the start a restore that was cut off goes on, and a Save that waits stays', () => {
  const phone = loadPhone({ ...waitingImport(), 'habity-pending': '{"10100":"Renamed"}' });
  phone.ready();
  assert.deepEqual([phone.steps(), phone.sent], [[1], []]);
  phone.answer(headOf([]));
  phone.answerAll();
  assert.deepEqual([phone.steps(), phone.sent], [[1, 2, 3, 4], []]);
  const plain = loadPhone({ 'habity-pending': '{"10100":"Renamed"}' });
  plain.ready();
  assert.deepEqual([plain.steps(), plain.sent], [[], [{ 10100: 'Renamed' }]]);
});

test('a page opened while a restore waits for the watch asks for it again', () => {
  const phone = loadPhone(waitingImport());
  phone.show();
  assert.deepEqual([phone.steps(), phone.userData().restoring], [[1], true]);
  phone.show();
  assert.deepEqual(phone.steps(), [1]); // already asked
});

test('a restore that failed is told on the next page, once', () => {
  const phone = loadPhone(waitingImport(3 * 60000));
  phone.ready();
  phone.answer(headOf([]));
  assert.deepEqual(phone.steps(), [1, 5]); // the watch tells it too
  phone.answer('');
  assert.deepEqual([phone.open().restoreFailed, phone.open().restoreFailed], ['late', '']);
});

test('a second page that still waits for its backup doesn\'t stop a restore', () => {
  const phone = loadPhone();
  phone.openPage(shared.recordsAnswer);
  phone.asked.length = 0;
  phone.show();
  phone.closeWith(JSON.stringify({ Import: phone.text() })); // from the first one
  phone.answer('', 0);
  phone.wait(2999);
  phone.answer('', 1);
  phone.wait(2999);
  phone.wait(2); // past the second one's 6 s
  assert.equal(phone.userData().restoring, true);
  phone.answerAll();
  assert.equal(phone.stored()['Name[0]'], 'Read');
});

test('1 s after the app starts, a backup is made and kept, once a day', () => {
  const phone = loadPhone();
  phone.ready();
  phone.wait(999);
  assert.deepEqual(phone.steps(), []);
  phone.wait(1);
  assert.deepEqual(phone.steps(), [1]);
  phone.answerExport(shared.recordsAnswer);
  assert.equal(phone.copy('newest').id, Buffer.from(shared.headAnswer, 'hex').readInt32LE(8));
  assert.equal(readBackup(phone.copy('newest').text).backup.habits.length, 2);
  phone.asked.length = 0;
  phone.ready();
  phone.wait(20000);
  assert.deepEqual(phone.steps(), []);
  assert.equal(phone.opened(), 0);
});

test('a backup that is cut off changes no copy, and the next start tries again', () => {
  const phone = loadPhone(copiedOn('2026-12-20'));
  const before = phone.copy('newest');
  phone.ready();
  phone.wait(1000);
  phone.answer(shared.headAnswer, 1);
  phone.wait(60000);
  assert.deepEqual(phone.copy('newest'), before);
  phone.asked.length = 0;
  phone.ready();
  phone.wait(1000);
  phone.answerExport(habitRecord('Other'));
  assert.match(phone.copy('newest').text, /Habit 1: Other/);
});

test('settings opened just before the automatic backup: one page, whose backup is kept as today\'s', () => {
  const phone = loadPhone();
  phone.ready();
  phone.wait(500);
  phone.show();
  phone.wait(2000);
  assert.deepEqual(phone.steps(), [1]);
  phone.answerExport(shared.recordsAnswer);
  assert.equal(phone.opened(), 1);
  assert.equal(phone.copy('newest').text, phone.text());
  assert.deepEqual(phone.userData().copies.map(({ kind }) => kind), ['Newest, complete']);
  phone.wait(20000);
  assert.deepEqual([phone.opened(), phone.steps()], [1, [1, 1]]);
});

test('settings opened during the automatic backup: one page, whose backup is kept as today\'s', () => {
  const phone = loadPhone();
  phone.ready();
  phone.wait(1000);
  phone.answer(shared.headAnswer, 1);
  phone.show();
  phone.answerExport(shared.recordsAnswer);
  assert.equal(phone.opened(), 1);
  assert.equal(phone.copy('newest').text, phone.text());
  phone.wait(20000);
  assert.equal(phone.opened(), 1);
});

test('with a copy of today, opening the settings changes no copy', () => {
  const phone = loadPhone();
  phone.openPage(shared.recordsAnswer);
  const before = phone.copy('newest');
  phone.openPage(habitRecord('Other'));
  assert.match(phone.text(), /Habit 1: Other/);
  assert.deepEqual([phone.copy('newest'), phone.copy('previous')], [before, null]);
});

test('without an answer the page still lists the copies', () => {
  const phone = loadPhone(copiedOn('2026-12-20'));
  phone.show();
  phone.wait(6000);
  assert.equal(phone.opened(), 1);
  assert.equal(phone.userData().backup, '');
  assert.equal(phone.userData().copies.length, 1);
});

test('the page is told when today\'s backup isn\'t saved: no room for it, or no answer from the watch', () => {
  const full = loadPhone(copiedOn('2026-12-20'));
  full.fill();
  full.openPage(shared.recordsAnswer);
  assert.equal(full.userData().notSavedToday, true);
  assert.notEqual(full.text(), '');

  const silent = loadPhone(copiedOn('2026-12-20'));
  silent.show();
  silent.wait(6000);
  assert.equal(silent.userData().notSavedToday, true);

  const failed = loadPhone(copiedOn('2026-12-20'));
  failed.show();
  failed.answer(''); // no head in it
  assert.deepEqual([failed.opened(), failed.userData().notSavedToday], [1, true]);

  const unreadable = loadPhone(); // the watch has a habit, and none that can be read
  unreadable.show();
  const head = Buffer.from(headOf([]), 'hex');
  head.writeUInt16LE(1, 6);
  unreadable.answer(head.toString('hex'), 1);
  unreadable.answer('030000');
  assert.equal(unreadable.userData().backupMissing.length, 1);
  assert.equal(unreadable.userData().notSavedToday, true);

  const unsaved = loadPhone(); // the watch shows its first habits and could save none of them
  unsaved.show();
  const nothing = Buffer.from(headOf([]), 'hex');
  nothing[12] = 1;
  unsaved.answer(nothing.toString('hex'));
  assert.equal(unsaved.userData().notSavedToday, true);
});

test('the page is told nothing when today\'s backup is saved, or none can be', () => {
  const phone = loadPhone();
  phone.openPage(shared.recordsAnswer); // in time
  assert.equal(phone.userData().notSavedToday, false);
  phone.fill();
  phone.openPage(habitRecord('Other')); // already there
  assert.equal(phone.userData().notSavedToday, false);
  phone.show();
  phone.wait(6000);
  assert.deepEqual([phone.text(), phone.userData().notSavedToday], ['', false]);

  assert.equal(loadPhone().open().notSavedToday, false); // no habits on the watch

  const restoring = loadPhone({ ...copiedOn('2026-12-20'), ...waitingImport() });
  restoring.show();
  assert.deepEqual([restoring.userData().restoring, restoring.userData().notSavedToday], [true, false]);
});

test('after a restore a backup is made at once, and the one from before it is kept', () => {
  const phone = loadPhone();
  phone.openPage(shared.recordsAnswer);
  const old = phone.copy('newest');
  phone.closeWith(JSON.stringify({ Import: phone.text() }));
  phone.wait(1500); // it waits for the watch
  assert.deepEqual(phone.steps(), [1, 1, 2]);
  phone.answerAll();
  phone.asked.length = 0;
  phone.wait(999);
  assert.deepEqual(phone.steps(), []);
  phone.wait(1);
  phone.answerExport(shared.recordsAnswer, 1234);
  assert.equal(phone.copy('newest').id, 1234);
  assert.deepEqual(phone.copy('previous'), old);
});

test('the app closed right after a restore arrived: the next start makes the backup', () => {
  const phone = loadPhone();
  phone.openPage(shared.recordsAnswer);
  phone.closeWith(JSON.stringify({ Import: phone.text() }));
  phone.answerAll();
  const next = loadPhone(phone.storage());
  next.ready();
  next.wait(1000);
  next.answerExport(shared.recordsAnswer, 1234);
  assert.equal(next.copy('newest').id, 1234);
  assert.deepEqual(next.copy('previous'), phone.copy('newest'));
});

test('while a restore waits for the watch no backup is made, and its page lists no copies', () => {
  const phone = loadPhone({ ...copiedOn('2026-12-20'), ...waitingImport() });
  phone.ready();
  phone.wait(60000); // the head is asked three times, and nothing after it
  assert.deepEqual(phone.steps(), [1, 1, 1]);
  phone.ready();
  phone.answer(''); // no head in it: the restore stays, and nothing is asked any more
  phone.wait(1500);
  assert.deepEqual(phone.steps(), [1, 1, 1, 1]);
  phone.ready();
  phone.answer(headOf([]));
  phone.wait(1500);
  assert.equal(phone.steps().at(-1), 2);
  phone.show();
  assert.deepEqual([phone.userData().restoring, phone.userData().copies], [true, []]);
});

test('both copies come through the real Clay as they are, whatever a habit\'s name', () => {
  const text = (name) => { // the page's own backup of a habit with that name
    const phone = loadPhone();
    phone.openPage(habitRecord(name));
    return phone.text();
  };
  const texts = ["$'</script>", '100% $&'].map(text);
  const stored = Object.fromEntries(['newest', 'previous'].map((name, i) =>
    [`habity-backup-${name}`, JSON.stringify({ id: i, text: texts[i] })]));
  const phone = loadPhone(stored, realClay);
  phone.show();
  phone.wait(6000);
  const page = phone.page();
  assert.deepEqual(page.copies.map((copy) => decodeURIComponent(copy.text)), texts);
  assert.equal(page.scriptEnds, loadPhone({}, realClay).openPage().scriptEnds);
});

// The storage of a phone from before the app was renamed, with these habits, both backups, and a Save and
// a restore that wait.
function beforeRename(list) {
  const phone = loadPhone();
  phone.openPage(shared.recordsAnswer);
  const text = phone.text().replace('Habity', 'Habitz');
  const copy = JSON.stringify({ id: 5, text });
  return {
    'clay-settings': JSON.stringify(Object.fromEntries(Array.from({ length: 10 }, (_, i) => [`Name[${i}]`, list[i] || '']))),
    'habitz-used-slots': JSON.stringify(Array(10).fill(true)),
    'habitz-pending': '{"10100":"Renamed"}',
    'habitz-backup-newest': copy,
    'habitz-backup-previous': copy,
    'habitz-backup-day': '2026-12-28',
    'habitz-import': JSON.stringify({ id: 9, time: Date.now() - 1000, text })
  };
}

// The storage of a phone that made its last automatic backup on that day.
function copiedOn(day) {
  const phone = loadPhone();
  phone.openPage(shared.recordsAnswer);
  return { ...phone.storage(), 'habity-backup-day': day };
}

// A restore that a run before this one stored and didn't finish, that long ago.
function waitingImport(age = 1000) {
  const phone = loadPhone();
  phone.openPage(shared.recordsAnswer);
  return { 'habity-import': JSON.stringify({ id: 9, time: Date.now() - age, text: phone.text() }) };
}

function pageOf(list) {
  const stored = Object.fromEntries(list.map((name, i) => [`Name[${i}]`, name]));
  return loadPhone({ 'clay-settings': JSON.stringify(stored) }, realClay).openPage();
}

// The package's own bundle, as the watch app gets it; npm leaves it zipped.
function realClay() {
  const zip = require.resolve('@rebble/clay/dist.zip');
  const source = execFileSync('unzip', ['-p', zip, 'js/index.js'], { encoding: 'utf8', maxBuffer: 1e7 });
  const bundle = new Module('clay-bundle');
  bundle.paths = module.paths;
  bundle._compile(source, 'clay-bundle.js');
  return bundle.exports;
}

// The page's names: one per slot, the rest empty.
function names(list) {
  return Object.fromEntries(Array.from({ length: 10 }, (_, i) => [`Name[${i}]`, { value: list[i] || '' }]));
}

// The head of a watch with habits in these slots, in hex.
function headOf(slots) {
  const head = Buffer.from(shared.headAnswer, 'hex');
  head.writeUInt16LE(slots.reduce((mask, slot) => mask | (1 << slot), 0), 4);
  return head.toString('hex');
}

// The records of one habit with this name, in hex: the fixture's first habit, renamed.
function habitRecord(name) {
  const NAME_AT = 103;
  const bytes = Buffer.concat([Buffer.from(shared.habits[0].record, 'hex').subarray(0, NAME_AT), Buffer.from(name)]);
  return Buffer.concat([Buffer.from([1, 0, bytes.length]), bytes]).toString('hex');
}

// open() shows the settings page, on a watch without habits, and returns what it gets; close(values)
// saves it. The watch never acknowledges a Save; nack() says that the last message didn't arrive.
// After failPage(), making the page throws. openPage(records), with the real Clay, runs the page's
// first script and returns the settings and the backup it holds; page() does that for the last one opened.
// ready() starts the app, closeWith(response) closes the page with this answer, answerAll() is the watch
// that takes every message of a restore, steps() what the asked messages are, text() the page's backup.
// answerExport(records, id) is a watch that sends its habits, copy(name) a saved backup, storage() all of it.
// After fill() the storage has no room for anything.
// show() only taps Settings: answer(data, next) is then the watch's answer to the last question
// (asked: all of them), and wait(ms) runs the timers.
function loadPhone(stored = {}, loadClay = null) {
  const store = new Map(Object.entries(stored));
  const listeners = {};
  const sent = [];
  const asked = [];
  const opened = [];
  let timers = [];
  let time = 0;
  let nackLast;
  let isFull = false;
  let clay;

  class FakeClay {
    constructor() {
      this.meta = {};
      clay = this;
    }
    generateUrl() {
      return 'url';
    }
    getSettings(response) {
      const values = JSON.parse(response);
      this.setSettings(Object.fromEntries(Object.entries(values).map(([k, v]) => [k, v.value])));
      return values;
    }
    setSettings(values) {
      const before = JSON.parse(store.get('clay-settings') || '{}');
      store.set('clay-settings', JSON.stringify({ ...before, ...values }));
    }
  }

  const globals = {
    Pebble: {
      addEventListener: (type, handler) => { listeners[type] = handler; },
      openURL: (url) => opened.push(url),
      sendAppMessage: (msg, onAck, onNack) => {
        (messageKeys.BackupStep in msg ? asked : sent).push(msg);
        nackLast = onNack;
      }
    },
    localStorage: {
      getItem: (k) => (store.has(k) ? store.get(k) : null),
      setItem(k, v) {
        if (isFull) throw new Error('no room');
        store.set(k, String(v));
      },
      removeItem: (k) => store.delete(k)
    },
    // As a browser's: it only runs as a plain function.
    setTimeout: function (run, ms) {
      if (this !== undefined && this !== globalThis) throw new TypeError('Illegal invocation');
      timers.push({ run, due: time + ms });
    }
  };
  const stubs = { '@rebble/clay': FakeClay, message_keys: messageKeys };
  const load = Module._load;
  Module._load = (request, ...rest) => stubs[request] || load(request, ...rest);
  Object.assign(globalThis, globals);
  try {
    if (loadClay) {
      const RealClay = loadClay();
      stubs['@rebble/clay'] = function (...args) { return (clay = new RealClay(...args)); };
    }
    delete require.cache[require.resolve('../src/pkjs/index')];
    require('../src/pkjs/index');
  } finally {
    Module._load = load;
  }

  const show = () => listeners.showConfiguration();

  function answer(data, next = -1) {
    const payload = {
      ...asked.at(-1),
      [messageKeys.BackupNext]: next,
      [messageKeys.BackupState]: 7,
      [messageKeys.BackupResult]: 1
    };
    if (data) payload[messageKeys.BackupData] = [...Buffer.from(data, 'hex')];
    listeners.appmessage({ payload });
  }

  // The watch's answers to an export: a head with the slots of these records and this store id, and them.
  function answerExport(records, id = null) {
    const slots = [];
    for (let at = 0; at < records.length; at += 2 * (3 + parseInt(records.slice(at + 4, at + 6), 16))) {
      if (records.slice(at, at + 2) === '01') slots.push(parseInt(records.slice(at + 2, at + 4), 16));
    }
    const head = Buffer.from(headOf(slots), 'hex');
    if (id !== null) head.writeInt32LE(id, 8);
    answer(head.toString('hex'), 1);
    answer(records);
  }

  function showAnswered(records) {
    show();
    if (!records) return answer(headOf([]));
    answerExport(records);
  }

  function page() {
    const html = decodeURIComponent(opened.at(-1).replace(/^data:text\/html;charset=utf-8,/, ''));
    const window = {};
    new Function('window', html.match(/<script>([^]*?)<\/script>/)[1])(window);
    return {
      meta: window.clayMeta,
      settings: window.claySettings,
      backup: window.clayMeta.userData.backup,
      copies: window.clayMeta.userData.copies,
      backupMissing: window.clayMeta.userData.backupMissing,
      readBackup: window.clayMeta.userData.readBackup,
      missingLines: window.clayMeta.userData.missingLines,
      scriptEnds: html.split('</script>').length
    };
  }

  return {
    sent,
    asked,
    show,
    answer,
    answerExport,
    copy: (name) => JSON.parse(store.get(`habity-backup-${name}`) || 'null'),
    storage: () => Object.fromEntries(store),
    fill: () => { isFull = true; },
    opened: () => opened.length,
    address: () => opened.at(-1),
    meta: () => page().meta,
    userData: () => clay.meta.userData,
    backup: () => readBackup(decodeURIComponent(clay.meta.userData.backup)).backup,
    nack: () => nackLast(),
    wait(ms) {
      const end = time + ms;
      for (;;) {
        timers.sort((a, b) => a.due - b.due);
        if (timers.length === 0 || timers[0].due > end) break;
        const timer = timers.shift();
        time = timer.due;
        timer.run();
      }
      time = end;
    },
    open() {
      showAnswered();
      return clay.meta.userData;
    },
    openPage(records) {
      showAnswered(records);
      return loadClay ? page() : null;
    },
    page,
    failPage() {
      clay.generateUrl = () => { throw new Error('no page'); };
    },
    ready: () => listeners.ready(),
    steps: () => asked.map((message) => message[messageKeys.BackupStep]),
    text: () => decodeURIComponent(clay.meta.userData.backup),
    answerAll() {
      for (let count = 0; count !== asked.length;) {
        count = asked.length;
        answer('', 0);
      }
    },
    closeWith: (response) => listeners.webviewclosed({ response }),
    stored: () => JSON.parse(store.get('clay-settings') || 'null'),
    close: (values) => listeners.webviewclosed({ response: JSON.stringify(values) })
  };
}
