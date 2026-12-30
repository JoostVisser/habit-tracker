#include "check.h"
#include "month.h"
#include "streaks.h"
#include "sample_habits.h"

#define TODAY 20805 // Friday 2026-12-18
#define ADDED 20814 // Sunday 2026-12-27
#define DECEMBER 20788

#define SLOT 3
#define BLOCKS (LAST_BLOCK + 1)

// The archive of slot SLOT, and how it is read.
static struct {
  bool has;
  uint8_t days[DAYS_BYTES];
} s_blocks[BLOCKS];
static int32_t s_failing_block = -1;
static ArchiveRead s_failure; // what its read gives
static int s_reads;

static ArchiveRead read_block(int slot, int32_t block, uint8_t days[DAYS_BYTES]) {
  CHECK_INT(slot, SLOT);
  s_reads++;
  memset(days, 0, DAYS_BYTES);
  if (block == s_failing_block) return s_failure;
  if (!s_blocks[block].has) return ARCHIVE_NONE;
  memcpy(days, s_blocks[block].days, DAYS_BYTES);
  return ARCHIVE_FOUND;
}

static Habit habit_done_from(int32_t first, int32_t last);
static void set_levels(Habit *habit, int32_t first, int32_t last, int level);

static Month built(const Habit *habit, const MonthView *view, int32_t today) {
  Month month;
  month_build(&month, habit, view, today, WEEK_FROM_MONDAY, SLOT, read_block);
  return month;
}

// The first sample habit: added 12 December, levels 2 1 2 2 0 2 1 up to today.
static Habit read_habit(void) {
  static Store store;
  sample_store(&store, TODAY);
  return store.habits[0];
}

static Habit added_habit(void) {
  return (Habit){.max_level = 2, .anchor = ADDED, .start = ADDED};
}

static Habit habit_done_daily(int days) {
  return habit_done_from(TODAY - days + 1, TODAY);
}

// With its archive, which no other habit has then.
static Habit habit_done_from(int32_t first, int32_t last) {
  Habit habit = {.max_level = 1, .anchor = first, .start = first};
  memset(s_blocks, 0, sizeof(s_blocks));
  set_levels(&habit, first, last, 1);
  return habit;
}

static void set_levels(Habit *habit, int32_t first, int32_t last, int level) {
  for (int32_t day = first; day <= last; day++) {
    Habit stored = *habit;
    habit_set_level(habit, day, level);
    DaySpan span = leaving_days(&stored, habit);
    for (int32_t block = 0; block < BLOCKS; block++) {
      if (archive_days(s_blocks[block].days, block, &stored, span)) s_blocks[block].has = true;
    }
  }
}

static void check_weeks(int year, int month, int count, int week_start, int lead, int weeks) {
  int32_t first = day_number(year, month, 1);
  Habit habit = {.max_level = 1, .anchor = first, .start = first};
  MonthView view = month_view(first);
  Month m;
  month_build(&m, &habit, &view, first, week_start, SLOT, read_block);
  CHECK_INT(m.count, count);
  // Each column has the letter of the days under it.
  for (int k = 0; k < WEEK_DAYS; k++) {
    const char expected[] = {weekday_letter(first - lead + k), '\0'};
    CHECK_STR(m.letters[k], expected);
  }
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
  CHECK(m.earlier && !m.later);
  CHECK(!month_move(&view, &habit, TODAY, 1));
  CHECK_INT(view.first, day_number(2026, 12, 1));
}

// Back to the month with the start day, also when that is before the window.
static void check_oldest_month(void) {
  Habit habit = habit_done_daily(400);
  MonthView view = month_view(TODAY);
  for (int i = 0; i < 12; i++) CHECK(month_move(&view, &habit, TODAY, -1));
  Month m = built(&habit, &view, TODAY);
  CHECK_STR(m.title, "December 2025");
  CHECK_STR(m.summary, "31 of 31 days");
  CHECK_INT(m.levels[0], 1);
  CHECK_INT(m.levels[17], 1);
  CHECK_INT(m.levels[18], 1);
  CHECK_INT(m.today, NO_DAY);
  CHECK(m.earlier && m.later);

  CHECK(month_move(&view, &habit, TODAY, -1));
  m = built(&habit, &view, TODAY);
  CHECK_STR(m.title, "November 2025");
  CHECK_STR(m.summary, "17 of 17 days");
  CHECK_INT(m.levels[12], DAY_BEFORE);
  CHECK_INT(m.levels[13], 1);
  CHECK(!m.earlier && m.later);
  CHECK(!month_move(&view, &habit, TODAY, -1));
  CHECK_INT(view.first, day_number(2025, 11, 1));

  CHECK(month_move(&view, &habit, TODAY, 1));
  CHECK(month_move(&view, &habit, TODAY, 1));
  m = built(&habit, &view, TODAY);
  CHECK_STR(m.title, "January");
  CHECK_STR(m.summary, "31 of 31 days");
  CHECK(m.earlier && m.later);
}

