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
const BEFORE_COMPLETE = 'habitz-backup-before-complete';
const COPIES = [NEWEST, COMPLETE, BEFORE, BEFORE_COMPLETE];
const KIND_BEFORE = 'Complete, from before an update, a restore or a fresh start';
const KIND_BEFORE_INCOMPLETE = 'Incomplete, from before an update, a restore or a fresh start';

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

test('with a damaged last complete one, an incomplete newest never costs a complete one from before', () => {
  const phone = start();
  const old = phone.keep(25, { id: 77 });
  phone.keep(26, { id: 88 });
  phone.keep(27, { id: 88, marks: '20?1' });
  phone.store.set(COMPLETE, 'damaged');
  const later = phone.keep(28, { id: 99, marks: '20?1' });
  assert.deepEqual([phone.text(NEWEST), phone.text(BEFORE_COMPLETE)], [later, old]);
  phone.keep(29, { id: 55 });
  assert.deepEqual([phone.text(BEFORE), phone.text(BEFORE_COMPLETE)], [later, old]);
});

test('stopped while a complete one from before makes room for an incomplete newest, it is still there', () => {
  for (const writes of [0, 1, 2]) {
    const phone = start();
    const old = phone.keep(25, { id: 77 });
    phone.keep(26, { id: 88, marks: '20?1' });
    phone.store.set(COMPLETE, 'damaged');
    phone.failFrom(writes + 1);
    phone.keep(27, { id: 99, marks: '20?1' });
    assert.ok(COPIES.map((key) => phone.store.get(key) || '').some((copy) => copy.includes(JSON.stringify(old))),
      `after ${writes} writes`);
  }
});

test('with a damaged last complete one, an incomplete backup leaves the complete newest as the last complete one', () => {
  for (const writes of [0, 1, 2, 3]) {
    const phone = start();
    const complete = phone.keep(26);
    phone.store.set(COMPLETE, 'damaged');
    phone.failFrom(writes + 1);
    const next = phone.keep(27, { marks: '20?1' });
    assert.ok(phone.copies.list().some((copy) => copy.text === complete), `after ${writes} writes`);
    phone.failFrom(Infinity);
    if (writes === 3) assert.deepEqual([phone.text(NEWEST), phone.text(COMPLETE)], [next, complete]);
  }

  const other = start(); // that of other habits is one from before, not the last complete one
  const old = other.keep(26);
  other.store.set(COMPLETE, 'damaged');
  other.keep(27, { id: 99, marks: '20?1' });
  assert.deepEqual(other.copies.list().map(({ kind }) => kind), ['Newest, incomplete', KIND_BEFORE]);
  assert.equal(other.text(BEFORE), old);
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
  const last = incomplete.keep(26, { id: 77, marks: '20?1' });
  incomplete.keep(27, { id: 99 });
  assert.deepEqual([incomplete.text(BEFORE), incomplete.text(BEFORE_COMPLETE)], [last, complete]);

  const never = start(); // had a complete one
  const only = never.keep(26, { id: 77, marks: '20?1' });
  never.keep(27, { id: 99 });
  assert.deepEqual([never.text(BEFORE), never.text(BEFORE_COMPLETE)], [only, null]);
});

test('with a block damaged weeks ago, a change keeps the last backup and the last complete one', () => {
  const change = { habits: (phone) => phone.keep(28, { id: 99 }), update(phone) {
    phone.setVersion('0.9.0');
    return phone.keep(28);
  } };
  for (const [name, make] of Object.entries(change)) {
    const { phone, complete, last } = damaged();
    const next = make(phone);
    assert.deepEqual(phone.copies.list(), [
      { title: '28 December 2026, 09:14', kind: 'Newest, complete', text: next },
      { title: '27 December 2026, 09:14', kind: KIND_BEFORE_INCOMPLETE, text: last },
      { title: '10 December 2026, 09:14', kind: KIND_BEFORE, text: complete }
    ], name);
    phone.keep(29, { marks: '20?1', id: name === 'habits' ? 99 : 77 });
    assert.deepEqual(phone.copies.list().map(({ kind }) => kind),
      ['Newest, incomplete', 'Last complete one', KIND_BEFORE_INCOMPLETE, KIND_BEFORE], name);
  }
});

