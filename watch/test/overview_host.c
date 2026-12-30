#include "check.h"
#include "overview.h"
#include "sample_habits.h"

#define TODAY 20805

static void check_streak_text(unsigned streak, const char *expected) {
  char text[STREAK_TEXT_SIZE];
  format_streak(streak, text);
  CHECK_STR(text, expected);
}

// The levels of the week that ends on `today`.
static void check_levels(const Habit *habit, int32_t today, const int8_t expected[WEEK_DAYS]) {
  static Store store;
  static Overview overview;
  store.mask = 1;
  store.habits[0] = *habit;
  overview_build(&overview, &store, today);
  for (int k = 0; k < WEEK_DAYS; k++) CHECK_INT(overview.habits[0].levels[k], expected[k]);
  CHECK_INT(overview.habits[0].level, expected[WEEK_DAYS - 1]);
}

static Habit habit_from(int32_t start) {
  return (Habit){.max_level = 2, .anchor = start, .start = start};
}

#define NONE DAY_BEFORE

static void check_days_before_start(void) {
  Habit habit = habit_from(TODAY);
  check_levels(&habit, TODAY, (int8_t[]){NONE, NONE, NONE, NONE, NONE, NONE, 0});

  habit = habit_from(TODAY - 3);
  const int8_t levels[] = {2, 1, 0, 1};
  for (int i = 0; i < 4; i++) habit_set_level(&habit, TODAY - 3 + i, levels[i]);
  check_levels(&habit, TODAY, (int8_t[]){NONE, NONE, NONE, 2, 1, 0, 1});

  habit = habit_from(TODAY - 5);
  check_levels(&habit, TODAY, (int8_t[]){NONE, 0, 0, 0, 0, 0, 0});
  habit = habit_from(TODAY - 6);
  check_levels(&habit, TODAY, (int8_t[WEEK_DAYS]){0});
  habit = habit_from(TODAY - 7);
  check_levels(&habit, TODAY, (int8_t[WEEK_DAYS]){0});
}

// Flown west, or a clock set back: today can still be set, so it is never without a level.
static void check_today_before_start(void) {
  Habit habit = habit_from(TODAY + 1);
  check_levels(&habit, TODAY, (int8_t[]){NONE, NONE, NONE, NONE, NONE, NONE, 0});
  // The next day, with nothing set.
  check_levels(&habit, TODAY + 1, (int8_t[]){NONE, NONE, NONE, NONE, NONE, NONE, 0});

  CHECK(habit_cycle_level(&habit, TODAY));
  CHECK_INT(habit_since(&habit), TODAY);
  check_levels(&habit, TODAY, (int8_t[]){NONE, NONE, NONE, NONE, NONE, NONE, 1});
  check_levels(&habit, TODAY + 1, (int8_t[]){NONE, NONE, NONE, NONE, NONE, 1, 0});
  CHECK(habit_cycle_level(&habit, TODAY));
  check_levels(&habit, TODAY + 1, (int8_t[]){NONE, NONE, NONE, NONE, NONE, 2, 0});
  CHECK(habit_cycle_level(&habit, TODAY)); // cleared: the first day is the start again
  CHECK_INT(habit_since(&habit), TODAY + 1);
  check_levels(&habit, TODAY, (int8_t[]){NONE, NONE, NONE, NONE, NONE, NONE, 0});
  check_levels(&habit, TODAY + 1, (int8_t[]){NONE, NONE, NONE, NONE, NONE, NONE, 0});

  // Added while the clock was over a year ahead: today is before the window.
  habit = habit_from(day_number(2028, 1, 22));
  CHECK(!habit_cycle_level(&habit, TODAY));
  check_levels(&habit, TODAY, (int8_t[]){NONE, NONE, NONE, NONE, NONE, NONE, 0});
}

#define ADDED 20814 // Sunday 2026-12-27

// The days between a filled-in one and the start are missed ones, until it is cleared.
static void check_filled_in_days(void) {
  Habit habit = habit_from(ADDED);
  habit_set_level(&habit, ADDED - 7, 1);
  habit_set_level(&habit, ADDED - 4, 1);
  check_levels(&habit, ADDED, (int8_t[]){0, 0, 1, 0, 0, 0, 0});
  habit_set_level(&habit, ADDED - 7, 0);
  check_levels(&habit, ADDED, (int8_t[]){NONE, NONE, 1, 0, 0, 0, 0});
  habit_set_level(&habit, ADDED - 4, 0);
  check_levels(&habit, ADDED, (int8_t[]){NONE, NONE, NONE, NONE, NONE, NONE, 0});
}

