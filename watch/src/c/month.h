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

typedef struct {
  int32_t first;  // the first day of the month on screen
  int32_t edited; // a day of that month, or NO_DAY while nothing is edited
} MonthView;

typedef struct {
  int8_t count;                  // its days
  int8_t lead;                   // empty places before the first one, in a week from the chosen day
  char letters[WEEK_DAYS][2];    // each column's weekday, as text
  int8_t today;                  // today's index in `levels`, or NO_DAY
  int8_t edited;                 // the edited day's
  int8_t levels[MONTH_DAYS_MAX]; // capped, or DAY_AHEAD or DAY_BEFORE
  bool earlier;                  // Up has somewhere to go
  bool later;                    // and so has Down
  char title[DAY_TEXT_SIZE]; // the month, or the edited day
  char summary[SUMMARY_SIZE]; // the line below the days
} Month;

// Today's month, with nothing edited.
MonthView month_view(int32_t today);
// Starts editing, on today or on an earlier month's last day. False, changing nothing, when that
// day is before the window, where nothing can be edited.
bool month_edit(MonthView *view, const Habit *habit, int32_t today);
// The same on `day` of this month. One that Up or Down can't reach gives the nearest they can: today,
// or the oldest one. False as above.
bool month_edit_at(MonthView *view, const Habit *habit, int32_t today, int32_t day);
// One month earlier (-1) or later (1); while editing one day, which can lead to another month.
// False, changing nothing, when there is none. Both stop a year before today, or at the habit's
// first day when that is older; the edited day never goes past the window's first day.
bool month_move(MonthView *view, const Habit *habit, int32_t today, int step);
// After a new day or the end of editing: an edited day after today or before the window becomes
// today. While nothing is edited, a month after today's becomes today's, and one from before where
// `month_move` stops becomes the earliest it reaches (today's at the latest). The rest stays.
void month_limit(MonthView *view, const Habit *habit, int32_t today);
// Days before the window come from the archive of `slot`: it is read once or twice for a month with
// such days, and otherwise not at all.
void month_build(Month *month, const Habit *habit, const MonthView *view, int32_t today,
                 int week_start, int slot, ArchiveReader *read);
