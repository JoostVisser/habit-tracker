#include "check.h"
#include "overview.h"
#include "settings.h"
#include "sample_habits.h"

#define TODAY 20805

static Store seeded(void) {
  Store store;
  sample_store(&store, TODAY);
  return store;
}

static bool same_habit(const Store *a, const Store *b, int slot) {
  return store_has(a, slot) == store_has(b, slot) &&
         memcmp(&a->habits[slot], &b->habits[slot], sizeof(Habit)) == 0;
}

static SettingsMessage message(void) {
  return (SettingsMessage){.has_format = true, .format = 1};
}

// What the page sends for "Run" with its own defaults, to a watch without habits.
static void check_first_habit(void) {
  Store store = {0};
  SettingsMessage m = message();
  m.slots[0] = (SlotSettings){.name = "Run", .color = "red", .has_max_level = true, .max_level = 1};
  SettingsResult r = settings_apply(&store, &m, TODAY);
  CHECK_INT(r.added, 1);
  CHECK_INT(store.mask, 1);
  Habit expected = {.name = "Run", .color = color_index("red"), .max_level = 1, .start = TODAY, .anchor = TODAY};
  CHECK(memcmp(&store.habits[0], &expected, sizeof(expected)) == 0);
  CHECK_INT(habit_since(&store.habits[0]), TODAY);
}

static SettingsResult apply_steps(Store *store, int max_level) {
  SettingsMessage m = message();
  m.slots[0] = (SlotSettings){.name = "Read", .has_max_level = true, .max_level = max_level};
  return settings_apply(store, &m, TODAY);
}

// A day done with one step is full with two. The same message again, as after a Save that was cut
// off, leaves a day that was set to half in between.
static void check_done_day_stays_full(void) {
  Store store = seeded();
  apply_steps(&store, 1);
  Habit *habit = &store.habits[0];
  habit_set_level(habit, TODAY, 0);
  habit_cycle_level(habit, TODAY);
  const Habit before = *habit;
  CHECK_INT(apply_steps(&store, 2).changed, 1);
  CHECK(memcmp(habit->days, before.days, DAYS_BYTES) == 0);
  CHECK_INT(habit_level(habit, TODAY), 2);

  habit_set_level(habit, TODAY - 1, 1);
  CHECK_INT(apply_steps(&store, 2).touched, 0);
  CHECK_INT(habit_level(habit, TODAY - 1), 1);
  CHECK_INT(habit_level(habit, TODAY), 2);
}

static int shown_level(const Store *store, int32_t day) {
  static Overview overview;
  overview_build(&overview, store, day);
  return overview.habits[0].level;
}

// Half days show as done with one step, and are half again with two.
static void check_half_days_come_back(void) {
  Store store = seeded();
  Habit *habit = &store.habits[0];
  habit_set_level(habit, TODAY - 1, 1);
  habit_set_level(habit, TODAY, 2);
  const Habit before = *habit;
  for (int max_level = 1; max_level <= 2; max_level++) {
    CHECK_INT(apply_steps(&store, max_level).changed, 1);
    CHECK(memcmp(habit->days, before.days, DAYS_BYTES) == 0);
    CHECK_INT(shown_level(&store, TODAY - 1), 1);
    CHECK_INT(shown_level(&store, TODAY), max_level);
  }
}

