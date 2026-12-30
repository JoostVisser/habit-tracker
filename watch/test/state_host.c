// What a press answers and what it changes, without a watch: main_host.c has what is seen and felt
// of it. The day is Friday 18 December 2026, with the sample habits. Their levels that day: Read 1
// of 2, Meditate, Stretch and Journal 0 of 2, No social media 1 of 1 and Water 1 of 1.
#include "check.h"
#include "state.h"
#include "sample_habits.h"

enum { READ, MEDITATE, STRETCH, JOURNAL, NO_SOCIAL_MEDIA, WATER }; // slots, and rows

#define UP (-1)
#define DOWN 1

// The saver, which can fail and which counts its calls.
static bool s_settles;
static uint16_t s_failing_slots; // the ones that can't be saved
static int s_settled;
static int s_saved;
static uint16_t s_saved_slots; // the last call's
static int s_saved_level;      // today's level of the selected habit in it

static State s_state;

static void check_select_saves(void);
static void check_buzz_after_clearing(void);
static void check_not_saved(void);
static void check_not_saved_beside(void);
static void check_not_settled(void);
static void check_settles_new_days_only(void);
static void check_wrong_date(void);
static void check_too_old(void);
static void check_select_as_pressed(void);
static void check_no_habits(void);
static void check_finishes_day(void);
static void check_finishes_day_beside_unsaved(void);
static void check_selection_ends(void);
static void check_select_out_of_view(void);
static void check_step_from(void);
static void check_hold_opens_todays_month(void);
static void check_hold_starts_afresh(void);
static void check_editing_steps(void);
static void check_back(void);
static void check_back_after_clearing_first_day(void);
static void check_refresh_keeps_selection(void);
static void check_refresh_closes_month(void);
static void check_refresh_limits_month(void);

static void check_tap(void);
static void check_tap_not_allowed(void);
static void check_finger_held(void);
static void check_swipe_month(void);
static void check_tap_day(void);
static void check_tap_day_refused(void);
static void check_hold_day(void);
static void check_hold_day_not_saved(void);

static void start(void);
static int32_t december(int day);
static void new_day(int32_t today);
static void remove_habit(int slot);
static void replace_read(int32_t added, int32_t done);
static void open_month(int row);
static Press select_row(int row);
static Press press_select(void);
static Press release_select(void);
static Press hold_select(void);
static Press tap(int slot);
static Press hold_day(int32_t day);
static bool settle(const Store *store, int slot);
static bool save(const Store *store, uint16_t slots);
static int level_of(int slot, int32_t day);
static void check_refused(Press press, const char *notice);

int main(void) {
  check_select_saves();
  check_buzz_after_clearing();
  check_not_saved();
  check_not_saved_beside();
  check_not_settled();
  check_settles_new_days_only();
  check_wrong_date();
  check_too_old();
  check_select_as_pressed();
  check_no_habits();
  check_finishes_day();
  check_finishes_day_beside_unsaved();
  check_selection_ends();
  check_select_out_of_view();
  check_step_from();
  check_hold_opens_todays_month();
  check_hold_starts_afresh();
  check_editing_steps();
  check_back();
  check_back_after_clearing_first_day();
  check_refresh_keeps_selection();
  check_refresh_closes_month();
  check_refresh_limits_month();
  check_tap();
  check_tap_not_allowed();
  check_finger_held();
  check_swipe_month();
  check_tap_day();
  check_tap_day_refused();
  check_hold_day();
  check_hold_day_not_saved();
  return checks_done("state");
}

static void check_select_saves(void) {
  start();
  Press press = press_select();
  CHECK_INT(press.result, PRESS_LEVEL);
  CHECK(press.has_buzz);
  CHECK_INT(press.buzz, BUZZ_FULL);
  CHECK(!press.notice);
  CHECK_INT(s_saved, 1);
  CHECK_INT(s_saved_slots, 1 << READ);
  CHECK_INT(s_saved_level, 2);
  CHECK_INT(level_of(READ, december(18)), 2);
  CHECK_INT(s_state.overview.habits[READ].level, 2);

  press = select_row(STRETCH);
  CHECK_INT(press.buzz, BUZZ_HALF);
  CHECK_INT(s_saved, 2);
  CHECK_INT(s_saved_slots, 1 << STRETCH);
}

