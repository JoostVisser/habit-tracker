import test from 'node:test';
import assert from 'node:assert/strict';
import { createRequire } from 'node:module';
import { SEED, PALETTE, seedModel, applySettings } from '../src/embeddedjs/settings.js';
import { levelAt, emptyModel } from '../src/embeddedjs/store.js';

const phone = createRequire(import.meta.url)('../src/pkjs/settings.js');
const DAY = 20805;

function apply(entries, model = seedModel(DAY)) {
  const before = structuredClone(model);
  const result = applySettings(model, new Map(Object.entries(entries).map(([k, v]) => [Number(k), v])), DAY);
  return { before, result, model: result.model ?? model };
}

function counts({ added, removed, changed, touched }) {
  return { added, removed, changed, touched };
}

test('the seed and the palette match the phone side', () => {
  assert.deepEqual(PALETTE, phone.PALETTE);
  assert.deepEqual(SEED.map(({ name, color, maxLevel }) => ({ name, color, maxLevel })), phone.SEED);
});

test('a rename keeps the levels and touches no other slot', () => {
  const { before, result, model } = apply({ 10024: 1, 10000: 'Read more' });
  assert.equal(model.habits[0].name, 'Read more');
  assert.deepEqual({ ...model.habits[0], name: 'Read' }, before.habits[0]);
  assert.deepEqual(model.habits.slice(1), before.habits.slice(1));
  assert.deepEqual(counts(result), { added: 0, removed: 0, changed: 1, touched: [0] });
});

test('an empty name clears the slot and its levels', () => {
  const { result, model } = apply({ 10024: 1, 10002: '  ' });
  assert.equal(model.habits[2], null);
  assert.deepEqual(counts(result), { added: 0, removed: 1, changed: 0, touched: [2] });
  apply({ 10024: 1, 10002: 'Stretch' }, model);
  assert.ok(model.habits[2].days.every((b) => b === 0));
});

test('a name in an empty slot starts an empty habit', () => {
  const given = apply({ 10024: 1, 10006: 'Floss', 10014: 'blue', 10022: 2 });
  assert.equal(PALETTE[given.model.habits[6].color], 'blue');
  assert.equal(given.model.habits[6].maxLevel, 2);
  assert.ok(given.model.habits[6].days.every((b) => b === 0));
  assert.deepEqual(counts(given.result), { added: 1, removed: 0, changed: 0, touched: [6] });
  assert.equal(PALETTE[apply({ 10024: 1, 10006: 'Floss' }).model.habits[6].color], 'red');
});

test('a slot without its name is unchanged, whatever else it carries', () => {
  const { before, result, model } = apply({ 10024: 1, 10009: 'pink', 10017: 1 });
  assert.deepEqual(model, before);
  assert.deepEqual(counts(result), { added: 0, removed: 0, changed: 0, touched: [] });
});

test('the same settings again change nothing', () => {
  const msg = { 10024: 1 };
  SEED.forEach((s, i) => Object.assign(msg, { [10000 + i]: s.name, [10008 + i]: s.color, [10016 + i]: s.maxLevel }));
  const { before, result, model } = apply(msg);
  assert.deepEqual(model, before);
  assert.deepEqual(counts(result), { added: 0, removed: 0, changed: 0, touched: [] });
});

test('odd values are cleaned', () => {
  assert.equal(apply({ 10024: 1, 10000: 'Read', 10008: 'magenta' }).model.habits[0].color, 255);
  const steps = (v) => apply({ 10024: 1, 10000: 'Read', 10016: v }).model.habits[0].maxLevel;
  assert.deepEqual([5, 0, '2', '1', -3].map(steps), [2, 1, 2, 1, 1]);
  assert.equal(apply({ 10024: 1, 10000: ` ${'é'.repeat(30)} ` }).model.habits[0].name, 'é'.repeat(24));
});

test('a missing or other format changes nothing', () => {
  for (const [msg, format] of [[{ 10000: 'X' }, 'none'], [{ 10024: 2, 10000: 'X', 10025: 1 }, 2]]) {
    const { before, result, model } = apply(msg);
    assert.deepEqual(result, { format });
    assert.deepEqual(model, before);
  }
});

test('reset goes back to the seed; probe is passed on', () => {
  const { result, model } = apply({ 10024: 1, 10025: 1 }, emptyModel(DAY - 100));
  assert.deepEqual(model, seedModel(DAY));
  assert.equal(result.reset, true);
  assert.equal(levelAt(model, model.habits[0], DAY - 1), 2);
  assert.equal(apply({ 10024: 1, 10026: 2 }).result.probe, 2);
});