// A first day over a year ago: Up stops at its month, also when that is its first or its last day.
static void check_start_month(void) {
  Habit habit = {.max_level = 1, .anchor = TODAY, .start = day_number(2025, 11, 30)};
  int32_t december = day_number(2025, 12, 1);
  MonthView view = {.first = december, .edited = NO_DAY};
  CHECK(built(&habit, &view, TODAY).earlier);
  CHECK(month_move(&view, &habit, TODAY, -1));
  CHECK(!month_move(&view, &habit, TODAY, -1));
  habit.start = december;
  view.first = december;
  CHECK(!month_move(&view, &habit, TODAY, -1));
}

static int moves_up(MonthView *view, const Habit *habit, int32_t today) {
  int moves = 0;
  while (moves < 1000 && month_move(view, habit, today, -1)) moves++;
  CHECK(!built(habit, view, today).earlier);
  return moves;
}

// The months of the last year can all be reached, also those before the first day.
static void check_months_before_start(void) {
  Habit habit = added_habit();
  MonthView view = month_view(ADDED);
  for (int i = 0; i < 12; i++) {
    CHECK(built(&habit, &view, ADDED).earlier);
    CHECK(month_move(&view, &habit, ADDED, -1));
    Month m = built(&habit, &view, ADDED);
    CHECK_STR(m.summary, "Not started yet");
    CHECK_INT(m.levels[m.count - 1], DAY_BEFORE);
  }
  Month m = built(&habit, &view, ADDED);
  CHECK_STR(m.title, "December 2025");
  CHECK(!m.earlier && m.later);
  CHECK(!month_move(&view, &habit, ADDED, -1));

  // Added early in a month: the days before are one press away.
  int32_t today = day_number(2027, 1, 2);
  habit = (Habit){.max_level = 1, .anchor = today, .start = today};
  view = month_view(today);
  CHECK(month_move(&view, &habit, today, -1));
  m = built(&habit, &view, today);
  CHECK_STR(m.title, "December 2026");
  CHECK(m.earlier);
  CHECK(month_edit(&view, &habit, today));
  CHECK_INT(view.edited, day_number(2026, 12, 31));
  CHECK_STR(built(&habit, &view, today).summary, "Edit days");
  CHECK(month_move(&view, &habit, today, -1));
  CHECK_INT(view.edited, day_number(2026, 12, 30));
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
  month_limit(&view, &habit, new_year);
  Month m = built(&habit, &view, new_year);
  CHECK_STR(m.title, "December 2026");
  CHECK_STR(m.summary, "18 of 31 days");
  CHECK_INT(m.today, NO_DAY);
  CHECK(m.earlier && m.later);

  // The clock set back.
  view = month_view(new_year);
  month_limit(&view, &habit, TODAY);
  CHECK_INT(view.first, day_number(2026, 12, 1));
  CHECK_STR(built(&habit, &view, TODAY).title, "December");
}

// The archive is read only for a month with days before the window, once per block.
static void check_reads(void) {
  Habit habit = habit_done_daily(400);
  MonthView view = month_view(TODAY);
  s_reads = 0;
  for (int i = 0; i < 11; i++) {
    built(&habit, &view, TODAY);
    month_move(&view, &habit, TODAY, -1);
  }
  CHECK_STR(built(&habit, &view, TODAY).title, "January");
  CHECK_INT(s_reads, 0);
  month_move(&view, &habit, TODAY, -1);
  built(&habit, &view, TODAY);
  CHECK_INT(s_reads, 1);
}

