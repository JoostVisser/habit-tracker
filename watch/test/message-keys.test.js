// The message keys' numbers (package.json) are shared with settings pages and watch apps already
// installed: append-only, a number never moves and is never used again.
const test = require('node:test');
const assert = require('node:assert/strict');
const { messageKeys } = require('../package.json').pebble;

const NUMBERS = { // how many each key takes: one per slot, slots 0-7 and then 8 and 9
  Name: 8, Color: 8, MaxLevel: 8, NameMore: 2, ColorMore: 2, MaxLevelMore: 2, Format: 1, Header: 1
};
const RETIRED = [10025, 10026]; // test hooks of an earlier build

test('the numbers stay where they are', () => {
  assert.deepEqual(messageKeys, {
    Name: 10000, Color: 10008, MaxLevel: 10016, Format: 10024,
    NameMore: 10027, ColorMore: 10029, MaxLevelMore: 10031, Header: 10033
  });
});

test('no key shares a number or takes a retired one', () => {
  const taken = Object.entries(messageKeys).flatMap(([name, first]) =>
    Array.from({ length: NUMBERS[name] }, (_, i) => first + i));
  assert.equal(new Set([...taken, ...RETIRED]).size, taken.length + RETIRED.length);
});
