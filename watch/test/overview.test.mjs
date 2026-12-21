import test from 'node:test';
import assert from 'node:assert/strict';
import { seedModel } from '../src/embeddedjs/settings.js';
import { setLevel } from '../src/embeddedjs/store.js';
import { buildOverview, streakText, nextLevel } from '../src/embeddedjs/overview.js';

const DAY = 20805;

test('the overview of the seed', () => {
  const { today, days, habits } = buildOverview(seedModel(DAY), DAY);
  assert.equal(today, '2026-12-18');
  assert.equal(days, 7);
  assert.deepEqual(habits[0], { id: 0, name: 'Read', maxLevel: 2, color: 'purple', level: 1, levels: [2, 1, 2, 2, 0, 2, 1], streak: 2 });
  assert.deepEqual(habits.map((h) => [h.name, h.streak]), [
    ['Read', 2], ['Meditate', 3], ['Stretch', 5], ['Journal', 2], ['No social media', 5], ['Water', 3]
  ]);
});

test('empty slots are left out; an unknown colour is named so', () => {
  const model = seedModel(DAY);
  model.habits[1] = null;
  model.habits[2].color = 255;
  const { habits } = buildOverview(model, DAY);
  assert.deepEqual(habits.map((h) => h.id), [0, 2, 3, 4, 5]);
  assert.equal(habits[1].color, 'unknown');
});

test('Select cycles the level', () => {
  assert.deepEqual([0, 1, 2].map((l) => nextLevel(l, 2)), [1, 2, 0]);
  assert.deepEqual([0, 1].map((l) => nextLevel(l, 1)), [1, 0]);
});

test('a stored 2 under max 1 reads 1, and Select makes it 0', () => {
  const model = seedModel(DAY);
  setLevel(model, model.habits[0], DAY, 2);
  model.habits[0].maxLevel = 1;
  const { level } = buildOverview(model, DAY).habits[0];
  assert.equal(level, 1);
  assert.equal(nextLevel(level, 1), 0);
});

test('streak text', () => {
  assert.deepEqual([0, 1, 5, 400].map(streakText), ['', '1 day', '5 days', '400 days']);
});
