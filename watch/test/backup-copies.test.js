// The backups that the phone keeps by itself (src/pkjs/backup-copies.js): which ones stay, whatever is
// cut off or fails, and when the next one is due.
const test = require('node:test');
const assert = require('node:assert/strict');
const { createCopies } = require('../src/pkjs/backup-copies');
const { writeBackup } = require('../src/pkjs/backup-text');

const NEWEST = 'habity-backup-newest';
const PREVIOUS = 'habity-backup-previous';
const DAY = 'habity-backup-day';
const DAMAGED = { marks: '20?1' };
const OTHER = { id: 99 }; // habits, after a reset, a fresh start or a restore
const FROM = ': from before a reset, a restore or missing days';

test('the first backup is the newest, and there is no previous one', () => {
  const phone = start();
  const text = phone.keep(27);
  assert.deepEqual([...phone.store.keys()], [NEWEST, DAY]);
  assert.deepEqual(phone.copies.list(), [{ title: '27 December 2026, 09:14', kind: 'Newest, complete', text }]);
});

test('before a backup of other habits a complete newest becomes the previous one', () => {
  for (const next of [{}, DAMAGED]) {
    const phone = withPrevious();
    const old = phone.keep(27);
    const newest = phone.keep(28, { ...next, ...OTHER });
    assert.deepEqual(phone.texts(), [newest, old]);
  }
});

test('an incomplete newest doesn\'t replace a complete previous one, also not when other habits come', () => {
  for (const next of [{}, DAMAGED]) {
    const phone = withPrevious();
    const complete = phone.keep(27);
    phone.keep(28, DAMAGED);
    const newest = phone.keep(29, { ...next, ...OTHER });
    assert.deepEqual(phone.texts(), [newest, complete]);
  }
});

test('an incomplete newest becomes the previous one when that is incomplete too, or isn\'t there', () => {
  for (const next of [{}, DAMAGED]) {
    const phone = start();
    const first = phone.keep(26, DAMAGED);
    const second = phone.keep(27, { ...next, ...OTHER });
    assert.deepEqual(phone.texts(), [second, first]);
    if (next !== DAMAGED) continue;
    const third = phone.keep(28, { id: 11 });
    assert.deepEqual(phone.texts(), [third, second]);
  }
});

test('the last complete backup stays through a fresh start and a restore of an incomplete one', () => {
  const phone = start();
  const complete = phone.keep(26);
  const damaged = phone.keep(27, DAMAGED);
  phone.keep(28, { habits: [], id: 88 }); // the fresh start: a watch without habits
  assert.deepEqual(phone.texts(), [damaged, complete]);
  phone.keep(29, { ...DAMAGED, ...OTHER }); // restored, under a new id
  assert.deepEqual(phone.copies.list()[1], { title: '26 December 2026, 09:14', kind: `Previous, complete${FROM}`, text: complete });
});

test('before the first incomplete backup the complete newest becomes the previous one', () => {
  for (const lack of [DAMAGED, { missing: [2] }, { unsaved: true }]) {
    const phone = withPrevious();
    const complete = phone.keep(27);
    const first = phone.keep(28, lack);
    assert.deepEqual(phone.texts(), [first, complete]);
    const second = phone.keep(29, lack);
    assert.deepEqual(phone.texts(), [second, complete]);
    const whole = phone.keep(30);
    assert.deepEqual(phone.texts(), [whole, complete]);
  }
});

test('other habits are kept only once they are saved, as their id can still change until then', () => {
  const phone = withPrevious();
  const before = phone.texts();
  const old = before[0];
  phone.keep(27, { ...OTHER, unsaved: true }); // the first start after a reset, whose writes fail
  assert.deepEqual(phone.texts(), before);
  assert.equal(phone.copies.isDue(), true);
  phone.keep(28, { id: 0 }); // the next one, which found some of the habits and no id
  const newest = phone.keep(29, { id: 0 });
  assert.deepEqual(phone.texts(), [newest, old]);

  const first = start(); // there is nothing to put aside
  const text = first.keep(27, { unsaved: true });
  assert.deepEqual(first.texts(), [text, null]);
});

test('on normal days the previous one stays', () => {
  const phone = withPrevious();
  const [, previous] = phone.texts();
  phone.keep(27);
  const newest = phone.keep(28);
  assert.deepEqual(phone.texts(), [newest, previous]);
});

test('the app\'s version isn\'t stored, so an update moves nothing', () => {
  const phone = start();
  const text = phone.keep(27);
  assert.deepEqual(JSON.parse(phone.store.get(NEWEST)), { id: 77, text });
});

