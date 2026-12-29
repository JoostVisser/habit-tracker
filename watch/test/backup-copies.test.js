// The backups that the phone keeps by itself (src/pkjs/backup-copies.js): which ones stay, whatever is
// cut off or fails, and when the next one is due.
const test = require('node:test');
const assert = require('node:assert/strict');
const { createCopies, APP_VERSION } = require('../src/pkjs/backup-copies');
const { writeBackup } = require('../src/pkjs/backup-text');

const NEWEST = 'habitz-backup-newest';
const COMPLETE = 'habitz-backup-complete';
const BEFORE = 'habitz-backup-before';
const DAY = 'habitz-backup-day';
const COPIES = [NEWEST, COMPLETE, BEFORE];
const KIND_BEFORE = 'From before an update, a restore or a fresh start';

test('the first backup, complete, is the newest and the complete one, and shows once', () => {
  const phone = start();
  const text = phone.keep(27);
  assert.deepEqual([phone.text(NEWEST), phone.text(COMPLETE), phone.text(BEFORE)], [text, text, null]);
  assert.deepEqual(phone.copies.list(), [{ title: '27 December 2026, 09:14', kind: 'Newest, complete', text }]);
});

test('an incomplete backup never replaces the last complete one', () => {
  for (const lack of [{ marks: '20?1' }, { missing: [2] }, { unsaved: true }]) {
    const phone = start();
    const complete = phone.keep(27);
    const incomplete = phone.keep(28, lack);
    assert.deepEqual([phone.text(NEWEST), phone.text(COMPLETE), phone.text(BEFORE)], [incomplete, complete, null]);
    assert.deepEqual(phone.copies.list().map(({ title, kind }) => [title, kind]), [
      ['28 December 2026, 09:14', 'Newest, incomplete'],
      ['27 December 2026, 09:14', 'Last complete one']
    ]);
  }
});

test('with a damaged last complete one, an incomplete newest never replaces a complete one from before', () => {
  const phone = start();
  const old = phone.keep(25, { id: 77 });
  phone.keep(26, { id: 88 });
  phone.keep(27, { id: 88, marks: '20?1' });
  phone.store.set(COMPLETE, 'damaged');
  phone.keep(28, { id: 99, marks: '20?1' });
  assert.equal(phone.text(BEFORE), old);
});

test('on the same version and with the same habits, the copy from before stays as it was', () => {
  const phone = start();
  const old = phone.keep(26, { id: 77 });
  phone.keep(27, { id: 99 });
  phone.keep(28, { id: 99 });
  assert.equal(phone.text(BEFORE), old);
});

test('an app update keeps the last backup of the version before it', () => {
  const phone = start();
  phone.keep(25);
  const old = phone.keep(26);
  phone.setVersion('0.9.0');
  phone.keep(27);
  assert.equal(phone.text(BEFORE), old);
  const newest = phone.keep(28);
  assert.equal(phone.text(BEFORE), old);
  assert.deepEqual(phone.copies.list(), [
    { title: '28 December 2026, 09:14', kind: 'Newest, complete', text: newest },
    { title: '26 December 2026, 09:14', kind: KIND_BEFORE, text: old }
  ]);
});

test('other habits, after a restore or a fresh start, keep the last backup of the ones before', () => {
  const phone = start();
  const old = phone.keep(26, { id: 77 });
  phone.keep(27, { id: 99 });
  assert.equal(phone.text(BEFORE), old);

  const incomplete = start();
  const complete = incomplete.keep(25, { id: 77 });
  incomplete.keep(26, { id: 77, marks: '20?1' });
  incomplete.keep(27, { id: 99 });
  assert.equal(incomplete.text(BEFORE), complete);

  const never = start(); // had a complete one
  const only = never.keep(26, { id: 77, marks: '20?1' });
  never.keep(27, { id: 99 });
  assert.equal(never.text(BEFORE), only);
});

test('stopped after any of its writes, a complete copy of the habits before is still there', () => {
  let stops = 0;
  for (let writes = 1; ; writes++) {
    const phone = start();
    const old = phone.keep(27, { id: 77 });
    phone.failFrom(writes + 1);
    const next = phone.keep(28, { id: 99 });
    const stopped = phone.copies.isDue();
    assert.ok(COPIES.some((key) => phone.text(key) === old), `after ${writes} writes`);
    phone.failFrom(Infinity);
    phone.keep(28, { id: 99 });
    assert.deepEqual(COPIES.map(phone.text), [next, next, old], `after ${writes} writes`);
    if (!stopped) break;
    stops++;
  }
  assert.equal(stops, 3);
});

test('without room for it the copies stay, nothing is thrown, and a backup is still due', () => {
  const phone = start();
  phone.keep(27, { id: 77 });
  const before = COPIES.map(phone.text);
  phone.failFrom(1);
  phone.keep(28, { id: 99 });
  assert.deepEqual(COPIES.map(phone.text), before);
  assert.equal(phone.copies.isDue(), true);
});