int main(void) {
  check_first_habit();
  check_done_day_stays_full();
  check_half_days_come_back();
  const Store seed = seeded();

  // A new name keeps the slot's levels; other slots don't change.
  Store store = seed;
  SettingsMessage m = message();
  m.slots[0].name = "  Read more ";
  SettingsResult r = settings_apply(&store, &m, TODAY);
  CHECK_INT(r.changed, 1);
  CHECK_INT(r.touched, 1);
  CHECK_STR(store.habits[0].name, "Read more");
  CHECK_INT(store.habits[0].color, seed.habits[0].color);
  CHECK(memcmp(store.habits[0].days, seed.habits[0].days, DAYS_BYTES) == 0);
  for (int i = 1; i < SLOTS; i++) CHECK(same_habit(&store, &seed, i));

  // An empty name clears the slot and its history.
  store = seed;
  m = message();
  m.slots[2].name = "";
  r = settings_apply(&store, &m, TODAY);
  CHECK_INT(r.removed, 1);
  CHECK(!store_has(&store, 2));
  for (int i = 0; i < DAYS_BYTES; i++) CHECK_INT(store.habits[2].days[i], 0);

  // A name in an empty slot starts an empty habit, with its colour or the slot's default.
  store = seed;
  m = message();
  m.slots[6].name = "Floss";
  r = settings_apply(&store, &m, TODAY);
  CHECK_INT(r.added, 1);
  CHECK(store_has(&store, 6));
  CHECK_INT(store.habits[6].color, color_index("red"));
  CHECK_INT(habit_level(&store.habits[6], TODAY), 0);
  CHECK_INT(store.habits[6].anchor, TODAY);
  CHECK_INT(store.habits[6].start, TODAY);
  store = seed;
  m.slots[6].color = "teal";
  settings_apply(&store, &m, TODAY);
  CHECK_INT(store.habits[6].color, color_index("teal"));

  // The day it was added stays through a new name, colour and number of steps. Removed and added
  // again, the habit starts on the new day.
  store = seed;
  m = message();
  m.slots[6].name = "Floss";
  settings_apply(&store, &m, TODAY);
  m.slots[6] = (SlotSettings){.name = "Teeth", .color = "blue", .has_max_level = true, .max_level = 2};
  CHECK_INT(settings_apply(&store, &m, 20850).changed, 1);
  CHECK_INT(store.habits[6].start, TODAY);
  m.slots[6].name = "";
  settings_apply(&store, &m, 20900);
  m.slots[6].name = "Teeth";
  CHECK_INT(settings_apply(&store, &m, 20900).added, 1);
  CHECK_INT(store.habits[6].start, 20900);

  // A slot whose record can't be read takes no settings; only removing it frees the slot.
  store = seed;
  store.mask &= (uint16_t)~4;
  store.unreadable = 4;
  memset(&store.habits[2], 0, sizeof(Habit));
  const Store damaged = store;
  m = message();
  m.slots[2] = (SlotSettings){.name = "Stretch", .color = "red", .has_max_level = true, .max_level = 1};
  r = settings_apply(&store, &m, TODAY);
  CHECK_INT(r.touched, 0);
  CHECK(memcmp(&store, &damaged, sizeof(store)) == 0);
  m.slots[2].name = " ";
  r = settings_apply(&store, &m, TODAY);
  CHECK_INT(r.removed, 1);
  CHECK_INT(r.touched, 4);
  CHECK_INT(store.unreadable, 0);
  CHECK(!store_has(&store, 2));
  m.slots[2].name = "Stretch";
  CHECK_INT(settings_apply(&store, &m, TODAY).added, 1);

  // Unknown colour, and steps outside 1..2.
  store = seed;
  m = message();
  m.slots[0] = (SlotSettings){.name = "Read", .color = "magenta", .has_max_level = true, .max_level = 5};
  m.slots[1] = (SlotSettings){.name = "Meditate", .has_max_level = true, .max_level = 0};
  settings_apply(&store, &m, TODAY);
  CHECK_INT(store.habits[0].color, COLOR_UNKNOWN);
  CHECK_INT(store.habits[0].max_level, 2);
  CHECK_INT(store.habits[1].max_level, 1);
  CHECK_INT(parse_max_level("2"), 2);
  CHECK_INT(parse_max_level("x"), 1);

  // A slot without a name in the message stays as it is, whatever else is sent for it.
  store = seed;
  m = message();
  m.slots[0].color = "red";
  r = settings_apply(&store, &m, TODAY);
  CHECK_INT(r.touched, 0);
  CHECK(same_habit(&store, &seed, 0));

  // The same values again change nothing.
  m = message();
  m.slots[0] = (SlotSettings){.name = "Read", .color = "purple", .has_max_level = true, .max_level = 2};
  CHECK_INT(settings_apply(&store, &m, TODAY).touched, 0);

  // Without format 1 the message is ignored. A message with the key numbers of an earlier build
  // arrives like this: the watch finds no format in it.
  for (int format = 0; format <= 2; format += 2) {
    store = seed;
    m = message();
    m.has_format = format != 0;
    m.format = format;
    m.slots[0].name = "Other";
    CHECK(settings_apply(&store, &m, TODAY).ignored);
    CHECK(memcmp(&store, &seed, sizeof(store)) == 0);
  }

  // A message with only the format is accepted and changes nothing.
  store = seed;
  m = message();
  r = settings_apply(&store, &m, TODAY);
  CHECK(!r.ignored);
  CHECK_INT(r.touched, 0);
  CHECK(memcmp(&store, &seed, sizeof(store)) == 0);

  // Slots 9 and 10 hold a habit like the others; a message without them, from an earlier settings
  // page, leaves them and the header as they are.
  store = seed;
  m = message();
  m.slots[8].name = "Floss";
  m.slots[9].name = "Draw";
  m.has_header = true;
  m.header = HEADER_NONE;
  r = settings_apply(&store, &m, TODAY);
  CHECK_INT(r.added, 2);
  CHECK_INT(r.touched, 0x300);
  CHECK(r.meta_changed);
  CHECK_INT(store.header, HEADER_NONE);
  CHECK_INT(store.habits[8].color, color_index("purple"));
  CHECK_INT(store.habits[9].color, color_index("teal"));
  const Store ten = store;
  m = message();
  for (int i = 0; i < 8; i++) m.slots[i] = (SlotSettings){.name = i == 0 ? "Read more" : ""};
  r = settings_apply(&store, &m, TODAY);
  CHECK_INT(r.touched, 0x3f); // slots 7 and 8 were empty
  CHECK(!r.meta_changed);
  CHECK(same_habit(&store, &ten, 8) && same_habit(&store, &ten, 9));
  CHECK_INT(store.header, HEADER_NONE);

  // A header that isn't one leaves the stored one; the same one again is no change.
  const int32_t headers[] = {7, -1, HEADER_VALUES, 256, HEADER_NONE};
  for (int i = 0; i < 5; i++) {
    m = message();
    m.has_header = true;
    m.header = headers[i];
    CHECK(!settings_apply(&store, &m, TODAY).meta_changed);
    CHECK_INT(store.header, HEADER_NONE);
  }
  m.header = HEADER_DOTS;
  CHECK(settings_apply(&store, &m, TODAY).meta_changed);
  CHECK_INT(store.header, HEADER_DOTS);

  // The week start in the same way; without it the stored one stays.
  const int32_t starts[] = {WEEK_FROM_SUNDAY, WEEK_FROM_SATURDAY, WEEK_FROM_MONDAY, WEEK_FROM_SUNDAY};
  for (int i = 0; i < 4; i++) {
    m = message();
    m.has_week_start = true;
    m.week_start = starts[i];
    r = settings_apply(&store, &m, TODAY);
    CHECK(r.meta_changed);
    CHECK_INT(r.touched, 0);
    CHECK_INT(store.week_start, starts[i]);
  }
  const int32_t others[] = {3, -1, 7, 256, 256 + WEEK_FROM_SATURDAY, WEEK_FROM_SUNDAY};
  for (int i = 0; i < 6; i++) {
    m.week_start = others[i];
    CHECK(!settings_apply(&store, &m, TODAY).meta_changed);
    CHECK_INT(store.week_start, WEEK_FROM_SUNDAY);
  }
  m = message();
  CHECK(!settings_apply(&store, &m, TODAY).meta_changed);
  CHECK_INT(store.week_start, WEEK_FROM_SUNDAY);

  // And the list's days.
  const int32_t lists[] = {LIST_THIS_WEEK, LIST_LAST_DAYS, LIST_THIS_WEEK};
  for (int i = 0; i < 3; i++) {
    m = message();
    m.has_list_days = true;
    m.list_days = lists[i];
    r = settings_apply(&store, &m, TODAY);
    CHECK(r.meta_changed);
    CHECK_INT(r.touched, 0);
    CHECK_INT(store.list_days, lists[i]);
    CHECK_INT(store.week_start, WEEK_FROM_SUNDAY);
  }
  const int32_t no_lists[] = {LIST_VALUES, -1, 256, LIST_THIS_WEEK};
  for (int i = 0; i < 4; i++) {
    m.list_days = no_lists[i];
    CHECK(!settings_apply(&store, &m, TODAY).meta_changed);
    CHECK_INT(store.list_days, LIST_THIS_WEEK);
  }
  m = message();
  CHECK(!settings_apply(&store, &m, TODAY).meta_changed);
  CHECK_INT(store.list_days, LIST_THIS_WEEK);

  // And the text size.
  const int32_t sizes[] = {TEXT_SMALLER, TEXT_REGULAR, TEXT_LARGER, TEXT_AUTO, TEXT_LARGER};
  for (int i = 0; i < 5; i++) {
    m = message();
    m.has_text_size = true;
    m.text_size = sizes[i];
    r = settings_apply(&store, &m, TODAY);
    CHECK(r.meta_changed);
    CHECK_INT(r.touched, 0);
    CHECK_INT(store.text_size, sizes[i]);
    CHECK_INT(store.list_days, LIST_THIS_WEEK);
  }
  const int32_t no_sizes[] = {TEXT_VALUES, -1, 256, TEXT_LARGER};
  for (int i = 0; i < 4; i++) {
    m.text_size = no_sizes[i];
    CHECK(!settings_apply(&store, &m, TODAY).meta_changed);
    CHECK_INT(store.text_size, TEXT_LARGER);
  }
  // The rest of a message with an unknown size is applied.
  m.text_size = TEXT_VALUES;
  m.has_list_days = true;
  m.list_days = LIST_LAST_DAYS;
  CHECK(settings_apply(&store, &m, TODAY).meta_changed);
  CHECK_INT(store.list_days, LIST_LAST_DAYS);
  m = message();
  CHECK(!settings_apply(&store, &m, TODAY).meta_changed);
  CHECK_INT(store.text_size, TEXT_LARGER);

  // Names are cut to 48 bytes without splitting a character: 47 bytes, then a two-byte é.
  store = seed;
  m = message();
  m.slots[0].name = "xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxé";
  settings_apply(&store, &m, TODAY);
  CHECK_INT(strlen(store.habits[0].name), 47);
  return checks_done("settings");
}
