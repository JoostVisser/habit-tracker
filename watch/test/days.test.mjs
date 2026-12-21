import test from 'node:test';
import assert from 'node:assert/strict';
import { dayNumber, habitDay, isoDate, dateLabel, dayLetter } from '../src/embeddedjs/days.js';

test('day numbers', () => {
  assert.equal(dayNumber(1970, 1, 1), 0);
  assert.equal(dayNumber(2026, 12, 18), 20805);
  assert.equal(dayNumber(2028, 2, 29), 21243);
});

test('the habit day starts at 04:00 local time', () => {
  assert.equal(isoDate(habitDay(2026, 12, 19, 3)), '2026-12-18'); // 03:59
  assert.equal(isoDate(habitDay(2026, 12, 19, 4)), '2026-12-19'); // 04:00
  assert.equal(isoDate(habitDay(2027, 1, 1, 3)), '2026-12-31');
});

test('isoDate inverts dayNumber over eight years, leap days included', () => {
  for (let day = 20454; day < 20454 + 8 * 366; day++) {
    assert.equal(isoDate(day), new Date(day * 86400000).toISOString().slice(0, 10));
  }
});

test('labels', () => {
  assert.equal(dateLabel(20805), 'FRI 18 DEC');
  assert.equal(dateLabel(20819), 'FRI 1 JAN');
  assert.equal([0, 1, 2, 3, 4, 5, 6].map((i) => dayLetter(20805 + i)).join(''), 'FSSMTWT');
});
