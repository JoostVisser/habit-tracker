// The phone-side wiring (src/pkjs/index.js), run on stand-ins for Pebble and Clay: what the page gets of the
// watch's report, what a Save of it sends, and in which order it asks, opens and stores.
const test = require('node:test');
const assert = require('node:assert/strict');
const Module = require('node:module');
const { execFileSync } = require('node:child_process');
const { readBackup, writeBackup } = require('../src/pkjs/backup-text');
const { messageKeys } = require('../package.json').pebble;
const settings = require('../src/pkjs/settings');
const { fakePage, SAMPLE_NAMES } = require('./fake-page');
const shared = require('./fixtures/backup-records.json');

const { PALETTE, SLOT_COLORS } = settings;
// The habits in slots 1 to 6 of a watch, as headOf takes them; their colours aren't the slots' own.
const SIX = SAMPLE_NAMES.slice(0, 6).map((name, slot) => ({ slot, name, color: slot + 2, maxLevel: slot < 4 ? 2 : 1 }));

test('a phone that never saved shows the watch\'s habits and settings, and Add takes a free slot', () => {
  const page = pageOf(loadPhone().open(headOf(SIX, { settings: [1, 6, 0, 0] })));
  assert.deepEqual(shownNames(page), SIX.map(({ name }) => name));
  assert.deepEqual([page.valuesOf(1), page.valuesOf(4)], [['Meditate', 'green', '2'], ['No social media', 'purple', '1']]);
  assert.deepEqual(['Header', 'WeekStart', 'ListDays', 'TextSize'].map((key) => page.items[key].get()), ['1', '6', '0', '0']);
  assert.equal(page.status(), 'No changes');
  page.tap('AddHabit');
  assert.equal(page.isHidden(6), false);
});

test('an untouched Save sends the watch\'s habits as they are, and nothing of the free slots', () => {
  const phone = loadPhone();
  phone.close(saved(pageOf(phone.open(headOf(SIX)))));
  const [msg] = phone.sent;
  SIX.forEach(({ slot, name, color, maxLevel }) => assert.deepEqual(
    [msg[10100 + slot], msg[10116 + slot], msg[10132 + slot]], [name, PALETTE[color], maxLevel]));
  assert.equal(Object.keys(msg).length, 6 * 3 + 5);
});

test('an untouched Save leaves a habit that can\'t be read alone', () => {
  const phone = loadPhone();
  const page = pageOf(phone.open(headOf(SIX.filter(({ slot }) => slot !== 2), { unreadable: [2] })));
  assert.equal(page.heading(2), 'Habit 3, Can\'t be read');
  phone.close(saved(page));
  assert.deepEqual([10102 in phone.sent[0], phone.sent[0][10103]], [false, 'Journal']);
});

test('a slot that is only half removed on the watch is never free, and Save empties it again', () => {
  const phone = loadPhone();
  const page = pageOf(phone.open(headOf(SIX.filter(({ slot }) => slot !== 2), { stored: [2] })));
  assert.equal(page.isHidden(2), true);
  page.tap('AddHabit');
  assert.deepEqual([page.isHidden(2), page.isHidden(6)], [true, false]);
  page.type(6, 'Swim');
  phone.close(saved(page));
  assert.deepEqual([phone.sent[0][10102], phone.sent[0][10106]], ['', 'Swim']);
});

test('a watch that started over shows no habits, whatever the phone still has of before', () => {
  const phone = loadPhone({ 'clay-settings': '{"Name[0]":"Read","Header":"1"}', ...copiedOn('2026-12-20') });
  const page = pageOf(phone.open());
  assert.deepEqual([shownNames(page), page.items.Header.get()], [[], '0']);
  phone.close(saved(page));
  assert.deepEqual(Object.keys(phone.sent[0]).map(Number), [10148, 10149, 10158, 10159, 10160]);
  page.tap('AddHabit');
  assert.equal(page.isHidden(0), false);
});

