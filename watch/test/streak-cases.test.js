// test/fixtures/streak_cases.json is the watch's own copy of the backend's streak cases, which
// define the rule for both. This test catches the two drifting apart, and fails too when the
// backend's file is gone or renamed. It is the one place where watch/ looks outside its folder:
// when the app moves to its own repository, we decide: either compare the copy with the backend's
// file from there, or let the watch app have its own streak rule.
const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');

const COPY = path.join(__dirname, 'fixtures/streak_cases.json');
const ORIGINAL = path.join(__dirname, '../../backend/tests/streak_cases.json');

test('the copy of the streak cases equals the backend\'s', () => {
  assert.deepEqual(read(COPY), read(ORIGINAL));
});

function read(file) {
  return JSON.parse(fs.readFileSync(file, 'utf8'));
}