// June 2026 lies in two blocks: 55 ends on the 3rd.
static void check_month_in_two_blocks(void) {
  Habit habit = habit_done_from(20500, 21200);
  MonthView view = {.first = day_number(2026, 6, 1), .edited = NO_DAY};
  s_reads = 0;
  CHECK_STR(built(&habit, &view, 21200).summary, "30 of 30 days");
  CHECK_INT(s_reads, 2);

  const ArchiveRead failures[] = {ARCHIVE_UNREADABLE, ARCHIVE_UNKNOWN};
  Month m;
  for (int f = 0; f < 2; f++) {
    s_failing_block = 55;
    s_failure = failures[f];
    m = built(&habit, &view, 21200);
    s_failing_block = -1;
    for (int i = 0; i < 30; i++) CHECK_INT(m.levels[i], i < 3 ? DAY_BEFORE : 1);
    CHECK_STR(m.summary, "Days can't be read");
    CHECK(m.earlier && m.later);
  }

  s_blocks[55].has = false; // nothing was done in it
  m = built(&habit, &view, 21200);
  for (int i = 0; i < 30; i++) CHECK_INT(m.levels[i], i < 3 ? 0 : 1);
  CHECK_STR(m.summary, "27 of 30 days");

  // While editing, the line stays: the window starts at 18 January 2027, in block 56.
  view = (MonthView){.first = day_number(2027, 1, 1), .edited = 20836};
  s_failing_block = 56;
  m = built(&habit, &view, 21200);
  s_failing_block = -1;
  CHECK_INT(m.levels[16], DAY_BEFORE);
  CHECK_INT(m.levels[17], 1);
  CHECK_STR(m.summary, "Edit days");
}

static void check_archived_level_capped(void) {
  Habit habit = {.max_level = 2, .anchor = TODAY - 399, .start = TODAY - 399};
  memset(s_blocks, 0, sizeof(s_blocks));
  set_levels(&habit, TODAY - 399, TODAY, 2);
  MonthView view = {.first = day_number(2025, 12, 1), .edited = NO_DAY};
  CHECK_INT(built(&habit, &view, TODAY).levels[0], 2);
  habit.max_level = 1;
  CHECK_INT(built(&habit, &view, TODAY).levels[0], 1);
  habit.max_level = 2; // full again, also in the archive
  CHECK_INT(built(&habit, &view, TODAY).levels[0], 2);
}

// The best streak lies wholly before the window: the habit's own record knows it.
static void check_best_before_window(void) {
  Habit habit = habit_done_from(20306, 20405);
  set_levels(&habit, 20796, TODAY, 1);
  MonthView view = month_view(TODAY);
  s_reads = 0;
  CHECK_STR(built(&habit, &view, TODAY).summary, "Streak 10, best 100");
  CHECK_INT(s_reads, 0);
}

