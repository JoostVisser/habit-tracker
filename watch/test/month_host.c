#include "check.h"
#include "month.h"
#include "streaks.h"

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

static void check_edited(const Habit *habit, const MonthView *view, int32_t day,
                         const char *title) {
  Month m = built(habit, view, TODAY);
  CHECK_INT(view->edited, day);
  CHECK_INT(view->first + m.edited, day);
  CHECK_STR(m.title, title);
  CHECK_STR(m.summary, "Edit days");
}

static void check_editing_days(void) {
  Habit habit = habit_done_daily(400);
  MonthView view = month_view(TODAY);
  CHECK_INT(built(&habit, &view, TODAY).edited, NO_DAY);
  month_edit(&view, TODAY);
  check_edited(&habit, &view, TODAY, "Today, 18 Dec");
  Month m = built(&habit, &view, TODAY);
  CHECK(m.earlier && !m.later);
  CHECK(!month_move(&view, &habit, TODAY, 1));
  CHECK(month_move(&view, &habit, TODAY, -1));
  check_edited(&habit, &view, TODAY - 1, "Yesterday, 17 Dec");
  CHECK(built(&habit, &view, TODAY).later);
  CHECK(month_move(&view, &habit, TODAY, -1));
  check_edited(&habit, &view, TODAY - 2, "Wed 16 Dec");

  // From one month into the other, and back.
  view.edited = day_number(2026, 12, 1);
  CHECK(month_move(&view, &habit, TODAY, -1));
  check_edited(&habit, &view, day_number(2026, 11, 30), "Mon 30 Nov");
  CHECK_INT(view.first, day_number(2026, 11, 1));
  CHECK(month_move(&view, &habit, TODAY, 1));
  check_edited(&habit, &view, day_number(2026, 12, 1), "Tue 1 Dec");
  CHECK_INT(view.first, day_number(2026, 12, 1));
}

// In an earlier month editing starts on its last day; the oldest stored day ends it.
static void check_editing_earlier_month(void) {
  Habit habit = habit_done_daily(400);
  MonthView view = month_view(TODAY);
  month_move(&view, &habit, TODAY, -1);
  month_edit(&view, TODAY);
  check_edited(&habit, &view, day_number(2026, 11, 30), "Mon 30 Nov");

  int32_t oldest = day_number(2025, 12, 19);
  while (view.edited > oldest) {
    if (!month_move(&view, &habit, TODAY, -1)) break;
  }
  check_edited(&habit, &view, oldest, "Fri 19 Dec");
  Month m = built(&habit, &view, TODAY);
  CHECK(!m.earlier && m.later);
  CHECK(!month_move(&view, &habit, TODAY, -1));
}

static void check_streaks(const Habit *habit, uint32_t current, uint32_t longest) {
  Streaks streaks = habit_streaks(habit, TODAY);
  CHECK_INT(streaks.current, current);
  CHECK_INT(streaks.longest, longest);
}

static void check_edited_streaks(void) {
  Habit habit = read_habit();
  MonthView view = month_view(TODAY);
  CHECK(habit_cycle_level(&habit, TODAY - 2)); // 0 to 1: joins the runs beside it
  CHECK_STR(built(&habit, &view, TODAY).summary, "Streak 7, best 7");

  habit = read_habit();
  CHECK(habit_cycle_level(&habit, TODAY - 1)); // 2 to 0
  CHECK_STR(built(&habit, &view, TODAY).summary, "Streak 1, best 4");

  // The oldest stored day joins the window to the days before it, which only `carry` still counts.
  habit = habit_done_daily(400);
  int32_t oldest = habit_first_day(&habit);
  CHECK(habit_cycle_level(&habit, oldest));
  check_streaks(&habit, 364, 364);
  CHECK_INT(habit.carry, 35);
  CHECK(habit_cycle_level(&habit, oldest));
  check_streaks(&habit, 400, 400);
  CHECK(!habit_cycle_level(&habit, oldest - 1));
  check_streaks(&habit, 400, 400);
}

static void check_editing_before_start(void) {
  Habit habit = read_habit();
  MonthView view = month_view(TODAY);
  int32_t day = TODAY - 8; // 10 December, two days before the start
  CHECK(habit_cycle_level(&habit, day));
  CHECK_INT(habit.start, day);
  Month m = built(&habit, &view, TODAY);
  CHECK_INT(m.levels[8], DAY_BEFORE);
  CHECK_INT(m.levels[9], 1);
  CHECK_INT(m.levels[10], 0);

  habit_cycle_level(&habit, day);
  CHECK(habit_cycle_level(&habit, day));
  CHECK_INT(habit_level(&habit, day), 0);
  CHECK_INT(habit.start, day);
  CHECK_INT(built(&habit, &view, TODAY).levels[9], 0);
}

// The window moves to the edited day, not to today.
static void check_editing_after_anchor(void) {
  Habit habit = {.max_level = 2, .anchor = TODAY - 10, .start = TODAY - 10};
  CHECK(habit_cycle_level(&habit, TODAY - 1));
  CHECK_INT(habit.anchor, TODAY - 1);
  CHECK_INT(habit.start, TODAY - 10);
  MonthView view = month_view(TODAY);
  Month m = built(&habit, &view, TODAY);
  CHECK_INT(m.levels[16], 1);
  CHECK_INT(m.levels[17], 0);
}

// November, before the start day, can only be reached by editing.
static void check_month_before_start(void) {
  Habit habit = read_habit();
  MonthView view = month_view(TODAY);
  month_edit(&view, TODAY);
  for (int i = 0; i < 18; i++) month_move(&view, &habit, TODAY, -1);
  check_edited(&habit, &view, day_number(2026, 11, 30), "Mon 30 Nov");
  view.edited = NO_DAY;
  Month m = built(&habit, &view, TODAY);
  CHECK_STR(m.title, "November");
  CHECK_STR(m.summary, "");
  CHECK(!m.earlier && m.later);
}

static void check_day_changes_while_editing(void) {
  Habit habit = habit_done_daily(18);
  int32_t new_year = day_number(2027, 1, 1);
  MonthView view = month_view(new_year);
  month_edit(&view, new_year);
  month_limit(&view, TODAY); // the clock set back
  check_edited(&habit, &view, TODAY, "Today, 18 Dec");

  month_limit(&view, TODAY + 1); // 04:00
  CHECK_INT(view.edited, TODAY);
  CHECK_STR(built(&habit, &view, TODAY + 1).title, "Yesterday, 18 Dec");
}

static void check_editing_with_window_ahead(void) {
  Habit habit = {.max_level = 1, .anchor = TODAY + 800, .start = TODAY - 40};
  MonthView view = month_view(TODAY);
  month_edit(&view, TODAY);
  check_edited(&habit, &view, TODAY, "Today, 18 Dec");
  CHECK(!month_move(&view, &habit, TODAY, -1));
  CHECK(!habit_cycle_level(&habit, TODAY));
  CHECK_INT(built(&habit, &view, TODAY).levels[17], DAY_BEFORE);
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
  check_editing_days();
  check_editing_earlier_month();
  check_edited_streaks();
  check_editing_before_start();
  check_editing_after_anchor();
  check_month_before_start();
  check_day_changes_while_editing();
  check_editing_with_window_ahead();
  return checks_done("month");
}
