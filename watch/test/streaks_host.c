#include "build/host/streak_cases.h"
#include "check.h"
#include "streaks.h"

#define TODAY 20805

static void check_shared_case(const StreakCase *c) {
  Habit habit = {.max_level = (uint8_t)c->max_level, .anchor = c->today};
  for (int i = 0; i < c->check_in_count; i++) {
    // The watch never sets a day after today; setting one here would move the window.
    if (c->check_ins[i].day > c->today) continue;
    int level = c->check_ins[i].level;
    habit_set_level(&habit, c->check_ins[i].day, capped_level(level, c->max_level));
  }
  Streaks streaks = habit_streaks(&habit, c->today);
  if (streaks.current != c->streak || streaks.longest != c->longest) {
    printf("case \"%s\": %u/%u, not %u/%u\n", c->name, (unsigned)streaks.current,
           (unsigned)streaks.longest, (unsigned)c->streak, (unsigned)c->longest);
    checks_failed++;
  }
}

// A habit done every day from `first` to `last`, set a day at a time.
static Habit habit_done(int32_t first, int32_t last) {
  Habit habit = {.max_level = 1, .anchor = first};
  for (int32_t day = first; day <= last; day++) habit_set_level(&habit, day, 1);
  return habit;
}

static void check_streaks(const Habit *habit, int32_t today, unsigned current, unsigned longest) {
  Streaks streaks = habit_streaks(habit, today);
  CHECK_INT(streaks.current, current);
  CHECK_INT(streaks.longest, longest);
}

int main(void) {
  CHECK_INT(STREAK_CASE_COUNT, 20);
  for (int i = 0; i < STREAK_CASE_COUNT; i++) check_shared_case(&STREAK_CASES[i]);

  // Longer than the window: the carry counts on.
  Habit habit = habit_done(TODAY - 399, TODAY);
  CHECK_INT(habit.carry, 35);
  check_streaks(&habit, TODAY, 400, 400);

  // Days after the last one set: still open for a day, then broken. The longest stays.
  check_streaks(&habit, TODAY + 1, 400, 400);
  check_streaks(&habit, TODAY + 2, 0, 400);
  check_streaks(&habit, TODAY + 5000, 0, 400);
  habit = habit_done(TODAY - 1, TODAY);
  check_streaks(&habit, TODAY, 2, 2);
  check_streaks(&habit, TODAY + 1, 2, 2);
  check_streaks(&habit, TODAY + 2, 0, 2);

  // The last day set was set back to 0: the day after it has no run to go on from.
  habit_set_level(&habit, TODAY, 0);
  check_streaks(&habit, TODAY, 1, 1);
  check_streaks(&habit, TODAY + 1, 0, 1);

  // The day before the window not done: only the window counts.
  habit = habit_done(TODAY - 364, TODAY);
  habit.longest_before = 10;
  check_streaks(&habit, TODAY, 365, 365);
  habit.longest_before = 500;
  check_streaks(&habit, TODAY, 365, 500);

  // The clock went back: later days are ignored.
  habit = habit_done(TODAY - 9, TODAY);
  check_streaks(&habit, TODAY - 4, 6, 6);
  return checks_done("streaks");
}
