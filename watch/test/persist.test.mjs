import test from 'node:test';
import assert from 'node:assert/strict';
import Persist from '../src/embeddedjs/persist.js';
import { seedModel } from '../src/embeddedjs/settings.js';
import { advance, levelAt, setLevel } from '../src/embeddedjs/store.js';

const DAY = 20805;

// A key-value store in memory. fails(op, key) says which calls throw; capacity is in bytes.
function fakeStore({ capacity = Infinity } = {}) {
  const records = new Map();
  const store = {
    records,
    fails: () => false,
    *[Symbol.iterator]() {
      check('keys');
      yield* [...records.keys()];
    },
    read(key) {
      check('read', key);
      return records.get(key)?.slice().buffer;
    },
    write(key, bytes) {
      check('write', key);
      const others = [...records].reduce((sum, [k, v]) => sum + (k === key ? 0 : v.length), 0);
      if (others + bytes.length > capacity) throw new Error('key-value error');
      records.set(key, Uint8Array.from(bytes));
    },
    delete(key) {
      check('delete', key);
      records.delete(key);
    }
  };
  const check = (op, key) => {
    if (store.fails(op, key)) throw new Error('key-value error');
  };
  return store;
}

// An app start on that store.
function open(store) {
  const errors = [];
  globalThis.device = {
    keyValue: {
      open() {
        if (store.fails('open')) throw new Error('key-value error');
        return store;
      }
    }
  };
  return { persist: new Persist((key, code) => errors.push([key, code])), errors };
}

function saved(options) {
  const store = fakeStore(options);
  const model = seedModel(DAY);
  assert.equal(open(store).persist.saveAll(model), true);
  return { store, model };
}

test('the first launch has no model; a saved one comes back whole', () => {
  assert.equal(open(fakeStore()).persist.load(DAY), null);
  const { store, model } = saved();
  const { persist, errors } = open(store);
  assert.deepEqual(persist.load(DAY), model);
  assert.equal(persist.usedBytes(), 648);
  assert.deepEqual(errors, []);
});

test('Select writes the days only; settings write the changed slots and meta', () => {
  const { store, model } = saved();
  const { persist } = open(store);
  const written = [];
  store.fails = (op, key) => {
    if (op === 'write' || op === 'delete') written.push(`${op} ${key}`);
    return false;
  };
  persist.saveDays(model, 1);
  assert.deepEqual(written.splice(0), ['write d1']);
  model.habits[2] = null;
  persist.saveSlots(model, [0, 2]);
  assert.deepEqual(written, ['write h0', 'write d0', 'delete h2', 'delete d2', 'write meta']);
});

test('a rollover that could not be saved is not undone by a later Select', () => {
  const { store, model } = saved();
  const { persist, errors } = open(store);
  store.fails = (op) => op === 'write';
  advance(model, DAY + 1);
  assert.equal(persist.saveAll(model), false);
  assert.ok(errors.length > 0);
  store.fails = () => false;
  setLevel(model, model.habits[0], DAY + 1, 2);
  assert.equal(persist.saveDays(model, 0), true);
  const restarted = open(store).persist.load(DAY + 1);
  advance(restarted, DAY + 1);
  assert.equal(levelAt(restarted, restarted.habits[0], DAY + 1), 2);
  assert.deepEqual(restarted, model);
});

test('clearing a habit works in a full store', () => {
  const { store, model } = saved({ capacity: 648 });
  const { persist } = open(store);
  assert.ok(persist.probe(true).keys === 0);
  model.habits[0] = null;
  assert.equal(persist.saveSlots(model, [0]), true);
  assert.equal(open(store).persist.load(DAY).habits[0], null);
});

test('damaged meta: the habits stay', () => {
  const { store, model } = saved();
  store.records.set('meta', new Uint8Array(8));
  const { persist, errors } = open(store);
  assert.deepEqual(persist.load(DAY), model);
  assert.deepEqual(errors, [['meta', -2]]);
  assert.equal(persist.behind, true); // the app saves again at once
});

test('damaged days: the habit stays, and the next save repairs the store', () => {
  const { store, model } = saved();
  store.records.delete('d3');
  const { persist, errors } = open(store);
  const loaded = persist.load(DAY);
  assert.equal(loaded.habits[3].name, 'Journal');
  assert.ok(loaded.habits[3].days.every((b) => b === 0));
  assert.deepEqual(errors, [['d3', -2]]);
  persist.saveFont(loaded);
  assert.ok(store.records.has('d3'));
  assert.deepEqual(loaded.habits[4], model.habits[4]);
});

test('one failed read: nothing is overwritten, the other habits show', () => {
  for (const bad of ['meta', 'h0', 'd0']) {
    const { store, model } = saved();
    const before = new Map(store.records);
    store.fails = (op, key) => op === 'read' && key === bad;
    const { persist, errors } = open(store);
    const loaded = persist.load(DAY);
    assert.deepEqual(loaded.habits[1], model.habits[1]);
    assert.ok(errors.some(([key, code]) => key === bad && code === -1));
    store.fails = () => false;
    assert.equal(persist.saveFont(loaded), false);
    assert.equal(persist.saveAll(loaded), false);
    assert.deepEqual(store.records, before);
    assert.deepEqual(open(store).persist.load(DAY), model);
  }
});

test('a damaged name still loads, with its days', () => {
  const { store, model } = saved();
  store.records.get('h0')[7] = 0xff;
  const habit = open(store).persist.load(DAY).habits[0];
  assert.ok(habit.name.startsWith('?'));
  assert.deepEqual(habit.days, model.habits[0].days);
});

test('a store that cannot be opened or listed: errors, no throw, nothing overwritten', () => {
  for (const op of ['open', 'keys']) {
    const { store, model } = saved();
    const before = new Map(store.records);
    store.fails = (o) => o === op;
    const { persist, errors } = open(store);
    assert.equal(persist.load(DAY), null);
    assert.equal(persist.saveAll(model), false);
    assert.equal(persist.usedBytes(), 0);
    persist.wipe();
    assert.ok(errors.length > 0);
    assert.deepEqual(store.records, before);
  }
});

test('the probe fills the store, cleans up, or keeps it full', () => {
  const { store, model } = saved({ capacity: 2000 });
  const { persist } = open(store);
  assert.deepEqual(persist.probe(false), { bytes: 1280, keys: 5, err: -1 });
  assert.equal(persist.usedBytes(), 648);
  assert.deepEqual(persist.probe(true), { bytes: 1280, keys: 5, err: -1 });
  assert.equal(persist.usedBytes(), 2000);
  persist.wipe();
  assert.equal(persist.saveAll(model), true);
  assert.equal(store.records.size, 13);
});