// A saved clear stops a running buzz; moving lets it go on.
static void check_buzz_after_clearing(void) {
  start();
  press_select();
  Press press = press_select();
  CHECK_INT(press.result, PRESS_LEVEL);
  CHECK(press.has_buzz);
  CHECK_INT(press.buzz, BUZZ_NONE);
  CHECK_INT(level_of(READ, december(18)), 0);
  CHECK(!state_up_or_down(&s_state, DOWN).has_buzz);
  CHECK(!state_up_or_down(&s_state, UP).has_buzz);
  CHECK(!state_up_or_down(&s_state, UP).has_buzz);
}

static void check_not_saved(void) {
  start();
  s_failing_slots = 1 << READ;
  Press press = press_select();
  CHECK_INT(press.result, PRESS_LEVEL);
  CHECK_STR(press.notice ? press.notice : "", "Not saved");
  CHECK(press.has_buzz);
  CHECK_INT(press.buzz, BUZZ_NOT_SAVED);
  CHECK_INT(level_of(READ, december(18)), 2);

  s_failing_slots = 0;
  press = press_select();
  CHECK(!press.notice);
}

// Read can't be saved, Meditate can.
static void check_not_saved_beside(void) {
  start();
  s_failing_slots = 1 << READ;
  Press press = press_select();
  CHECK_INT(press.result, PRESS_LEVEL);
  CHECK_STR(press.notice ? press.notice : "", "Not saved");
  CHECK_INT(press.buzz, BUZZ_NOT_SAVED);
  press = select_row(MEDITATE);
  CHECK_INT(press.result, PRESS_LEVEL);
  CHECK(!press.notice);
  CHECK_INT(press.buzz, BUZZ_HALF);
}

static void check_not_settled(void) {
  start();
  new_day(december(19));
  s_settles = false;
  check_refused(press_select(), "Not saved");
  CHECK_INT(s_settled, 1);
  CHECK_INT(s_saved, 0);
  CHECK_INT(level_of(READ, december(19)), 0);
  CHECK_INT(s_state.store.habits[READ].anchor, december(18));
}

static void check_settles_new_days_only(void) {
  start();
  s_settles = false;
  CHECK_INT(press_select().result, PRESS_LEVEL);
  open_month(READ);
  press_select();
  state_up_or_down(&s_state, UP);
  CHECK_INT(press_select().result, PRESS_LEVEL);
  CHECK_INT(s_settled, 0);
}

static void check_wrong_date(void) {
  start();
  int32_t added = day_number(2028, 1, 22);
  replace_read(added, added);
  check_refused(press_select(), "Wrong date? Not saved");
  open_month(READ);
  check_refused(press_select(), "Wrong date? Not saved");
  CHECK(!state_editing(&s_state));
  CHECK_INT(s_saved, 0);
}

static void check_too_old(void) {
  start();
  int32_t first = day_number(2025, 8, 5);
  replace_read(first, december(18));
  open_month(READ);
  while (state_up_or_down(&s_state, UP).result == PRESS_MONTH) continue;
  CHECK_INT(s_state.view.first, day_number(2025, 8, 1));
  check_refused(press_select(), "Too old to change");
  CHECK(!state_editing(&s_state));
}

// Another habit or another day came under Select while it was down.
static void check_select_as_pressed(void) {
  start();
  state_select_down(&s_state, true);
  state_up_or_down(&s_state, DOWN);
  CHECK_INT(release_select().result, PRESS_NOTHING);
  CHECK_INT(state_hold_select(&s_state).result, PRESS_NOTHING);

  start();
  state_select_down(&s_state, true);
  new_day(december(19));
  Press press = release_select();
  CHECK_INT(press.result, PRESS_NOTHING);
  CHECK(!press.notice);
  CHECK(!press.has_buzz);
  CHECK_INT(state_hold_select(&s_state).result, PRESS_NOTHING);
  CHECK(!s_state.in_month);

  // Nor before Select ever went down.
  start();
  CHECK_INT(state_hold_select(&s_state).result, PRESS_NOTHING);
}

