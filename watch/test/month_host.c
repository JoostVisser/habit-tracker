#include "check.h"
#include "month.h"

#define TODAY 20805 // Friday 2026-12-18

static Month built(const Habit *habit, const MonthView *view, int32_t today) {
  Month month;
  month_build(&month, habit, view, today);
  return month;
}

// The first sample habit: added 12 December, levels 2 1 2 2 0 2 1 up to today.
static Habit read_habit(void) {
  static Store store;
  store_seed(&store, TODAY);
  return store.habits[0];
}

static Habit habit_done_daily(int days) {
  Habit habit = {.max_level = 1, .anchor = TODAY - days + 1, .start = TODAY - days + 1};
  for (int32_t day = habit.start; day <= TODAY; day++) habit_set_level(&habit, day, 1);
  return habit;
}

static void check_weeks(int year, int month, int count, int lead, int weeks) {
  int32_t first = day_number(year, month, 1);
  Habit habit = {.max_level = 1, .anchor = first, .start = first};
  MonthView view = month_view(first);
  Month m = built(&habit, &view, first);
  CHECK_INT(m.count, count);
  CHECK_INT(m.lead, lead);
  CHECK_INT((m.lead + m.count + 6) / 7, weeks);
}

static void check_this_month(void) {
  Habit habit = read_habit();
  MonthView view = month_view(TODAY);
  Month m = built(&habit, &view, TODAY);
  CHECK_STR(m.title, "December");
  CHECK_STR(m.summary, "Streak 2, best 4");
  CHECK_INT(m.levels[10], DAY_BEFORE);
  CHECK_INT(m.levels[11], 2);
  CHECK_INT(m.levels[17], 1);
  CHECK_INT(m.levels[18], DAY_AHEAD);
  CHECK_INT(m.levels[30], DAY_AHEAD);
  CHECK_INT(m.today, 17);
  CHECK(!m.earlier && !m.later);
  CHECK(!month_move(&view, &habit, TODAY, -1));
  CHECK(!month_move(&view, &habit, TODAY, 1));
  CHECK_INT(view.first, day_number(2026, 12, 1));
}

// Back to the first day that is stored, however old the habit is.
static void check_oldest_month(void) {
  Habit habit = habit_done_daily(400);
  MonthView view = month_view(TODAY);
  for (int i = 0; i < 12; i++) CHECK(month_move(&view, &habit, TODAY, -1));
  Month m = built(&habit, &view, TODAY);
  CHECK_STR(m.title, "December 2025");
  CHECK_STR(m.summary, "13 of 13 days");
  CHECK_INT(m.levels[17], DAY_BEFORE);
  CHECK_INT(m.levels[18], 1);
  CHECK_INT(m.today, NO_DAY);
  CHECK(!m.earlier && m.later);
  CHECK(!month_move(&view, &habit, TODAY, -1));
  CHECK_INT(view.first, day_number(2025, 12, 1));

  CHECK(month_move(&view, &habit, TODAY, 1));
  m = built(&habit, &view, TODAY);
  CHECK_STR(m.title, "January");
  CHECK_STR(m.summary, "31 of 31 days");
  CHECK(m.earlier && m.later);
}

// Up stops at the month that holds the start day, also when that is its first or its last day.
static void check_start_month(void) {
  Habit habit = {.max_level = 1, .anchor = TODAY, .start = day_number(2026, 11, 30)};
  MonthView view = month_view(TODAY);
  CHECK(built(&habit, &view, TODAY).earlier);
  CHECK(month_move(&view, &habit, TODAY, -1));
  CHECK(!month_move(&view, &habit, TODAY, -1));
  habit.start = day_number(2026, 12, 1);
  view = month_view(TODAY);
  CHECK(!month_move(&view, &habit, TODAY, -1));
}

static void check_counts(void) {
  int32_t last = day_number(2026, 11, 30);
  Habit habit = {.max_level = 2, .anchor = last - 3, .start = last - 3};
  habit_set_level(&habit, last - 3, 2);
  habit_set_level(&habit, last - 2, 1);
  MonthView view = month_view(last);
  Month m = built(&habit, &view, TODAY);
  CHECK_STR(m.summary, "2 of 4 days");
  CHECK_INT(m.levels[26], 2);
  CHECK_INT(m.levels[27], 1);
  CHECK_INT(m.levels[28], 0);

  // One step now: an earlier 2 is full.
  habit.max_level = 1;
  CHECK_INT(built(&habit, &view, TODAY).levels[26], 1);

  Habit single = {.max_level = 1, .anchor = last, .start = last};
  CHECK_STR(built(&single, &view, TODAY).summary, "0 of 1 day");
}

static void check_day_changes(void) {
  Habit habit = habit_done_daily(18);
  MonthView view = month_view(TODAY);
  int32_t new_year = day_number(2027, 1, 1);
  month_limit(&view, new_year);
  Month m = built(&habit, &view, new_year);
  CHECK_STR(m.title, "December 2026");
  CHECK_STR(m.summary, "18 of 31 days");
  CHECK_INT(m.today, NO_DAY);
  CHECK(!m.earlier && m.later);

  // The clock set back.
  view = month_view(new_year);
  month_limit(&view, TODAY);
  CHECK_INT(view.first, day_number(2026, 12, 1));
  CHECK_STR(built(&habit, &view, TODAY).title, "December");
}

// Its last level was set while the clock was far ahead: today lies before the days it stores.
static void check_window_ahead(void) {
  Habit habit = {.max_level = 1, .anchor = TODAY + 800, .start = TODAY - 40};
  MonthView view = month_view(TODAY);
  Month m = built(&habit, &view, TODAY);
  CHECK_INT(m.levels[0], DAY_BEFORE);
  CHECK_INT(m.levels[17], DAY_BEFORE);
  CHECK_INT(m.levels[18], DAY_AHEAD);
  CHECK(!m.earlier && !m.later);
  CHECK(!month_move(&view, &habit, TODAY, -1));
}

int main(void) {
  check_weeks(2026, 12, 31, 1, 5);
  check_weeks(2026, 11, 30, 6, 6);
  check_weeks(2027, 2, 28, 0, 4);
  check_weeks(2028, 2, 29, 1, 5);
  check_this_month();
  check_oldest_month();
  check_start_month();
  check_counts();
  check_day_changes();
  check_window_ahead();
  return checks_done("month");
}