static void check_streak_of_filled_in_days(void) {
  static Store store;
  static Overview overview;
  store.mask = 1;
  store.habits[0] = habit_from(ADDED);
  for (int32_t day = ADDED - 3; day < ADDED; day++) habit_set_level(&store.habits[0], day, 1);
  overview_build(&overview, &store, ADDED);
  CHECK_INT(overview.habits[0].streak, 3);
  habit_set_level(&store.habits[0], ADDED, 1);
  overview_build(&overview, &store, ADDED);
  CHECK_INT(overview.habits[0].streak, 4);
}

// The streak and today's level don't depend on how many days the habit has.
static void check_streak_of_new_habit(void) {
  static Store store;
  static Overview overview;
  store.mask = 3;
  store.habits[0] = habit_from(TODAY - 1);
  store.habits[1] = habit_from(TODAY - 20);
  for (int slot = 0; slot < 2; slot++) {
    habit_set_level(&store.habits[slot], TODAY - 1, 2);
    habit_set_level(&store.habits[slot], TODAY, 1);
  }
  overview_build(&overview, &store, TODAY);
  CHECK_INT(overview.habits[0].levels[4], DAY_BEFORE);
  CHECK_INT(overview.habits[1].levels[4], 0);
  for (int i = 0; i < 2; i++) {
    CHECK_INT(overview.habits[i].streak, 2);
    CHECK_INT(overview.habits[i].level, 1);
  }
}

// Where today stands in the strip, and the letters of the days that show with it, oldest first.
static void check_strip(ListDays list_days, WeekStart week_start, int32_t today, int column,
                        const char *letters) {
  static Store store;
  static Overview overview;
  store.list_days = (uint8_t)list_days;
  store.week_start = (uint8_t)week_start;
  overview_build(&overview, &store, today);
  CHECK_INT(overview.today_column, column);
  char shown[WEEK_DAYS + 1] = "";
  for (int c = 0; c < WEEK_DAYS; c++) strcat(shown, overview.letters[c + ROW_TODAY - column]);
  CHECK_STR(shown, letters);
}

static void check_strips(void) {
  const int32_t monday = TODAY - 4; // the 14th
  check_strip(LIST_THIS_WEEK, WEEK_FROM_MONDAY, monday, 0, "MTWTFSS");
  check_strip(LIST_THIS_WEEK, WEEK_FROM_MONDAY, monday + 2, 2, "MTWTFSS");
  check_strip(LIST_THIS_WEEK, WEEK_FROM_MONDAY, monday + 6, 6, "MTWTFSS");
  check_strip(LIST_THIS_WEEK, WEEK_FROM_MONDAY, monday + 7, 0, "MTWTFSS");
  check_strip(LIST_THIS_WEEK, WEEK_FROM_SATURDAY, monday - 2, 0, "SSMTWTF");
  check_strip(LIST_THIS_WEEK, WEEK_FROM_SATURDAY, monday + 1, 3, "SSMTWTF");
  check_strip(LIST_THIS_WEEK, WEEK_FROM_SATURDAY, monday + 4, 6, "SSMTWTF");
  check_strip(LIST_THIS_WEEK, WEEK_FROM_SUNDAY, monday - 1, 0, "SMTWTFS");
  check_strip(LIST_THIS_WEEK, WEEK_FROM_SUNDAY, monday + 2, 3, "SMTWTFS");
  check_strip(LIST_THIS_WEEK, WEEK_FROM_SUNDAY, monday + 5, 6, "SMTWTFS");
  // The last 7 days end today, whatever day weeks start on.
  const WeekStart starts[] = {WEEK_FROM_MONDAY, WEEK_FROM_SATURDAY, WEEK_FROM_SUNDAY};
  for (int i = 0; i < 3; i++) {
    check_strip(LIST_LAST_DAYS, starts[i], monday, 6, "TWTFSSM");
    check_strip(LIST_LAST_DAYS, starts[i], monday + 4, 6, "SSMTWTF");
  }
}

