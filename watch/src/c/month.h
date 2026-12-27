// One habit's month: how far back its months and days go, the day being edited, and what the month
// view shows. Pure.
#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "archive.h"
#include "days.h"
#include "store.h"

#define MONTH_DAYS_MAX 31
#define NO_DAY (-1)     // day numbers and places are never negative
#define SUMMARY_SIZE 36 // "Streak 4294967295, best 4294967295" and its terminator

// A day of the month without a level: a speck.
#define DAY_AHEAD (-1)  // after today
#define DAY_BEFORE (-2) // before the habit's first day, or it can't be read

typedef struct {
  int32_t first;  // the first day of the month on screen
  int32_t edited; // a day of that month, or NO_DAY while nothing is edited
} MonthView;

typedef struct {
  int8_t count;                  // its days
  int8_t lead;                   // empty places before the first one; a week starts on Monday
  int8_t today;                  // today's index in `levels`, or NO_DAY
  int8_t edited;                 // the edited day's
  int8_t levels[MONTH_DAYS_MAX]; // capped, or DAY_AHEAD or DAY_BEFORE
  bool earlier;                  // Up has somewhere to go
  bool later;                    // and so has Down
  char title[DAY_TEXT_SIZE]; // the month, or the edited day
  char summary[SUMMARY_SIZE]; // the line below the days; "" for none
} Month;

// Today's month, with nothing edited.
MonthView month_view(int32_t today);
// Starts editing, on today or on an earlier month's last day. False, changing nothing, when that
// day is before the window, where nothing can be edited.
bool month_edit(MonthView *view, const Habit *habit, int32_t today);
// One month earlier (-1) or later (1); while editing one day, which can lead to another month.
// False, changing nothing, when there is none: nothing is before the habit's first day, and no day
// before the window can be edited.
bool month_move(MonthView *view, const Habit *habit, int32_t today, int step);
// After a new day: an edited day after today or before the habit's first day becomes today, and a
// month after today's or wholly before the first day becomes today's. The rest stays.
void month_limit(MonthView *view, const Habit *habit, int32_t today);
// Days before the window come from the archive of `slot`: it is read once or twice for a month with
// such days, and otherwise not at all.
void month_build(Month *month, const Habit *habit, const MonthView *view, int32_t today, int slot,
                 ArchiveReader *read);
