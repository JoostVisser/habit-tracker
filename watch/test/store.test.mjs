import test from 'node:test';
import assert from 'node:assert/strict';
import * as store from '../src/embeddedjs/store.js';

const DAY = 20805;

function modelWith(anchor, levels = {}) {
  const model = store.emptyModel(anchor);
  const habit = (model.habits[0] = store.newHabit('Read', 6, 2));
  for (const [day, level] of Object.entries(levels)) assert.ok(store.setLevel(model, habit, Number(day), level));
  return { model, habit };
}

// Marks n days ending at `last` done the way the watch does: day by day, moving the window.
function live(n, last) {
  const { model, habit } = modelWith(last - n);
  for (let day = last - n + 1; day <= last; day++) {
    store.advance(model, day);
    store.setLevel(model, habit, day, 1);
  }
  return { model, habit };
}

test('a level is stored in the ring: day 20805 is slot 197', () => {
  const { model, habit } = modelWith(DAY, { [DAY]: 2 });
  assert.equal(store.levelAt(model, habit, DAY), 2);
  assert.equal(DAY % 368, 197);
  assert.equal(habit.days[197 >> 2], 2 << (2 * (197 & 3)));
  assert.equal(habit.days.filter((b) => b).length, 1);
});

test('400 done days: the streak outgrows the 365-day window', () => {
  const { model, habit } = live(400, DAY);
  assert.equal(habit.carry, 35);
  assert.equal(store.currentStreakOf(model, habit, DAY), 400);
  assert.equal(store.longestStreakOf(model, habit, DAY), 400);
});

test('400 done days before an open today: still 400', () => {
  const { model, habit } = live(400, DAY - 1);
  store.advance(model, DAY);
  assert.equal(store.levelAt(model, habit, DAY), 0);
  assert.equal(store.currentStreakOf(model, habit, DAY), 400);
});

test('a gap just before the window: 365, not more', () => {
  const { model, habit } = live(365, DAY);
  habit.longestBefore = 10;
  assert.equal(habit.carry, 0);
  assert.equal(store.currentStreakOf(model, habit, DAY), 365);
  assert.equal(store.longestStreakOf(model, habit, DAY), 365);
});

test('longestBefore wins over shorter runs in the window', () => {
  const { model, habit } = modelWith(DAY, { [DAY]: 1 });
  habit.longestBefore = 10;
  assert.equal(store.longestStreakOf(model, habit, DAY), 10);
});

test('advancing 20805 → 20808 clears the new days and folds 20441–20443 into carry', () => {
  const { model, habit } = modelWith(DAY, { 20441: 1, 20442: 2, 20443: 1, 20444: 1, [DAY]: 2 });
  assert.equal(store.advance(model, DAY + 3), true);
  assert.equal(model.anchor, DAY + 3);
  assert.equal(habit.carry, 3);
  assert.equal(habit.longestBefore, 3);
  for (const day of [20806, 20807, 20808]) assert.equal(store.levelAt(model, habit, day), 0);
  assert.equal(store.levelAt(model, habit, DAY), 2);
  assert.equal(store.levelAt(model, habit, 20443), 0); // left the window
});

test('a jump of exactly 365 days folds all; more than 365 days resets carry', () => {
  const full = live(365, DAY);
  store.advance(full.model, DAY + 365);
  assert.equal(full.habit.carry, 365);
  const jump = live(365, DAY);
  store.advance(jump.model, DAY + 366);
  assert.equal(jump.habit.carry, 0);
  assert.equal(jump.habit.longestBefore, 365);
  assert.ok(jump.habit.days.every((b) => b === 0));
});

test('the clock going back keeps the anchor; days in the window can still be written', () => {
  const { model, habit } = modelWith(DAY, { [DAY - 2]: 1, [DAY - 1]: 1, [DAY]: 1 });
  assert.equal(store.advance(model, DAY - 2), false);
  assert.equal(model.anchor, DAY);
  assert.equal(store.currentStreakOf(model, habit, DAY - 2), 1);
  assert.equal(store.setLevel(model, habit, DAY - 364, 1), true);
  assert.equal(store.setLevel(model, habit, DAY - 365, 1), false);
});

test('meta bytes', () => {
  const { model } = modelWith(DAY);
  model.font = 2;
  model.habits[5] = store.newHabit('Water', 2, 1);
  assert.deepEqual([...store.encodeMeta(model)], [1, 2, DAY & 255, DAY >> 8, 0b100001, 0, 0, 0]);
  assert.deepEqual(store.decodeMeta(store.encodeMeta(model)), { font: 2, anchor: DAY, mask: 0b100001 });
  assert.equal(store.decodeMeta(undefined), null);
  assert.equal(store.decodeMeta(new Uint8Array(8)), null);
});

test('habit bytes, with a multi-byte name', () => {
  const habit = store.newHabit('Crème €🏃', 6, 2);
  habit.carry = 0x0123;
  habit.longestBefore = 0x0456;
  const bytes = store.encodeHabit(habit);
  const name = [...new TextEncoder().encode('Crème €🏃')];
  assert.deepEqual([...bytes], [6, 2, 0x23, 0x01, 0x56, 0x04, name.length, ...name]);
  assert.deepEqual(store.decodeHabit(bytes, habit.days), habit);
});

test('a damaged habit record reads as null, damaged days as none', () => {
  const habit = store.newHabit('Read', 6, 2);
  assert.deepEqual(store.decodeHabit(store.encodeHabit(habit), undefined), habit);
  assert.deepEqual(store.decodeHabit(store.encodeHabit(habit), new Uint8Array(3)), habit);
  assert.equal(store.decodeHabit(store.encodeHabit(habit).subarray(0, 9), habit.days), null);
  assert.equal(store.decodeHabit(undefined, habit.days), null);
});

test('names are cut at a character boundary', () => {
  assert.equal(store.cutToBytes('abc', 48), 'abc');
  assert.equal(store.cutToBytes('é'.repeat(30), 47), 'é'.repeat(23));
  assert.equal(store.cutToBytes('🏃🏃', 7), '🏃');
});
