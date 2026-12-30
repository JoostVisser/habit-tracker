// The one shape the list reads, built from the store and shaped like the backend's GET /overview, so
// an API version can fill it instead. That response doesn't say which days are before the habit's
// first one: an API version needs that from elsewhere. The letters and today's column are the watch's
// own, from its settings. Pure.
#pragma once
#include "days.h"
#include "store.h"

#define STREAK_TEXT_SIZE 16
// The days that a row can show: the last seven, today at ROW_TODAY, and the six after it, which the
// week that today is in can have.
#define ROW_DAYS (2 * WEEK_DAYS - 1)
#define ROW_TODAY (WEEK_DAYS - 1)

typedef struct {
  uint8_t id; // the slot
  char name[NAME_BYTES + 1];
  uint8_t max_level;
  const char *color; // hue name; "" when unknown
  uint8_t level;     // today's, capped
  // Capped, oldest first, ending today; DAY_BEFORE before the habit's first day, but never for today.
  int8_t levels[WEEK_DAYS];
  uint32_t streak;
} OverviewHabit;

typedef struct {
  char today[ISO_DATE_SIZE];
  uint8_t days;
  int8_t today_column;        // in the selected habit's strip, 0 to 6
  char letters[ROW_DAYS][2]; // each day's, as text
  bool unreadable; // a habit that isn't in `habits`: its record can't be read
  uint8_t count;
  OverviewHabit habits[SLOTS]; // in slot order, empty slots left out
} Overview;

void overview_build(Overview *overview, const Store *store, int32_t today);
// The level of a row's day k, or DAY_AHEAD after today.
int overview_level(const OverviewHabit *habit, int k);
// "1 day", "5 days"; empty for 0.
void format_streak(uint32_t streak, char out[STREAK_TEXT_SIZE]);
