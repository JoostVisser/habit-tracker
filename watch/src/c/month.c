#include "month.h"

#include <stdio.h>
#include <string.h>

#include "streaks.h"

static bool can_move(const MonthView *view, const Habit *habit, int32_t today, int step);
static int32_t first_shown_day(const Habit *habit);
static int8_t index_of(const Month *month, int32_t first, int32_t day);
static void write_summary(Month *month, const Habit *habit, int32_t today);

MonthView month_view(int32_t today) {
  return (MonthView){.first = month_start(today), .edited = NO_DAY};
}

void month_edit(MonthView *view, int32_t today) {
  int32_t last = next_month_start(view->first) - 1;
  view->edited = last < today ? last : today;
}

bool month_move(MonthView *view, const Habit *habit, int32_t today, int step) {
  if (!can_move(view, habit, today, step)) return false;
  if (view->edited != NO_DAY) {
    view->edited += step;
    view->first = month_start(view->edited);
  } else {
    view->first = step < 0 ? month_start(view->first - 1) : next_month_start(view->first);
  }
  return true;
}

void month_limit(MonthView *view, int32_t today) {
  if (view->edited > today) view->edited = today;
  if (view->first > today) view->first = month_start(today);
}

void month_build(Month *month, const Habit *habit, const MonthView *view, int32_t today) {
  memset(month, 0, sizeof(*month));
  month->count = (int8_t)(next_month_start(view->first) - view->first);
  month->lead = (int8_t)weekday(view->first);
  month->today = index_of(month, view->first, today);
  month->edited = index_of(month, view->first, view->edited);
  int32_t first_shown = first_shown_day(habit);
  for (int i = 0; i < month->count; i++) {
    int32_t day = view->first + i;
    if (day > today) {
      month->levels[i] = DAY_AHEAD;
    } else if (day < first_shown) {
      month->levels[i] = DAY_BEFORE;
    } else {
      month->levels[i] = (int8_t)capped_level(habit_level(habit, day), habit->max_level);
    }
  }
  month->earlier = can_move(view, habit, today, -1);
  month->later = can_move(view, habit, today, 1);
  if (view->edited != NO_DAY) {
    format_day(view->edited, today, month->title);
    strcpy(month->summary, "Edit days");
  } else {
    format_month(view->first, today, month->title);
    write_summary(month, habit, today);
  }
}

// Any stored day can be edited, also one before the start day.
static bool can_move(const MonthView *view, const Habit *habit, int32_t today, int step) {
  if (view->edited != NO_DAY) {
    return step < 0 ? view->edited > habit_first_day(habit) : view->edited < today;
  }
  return step < 0 ? view->first > first_shown_day(habit) : next_month_start(view->first) <= today;
}

// Days before the window aren't stored any more, so they show like days before the start.
static int32_t first_shown_day(const Habit *habit) {
  int32_t stored = habit_first_day(habit);
  return habit->start > stored ? habit->start : stored;
}

static int8_t index_of(const Month *month, int32_t first, int32_t day) {
  return day >= first && day < first + month->count ? (int8_t)(day - first) : NO_DAY;
}

static void write_summary(Month *month, const Habit *habit, int32_t today) {
  if (month->today != NO_DAY) {
    Streaks streaks = habit_streaks(habit, today);
    snprintf(month->summary, SUMMARY_SIZE, "Streak %u, best %u", (unsigned)streaks.current,
             (unsigned)streaks.longest);
    return;
  }
  int done = 0, days = 0;
  for (int i = 0; i < month->count; i++) {
    if (month->levels[i] > 0) done++;
    if (month->levels[i] >= 0) days++;
  }
  if (days == 0) return;
  snprintf(month->summary, SUMMARY_SIZE, "%d of %d day%s", done, days, days == 1 ? "" : "s");
}