test('when only the write of the newest failed, the complete one is called the newest', () => {
  for (const [marks, kind] of [['2001', 'Older, complete'], ['20?1', 'Older, incomplete']]) {
    const phone = start();
    const old = phone.keep(26, { marks });
    phone.failFrom(2);
    const text = phone.keep(27);
    assert.deepEqual([phone.text(NEWEST), phone.text(COMPLETE)], [old, text]);
    assert.deepEqual(phone.copies.list().map((copy) => [copy.text, copy.kind]), [[text, 'Newest, complete'], [old, kind]]);
  }
});

test('a copy that can\'t be read isn\'t listed, never becomes the one from before, and makes a backup due', () => {
  const cutOff = JSON.stringify({ version: APP_VERSION, id: 77, text: textOf(27).split('\n').slice(0, -1).join('\n') });
  for (const damaged of ['{', 'null', '{}', '7', cutOff]) {
    const phone = start();
    const complete = phone.keep(26, { id: 77 });
    phone.keep(27, { id: 77, marks: '20?1' });
    assert.equal(phone.copies.isDue(), false);
    phone.store.set(NEWEST, damaged);
    assert.equal(phone.copies.isDue(), true);
    assert.deepEqual(phone.copies.list().map(({ kind }) => kind), ['Last complete one']);
    phone.keep(27, { id: 99 });
    assert.equal(phone.text(BEFORE), complete);

    const alone = start({ [NEWEST]: damaged, [COMPLETE]: damaged });
    assert.deepEqual(alone.copies.list(), []);
    alone.keep(27, { id: 99 });
    assert.equal(alone.text(BEFORE), null);
  }
});

test('a cut-off backup, or one without habits, changes nothing', () => {
  const phone = start();
  phone.keep(27);
  phone.setDay(28);
  const before = [...phone.store];
  phone.copies.keep(textOf(28).split('\n').slice(0, -1).join('\n'), { id: 99 });
  phone.copies.keep('', { id: 99 });
  phone.copies.keep(textOf(28, { habits: [] }), { id: 99 });
  assert.deepEqual([...phone.store], before);
  assert.equal(phone.copies.isDue(), true);
});

test('one is due once a day, and a day starts at 04:00', () => {
  const phone = start();
  assert.equal(phone.copies.isDue(), true);
  phone.keep(28);
  assert.equal(phone.copies.isDue(), false);
  phone.setDay(29, 3, 59);
  assert.equal(phone.copies.isDue(), false);
  phone.setDay(29, 4, 0);
  assert.equal(phone.copies.isDue(), true);
  phone.keep(29);
  phone.copies.makeDue();
  assert.equal(phone.copies.isDue(), true);
});

test('a day starts at 04:00 on the first of a month and a year too', () => {
  const phone = start();
  phone.keep(31);
  phone.setDay(32, 3, 59); // 1 January
  assert.equal(phone.copies.isDue(), false);
  phone.setDay(32, 4, 0);
  assert.equal(phone.copies.isDue(), true);
});

test('the version is the app\'s', () => {
  assert.equal(APP_VERSION, require('../package.json').version);
});

// A phone with this storage. keep(day, what) makes and keeps a backup of that day in December 2026,
// 09:14, and returns its text. failFrom(n): from now on the nth write and later ones throw.
function start(stored = {}) {
  const store = new Map(Object.entries(stored));
  let time = new Date(2026, 11, 27, 9, 14);
  let writes = 0;
  let failAt = Infinity;
  const storage = {
    getItem: (key) => (store.has(key) ? store.get(key) : null),
    setItem(key, value) {
      if (++writes >= failAt) throw new Error('no room');
      store.set(key, String(value));
    },
    removeItem: (key) => store.delete(key)
  };
  const copies = createCopies({ storage, now: () => time });
  const setDay = (day, hours = 9, minutes = 14) => { time = new Date(2026, 11, day, hours, minutes); };
  return {
    store,
    copies,
    setDay,
    keep(day, { id = 77, ...what } = {}) {
      setDay(day);
      const text = textOf(day, what);
      copies.keep(text, { id });
      return text;
    },
    text: (key) => (store.has(key) ? JSON.parse(store.get(key)).text : null),
    // As if an app of that version had made the copies.
    setVersion: (version) => COPIES.filter((key) => store.has(key))
      .forEach((key) => store.set(key, JSON.stringify({ ...JSON.parse(store.get(key)), version }))),
    failFrom: (n) => { writes = 0; failAt = n; }
  };
}

function textOf(day, { marks = '2001', missing = [], unsaved = false, habits } = {}) {
  const habit = { slot: 0, name: 'Read', color: 'purple', maxLevel: 2, start: 20802, first: 20802, marks,
    window: 20441, carry: 0, best: 0 };
  return writeBackup({ made: `2026-12-${day} 09:14`, header: 'dots', weekStart: 0, listDays: 0, textSize: 0,
    habits: habits || [habit], missing, unsaved });
}