test('over an update on which every backup is incomplete too, the complete one stays', () => {
  const { phone, complete, last } = damaged();
  phone.setVersion('0.9.0');
  const newest = phone.keep(28, { marks: '20?1' });
  assert.deepEqual(COPIES.map(phone.text), [newest, complete, last, complete]);
  assert.equal(phone.copies.list().length, 3);
  phone.keep(29, { id: 99 });
  assert.deepEqual([phone.text(BEFORE), phone.text(BEFORE_COMPLETE)], [newest, complete]);
});

test('a complete last backup takes the place of both from before', () => {
  const { phone } = damaged();
  phone.keep(28, { id: 99 });
  const last = phone.keep(29, { id: 99 });
  const next = phone.keep(30, { id: 55 });
  assert.deepEqual(COPIES.map(phone.text), [next, next, last, null]);
});

test('a later complete one whose newest was never written goes to before, not that newest', () => {
  const phone = start();
  phone.keep(26);
  phone.failFrom(2);
  const last = phone.keep(27);
  phone.failFrom(Infinity);
  phone.keep(28, { id: 99 });
  assert.equal(phone.text(BEFORE), last);
});

test('the write of the newest failing before and after a change puts no older copy back', () => {
  const phone = start();
  phone.keep(25);
  phone.failFrom(2);
  const last = phone.keep(26);
  phone.failFrom(3);
  phone.keep(27, { id: 99 });
  phone.failFrom(Infinity);
  const next = phone.keep(28, { id: 99, marks: '20?1' });
  assert.deepEqual([phone.text(NEWEST), phone.text(BEFORE)], [next, last]);
});

test('back on the version before, with a damaged block, both copies are kept', () => {
  const phone = start();
  const complete = phone.keep(10);
  const last = phone.keep(27, { marks: '20?1' });
  phone.store.set(NEWEST, JSON.stringify({ number: 2, version: '1.1.0', id: 77, text: last }));
  phone.keep(28);
  assert.deepEqual([phone.text(BEFORE), phone.text(BEFORE_COMPLETE)], [last, complete]);
});

test('a restore in the same minute, or with the clock back, never costs the last complete one from before', () => {
  for (const day of [27, 26]) {
    const { phone, complete, last } = damaged();
    phone.failFrom(4); // from before twice, the complete one, and then not the newest
    const restored = phone.keep(day, { id: 99, name: 'Restored' });
    phone.failFrom(Infinity);
    const next = phone.keep(day, { id: 99, name: 'Next' });
    assert.deepEqual(COPIES.map(phone.text), [next, next, last, complete], `day ${day}`);
    assert.ok(!phone.copies.list().some((copy) => copy.text === restored));
  }
});

test('two failed writes in the same minute, around a change, don\'t cost the last complete one', () => {
  const phone = start();
  phone.keep(27, { name: 'First' });
  phone.failFrom(2);
  const last = phone.keep(27, { name: 'Last' });
  phone.failFrom(3);
  phone.keep(27, { id: 99, name: 'Restored' });
  phone.failFrom(Infinity);
  const next = phone.keep(27, { id: 99, name: 'Next' });
  assert.deepEqual(COPIES.map(phone.text), [next, next, last, null]);
});

test('with the clock back, the last backup is still the newest, and is kept over a change', () => {
  const phone = start();
  const complete = phone.keep(28);
  const last = phone.keep(27, { marks: '20?1' });
  assert.deepEqual(phone.copies.list().map(({ text, kind }) => [text, kind]),
    [[last, 'Newest, incomplete'], [complete, 'Last complete one']]);
  phone.keep(27, { id: 99, name: 'Next' });
  assert.deepEqual([phone.text(BEFORE), phone.text(BEFORE_COMPLETE)], [last, complete]);
});