static void check_no_habits(void) {
  start();
  for (int i = 0; i < SAMPLE_HABITS; i++) remove_habit(i);
  CHECK_INT(state_slot(&s_state), -1);
  CHECK_INT(press_select().result, PRESS_NOTHING);
  CHECK_INT(hold_select().result, PRESS_NOTHING);
  CHECK_INT(state_up_or_down(&s_state, UP).result, PRESS_NOTHING);
  CHECK_INT(state_up_or_down(&s_state, DOWN).result, PRESS_NOTHING);
  CHECK_INT(s_saved, 0);
  CHECK_INT(state_back(&s_state).result, PRESS_LEAVE);
}

static void check_finishes_day(void) {
  for (int i = 0; i < 4; i++) {
    bool in_month = i == 1, none = i == 2, unsaved = i == 3;
    start();
    if (none) s_state.store.header = HEADER_NONE;
    CHECK_INT(select_row(READ).result, PRESS_LEVEL);
    for (int row = MEDITATE; row <= STRETCH; row++) {
      select_row(row);
      CHECK_INT(press_select().result, PRESS_LEVEL);
    }
    CHECK_INT(select_row(JOURNAL).result, PRESS_LEVEL);
    if (in_month) {
      open_month(JOURNAL);
      press_select();
    }
    s_failing_slots = unsaved ? 1 << JOURNAL : 0;
    CHECK_INT(press_select().result, i == 0 ? PRESS_FINISHED : PRESS_LEVEL);
    CHECK(all_full(&s_state.overview));
  }
}

// Every dot is full on screen, also Read's, which isn't saved.
static void check_finishes_day_beside_unsaved(void) {
  start();
  s_failing_slots = 1 << READ;
  CHECK_INT(select_row(READ).buzz, BUZZ_NOT_SAVED);
  for (int row = MEDITATE; row <= STRETCH; row++) {
    select_row(row);
    press_select();
  }
  CHECK_INT(select_row(JOURNAL).result, PRESS_LEVEL);
  Press press = press_select();
  CHECK_INT(press.result, PRESS_FINISHED);
  CHECK(!press.notice);
  CHECK_INT(press.buzz, BUZZ_FULL);
}

static void check_selection_ends(void) {
  start();
  CHECK_INT(state_up_or_down(&s_state, UP).result, PRESS_NOTHING);
  for (int row = MEDITATE; row <= WATER; row++) {
    CHECK_INT(state_up_or_down(&s_state, DOWN).result, PRESS_SELECTED);
    CHECK_INT(state_slot(&s_state), row);
  }
  CHECK_INT(state_up_or_down(&s_state, DOWN).result, PRESS_NOTHING);
  CHECK_INT(state_slot(&s_state), WATER);
  CHECK_INT(state_up_or_down(&s_state, UP).result, PRESS_SELECTED);
  CHECK_INT(state_slot(&s_state), NO_SOCIAL_MEDIA);
}

// It only brings the list back; the next press is an ordinary one.
static void check_select_out_of_view(void) {
  start();
  Press press = state_select_down(&s_state, false);
  CHECK_INT(press.result, PRESS_SELECTED);
  CHECK(!press.has_buzz);
  CHECK_INT(release_select().result, PRESS_NOTHING);
  CHECK_INT(state_hold_select(&s_state).result, PRESS_NOTHING);
  CHECK_INT(state_slot(&s_state), READ);
  CHECK_INT(s_saved, 0);
  CHECK(!s_state.in_month);
  CHECK_INT(state_select_down(&s_state, true).result, PRESS_NOTHING);
  CHECK_INT(release_select().result, PRESS_LEVEL);
}