// The levels are the last 7 days' in both settings, and so is the streak: they are what the other
// rows' dots show. After today there are none.
static void check_levels_in_both(void) {
  static Store store;
  static Overview last, week;
  sample_store(&store, TODAY);
  for (int32_t today = TODAY - 4; today < TODAY + 3; today++) {
    store.list_days = LIST_LAST_DAYS;
    overview_build(&last, &store, today);
    store.list_days = LIST_THIS_WEEK;
    overview_build(&week, &store, today);
    CHECK(memcmp(last.habits, week.habits, sizeof(last.habits)) == 0);
    for (int k = 0; k < ROW_DAYS; k++) {
      int level = overview_level(&week.habits[0], k);
      CHECK_INT(level, k < 7 ? week.habits[0].levels[k] : DAY_AHEAD);
    }
  }
}

// Weeks from Monday: added on Wednesday the 16th, on Friday; and added today, on Monday the 14th.
static void check_new_habit_in_week(void) {
  static Store store;
  static Overview overview;
  store.mask = 1;
  store.list_days = LIST_THIS_WEEK;
  store.habits[0] = habit_from(TODAY - 2);
  overview_build(&overview, &store, TODAY);
  const int friday[] = {NONE, NONE, 0, 0, 0, DAY_AHEAD, DAY_AHEAD};
  for (int c = 0; c < 7; c++) CHECK_INT(overview_level(&overview.habits[0], c + 2), friday[c]);
  store.habits[0] = habit_from(TODAY - 4);
  overview_build(&overview, &store, TODAY - 4);
  for (int c = 0; c < 7; c++) {
    CHECK_INT(overview_level(&overview.habits[0], c + 6), c == 0 ? 0 : DAY_AHEAD);
  }
}

// The empty screen has to tell a new watch from one whose habits can't be read.
static void check_unreadable(void) {
  static Store store;
  static Overview overview;
  overview_build(&overview, &store, TODAY);
  CHECK_INT(overview.count, 0);
  CHECK(!overview.unreadable);
  store.unreadable = 1u << 9;
  overview_build(&overview, &store, TODAY);
  CHECK_INT(overview.count, 0);
  CHECK(overview.unreadable);
}

int main(void) {
  check_unreadable();
  static Store store;
  static Overview overview;
  sample_store(&store, TODAY);
  overview_build(&overview, &store, TODAY);
  CHECK_STR(overview.today, "2026-12-18");
  CHECK_INT(overview.days, 7);
  CHECK_INT(overview.count, 6);

  const char *names[] = {"Read", "Meditate", "Stretch", "Journal", "No social media", "Water"};
  const char *colors[] = {"purple", "teal", "orange", "blue", "pink", "yellow"};
  const int max_levels[] = {2, 2, 2, 2, 1, 1};
  const int streaks[] = {2, 3, 5, 2, 5, 3};
  for (int i = 0; i < 6; i++) {
    CHECK_INT(overview.habits[i].id, i);
    CHECK_STR(overview.habits[i].name, names[i]);
    CHECK_STR(overview.habits[i].color, colors[i]);
    CHECK_INT(overview.habits[i].max_level, max_levels[i]);
    CHECK_INT(overview.habits[i].streak, streaks[i]);
  }
  const int8_t read[] = {2, 1, 2, 2, 0, 2, 1};
  CHECK(memcmp(overview.habits[0].levels, read, 7) == 0);
  CHECK_INT(overview.habits[0].level, 1);

  // Three days later nothing is stored for the new days: they read 0, and the streaks are over.
  overview_build(&overview, &store, TODAY + 3);
  const int8_t read_later[] = {2, 0, 2, 1, 0, 0, 0};
  CHECK(memcmp(overview.habits[0].levels, read_later, 7) == 0);
  CHECK_INT(overview.habits[0].level, 0);
  CHECK_INT(overview.habits[0].streak, 0);

  // Empty slots are left out, a lowered max caps, an unknown colour has no name.
  store.mask = 0x82;
  store.habits[1].max_level = 1;
  store.habits[1].color = COLOR_UNKNOWN;
  overview_build(&overview, &store, TODAY);
  CHECK_INT(overview.count, 2);
  CHECK_INT(overview.habits[1].id, 7);
  CHECK_STR(overview.habits[0].color, "");
  CHECK_INT(overview.habits[0].levels[0], 1);

  check_days_before_start();
  check_today_before_start();
  check_filled_in_days();
  check_streak_of_filled_in_days();
  check_streak_of_new_habit();
  check_strips();
  check_levels_in_both();
  check_new_habit_in_week();

  check_streak_text(0, "");
  check_streak_text(1, "1 day");
  check_streak_text(5, "5 days");
  check_streak_text(400, "400 days");
  return checks_done("overview");
}