test('back on the version before after a failed write, the complete one of the version between is kept', () => {
  const phone = start();
  phone.keep(25);
  phone.failFrom(2);
  const between = phone.keep(26, { name: 'Between' });
  phone.failFrom(Infinity);
  phone.store.set(COMPLETE, JSON.stringify({ ...JSON.parse(phone.store.get(COMPLETE)), text: between, version: '1.1.0', number: 2 }));
  phone.keep(27);
  assert.equal(phone.text(BEFORE), between);
});

test('copies without a number are listed, kept over a change, and followed by numbered ones', () => {
  const { phone, complete, last } = damaged();
  for (const key of COPIES.filter((one) => phone.store.has(one))) {
    const { number, ...copy } = JSON.parse(phone.store.get(key));
    phone.store.set(key, JSON.stringify(copy));
  }
  assert.deepEqual(phone.copies.list().map(({ kind }) => kind), ['Newest, incomplete', 'Last complete one']);
  phone.failFrom(4);
  phone.keep(26, { id: 99 });
  phone.failFrom(Infinity);
  const next = phone.keep(26, { id: 99, name: 'Next' });
  assert.deepEqual(COPIES.map(phone.text), [next, next, last, complete]);
});

// Orders of backups, changes, failed writes and stops, from a fixed seed. After every step the last copy and
// the last complete one, of the present habits and of those before the last change, are still there.
test('in any order of events the copies that count are there, and are called what they are', () => {
  const random = seeded(1);
  const pick = (list) => list[Math.floor(random() * list.length)];
  for (let run = 0; run < 1200; run++) {
    const phone = start();
    const saved = []; // {text, habits: 1 for the first, 2 after a change, complete}
    const steps = [];
    let habits = 1;
    let id = 1;
    let day = 20;
    for (let step = 0; step < 10; step++) {
      const change = pick(['', '', '', 'restore', 'update']);
      if (change) habits++;
      if (change === 'restore') id++;
      if (change === 'update') phone.setVersion('0.9.0');
      day = Math.min(30, Math.max(10, day + pick([0, 0, 1, 1, -1])));
      const complete = random() < 0.5;
      const fault = pick(['', '', 'fail', 'close']);
      const at = 1 + Math.floor(random() * 5);
      if (fault === 'fail') phone.failOnly(at);
      if (fault === 'close') phone.closeAt(at);
      const text = phone.keep(day, { id, name: `Step ${step}`, marks: complete ? '2001' : '20?1' });
      phone.failFrom(Infinity);
      steps.push(`${change} ${day} ${complete ? 'complete' : 'incomplete'} ${fault && fault + at}`);
      const there = COPIES.map(phone.text);
      if (there.includes(text)) saved.push({ text, habits, complete });

      const where = `run ${run}: ${steps.join(', ')}`;
      const before = Math.max(...saved.filter((copy) => copy.habits < habits).map((copy) => copy.habits));
      for (const which of [habits, before]) {
        const own = saved.filter((copy) => copy.habits === which);
        for (const copy of [own.at(-1), own.filter((one) => one.complete).at(-1)]) {
          if (copy) assert.ok(there.includes(copy.text), where);
        }
      }
      const listed = phone.copies.list().map(({ text: one, kind }) => ({ kind, ...saved.find((copy) => copy.text === one) }));
      assert.equal(new Set(listed.map((copy) => copy.text)).size, new Set(there.filter(Boolean)).size, where);
      listed.forEach((copy, i) => {
        // Until a first newest was written there is only the complete one.
        assert.equal(/^Newest/.test(copy.kind), i === 0 && phone.text(NEWEST) !== null, where);
        if (i === 0) assert.equal(copy.text, saved.at(-1).text, where);
        if (copy.kind === 'Last complete one') {
          assert.equal(copy.text, saved.filter((one) => one.complete).at(-1).text, where);
        } else assert.match(copy.kind, new RegExp(copy.complete ? '\\bcomplete' : '\\bincomplete', 'i'), where);
        if (/from before/.test(copy.kind)) assert.ok(copy.habits < listed[0].habits, where);
      });
    }
  }
});

