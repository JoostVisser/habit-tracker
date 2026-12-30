#include "check.h"
#include "progress.h"
#include "sample_habits.h"

#define TODAY 20805

static void check_buzz(void);
static void check_all_full(void);
static void check_glance(void);
static void check_glance_of_the_store(void);
static void fill(Overview *overview, int count, int full);
static void check_texts(const Overview *overview, const char *now, const char *reset);
static void check_no_texts(const Overview *overview, bool stored);

int main(void) {
  check_buzz();
  check_all_full();
  check_glance();
  check_glance_of_the_store();
  return checks_done("progress");
}

static void check_buzz(void) {
  CHECK_INT(buzz_for_level(1, 2, true), BUZZ_HALF);
  CHECK_INT(buzz_for_level(2, 2, true), BUZZ_FULL);
  CHECK_INT(buzz_for_level(1, 1, true), BUZZ_FULL);
  CHECK_INT(buzz_for_level(2, 1, true), BUZZ_FULL); // a done day as it is stored
  // Cleared.
  CHECK_INT(buzz_for_level(0, 2, true), BUZZ_NONE);
  CHECK_INT(buzz_for_level(0, 1, true), BUZZ_NONE);
  // Not saved: the same for every level, clearing included.
  CHECK_INT(buzz_for_level(1, 2, false), BUZZ_NOT_SAVED); // half
  CHECK_INT(buzz_for_level(2, 2, false), BUZZ_NOT_SAVED); // full
  CHECK_INT(buzz_for_level(1, 1, false), BUZZ_NOT_SAVED); // done-or-not
  CHECK_INT(buzz_for_level(2, 1, false), BUZZ_NOT_SAVED);
  CHECK_INT(buzz_for_level(0, 2, false), BUZZ_NOT_SAVED); // cleared
  CHECK_INT(buzz_for_level(0, 1, false), BUZZ_NOT_SAVED);
}

static void check_all_full(void) {
  static Overview overview;
  fill(&overview, 6, 6);
  CHECK(all_full(&overview));
  overview.habits[4].level = 1; // half
  CHECK(!all_full(&overview));
  fill(&overview, 6, 5);
  CHECK(!all_full(&overview));
  fill(&overview, 1, 1);
  CHECK(all_full(&overview));
  fill(&overview, 0, 0);
  CHECK(!all_full(&overview));

  // A habit that can't be read doesn't keep the day from being finished.
  static Store store;
  sample_store(&store, TODAY);
  for (int i = 1; i < 6; i++) CHECK(habit_set_level(&store.habits[i], TODAY, store.habits[i].max_level));
  overview_build(&overview, &store, TODAY);
  CHECK(!all_full(&overview));
  store.mask &= (uint16_t)~(1u << 0);
  store.unreadable = 1u << 0;
  overview_build(&overview, &store, TODAY);
  CHECK(all_full(&overview));
}

static void check_glance(void) {
  static Overview overview;
  fill(&overview, 6, 3);
  overview.habits[3].level = 1; // half doesn't count
  check_texts(&overview, "3 of 6", "0 of 6");
  check_no_texts(&overview, false);

  fill(&overview, 6, 0);
  check_texts(&overview, "0 of 6", "0 of 6");
  fill(&overview, 6, 6);
  check_texts(&overview, "6 of 6", "0 of 6");
  fill(&overview, 10, 10);
  check_texts(&overview, "10 of 10", "0 of 10");
  fill(&overview, 1, 0);
  check_texts(&overview, "0 of 1", "0 of 1");
  fill(&overview, 0, 0);
  check_no_texts(&overview, true);
}

static void check_glance_of_the_store(void) {
  static Store store;
  static Overview overview;
  // The sample habits: No social media and Water are full, Read is half.
  sample_store(&store, TODAY);
  overview_build(&overview, &store, TODAY);
  check_texts(&overview, "2 of 6", "0 of 6");
  // The next day nothing is done yet.
  overview_build(&overview, &store, TODAY + 1);
  check_texts(&overview, "0 of 6", "0 of 6");

  CHECK(habit_set_level(&store.habits[1], TODAY, 2));
  overview_build(&overview, &store, TODAY);
  check_texts(&overview, "3 of 6", "0 of 6");

  // A seventh habit.
  store_default_habit(&store.habits[6], 6, TODAY);
  store.mask |= 1u << 6;
  overview_build(&overview, &store, TODAY);
  check_texts(&overview, "3 of 7", "0 of 7");
  store.mask &= (uint16_t)~(1u << 6);

  // A full habit removed.
  store.mask &= (uint16_t)~(1u << 5);
  overview_build(&overview, &store, TODAY);
  check_texts(&overview, "2 of 5", "0 of 5");
  store.mask |= 1u << 5;

  // A habit that can't be read isn't counted, like the dots.
  store.mask &= (uint16_t)~(1u << 0);
  store.unreadable = 1u << 0;
  overview_build(&overview, &store, TODAY);
  check_texts(&overview, "3 of 5", "0 of 5");
}

// `count` two-step habits, the first `full` of them full.
static void fill(Overview *overview, int count, int full) {
  memset(overview, 0, sizeof(*overview));
  overview->count = (uint8_t)count;
  for (int i = 0; i < count; i++) {
    overview->habits[i].max_level = 2;
    overview->habits[i].level = i < full ? 2 : 0;
  }
}

static void check_texts(const Overview *overview, const char *now, const char *reset) {
  GlanceTexts texts = {"", ""};
  CHECK(glance_texts(overview, true, &texts));
  CHECK_STR(texts.now, now);
  CHECK_STR(texts.reset, reset);
}

static void check_no_texts(const Overview *overview, bool stored) {
  GlanceTexts texts;
  CHECK(!glance_texts(overview, stored, &texts));
}