static void check_step_from(void) {
  start();
  CHECK_INT(state_step_from(&s_state, JOURNAL, DOWN).result, PRESS_SELECTED);
  CHECK_INT(state_slot(&s_state), NO_SOCIAL_MEDIA);
  CHECK_INT(state_step_from(&s_state, STRETCH, UP).result, PRESS_SELECTED);
  CHECK_INT(state_slot(&s_state), MEDITATE);
  // At an end of the list it goes to that row, and also to the selected one, which was out of view.
  CHECK_INT(state_step_from(&s_state, WATER, DOWN).result, PRESS_SELECTED);
  CHECK_INT(state_slot(&s_state), WATER);
  CHECK_INT(state_step_from(&s_state, NO_SOCIAL_MEDIA, DOWN).result, PRESS_SELECTED);
  CHECK_INT(state_slot(&s_state), WATER);
}

static void check_hold_opens_todays_month(void) {
  start();
  CHECK_INT(hold_select().result, PRESS_OPENED);
  CHECK(s_state.in_month);
  CHECK(!state_editing(&s_state));
  CHECK_INT(s_state.view.first, december(1));
  CHECK_INT(state_up_or_down(&s_state, DOWN).result, PRESS_NOTHING);
  CHECK_INT(state_up_or_down(&s_state, UP).result, PRESS_MONTH);
  CHECK_INT(s_state.view.first, day_number(2026, 11, 1));
}

// Not in the month of when the app opened, nor editing as in a month that a message closed.
static void check_hold_starts_afresh(void) {
  start();
  new_day(day_number(2027, 1, 1));
  CHECK_INT(hold_select().result, PRESS_OPENED);
  CHECK_INT(s_state.view.first, day_number(2027, 1, 1));

  start();
  open_month(READ);
  press_select();
  CHECK(state_editing(&s_state));
  remove_habit(READ);
  CHECK(!s_state.in_month);
  CHECK_INT(hold_select().result, PRESS_OPENED);
  CHECK(!state_editing(&s_state));
}

static void check_editing_steps(void) {
  start();
  open_month(READ);
  CHECK_INT(press_select().result, PRESS_EDITING);
  CHECK_INT(s_state.view.edited, december(18));
  CHECK_INT(state_up_or_down(&s_state, UP).result, PRESS_DAY);
  CHECK_INT(state_up_or_down(&s_state, UP).result, PRESS_DAY);
  CHECK_INT(s_state.view.edited, december(16));
  CHECK_INT(press_select().result, PRESS_LEVEL);
  CHECK_INT(level_of(READ, december(18)), 1);

  while (s_state.view.edited > december(1)) state_up_or_down(&s_state, UP);
  CHECK_INT(state_up_or_down(&s_state, UP).result, PRESS_MONTH);
  CHECK_INT(s_state.view.edited, day_number(2026, 11, 30));
}

static void check_back(void) {
  start();
  open_month(READ);
  state_up_or_down(&s_state, UP);
  press_select();
  CHECK(state_editing(&s_state));
  CHECK_INT(state_back(&s_state).result, PRESS_EDITING);
  CHECK(s_state.in_month && !state_editing(&s_state));
  CHECK_INT(s_state.view.first, day_number(2026, 11, 1));
  CHECK_INT(state_back(&s_state).result, PRESS_CLOSED);
  CHECK(!s_state.in_month);
  CHECK_INT(s_state.view.first, december(1));
  CHECK_INT(state_back(&s_state).result, PRESS_LEAVE);
}

// The first day was over a year ago, and clearing it takes its month out of reach.
static void check_back_after_clearing_first_day(void) {
  start();
  int32_t first = day_number(2025, 9, 24);
  replace_read(day_number(2026, 9, 9), first);
  open_month(READ);
  while (state_up_or_down(&s_state, UP).result == PRESS_MONTH) continue;
  CHECK_INT(s_state.view.first, day_number(2025, 9, 1));
  press_select();
  while (s_state.view.edited > first) state_up_or_down(&s_state, UP);
  press_select();
  press_select();
  CHECK_INT(level_of(READ, first), 0);
  CHECK_INT(s_state.view.edited, first);
  CHECK_INT(state_back(&s_state).result, PRESS_EDITING);
  CHECK_INT(s_state.view.first, day_number(2025, 12, 1));
}