test('stopped after any write of a change with a damaged block, both from before are still there', () => {
  for (const what of [{}, { marks: '20?1' }]) {
    let stops = 0;
    for (let writes = 0; ; writes++) {
      const { phone, complete, last } = damaged();
      phone.failFrom(writes + 1);
      phone.keep(28, { id: 99, ...what });
      const stopped = phone.copies.isDue();
      const texts = COPIES.map(phone.text);
      assert.ok(texts.includes(complete) && texts.includes(last), `after ${writes} writes`);
      phone.failFrom(Infinity);
      const next = phone.keep(29, { id: 99, ...what });
      assert.deepEqual([NEWEST, BEFORE, BEFORE_COMPLETE].map(phone.text), [next, last, complete], `after ${writes} writes`);
      if (!stopped) break;
      stops++;
    }
    assert.equal(stops, what.marks ? 4 : 5);
  }
});

test('a newest that can\'t be read doesn\'t cost the last incomplete one from before', () => {
  const { phone, complete, last } = damaged();
  phone.keep(28, { id: 99, marks: '20?1' });
  phone.store.set(NEWEST, 'damaged');
  phone.keep(29, { id: 99, marks: '20?1' });
  assert.deepEqual([phone.text(BEFORE), phone.text(BEFORE_COMPLETE)], [last, complete]);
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
    assert.deepEqual(COPIES.map(phone.text), [next, next, old, null], `after ${writes} writes`);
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

// A phone whose last complete backup is of the 10th; a block was damaged then, and the last one is of the 27th.
function damaged() {
  const phone = start();
  const complete = phone.keep(10);
  phone.keep(11, { marks: '20?1' });
  return { phone, complete, last: phone.keep(27, { marks: '20?1' }) };
}

// Numbers from 0 up to 1, the same ones each time (mulberry32).
function seeded(seed) {
  return () => {
    seed = (seed + 0x6d2b79f5) | 0;
    let mixed = Math.imul(seed ^ (seed >>> 15), 1 | seed);
    mixed = (mixed + Math.imul(mixed ^ (mixed >>> 7), 61 | mixed)) ^ mixed;
    return ((mixed ^ (mixed >>> 14)) >>> 0) / 4294967296;
  };
}

// A phone with this storage. keep(day, what) makes and keeps a backup of that day in December 2026,
// 09:14, and returns its text. failFrom(n): from now on the nth write and later ones throw. failOnly(n): only
// that one. closeAt(n): the app closes at the nth change of the storage, a removal included.
function start(stored = {}) {
  const store = new Map(Object.entries(stored));
  let time = new Date(2026, 11, 27, 9, 14);
  let writes = 0;
  let fails = () => false; // (number of the write)
  let closes = false; // whether removals count too
  const storage = {
    getItem: (key) => (store.has(key) ? store.get(key) : null),
    setItem(key, value) {
      if (fails(++writes)) throw new Error('no room');
      store.set(key, String(value));
    },
    removeItem(key) {
      if (closes && fails(++writes)) throw new Error('closed');
      store.delete(key);
    }
  };
  const setFault = (test, closing = false) => { writes = 0; fails = test; closes = closing; };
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
    failFrom: (n) => setFault((write) => write >= n),
    failOnly: (n) => setFault((write) => write === n),
    closeAt: (n) => setFault((write) => write >= n, true)
  };
}

function textOf(day, { marks = '2001', missing = [], unsaved = false, habits, name = 'Read' } = {}) {
  const habit = { slot: 0, name, color: 'purple', maxLevel: 2, start: 20802, first: 20802, marks,
    window: 20441, carry: 0, best: 0 };
  return writeBackup({ made: `2026-12-${day} 09:14`, header: 'dots', weekStart: 0, listDays: 0, textSize: 0,
    habits: habits || [habit], missing, unsaved });
}