test('stopped after any write, no copy is lost that would have stayed, and the next start gives the same', () => {
  for (const what of [OTHER, { ...OTHER, ...DAMAGED }, DAMAGED]) {
    for (const [writes, kept] of [[0, 'both'], [1, 'old'], [2, 'done'], [3, 'done']]) {
      const phone = withPrevious();
      const [, previous] = phone.texts();
      const old = phone.keep(27);
      phone.failFrom(writes + 1);
      const next = phone.keep(28, what);
      const there = { both: [old, previous], old: [old, old], done: [next, old] };
      assert.deepEqual(phone.texts(), there[kept], `after ${writes} writes`);
      assert.equal(phone.copies.isDue(), writes < 3);
      phone.failFrom(Infinity);
      const again = phone.keep(28, { ...what, name: 'Again' });
      assert.deepEqual(phone.texts(), [again, old], `after ${writes} writes`);
      assert.equal(phone.copies.isDue(), false);
    }
  }
});

test('stopped after any write, the complete previous one stays when an incomplete newest is replaced', () => {
  for (const what of [OTHER, { ...OTHER, ...DAMAGED }]) {
    for (const writes of [0, 1, 2]) {
      const phone = withPrevious();
      const complete = phone.keep(27);
      const damaged = phone.keep(28, DAMAGED);
      phone.failFrom(writes + 1);
      const next = phone.keep(29, what);
      assert.deepEqual(phone.texts(), [writes ? next : damaged, complete], `after ${writes} writes`);
      assert.equal(phone.copies.isDue(), writes < 2);
      phone.failFrom(Infinity);
      const again = phone.keep(29, { ...what, name: 'Again' });
      assert.deepEqual(phone.texts(), [again, complete], `after ${writes} writes`);
    }
  }
});

test('a newest that can\'t be read isn\'t listed, makes a backup due, and never becomes the previous one', () => {
  const cutOff = JSON.stringify({ id: 77, text: cut(textOf(27)) });
  for (const damaged of ['{', 'null', '{}', '7', cutOff]) {
    const phone = withPrevious();
    const [, previous] = phone.texts();
    phone.store.set(NEWEST, damaged);
    assert.equal(phone.copies.isDue(), true);
    assert.deepEqual(phone.copies.list().map(({ text }) => text), [previous]);
    const newest = phone.keep(27, { ...OTHER, ...DAMAGED });
    assert.deepEqual(phone.texts(), [newest, previous]);

    phone.store.set(PREVIOUS, damaged);
    assert.deepEqual(phone.copies.list().map(({ text }) => text), [newest]);
  }
});

test('a cut-off backup, or one without habits, changes nothing', () => {
  const phone = withPrevious();
  phone.setDay(28);
  const before = [...phone.store];
  for (const text of [cut(textOf(28)), '', textOf(28, { habits: [] })]) phone.copies.keep(text, OTHER);
  assert.deepEqual([...phone.store], before);
  assert.equal(phone.copies.isDue(), true);
});

test('the list says which copy is which, and whether it is complete', () => {
  const phone = start();
  const complete = phone.keep(26);
  const damaged = phone.keep(27, DAMAGED);
  assert.deepEqual(phone.copies.list(), [
    { title: '27 December 2026, 09:14', kind: 'Newest, incomplete', text: damaged },
    { title: '26 December 2026, 09:14', kind: `Previous, complete${FROM}`, text: complete }
  ]);
  phone.keep(28, OTHER);
  assert.deepEqual(phone.copies.list().map(({ kind }) => kind), ['Newest, complete', `Previous, complete${FROM}`]);
});

test('a text that is there twice is listed once, as the newest', () => {
  const phone = start();
  const text = phone.keep(27);
  phone.failFrom(2);
  phone.keep(28, OTHER);
  assert.deepEqual(phone.texts(), [text, text]);
  assert.deepEqual(phone.copies.list().map(({ kind }) => kind), ['Newest, complete']);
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

// A phone with both copies, of the 25th and the 26th; the previous one is of other habits.
function withPrevious() {
  const phone = start();
  phone.keep(25, { id: 55 });
  phone.keep(26);
  return phone;
}

// keep(day, what) makes and keeps a backup of that day in December 2026, 09:14, and returns its text.
// texts(): of the newest and the previous one. failFrom(n): from now on the nth write and later ones throw.
function start() {
  const store = new Map();
  let time = new Date(2026, 11, 27, 9, 14);
  let writes = 0;
  let failing = Infinity;
  const storage = {
    getItem: (key) => (store.has(key) ? store.get(key) : null),
    setItem(key, value) {
      if (++writes >= failing) throw new Error('no room');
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
    texts: () => [NEWEST, PREVIOUS].map((key) => (store.has(key) ? JSON.parse(store.get(key)).text : null)),
    failFrom(n) {
      writes = 0;
      failing = n;
    }
  };
}

function textOf(day, { marks = '2001', missing = [], unsaved = false, habits, name = 'Read' } = {}) {
  const habit = { slot: 0, name, color: 'purple', maxLevel: 2, start: 20802, first: 20802, marks,
    window: 20441, carry: 0, best: 0 };
  return writeBackup({ made: `2026-12-${day} 09:14`, header: 'dots', weekStart: 0, listDays: 0, textSize: 0,
    habits: habits || [habit], missing, unsaved });
}

// Without its last line.
function cut(text) {
  return text.split('\n').slice(0, -1).join('\n');
}