// The last level was set while the clock was far ahead: today lies before the window. The days are
// in the archive.
static void check_window_ahead(void) {
  Habit habit = habit_done_from(TODAY, TODAY + 10);
  set_levels(&habit, 21600, 21600, 1);
  int32_t today = TODAY + 11; // 29 December, with the clock back
  Habit before = habit;
  CHECK(!habit_cycle_level(&habit, today));
  CHECK(memcmp(&habit, &before, sizeof(habit)) == 0);
  MonthView view = month_view(today);
  Month m = built(&habit, &view, today);
  for (int i = 0; i < 31; i++) {
    CHECK_INT(m.levels[i], i < 17 ? DAY_BEFORE : i < 28 ? 1 : i == 28 ? 0 : DAY_AHEAD);
  }
  CHECK_STR(m.summary, "Streak 0, best 11");
  CHECK(!m.earlier && !m.later);
  CHECK(!month_edit(&view, &habit, today));
  CHECK_INT(view.edited, NO_DAY);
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
  CHECK(month_edit(&view, &habit, TODAY));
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

// In an earlier month editing starts on its last day; the window's oldest day ends it.
static void check_editing_earlier_month(void) {
  Habit habit = habit_done_daily(400);
  MonthView view = month_view(TODAY);
  month_move(&view, &habit, TODAY, -1);
  CHECK(month_edit(&view, &habit, TODAY));
  check_edited(&habit, &view, day_number(2026, 11, 30), "Mon 30 Nov");

  int32_t oldest = day_number(2025, 12, 19);
  while (view.edited > oldest) {
    if (!month_move(&view, &habit, TODAY, -1)) break;
  }
  check_edited(&habit, &view, oldest, "Fri 19 Dec 2025");
  Month m = built(&habit, &view, TODAY);
  CHECK(!m.earlier && m.later);
  CHECK_INT(m.levels[17], 1); // archived: it shows
  CHECK(!month_move(&view, &habit, TODAY, -1));
}

// A month wholly before the window can't be edited; one partly before it only from its last day.
static void check_editing_old_months(void) {
  Habit habit = habit_done_daily(400);
  MonthView view = {.first = day_number(2025, 12, 1), .edited = NO_DAY};
  CHECK(month_edit(&view, &habit, TODAY));
  check_edited(&habit, &view, day_number(2025, 12, 31), "Wed 31 Dec 2025");
  view = (MonthView){.first = day_number(2025, 11, 1), .edited = NO_DAY};
  CHECK(!month_edit(&view, &habit, TODAY));
  CHECK_INT(view.edited, NO_DAY);
  CHECK_INT(view.first, day_number(2025, 11, 1));

  // 31 December as the window's oldest day, and one day later.
  int32_t today = 20817;
  habit = habit_done_from(20400, today);
  view = (MonthView){.first = day_number(2025, 12, 1), .edited = NO_DAY};
  CHECK(month_edit(&view, &habit, today));
  CHECK_INT(view.edited, day_number(2025, 12, 31));
  CHECK(!built(&habit, &view, today).earlier);
  CHECK(!month_move(&view, &habit, today, -1));
  set_levels(&habit, today + 1, today + 1, 1);
  view.edited = NO_DAY;
  CHECK(!month_edit(&view, &habit, today + 1));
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
  int32_t oldest = window_first_day(&habit);
  CHECK(habit_cycle_level(&habit, oldest));
  check_streaks(&habit, 364, 364);
  CHECK_INT(habit.carry, 35);
  CHECK(habit_cycle_level(&habit, oldest));
  check_streaks(&habit, 400, 400);
  CHECK(!habit_cycle_level(&habit, oldest - 1));
  check_streaks(&habit, 400, 400);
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

static int level_on(const Habit *habit, const MonthView *view, int32_t today, int32_t day) {
  return built(habit, view, today).levels[day - view->first];
}

// A selected day before the first one is a day like any other: a circle, which Select steps.
static void check_editing_before_start(void) {
  Habit habit = added_habit();
  MonthView view = month_view(ADDED);
  CHECK(month_edit(&view, &habit, ADDED));
  CHECK(built(&habit, &view, ADDED).earlier);
  CHECK(month_move(&view, &habit, ADDED, -1));
  Month m = built(&habit, &view, ADDED);
  CHECK_STR(m.title, "Yesterday, 26 Dec");
  CHECK_STR(m.summary, "Edit days");
  CHECK_INT(m.edited, 25);
  CHECK_INT(m.levels[25], 0);
  CHECK_INT(m.levels[24], DAY_BEFORE);
  CHECK_INT(m.levels[26], 0);
  CHECK(month_move(&view, &habit, ADDED, -1));
  CHECK_INT(level_on(&habit, &view, ADDED, ADDED - 1), DAY_BEFORE);
  CHECK_INT(level_on(&habit, &view, ADDED, ADDED - 2), 0);

  const int two_steps[] = {1, 2, 0}, one_step[] = {1, 0};
  for (int i = 0; i < 3; i++) {
    CHECK(habit_cycle_level(&habit, view.edited));
    CHECK_INT(level_on(&habit, &view, ADDED, view.edited), two_steps[i]);
  }
  habit.max_level = 1;
  for (int i = 0; i < 2; i++) {
    CHECK(habit_cycle_level(&habit, view.edited));
    CHECK_INT(level_on(&habit, &view, ADDED, view.edited), one_step[i]);
  }
}

// Specks up to `since`, then circles: `done` holds the done days.
static void check_december(const Habit *habit, int since, uint32_t done) {
  MonthView view = month_view(ADDED);
  Month m = built(habit, &view, ADDED);
  for (int date = 1; date <= 31; date++) {
    int level = date > 27 ? DAY_AHEAD : date < since ? DAY_BEFORE : (int)((done >> date) & 1);
    CHECK_INT(m.levels[date - 1], level);
  }
}

static void check_filled_in_days(void) {
  Habit habit = added_habit();
  habit_set_level(&habit, ADDED - 7, 1);
  habit_set_level(&habit, ADDED - 4, 1);
  check_december(&habit, 20, 1u << 20 | 1u << 23);
  habit_set_level(&habit, ADDED - 7, 0);
  check_december(&habit, 23, 1u << 23);
  habit_set_level(&habit, ADDED - 4, 0);
  check_december(&habit, 27, 0);

  // An earlier month counts from the first day.
  int32_t day = day_number(2026, 11, 20);
  habit_set_level(&habit, day, 1);
  MonthView view = month_view(ADDED);
  CHECK(built(&habit, &view, ADDED).earlier);
  CHECK(month_move(&view, &habit, ADDED, -1));
  Month m = built(&habit, &view, ADDED);
  CHECK_STR(m.title, "November");
  CHECK_STR(m.summary, "1 of 11 days");
  CHECK(m.earlier);
}

// Up stops a year before today, whenever the habit was added.
static void check_editing_stops_after_a_year(void) {
  Habit habit = added_habit();
  MonthView view = month_view(ADDED);
  CHECK(month_edit(&view, &habit, ADDED));
  CHECK_INT(moves_up(&view, &habit, ADDED), 364);
  Month m = built(&habit, &view, ADDED);
  CHECK_STR(m.title, "Sun 28 Dec 2025");
  CHECK(!m.earlier && m.later);
  CHECK_INT(m.levels[27], 0);
  CHECK(!month_move(&view, &habit, ADDED, -1));
  CHECK_INT(view.edited, ADDED - 364);
  CHECK(month_move(&view, &habit, ADDED, 1));
  CHECK_STR(built(&habit, &view, ADDED).title, "Mon 29 Dec 2025");
}

// Left alone for 300 days, its window goes 664 days back; `since` is its first day.
static Habit habit_left_alone(int32_t since) {
  Habit habit = {.max_level = 1, .anchor = ADDED - 310, .start = ADDED - 310};
  habit_set_level(&habit, ADDED - 300, 1);
  habit_set_level(&habit, since, 1);
  return habit;
}

// The window can hold days over a year ago: Up goes there only for a first day that old.
static void check_up_when_left_alone(void) {
  Habit habit = habit_left_alone(ADDED - 310);
  MonthView view = month_view(ADDED);
  CHECK_INT(moves_up(&view, &habit, ADDED), 12);
  view = month_view(ADDED);
  CHECK(month_edit(&view, &habit, ADDED));
  CHECK_INT(moves_up(&view, &habit, ADDED), 364);

  habit = habit_left_alone(ADDED - 500);
  view = month_view(ADDED);
  moves_up(&view, &habit, ADDED);
  CHECK_INT(view.first, month_start(ADDED - 500));
  view = month_view(ADDED);
  CHECK(month_edit(&view, &habit, ADDED));
  CHECK_INT(moves_up(&view, &habit, ADDED), 500);

  // Cleared while it is selected: after editing, its month is out of reach.
  CHECK(habit_cycle_level(&habit, view.edited));
  view.edited = NO_DAY;
  month_limit(&view, &habit, ADDED);
  CHECK_INT(view.first, month_start(ADDED - 364));
  CHECK(!month_move(&view, &habit, ADDED, -1));
}

// A first day before the window: its month shows, but editing stops at the window.
static void check_up_with_archive(void) {
  Habit habit = habit_done_from(ADDED - 500, ADDED);
  MonthView view = month_view(ADDED);
  moves_up(&view, &habit, ADDED);
  CHECK_INT(view.first, month_start(ADDED - 500));
  view = month_view(ADDED);
  CHECK(month_edit(&view, &habit, ADDED));
  moves_up(&view, &habit, ADDED);
  CHECK_INT(view.edited, window_first_day(&habit));
}

// A clock that ran 100 days ahead: the window starts less than a year ago, and Up stops there.
static void check_up_when_clock_ran_ahead(void) {
  Habit habit = added_habit();
  habit_set_level(&habit, ADDED + 100, 1);
  MonthView view = month_view(ADDED);
  moves_up(&view, &habit, ADDED);
  CHECK_INT(view.first, month_start(ADDED - 264));
  view = month_view(ADDED);
  CHECK(month_edit(&view, &habit, ADDED));
  CHECK_INT(moves_up(&view, &habit, ADDED), 264);
}

static void check_limited(const Habit *habit, int32_t today, int32_t from, int32_t first) {
  MonthView view = {.first = from, .edited = NO_DAY};
  month_limit(&view, habit, today);
  CHECK_INT(view.first, first);
  CHECK_INT(view.edited, NO_DAY);
}

// Back from editing: the month stays, also with only days before the first one.
static void check_stops_editing_before_start(void) {
  int32_t october = day_number(2026, 10, 1);
  Habit habit = added_habit();
  check_limited(&habit, ADDED, october, october);
  habit_set_level(&habit, day_number(2026, 11, 5), 1);
  check_limited(&habit, ADDED, october, october);

  // The window can lie wholly after today: never a month after today's.
  habit = (Habit){.max_level = 1, .anchor = ADDED + 800, .start = ADDED + 800};
  check_limited(&habit, ADDED, october, DECEMBER);
}

// Flown west, or a clock set back: a level on today makes it the first day, clearing undoes that.
static void check_editing_today_before_start(void) {
  Habit habit = {.max_level = 1, .anchor = TODAY + 1, .start = TODAY + 1};
  MonthView at_rest = month_view(TODAY), view = at_rest;
  CHECK_INT(level_on(&habit, &at_rest, TODAY, TODAY), DAY_BEFORE);
  CHECK(month_edit(&view, &habit, TODAY));
  check_edited(&habit, &view, TODAY, "Today, 18 Dec");
  CHECK_INT(level_on(&habit, &view, TODAY, TODAY), 0);
  CHECK(habit_cycle_level(&habit, TODAY));
  CHECK_INT(level_on(&habit, &view, TODAY, TODAY), 1);
  CHECK_INT(level_on(&habit, &at_rest, TODAY, TODAY), 1);
  CHECK(habit_cycle_level(&habit, TODAY));
  CHECK_INT(level_on(&habit, &view, TODAY, TODAY), 0);
  CHECK_INT(level_on(&habit, &at_rest, TODAY, TODAY), DAY_BEFORE);
  Month m = built(&habit, &view, TODAY);
  CHECK(m.earlier && !m.later);
  CHECK(month_move(&view, &habit, TODAY, -1));
}

// Today moved forward: a month that is out of reach now becomes the earliest one that isn't.
static void check_day_changes_before_start(void) {
  Habit habit = added_habit();
  int32_t today = day_number(2026, 12, 30); // a year after 31 December 2025
  int32_t december = day_number(2025, 12, 1), january = day_number(2026, 1, 1);
  check_limited(&habit, today, december, december);
  check_limited(&habit, today + 1, december, january);

  // A wrong clock, corrected.
  int32_t october = day_number(2025, 10, 1), november = day_number(2025, 11, 1);
  check_limited(&habit, ADDED, october, december);
  habit = habit_done_from(day_number(2025, 11, 5), ADDED);
  check_limited(&habit, ADDED, october, november);

  // 04:00 in the night to the start day, on the 1st: yesterday's month stays.
  int32_t start = day_number(2026, 12, 1);
  habit = (Habit){.max_level = 1, .anchor = start, .start = start};
  check_limited(&habit, start, month_start(start - 1), month_start(start - 1));
}

// The edited day stays, also before the first one, unless it is after today or before the
// window.
static void check_day_changes_editing_before_start(void) {
  int32_t december = day_number(2026, 12, 1);
  Habit habit = habit_done_from(day_number(2026, 12, 12), TODAY);
  MonthView view = month_view(december);
  CHECK(month_edit(&view, &habit, december));
  month_limit(&view, &habit, TODAY);
  check_edited(&habit, &view, december, "Tue 1 Dec");

  // 04:00, with the start still ahead.
  habit = (Habit){.max_level = 1, .anchor = TODAY + 1, .start = TODAY + 1};
  view = month_view(TODAY - 1);
  CHECK(month_edit(&view, &habit, TODAY - 1));
  month_limit(&view, &habit, TODAY);
  check_edited(&habit, &view, TODAY - 1, "Yesterday, 17 Dec");

  // On the 1st, its month stays too.
  habit.start = december;
  view = month_view(december - 1);
  CHECK(month_edit(&view, &habit, december - 1));
  month_limit(&view, &habit, december);
  CHECK_INT(view.edited, december - 1);
  CHECK_INT(view.first, day_number(2026, 11, 1));

  habit = added_habit();
  view = month_view(ADDED);
  CHECK(month_edit(&view, &habit, ADDED));
  CHECK(month_move(&view, &habit, ADDED, -1));
  month_limit(&view, &habit, ADDED + 1);
  CHECK_INT(view.edited, ADDED - 1);
  month_limit(&view, &habit, ADDED - 5); // the clock set back
  CHECK_INT(view.edited, ADDED - 5);

  // Far back, to before the window, and right again: that day can't be changed.
  month_limit(&view, &habit, ADDED - 800);
  CHECK_INT(view.edited, ADDED - 800);
  month_limit(&view, &habit, ADDED);
  CHECK_INT(view.edited, ADDED);
  view.edited = ADDED - 364;
  month_limit(&view, &habit, ADDED);
  CHECK_INT(view.edited, ADDED - 364);
}

static void check_day_changes_while_editing(void) {
  Habit habit = habit_done_daily(18);
  int32_t new_year = day_number(2027, 1, 1);
  MonthView view = month_view(new_year);
  CHECK(month_edit(&view, &habit, new_year));
  month_limit(&view, &habit, TODAY); // the clock set back
  check_edited(&habit, &view, TODAY, "Today, 18 Dec");

  month_limit(&view, &habit, TODAY + 1); // 04:00
  CHECK_INT(view.edited, TODAY);
  CHECK_STR(built(&habit, &view, TODAY + 1).title, "Yesterday, 18 Dec");
}

// The clock went back while a day was edited: that day is now before the window, but still shows.
static void check_editing_with_window_ahead(void) {
  Habit habit = habit_done_from(TODAY - 40, TODAY);
  set_levels(&habit, TODAY + 800, TODAY + 800, 1);
  MonthView view = month_view(TODAY + 800);
  CHECK(month_edit(&view, &habit, TODAY + 800));
  month_limit(&view, &habit, TODAY);
  check_edited(&habit, &view, TODAY, "Today, 18 Dec");
  CHECK(!month_move(&view, &habit, TODAY, -1));
  CHECK(!habit_cycle_level(&habit, TODAY));
  CHECK_INT(built(&habit, &view, TODAY).levels[17], 1);

  // The first day is ahead too: today is a circle that can't be stepped.
  habit = (Habit){.max_level = 1, .anchor = TODAY + 800, .start = TODAY + 800};
  view = month_view(TODAY + 800);
  CHECK(month_edit(&view, &habit, TODAY + 800));
  s_reads = 0;
  month_limit(&view, &habit, TODAY);
  check_edited(&habit, &view, TODAY, "Today, 18 Dec");
  CHECK_INT(built(&habit, &view, TODAY).levels[17], 0);
  CHECK(!month_move(&view, &habit, TODAY, -1));
  CHECK(!habit_cycle_level(&habit, TODAY));
  CHECK_INT(s_reads, 0);
}

static void check_edit_at(void) {
  Habit habit = read_habit();
  MonthView view = month_view(TODAY);
  CHECK(month_edit_at(&view, &habit, TODAY, TODAY - 2));
  check_edited(&habit, &view, TODAY - 2, "Wed 16 Dec");
  CHECK(month_edit_at(&view, &habit, TODAY, TODAY - 7)); // before its first day
  check_edited(&habit, &view, TODAY - 7, "Fri 11 Dec");
  for (int day = 19; day <= 31; day++) {
    view.edited = TODAY - 2;
    CHECK(month_edit_at(&view, &habit, TODAY, day_number(2026, 12, day)));
    CHECK_INT(view.edited, TODAY);
  }

  // No further back than Up goes: a year, or the first day when that is older.
  view = (MonthView){.first = day_number(2025, 12, 1), .edited = NO_DAY};
  CHECK(month_edit_at(&view, &habit, TODAY, day_number(2025, 12, 10)));
  CHECK_INT(view.edited, day_number(2025, 12, 19));
  CHECK(!month_move(&view, &habit, TODAY, -1));
  habit = habit_done_from(day_number(2025, 10, 5), day_number(2026, 10, 1));
  CHECK_INT(window_first_day(&habit), day_number(2025, 10, 2));
  view = (MonthView){.first = day_number(2025, 10, 1), .edited = NO_DAY};
  CHECK(month_edit_at(&view, &habit, TODAY, day_number(2025, 10, 3)));
  CHECK_INT(view.edited, day_number(2025, 10, 5));
  CHECK(!month_move(&view, &habit, TODAY, -1));
  // Nor to a day before the window, which only shows.
  habit = habit_done_daily(400);
  view = (MonthView){.first = day_number(2025, 12, 1), .edited = NO_DAY};
  CHECK(month_edit_at(&view, &habit, TODAY, day_number(2025, 12, 10)));
  CHECK_INT(view.edited, window_first_day(&habit));

  view = (MonthView){.first = day_number(2025, 8, 1), .edited = NO_DAY};
  CHECK(!month_edit_at(&view, &habit, TODAY, day_number(2025, 8, 20)));
  CHECK_INT(view.edited, NO_DAY);
}

// Clearing the first day, over a year ago, takes its month out of reach: the cursor stays in it.
static void check_edit_at_after_clearing_first_day(void) {
  int32_t first = day_number(2025, 9, 24);
  Habit habit = {.max_level = 1, .anchor = day_number(2026, 9, 9), .start = day_number(2026, 9, 9)};
  MonthView view = {.first = day_number(2025, 9, 1), .edited = first};
  CHECK(month_edit_at(&view, &habit, TODAY, first));
  CHECK_INT(view.edited, first);
  CHECK(month_edit_at(&view, &habit, TODAY, first - 4));
  CHECK_INT(view.edited, first);
  CHECK(month_edit_at(&view, &habit, TODAY, first + 4));
  CHECK_INT(view.edited, first + 4);
}

int main(void) {
  check_weeks(2026, 12, 31, WEEK_FROM_MONDAY, 1, 5);
  check_weeks(2026, 12, 31, WEEK_FROM_SATURDAY, 3, 5);
  check_weeks(2026, 12, 31, WEEK_FROM_SUNDAY, 2, 5);
  check_weeks(2026, 11, 30, WEEK_FROM_MONDAY, 6, 6);
  check_weeks(2026, 11, 30, WEEK_FROM_SATURDAY, 1, 5);
  check_weeks(2026, 11, 30, WEEK_FROM_SUNDAY, 0, 5);
  check_weeks(2026, 8, 31, WEEK_FROM_MONDAY, 5, 6);
  check_weeks(2026, 8, 31, WEEK_FROM_SATURDAY, 0, 5);
  check_weeks(2026, 8, 31, WEEK_FROM_SUNDAY, 6, 6);
  check_weeks(2027, 1, 31, WEEK_FROM_MONDAY, 4, 5);
  check_weeks(2027, 1, 31, WEEK_FROM_SATURDAY, 6, 6);
  check_weeks(2027, 1, 31, WEEK_FROM_SUNDAY, 5, 6);
  check_weeks(2027, 2, 28, WEEK_FROM_MONDAY, 0, 4);
  check_weeks(2025, 2, 28, WEEK_FROM_SATURDAY, 0, 4);
  check_weeks(2026, 2, 28, WEEK_FROM_SUNDAY, 0, 4);
  check_weeks(2028, 2, 29, WEEK_FROM_MONDAY, 1, 5);
  check_this_month();
  check_oldest_month();
  check_start_month();
  check_months_before_start();
  check_counts();
  check_day_changes();
  check_reads();
  check_month_in_two_blocks();
  check_archived_level_capped();
  check_best_before_window();
  check_window_ahead();
  check_editing_days();
  check_editing_earlier_month();
  check_editing_old_months();
  check_edit_at();
  check_edit_at_after_clearing_first_day();
  check_edited_streaks();
  check_editing_after_anchor();
  check_editing_before_start();
  check_filled_in_days();
  check_editing_stops_after_a_year();
  check_up_when_left_alone();
  check_up_with_archive();
  check_up_when_clock_ran_ahead();
  check_stops_editing_before_start();
  check_editing_today_before_start();
  check_day_changes_before_start();
  check_day_changes_editing_before_start();
  check_day_changes_while_editing();
  check_editing_with_window_ahead();
  return checks_done("month");
}
