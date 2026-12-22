#include "build/host/streak_cases.h"
#include "check.h"
#include "streaks.h"

#define TODAY 20805

static void check_shared_case(const StreakCase *c) {
  Habit habit = {.max_level = (uint8_t)c->max_level};
  for (int i = 0; i < c->check_in_count; i++) {
    // Check-ins after today fall outside the window and are dropped, like on the watch.
    int level = c->check_ins[i].level;
    habit_set_level(&habit, c->today, c->check_ins[i].day, capped_level(level, c->max_level));
  }
  Streaks streaks = habit_streaks(&habit, c->today, c->today);
  if (streaks.current != c->streak || streaks.longest != c->longest) {
    printf("case \"%s\": %u/%u, not %u/%u\n", c->name, (unsigned)streaks.current,
           (unsigned)streaks.longest, (unsigned)c->streak, (unsigned)c->longest);
    checks_failed++;
  }
}

// A store with one habit, done every day from `first` to `last`, written a day at a time.
static Store store_done(int32_t first, int32_t last) {
  Store store = {.anchor = first, .mask = 1};
  store.habits[0].max_level = 1;
  for (int32_t day = first; day <= last; day++) {
    store_advance(&store, day);
    habit_set_level(&store.habits[0], store.anchor, day, 1);
  }
  return store;
}

static void check_streaks(const Store *store, int32_t today, unsigned current, unsigned longest) {
  Streaks streaks = habit_streaks(&store->habits[0], store->anchor, today);
  CHECK_INT(streaks.current, current);
  CHECK_INT(streaks.longest, longest);
}

int main(void) {
  CHECK_INT(STREAK_CASE_COUNT, 20);
  for (int i = 0; i < STREAK_CASE_COUNT; i++) check_shared_case(&STREAK_CASES[i]);

  // Longer than the window: the carry counts on.
  Store store = store_done(TODAY - 399, TODAY);
  CHECK_INT(store.habits[0].carry, 35);
  check_streaks(&store, TODAY, 400, 400);

  // Today still open: 400 days up to yesterday.
  store = store_done(TODAY - 400, TODAY - 1);
  store_advance(&store, TODAY);
  check_streaks(&store, TODAY, 400, 400);

  // The day before the window not done: only the window counts.
  store = store_done(TODAY - 364, TODAY);
  store.habits[0].longest_before = 10;
  check_streaks(&store, TODAY, 365, 365);
  store.habits[0].longest_before = 500;
  check_streaks(&store, TODAY, 365, 500);

  // The clock went back: later days are ignored.
  store = store_done(TODAY - 9, TODAY);
  check_streaks(&store, TODAY - 4, 6, 6);
  return checks_done("streaks");
}