static void check_refresh_keeps_selection(void) {
  start();
  state_up_or_down(&s_state, DOWN);
  remove_habit(READ);
  CHECK_INT(state_slot(&s_state), MEDITATE);
  CHECK_INT(s_state.selected, 0);
  remove_habit(MEDITATE);
  CHECK_INT(state_slot(&s_state), STRETCH);
  while (state_up_or_down(&s_state, DOWN).result == PRESS_SELECTED) continue;
  remove_habit(WATER);
  CHECK_INT(state_slot(&s_state), NO_SOCIAL_MEDIA);
}

static void check_refresh_closes_month(void) {
  start();
  open_month(MEDITATE);
  s_state.store.mask &= (uint16_t)~(1u << READ);
  CHECK(!state_refresh(&s_state));
  CHECK(s_state.in_month);
  s_state.store.mask &= (uint16_t)~(1u << MEDITATE);
  CHECK(state_refresh(&s_state));
  CHECK(!s_state.in_month);
  CHECK_INT(state_slot(&s_state), STRETCH);
  CHECK(!state_refresh(&s_state));
}

static void check_refresh_limits_month(void) {
  start();
  open_month(READ);
  new_day(day_number(2026, 11, 10));
  CHECK_INT(s_state.view.first, day_number(2026, 11, 1));
  CHECK_STR(s_state.overview.today, "2026-11-10");
}

static void check_tap(void) {
  start();
  CHECK_INT(tap(STRETCH).result, PRESS_TAPPED);
  CHECK_INT(s_state.selected, STRETCH);
  CHECK_INT(s_saved, 0);
  Press press = tap(STRETCH);
  CHECK_INT(press.result, PRESS_LEVEL);
  CHECK_INT(press.buzz, BUZZ_HALF);
  CHECK_INT(s_saved, 1);
  CHECK_INT(s_saved_slots, 1 << STRETCH);
  CHECK_INT(level_of(STRETCH, december(18)), 1);

  // Refused and unsaved ones are told as Select's.
  s_failing_slots = 1 << STRETCH;
  press = tap(STRETCH);
  CHECK_STR(press.notice, NOTICE_NOT_SAVED);
  CHECK_INT(press.buzz, BUZZ_NOT_SAVED);
}

static void check_tap_not_allowed(void) {
  start();
  CHECK_INT(tap(-1).result, PRESS_NOTHING);
  CHECK_INT(tap(SAMPLE_HABITS).result, PRESS_NOTHING);
  int32_t yesterday = december(17);
  Saver saver = {.settle = settle, .save = save};
  CHECK_INT(state_tap(&s_state, READ, yesterday, &saver).result, PRESS_NOTHING);
  CHECK_INT(state_hold(&s_state, READ, yesterday).result, PRESS_NOTHING);
  remove_habit(MEDITATE);
  CHECK_INT(tap(MEDITATE).result, PRESS_NOTHING);
  CHECK_INT(state_hold(&s_state, MEDITATE, december(18)).result, PRESS_NOTHING);
  CHECK_INT(s_state.selected, 0);
  open_month(0);
  CHECK_INT(tap(READ).result, PRESS_NOTHING);
  CHECK_INT(state_hold(&s_state, READ, december(18)).result, PRESS_NOTHING);
  CHECK_INT(s_saved, 0);
}

static void check_finger_held(void) {
  start();
  // A Select that is still down stays without effect.
  state_select_down(&s_state, true);
  Press press = state_hold(&s_state, WATER, december(18));
  CHECK_INT(press.result, PRESS_OPENED);
  CHECK(press.has_buzz);
  CHECK_INT(press.buzz, BUZZ_HELD);
  CHECK(s_state.in_month);
  CHECK_INT(state_slot(&s_state), WATER);
  CHECK_INT(s_state.view.first, december(1));
  state_back(&s_state);
  CHECK_INT(release_select().result, PRESS_NOTHING);
  CHECK_INT(s_saved, 0);
}

