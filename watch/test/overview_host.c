#include "check.h"
#include "overview.h"

#define TODAY 20805

static void check_streak_text(unsigned streak, const char *expected) {
  char text[STREAK_TEXT_SIZE];
  format_streak(streak, text);
  CHECK_STR(text, expected);
}

int main(void) {
  static Store store;
  static Overview overview;
  store_seed(&store, TODAY);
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
  const uint8_t read[] = {2, 1, 2, 2, 0, 2, 1};
  CHECK(memcmp(overview.habits[0].levels, read, 7) == 0);
  CHECK_INT(overview.habits[0].level, 1);

  // Three days later nothing is stored for the new days: they read 0, and the streaks are over.
  overview_build(&overview, &store, TODAY + 3);
  const uint8_t read_later[] = {2, 0, 2, 1, 0, 0, 0};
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

  check_streak_text(0, "");
  check_streak_text(1, "1 day");
  check_streak_text(5, "5 days");
  check_streak_text(400, "400 days");
  return checks_done("overview");
}
