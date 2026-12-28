// Turns the fixtures that C tests share with others into headers, streak_cases.h for streaks_host.c
// and backup_records.h for backup_host.c:
//   node tools/gen-cases.mjs <folder>
import { mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';

const { cases } = fixture('streak_cases.json');
const backup = fixture('backup-records.json');
const folder = process.argv[2];

mkdirSync(folder, { recursive: true });
writeFileSync(join(folder, 'streak_cases.h'), `// Made by tools/gen-cases.mjs from test/fixtures/streak_cases.json.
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
writeFileSync(join(folder, 'backup_records.h'), `// Made by tools/gen-cases.mjs from test/fixtures/backup-records.json.
#pragma once
#include <stdint.h>

typedef struct { int32_t day; int level; } StoredDay;
typedef struct {
  int slot;
  const char *name;
  const char *color;
  int max_level;
  int32_t anchor;
  int32_t start;
  int carry;
  int longest_before;
  int day_count;
  StoredDay days[${Math.max(...backup.habits.map((h) => Object.keys(h.days).length))}];
  int size;
  uint8_t record[${Math.max(...backup.habits.map((h) => h.record.length / 2))}];
} StoredHabit;

#define STORED_TODAY ${day(backup.today)}
#define STORED_HABIT_COUNT ${backup.habits.length}
static const StoredHabit STORED_HABITS[STORED_HABIT_COUNT] = {
${backup.habits.map(storedHabit).join('\n')}
};
#define STORED_BLOCK_KEY ${20000 + 1000 * backup.block.slot + backup.block.number}
static const uint8_t STORED_BLOCK_DAYS[] = ${bytes(backup.block.record)};
static const uint8_t HEAD_ANSWER[] = ${bytes(backup.headAnswer)};
static const uint8_t RECORDS_ANSWER[] = ${bytes(backup.recordsAnswer)};
`);

function fixture(name) {
  return JSON.parse(readFileSync(new URL(`../test/fixtures/${name}`, import.meta.url), 'utf8'));
}

function row(c) {
  const checkIns = c.checkIns.map((ci) => `{${day(ci.date)}, ${ci.level}}`).join(', ') || '{0, 0}';
  return `  {${JSON.stringify(c.name)}, ${day(c.today)}, ${c.maxLevel}, ${c.checkIns.length}, {${checkIns}}, ${c.streak}, ${c.longestStreak}},`;
}

function storedHabit(h) {
  const days = Object.entries(h.days).map(([date, level]) => `{${day(date)}, ${level}}`);
  return `  {${h.slot}, ${JSON.stringify(h.name)}, ${JSON.stringify(h.color)}, ${h.maxLevel}, ${day(h.anchor)}, ${day(h.start)}, ${h.carry}, ${h.longestBefore}, ${days.length}, {${days.join(', ')}}, ${h.record.length / 2}, ${bytes(h.record)}},`;
}

function bytes(hex) {
  return `{${hex.match(/../g).map((byte) => `0x${byte}`).join(', ')}}`;
}

function day(date) {
  return Date.parse(`${date}T00:00:00Z`) / 86400000;
}