static void check_swipe_month(void) {
  start();
  CHECK_INT(state_swipe_month(&s_state, UP).result, PRESS_NOTHING);
  open_month(READ);
  press_select();
  CHECK_INT(state_swipe_month(&s_state, DOWN).result, PRESS_NOTHING);
  CHECK_INT(s_state.view.edited, december(18));
  CHECK_INT(state_swipe_month(&s_state, UP).result, PRESS_MONTH);
  CHECK(!state_editing(&s_state));
  CHECK_INT(s_state.view.first, day_number(2026, 11, 1));
  CHECK_INT(state_up_or_down(&s_state, UP).result, PRESS_MONTH);
  CHECK_INT(s_state.view.first, day_number(2026, 10, 1));
  CHECK_INT(s_saved, 0);
}

static void check_tap_day(void) {
  start();
  CHECK_INT(state_tap_day(&s_state, december(16)).result, PRESS_NOTHING);
  CHECK(!state_editing(&s_state));
  open_month(READ);
  CHECK_INT(state_tap_day(&s_state, NO_DAY).result, PRESS_NOTHING);
  CHECK(!state_editing(&s_state));
  Press press = state_tap_day(&s_state, december(16));
  CHECK_INT(press.result, PRESS_EDITING);
  CHECK(!press.has_buzz);
  CHECK_INT(s_state.view.edited, december(16));
  CHECK_INT(state_tap_day(&s_state, december(16)).result, PRESS_NOTHING);
  CHECK_INT(state_tap_day(&s_state, NO_DAY).result, PRESS_NOTHING);
  CHECK_INT(s_state.view.edited, december(16));
  press = state_tap_day(&s_state, december(11));
  CHECK_INT(press.result, PRESS_DAY);
  CHECK(!press.has_buzz);
  CHECK_INT(s_state.view.edited, december(11));
  CHECK_INT(state_tap_day(&s_state, december(25)).result, PRESS_DAY);
  CHECK_INT(s_state.view.edited, december(18));
  CHECK_INT(state_tap_day(&s_state, december(31)).result, PRESS_NOTHING);
  CHECK_INT(s_settled, 0);
  CHECK_INT(s_saved, 0);
}

static void check_tap_day_refused(void) {
  start();
  int32_t first = day_number(2025, 8, 5);
  replace_read(first, december(18));
  open_month(READ);
  while (state_up_or_down(&s_state, UP).result == PRESS_MONTH) continue;
  check_refused(state_tap_day(&s_state, first), "Too old to change");
  CHECK(!state_editing(&s_state));

  start();
  int32_t added = day_number(2028, 1, 22);
  replace_read(added, added);
  open_month(READ);
  check_refused(state_tap_day(&s_state, december(16)), "Wrong date? Not saved");
  CHECK(!state_editing(&s_state));
  CHECK_INT(s_saved, 0);
}

// Only the day under the cursor, and only while there is one.
static void check_hold_day(void) {
  start();
  CHECK_INT(hold_day(december(18)).result, PRESS_NOTHING);
  CHECK_INT(hold_day(NO_DAY).result, PRESS_NOTHING);
  open_month(READ);
  CHECK_INT(hold_day(december(18)).result, PRESS_NOTHING);
  CHECK_INT(hold_day(NO_DAY).result, PRESS_NOTHING);
  state_tap_day(&s_state, december(16));
  CHECK_INT(hold_day(december(17)).result, PRESS_NOTHING);
  CHECK_INT(hold_day(NO_DAY).result, PRESS_NOTHING);
  CHECK_INT(s_saved, 0);

  static const Buzz BUZZES[] = {BUZZ_HALF, BUZZ_FULL, BUZZ_HELD}; // the last one clears
  for (int i = 0; i < 3; i++) {
    Press press = hold_day(december(16));
    CHECK_INT(press.result, PRESS_LEVEL);
    CHECK(press.has_buzz);
    CHECK_INT(press.buzz, BUZZES[i]);
    CHECK(!press.notice);
    CHECK_INT(level_of(READ, december(16)), (i + 1) % 3);
    CHECK_INT(s_saved, i + 1);
    CHECK_INT(s_saved_slots, 1 << READ);
    CHECK_INT(s_state.view.edited, december(16));
  }
}

