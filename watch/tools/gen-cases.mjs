// Turns the shared streak cases into a C header for streaks_host.c:
//   node tools/gen-cases.mjs <out.h>
import { mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { dirname } from 'node:path';

const source = new URL('../../backend/tests/streak_cases.json', import.meta.url);
const { cases } = JSON.parse(readFileSync(source, 'utf8'));
const out = process.argv[2];

mkdirSync(dirname(out), { recursive: true });
writeFileSync(out, `// Made by tools/gen-cases.mjs from backend/tests/streak_cases.json.
#pragma once
#include <stdint.h>

typedef struct { int32_t day; int level; } CheckIn;
typedef struct {
  const char *name;
  int32_t today;
  int max_level;
  int check_in_count;
  CheckIn check_ins[${Math.max(1, ...cases.map((c) => c.checkIns.length))}];
  uint32_t streak;
  uint32_t longest;
} StreakCase;

#define STREAK_CASE_COUNT ${cases.length}
static const StreakCase STREAK_CASES[STREAK_CASE_COUNT] = {
${cases.map(row).join('\n')}
};
`);

function row(c) {
  const checkIns = c.checkIns.map((ci) => `{${day(ci.date)}, ${ci.level}}`).join(', ') || '{0, 0}';
  return `  {${JSON.stringify(c.name)}, ${day(c.today)}, ${c.maxLevel}, ${c.checkIns.length}, {${checkIns}}, ${c.streak}, ${c.longestStreak}},`;
}

function day(date) {
  return Date.parse(`${date}T00:00:00Z`) / 86400000;
}
