// The message keys' numbers (package.json) are shared with settings pages and watch apps already
// installed: append-only, a number never moves and is never used again.
const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const { messageKeys } = require('../package.json').pebble;
const { SEED } = require('../src/pkjs/settings');

const FIRST = 10100; // every number below it is retired: earlier builds used some of them
const PER_FIELD = 16; // numbers set aside for a field with one value per slot
const PER_SLOT = ['Name', 'Color', 'MaxLevel'];

test('the numbers stay where they are', () => {
  assert.deepEqual(messageKeys, {
    Name: 10100, Color: 10116, MaxLevel: 10132, Format: 10148, Header: 10149,
    BackupStep: 10151, BackupRun: 10152, BackupAt: 10153, BackupNext: 10154,
    BackupState: 10155, BackupResult: 10156, BackupData: 10157
  });
});

test('10150 is free: it is set aside for another setting', () => {
  assert.ok(!Object.values(messageKeys).includes(10150));
});

test('the watch and the settings page have the same slots, and they fit a field\'s numbers', () => {
  assert.equal(watchSlots(), SEED.length);
  assert.ok(watchSlots() <= PER_FIELD);
});

test('no key takes a retired number or one set aside for another field', () => {
  const taken = Object.entries(messageKeys).flatMap(([name, first]) =>
    Array.from({ length: PER_SLOT.includes(name) ? PER_FIELD : 1 }, (_, i) => first + i));
  assert.equal(new Set(taken).size, taken.length);
  assert.ok(Math.min(...taken) >= FIRST);
});

function watchSlots() {
  const header = fs.readFileSync(path.join(__dirname, '../src/c/store.h'), 'utf8');
  const line = header.match(/^#define SLOTS (\d+)$/m);
  assert.ok(line, 'no "#define SLOTS <number>" in src/c/store.h');
  return Number(line[1]);
}
