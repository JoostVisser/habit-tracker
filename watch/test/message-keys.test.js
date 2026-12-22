// The message keys' numbers (package.json) are shared with settings pages and watch apps already
// installed: append-only, a number never moves and is never used again.
const test = require('node:test');
const assert = require('node:assert/strict');
const { messageKeys } = require('../package.json').pebble;

const SLOTS = 8;
const PER_SLOT = ['Name', 'Color', 'MaxLevel'];
const RETIRED = [10025, 10026]; // test hooks of an earlier build

test('the numbers stay where they are', () => {
  assert.deepEqual(messageKeys, { Name: 10000, Color: 10008, MaxLevel: 10016, Format: 10024 });
});

test('no key shares a number or takes a retired one', () => {
  const taken = Object.entries(messageKeys).flatMap(([name, first]) =>
    Array.from({ length: PER_SLOT.includes(name) ? SLOTS : 1 }, (_, i) => first + i));
  assert.equal(new Set([...taken, ...RETIRED]).size, taken.length + RETIRED.length);
});
