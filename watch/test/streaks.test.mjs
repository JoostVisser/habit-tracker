import test from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { currentStreak, longestStreak } from '../src/embeddedjs/streaks.js';

const { cases } = JSON.parse(readFileSync(new URL('../../backend/tests/streak_cases.json', import.meta.url)));

test('there are 20 shared cases', () => assert.equal(cases.length, 20));

for (const c of cases) {
  test(`shared case: ${c.name}`, () => {
    const { levels, first, today } = dense(c);
    const levelAt = (day) => levels[day - first];
    assert.equal(currentStreak(levelAt, first, today, 0), c.streak);
    assert.equal(longestStreak(levelAt, first, today, 0, 0), c.longestStreak);
  });
}

// The check-ins as capped levels from the earliest date to today; later dates are dropped.
function dense({ today: todayIso, maxLevel, checkIns }) {
  const today = day(todayIso);
  const past = checkIns.map((c) => ({ day: day(c.date), level: c.level })).filter((c) => c.day <= today);
  const first = Math.min(today, ...past.map((c) => c.day));
  const levels = new Array(today - first + 1).fill(0);
  for (const c of past) levels[c.day - first] = Math.min(c.level, maxLevel);
  return { levels, first, today };
}

function day(iso) {
  return Date.parse(`${iso}T00:00:00Z`) / 86400000;
}