test('a page without habits points to a saved backup, and no other page does', () => {
  const isTold = (userData) => {
    const page = pageOf(userData);
    return page.isSeen(page.items.HadNote.$element[0]);
  };
  const withCopy = () => loadPhone(copiedOn('2026-12-20'));
  assert.equal(isTold(withCopy().open()), true);
  assert.equal(isTold(loadPhone().open()), false); // no saved backup
  assert.equal(isTold(withCopy().open(headOf(SIX))), false);
  assert.equal(isTold(withCopy().open(headOf([], { unreadable: [2] }))), false);
  const silent = withCopy();
  silent.show();
  silent.wait(6000);
  assert.equal(isTold(silent.userData()), false);
  const restoring = loadPhone(waitingImport());
  restoring.show();
  assert.equal(isTold(restoring.userData()), false);
});

test('a watch that refuses to send its habits, as after a restore it can\'t load, gets the no-answer page', () => {
  const phone = loadPhone();
  phone.show();
  phone.refuse();
  assert.equal(phone.opened(), 1);
  assert.equal(phone.userData().habits, '');
  const page = pageOf(phone.userData());
  assert.match(page.shownText('TopNote'), /^Your watch didn't answer\./);
  assert.equal(page.isSeen(page.items.Save.$element[0]), false);
});

test('a Save that still waits is on the page, also when the watch gets it before the page opens', () => {
  const phone = loadPhone();
  let page = pageOf(phone.open(headOf(SIX)));
  page.type(0, 'Books');
  remove(page, 5);
  page.tap('AddHabit');
  page.type(6, 'Swim');
  page.choose('WeekStart', '5');
  phone.close(saved(page));

  const reopen = [() => phone.open(headOf(SIX)), () => {
    phone.show();
    phone.answer(headOf(SIX), 1);
    phone.ack();
    phone.wait(6000);
    return phone.userData();
  }];
  for (const open of reopen) {
    page = pageOf(open());
    assert.deepEqual(shownNames(page), ['Books', 'Meditate', 'Stretch', 'Journal', 'No social media', 'Swim']);
    assert.equal(page.items.WeekStart.get(), '5');
    assert.equal(page.status(), 'No changes');
    page.tap('AddHabit');
    assert.deepEqual([page.isHidden(5), page.isHidden(7)], [true, false]);
    page.type(7, 'Draw');
    assert.equal(settings.toMessage(saved(page), messageKeys)[10105], '');
  }
  assert.deepEqual(shownNames(pageOf(phone.open(headOf(SIX)))), SIX.map(({ name }) => name)); // the watch knows better by now
});

test('a Save from one page is on the next one, also when that one was opened first and still waits', () => {
  const phone = loadPhone();
  const page = pageOf(phone.open(headOf(SIX)));
  phone.show();
  phone.answer(headOf(SIX), 1);
  page.type(0, 'Books');
  phone.close(saved(page));
  phone.ack();
  phone.wait(6000);
  assert.equal(shownNames(pageOf(phone.userData()))[0], 'Books');
});

test('names come from the watch through the real Clay as they are, and a grey habit gets its slot\'s colour', () => {
  const names = ["$'", '$$META$$', '</script>', '100%', 'Café 🏃', 'é'.repeat(24)];
  const phone = loadPhone({}, realClay);
  phone.open(headOf(names.map((name, slot) => ({ slot, name, color: 255, maxLevel: 1 }))));
  const { meta, scriptEnds } = phone.page();
  const page = pageOf(meta.userData);
  assert.deepEqual(shownNames(page), names);
  assert.deepEqual(names.map((_, i) => page.valuesOf(i)[1]), SLOT_COLORS.slice(0, 6));
  phone.close(saved(page));
  assert.deepEqual(names.map((_, i) => phone.sent[0][10100 + i]), names);
  assert.ok(!(10106 in phone.sent[0])); // the mark of a free slot came through too
  assert.equal(scriptEnds, loadPhone({}, realClay).openPage().scriptEnds);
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

test('without a watch the page opens after 6 s, without habits, and a late answer changes nothing', () => {
  const phone = loadPhone();
  phone.show();
  phone.wait(5999);
  assert.equal(phone.opened(), 0);
  phone.wait(1);
  assert.equal(phone.opened(), 1);
  assert.equal(phone.asked.length, 2); // at 0 s and 3 s
  assert.deepEqual([phone.userData().habits, phone.userData().backup], ['', '']);
  assert.deepEqual(phone.userData().backupMissing, []);
  phone.answer(shared.headAnswer);
  phone.wait(20000);
  assert.equal(phone.opened(), 1);
});

test('a watch that sends its habits but not the whole backup: the page opens with them after 6 s', () => {
  const phone = loadPhone();
  phone.show();
  phone.answer(headOf(SIX), 1);
  phone.wait(5999);
  assert.equal(phone.opened(), 0);
  phone.wait(1);
  assert.equal(phone.opened(), 1);
  const page = pageOf(phone.userData());
  assert.equal(shownNames(page).length, 6);
  assert.equal(page.row('BackupHeading').textContent, 'Make a backup, Not available');
  phone.answer(shared.recordsAnswer);
  phone.wait(20000);
  assert.equal(phone.opened(), 1);
});

test('while no message can be delivered the phone keeps asking for 6 s: the watch\'s app can still be starting', () => {
  for (const isAnswered of [true, false]) {
    const phone = loadPhone();
    phone.show();
    for (let i = 0; i < 3; i++) {
      phone.nack();
      phone.wait(1000);
    }
    assert.deepEqual([phone.opened(), phone.asked.length], [0, 4]);
    if (isAnswered) phone.answer(headOf([]));
    else phone.wait(2999);
    assert.equal(phone.opened(), isAnswered ? 1 : 0);
    phone.wait(20000);
    assert.equal(phone.opened(), 1);
    assert.equal(phone.userData().habits === '', !isAnswered);
  }
});

test('a page that opens without its backup leaves the day\'s to the phone, which makes it 1 s later', () => {
  const slow = (phone) => phone.wait(6000);
  const undelivered = (phone) => {
    for (let i = 0; i < 6; i++) {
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

test('the page\'s address stays under 1,000,000 characters, with ten habits, a backup of ten years and two copies', () => {
  const phone = loadPhone({}, realClay);
  phone.open(headOf(Array.from({ length: 10 }, (_, slot) => ({ slot, name: "$'</script>".repeat(2), color: 0, maxLevel: 2 }))));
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

test('a restore goes to the watch, and leaves no text in Clay\'s settings', () => {
  for (const encode of [(text) => text, encodeURIComponent]) { // the phone, the emulator
    const phone = loadPhone({}, realClay);
    phone.openPage(shared.recordsAnswer);
    phone.asked.length = 0;
    phone.closeWith(encode(JSON.stringify({ Import: phone.text() })));
    phone.answerAll();
    assert.deepEqual(phone.steps(), [2, 3, 4]);
    assert.deepEqual(phone.sent, []);
    assert.ok(!('clay-settings' in phone.storage()));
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
  phone.close(names(['Read']));
  phone.answerAll();
  phone.show(); // it is done: an ordinary page
  assert.equal(phone.asked.at(-1)[messageKeys.BackupStep], 1);
  assert.deepEqual(phone.sent, []);

  // Also when it was done before that Save.
  const later = loadPhone();
  later.openPage(shared.recordsAnswer);
  later.closeWith(JSON.stringify({ Import: later.text() }));
  later.show();
  later.answerAll();
  later.close(names(['Old']));
  assert.deepEqual(later.sent, []);
});

test('a page that was already open saves nothing after a restore from another page', () => {
  const phone = loadPhone();
  phone.openPage(shared.recordsAnswer); // page 1
  phone.openPage(shared.recordsAnswer); // page 2
  phone.closeWith(JSON.stringify({ Import: phone.text() })); // from page 1
  phone.answerAll();
  phone.close(names(['Read', 'Walk', 'Swim']));
  assert.deepEqual(phone.sent, []);
});

test('after a restore the page shows what the watch has then, never what it told before', () => {
  const phone = loadPhone();
  phone.openPage(shared.recordsAnswer);
  phone.show();
  phone.answer(headOf(SIX), 1); // and that page still waits
  phone.closeWith(JSON.stringify({ Import: phone.text() }));
  phone.answerAll();
  phone.wait(6000);
  assert.deepEqual([phone.opened(), phone.userData().habits], [2, '']);
  const page = pageOf(phone.open(headOf([{ ...SIX[1], name: 'Run' }, { ...SIX[1], slot: 8, name: 'Swim' }])));
  assert.deepEqual([shownNames(page), page.isHidden(1), page.isHidden(8)], [['Run', 'Swim'], false, false]);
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
  phone.show();
  phone.wait(6000);
  assert.equal(phone.userData().restoreFailed, ''); // no answer: that page doesn't show it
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
  assert.equal(phone.steps().at(-1), 4);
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
  assert.deepEqual([failed.opened(), failed.userData().habits, failed.userData().notSavedToday], [1, '', true]);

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

// The settings page on what the phone gives it.
function pageOf(userData) {
  return fakePage([], '', undefined, userData);
}

function shownNames(page) {
  return SLOT_COLORS.flatMap((_, i) => (page.isHidden(i) ? [] : [page.heading(i)]));
}

// The page's answer after a tap on Save.
function saved(page) {
  assert.equal(page.save(), true);
  return page.answer();
}

function remove(page, i) {
  page.openRow(`Heading${i}`);
  page.tap(`Remove${i}`);
  page.tap(`Remove${i}`);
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

// The head of a watch that shows these habits, {slot, name, color: its number, maxLevel} each, in hex. stored:
// other slots of which something is still there, unreadable: those with a habit that can't be read, settings: the header,
// week start, list's days and text size, as numbers.
function headOf(habits, { stored = [], unreadable = [], settings: values = [0, 0, 0, 0] } = {}) {
  const maskOf = (slots) => slots.reduce((mask, slot) => mask | (1 << slot), 0);
  const head = Buffer.from(shared.headAnswer, 'hex').subarray(0, 20);
  head.writeUInt16LE(maskOf([...habits.map(({ slot }) => slot), ...stored]), 4);
  head.writeUInt16LE(maskOf(unreadable), 6);
  return Buffer.concat([head.subarray(0, 16), Buffer.from(values), ...habits.map(({ slot, name, color, maxLevel }) =>
    Buffer.concat([Buffer.from([5, slot, 2 + Buffer.byteLength(name), color, maxLevel]), Buffer.from(name)]))]).toString('hex');
}

// The records of one habit with this name, in hex: the fixture's first habit, renamed.
function habitRecord(name) {
  const NAME_AT = 103;
  const bytes = Buffer.concat([Buffer.from(shared.habits[0].record, 'hex').subarray(0, NAME_AT), Buffer.from(name)]);
  return Buffer.concat([Buffer.from([1, 0, bytes.length]), bytes]).toString('hex');
}

// open(head) shows the settings page and returns what it gets: on a watch without habits, or on one that sends
// this head and no records, so that it opens after 6 s. close(values) saves it. The watch acknowledges a Save
// only on ack(); nack() says that the last message didn't arrive.
// openPage(records), with the real Clay, runs the page's first script and returns what it holds; page()
// does that for the last one opened.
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
  let ackSave;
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
  }

  const globals = {
    Pebble: {
      addEventListener: (type, handler) => { listeners[type] = handler; },
      openURL: (url) => opened.push(url),
      sendAppMessage: (msg, onAck, onNack) => {
        (messageKeys.BackupStep in msg ? asked : sent).push(msg);
        nackLast = onNack;
        if (!(messageKeys.BackupStep in msg)) ackSave = onAck;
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

  // BackupResult 3: the watch refuses the last question.
  function refuse() {
    listeners.appmessage({ payload: { ...asked.at(-1), [messageKeys.BackupResult]: 3 } });
  }

  // The watch's answers to an export: a head with the habits of these records and this store id, and them.
  function answerExport(records, id = null) {
    const habits = [];
    for (let at = 0; at < records.length; at += 2 * (3 + parseInt(records.slice(at + 4, at + 6), 16))) {
      const [kind, slot, size, , color, maxLevel] = Buffer.from(records.slice(at, at + 12), 'hex');
      const name = Buffer.from(records.slice(at + 2 * (3 + 103), at + 2 * (3 + size)), 'hex').toString();
      if (kind === 1) habits.push({ slot, name, color, maxLevel });
    }
    const head = Buffer.from(headOf(habits), 'hex');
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
    refuse,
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
    ack: () => ackSave(),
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
    open(head) {
      show();
      answer(head || headOf([]), head ? 1 : -1);
      if (head) this.wait(6000);
      return clay.meta.userData;
    },
    openPage(records) {
      showAnswered(records);
      return loadClay ? page() : null;
    },
    page,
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
    close: (values) => listeners.webviewclosed({ response: JSON.stringify(values) })
  };
}