static void check_hold_day_not_saved(void) {
  start();
  open_month(READ);
  state_tap_day(&s_state, december(17));
  s_failing_slots = 1 << READ;
  Press press = hold_day(december(17)); // 2 to 0
  CHECK_INT(press.result, PRESS_LEVEL);
  CHECK_STR(press.notice ? press.notice : "", NOTICE_NOT_SAVED);
  CHECK_INT(press.buzz, BUZZ_NOT_SAVED);
  CHECK_INT(level_of(READ, december(17)), 0);

  new_day(december(19));
  state_tap_day(&s_state, december(19));
  s_settles = false;
  check_refused(hold_day(december(19)), NOTICE_NOT_SAVED);
  CHECK_INT(level_of(READ, december(19)), 0);
  CHECK_INT(s_saved, 1);
}

// The day and the habits that every test starts with.
static void start(void) {
  s_settles = true;
  s_failing_slots = 0;
  s_settled = s_saved = 0;
  s_saved_slots = 0;
  state_start(&s_state, december(18));
  sample_store(&s_state.store, december(18));
  CHECK(!state_refresh(&s_state));
}

static int32_t december(int day) {
  return day_number(2026, 12, day);
}

static void new_day(int32_t today) {
  s_state.today = today;
  state_refresh(&s_state);
}

static void remove_habit(int slot) {
  s_state.store.mask &= (uint16_t)~(1u << slot);
  state_refresh(&s_state);
}

// Read, with one done day.
static void replace_read(int32_t added, int32_t done) {
  Habit *habit = &s_state.store.habits[READ];
  store_default_habit(habit, READ, added);
  habit_set_level(habit, done, 1);
  state_refresh(&s_state);
}

static void open_month(int row) {
  while (s_state.selected < row) state_up_or_down(&s_state, DOWN);
  CHECK_INT(hold_select().result, PRESS_OPENED);
}

static Press select_row(int row) {
  while (s_state.selected < row) state_up_or_down(&s_state, DOWN);
  return press_select();
}

static Press press_select(void) {
  if (!s_state.in_month) state_select_down(&s_state, true);
  return release_select();
}

static Press release_select(void) {
  return state_select(&s_state, &(Saver){.settle = settle, .save = save});
}

static Press hold_select(void) {
  state_select_down(&s_state, true);
  return state_hold_select(&s_state);
}

static Press tap(int slot) {
  return state_tap(&s_state, slot, s_state.today, &(Saver){.settle = settle, .save = save});
}

static Press hold_day(int32_t day) {
  return state_hold_day(&s_state, day, &(Saver){.settle = settle, .save = save});
}

static bool settle(const Store *store, int slot) {
  CHECK(store == &s_state.store);
  CHECK_INT(slot, state_slot(&s_state));
  s_settled++;
  return s_settles;
}

static bool save(const Store *store, uint16_t slots) {
  CHECK(store == &s_state.store);
  s_saved++;
  s_saved_slots = slots;
  s_saved_level = habit_level(&store->habits[state_slot(&s_state)], s_state.today);
  return !(slots & s_failing_slots);
}

static int level_of(int slot, int32_t day) {
  return habit_level(&s_state.store.habits[slot], day);
}

static void check_refused(Press press, const char *notice) {
  CHECK_INT(press.result, PRESS_NOTHING);
  CHECK_STR(press.notice ? press.notice : "", notice);
  CHECK(press.has_buzz);
  CHECK_INT(press.buzz, BUZZ_NOT_SAVED);
}
