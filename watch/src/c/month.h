// One habit's month: how far back its months go, and what the month view shows of one. Pure.
#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "days.h"
#include "store.h"

#define MONTH_DAYS_MAX 31
#define NO_DAY (-1)     // day numbers and places are never negative
#define SUMMARY_SIZE 36 // "Streak 4294967295, best 4294967295" and its terminator

// A day of the month without a level.
#define DAY_AHEAD (-1)  // after today: stays empty
#define DAY_BEFORE (-2) // before the habit's first day: a speck

typedef struct {
  int32_t first; // the first day of the month on screen
} MonthView;

typedef struct {
  int8_t count;                  // its days
  int8_t lead;                   // empty places before the first one; a week starts on Monday
  int8_t today;                  // today's index in `levels`, or NO_DAY
  int8_t levels[MONTH_DAYS_MAX]; // capped, or DAY_AHEAD or DAY_BEFORE
  bool earlier;                  // Up has somewhere to go
  bool later;                    // and so has Down
  char title[MONTH_TEXT_SIZE];
  char summary[SUMMARY_SIZE]; // the line below the days; "" for none
} Month;

// Today's month.
MonthView month_view(int32_t today);
// One month earlier (-1) or later (1). False, changing nothing, when there is none.
bool month_move(MonthView *view, const Habit *habit, int32_t today, int step);
// After a new day: a month after today, left by a clock set back, becomes today's.
void month_limit(MonthView *view, int32_t today);
void month_build(Month *month, const Habit *habit, const MonthView *view, int32_t today);
