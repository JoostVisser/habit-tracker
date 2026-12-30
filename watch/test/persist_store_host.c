#include "persist_store.h"

#include <pebble.h>

#include "../demo/demo.h"
#include "check.h"
#include "month.h"
#include "overview.h"
#include "progress.h"
#include "settings.h"
#include "storage.h"
#include "streaks.h"

#define TODAY 20805

static const char *const NAMES[] = {"Read", "Meditate", "Stretch", "Journal", "No social media", "Water"};

static void check_format(void);
static void check_storage_not_opened(void);
static void check_missed_record(void);
static void check_start_day(void);
static void check_days_away(void);
static void check_wrong_clock(void);
static void check_long_streak(void);
static void check_unreadable(void);
static void check_meta_lost(void);
static void check_first_launch(void);
static void check_first_launch_cut_off(void);
static void check_first_launch_without_storage(void);
static void check_first_launch_without_meta(void);
static void check_only_habit_missed(void);
static void check_last_habit_removed(void);
static void check_old_records(void);
static void put_trial_records(void);
static void put_version_2_records(void);
static void check_failed_writes(void);
static void check_one_unsaved_habit(void);
static void check_unsaved_header(void);
static void check_choices(void);
static ImportResult import_backup(uint32_t id);
static ImportResult import_two(uint32_t id);
static void check_ten_after_restart(void);
static void check_first_archived_day(void);
static void check_undone_day_leaves(void);
static void check_long_history(void);
static void check_pauses(void);
static void check_edit_moves_window(void);
static void check_archive_before_start(void);
static void check_filled_in_days_after_wrong_clock(void);
static void check_start_after_failed_write(void);
static void check_new_habit_without_archive(void);
static void check_edit_after_cut_off(void);
static void check_archive_write_fails(void);
static void check_archive_unreadable(void);
static void check_archive_unreadable_once(void);
static void check_one_of_two_blocks_unreadable(void);
static void check_archive_missed(void);
static void check_archive_not_opened(void);
static void check_archive_unreadable_then_missed(void);
static void check_remove_with_archive(void);
static void check_remove_fails(void);
static void check_remove_unreadable_with_archive(void);
static void check_leftover_archive(void);
static void check_short_meta(void);
static void check_import(void);
static void check_import_cut_off(void);
static void check_import_write_fails(void);
static void check_import_meta_fails(void);
static void check_restart_after_doubtful_switch(void);
static void check_import_after_doubtful_switch(void);
static void check_import_twice(void);
static void check_second_side_in_use(void);
static void check_meta_lost_and_habit_missed(void);
static void check_meta_lost_on_second_side(void);
static void check_import_clearing_fails(void);
static void check_import_refused(void);
static void check_import_needs_meta(void);
static void check_first_launch_id(void);
static void check_demo(int days, int archives);
static void check_demo_once(void);
static void check_demo_cut_off(void);
static void check_seeds_again(int32_t today, int days, int32_t build, const void *expected);

static void check_writes(uint32_t first, uint32_t second, uint32_t third);
static bool rename_slot(Store *store, int slot, const char *name, int32_t today);
static void add_read(Store *store, int32_t day);
static void press_daily(Store *store, int32_t first, int32_t last);
static int archive_records(int slot);

time_t fake_time(time_t *tloc) {
  (void)tloc; // persist_store.c passes none
  return 1797580800;
}

int main(void) {
  check_format();
  check_storage_not_opened();
  check_missed_record();
  check_start_day();
  check_days_away();
  check_wrong_clock();
  check_long_streak();
  check_unreadable();
  check_meta_lost();
  check_first_launch();
  check_first_launch_cut_off();
  check_first_launch_without_storage();
  check_first_launch_without_meta();
  check_only_habit_missed();
  check_last_habit_removed();
  check_old_records();
  check_failed_writes();
  check_one_unsaved_habit();
  check_unsaved_header();
  check_choices();
  check_ten_after_restart();
  check_first_archived_day();
  check_undone_day_leaves();
  check_long_history();
  check_pauses();
  check_edit_moves_window();
  check_archive_before_start();
  check_filled_in_days_after_wrong_clock();
  check_start_after_failed_write();
  check_new_habit_without_archive();
  check_edit_after_cut_off();
  check_archive_write_fails();
  check_archive_unreadable();
  check_archive_unreadable_once();
  check_one_of_two_blocks_unreadable();
  check_archive_missed();
  check_archive_not_opened();
  check_archive_unreadable_then_missed();
  check_remove_with_archive();
  check_remove_fails();
  check_remove_unreadable_with_archive();
  check_leftover_archive();
  check_short_meta();
  check_import();
  check_import_cut_off();
  check_import_write_fails();
  check_import_meta_fails();
  check_restart_after_doubtful_switch();
  check_import_after_doubtful_switch();
  check_import_twice();
  check_second_side_in_use();
  check_meta_lost_on_second_side();
  check_meta_lost_and_habit_missed();
  check_import_clearing_fails();
  check_import_refused();
  check_import_needs_meta();
  check_first_launch_id();
  check_demo(120, 0);
  check_demo(1100, 15);
  check_demo_once();
  check_demo_cut_off();
  return checks_done("persist_store");
}

// Which of keys `first` to `last` hold the same bytes as in `before`.
static bool same_keys(const void *before, int first, int last) {
  size_t key = sizeof(s_keys[0]);
  return memcmp((const uint8_t *)before + (size_t)first * key, &s_keys[first],
                (size_t)(last - first + 1) * key) == 0;
}

// The six sample habits, with a carry on the second.
static Store stored_habits(void) {
  Store store;
  sample_store(&store, TODAY);
  store.habits[1].carry = 7;
  store.habits[1].longest_before = 300;
  return store;
}

static void put_records(void) {
  static Store store;
  store = stored_habits();
  for (int i = 0; i < 6; i++) {
    uint8_t bytes[HABIT_BYTES_MAX];
    int size = encode_habit(&store.habits[i], bytes);
    put(40 + (uint32_t)i, bytes, size);
  }
  put(3, (const uint8_t[]){3, 0}, 2);
}

// The slots in `slots` hold what put_records wrote, and no other slot holds a habit.
static void check_habits(const Store *store, uint16_t slots) {
  static Store expected;
  expected = stored_habits();
  CHECK_INT(store->mask, slots);
  for (int i = 0; i < 6; i++) {
    if (!((slots >> i) & 1)) continue;
    CHECK_STR(store->habits[i].name, NAMES[i]);
    CHECK(memcmp(&store->habits[i], &expected.habits[i], sizeof(Habit)) == 0);
  }
}

static void check_format(void) {
  empty_storage();
  static Store store;
  sample_store(&store, TODAY);
  store.habits[0] = sample_habit(0, TODAY);
  store.habits[0].days[91] = 0xe4;
  CHECK(persist_save(&store, 1));
  CHECK_INT(s_keys[40].size, 107);
  const uint8_t head[] = {3, 6, 2, 0x45, 0x51, 0x45, 0x51, 0, 0, 0, 0};
  CHECK(memcmp(s_keys[40].bytes, head, sizeof(head)) == 0);
  CHECK(memcmp(s_keys[40].bytes + 11, store.habits[0].days, 92) == 0);
  CHECK(memcmp(s_keys[40].bytes + 103, "Read", 4) == 0);

  memset(store.habits[0].name, 'x', NAME_BYTES);
  CHECK(persist_save(&store, 1));
  CHECK_INT(s_keys[40].size, 151);
  CHECK_INT(s_writes, 2);

  store.header = HEADER_NONE;
  CHECK(persist_save_meta(&store));
  CHECK_INT(s_keys[3].size, META_BYTES);
  CHECK_INT(s_keys[3].bytes[0], 3);
  CHECK_INT(s_keys[3].bytes[1], 1);
  static Store read;
  CHECK_INT(persist_load(&read), LOADED);
  CHECK_INT(read.header, HEADER_NONE);
  CHECK_INT(read.mask, 1);
}

// "Not there" and "can't look" differ: nothing is written, and there are no sample habits.
static void check_storage_not_opened(void) {
  static Store store;
  empty_storage();
  put_records();
  static uint8_t before[sizeof(s_keys)];
  memcpy(before, s_keys, sizeof(s_keys));
  s_unopened = true;
  CHECK_INT(persist_load(&store), LOAD_FAILED);
  CHECK_INT(store.mask, 0);
  s_unopened = false; // the storage works again, but this run doesn't know what is in it
  SettingsMessage message = {.has_format = true, .format = 1};
  for (int i = 0; i < SLOTS; i++) message.slots[i].name = i < 6 ? NAMES[i] : "";
  CHECK(!persist_save(&store, settings_apply(&store, &message, TODAY).touched));
  CHECK(!persist_save_meta(&store));
  message.slots[6].name = "Floss"; // not even in a slot that is empty
  CHECK(!persist_save(&store, settings_apply(&store, &message, TODAY).touched));
  CHECK_INT(s_writes, 0);
  CHECK(same_keys(before, 0, KEYS - 1));
  // A day later that change is still waiting: it isn't written before the window moves either.
  CHECK(!persist_settle(&store, 6));
  CHECK_INT(s_writes, 0);
  CHECK(same_keys(before, 0, KEYS - 1));
  CHECK_INT(persist_load(&store), LOADED);
  check_habits(&store, 0x3f);
}

// A record missed at the start is not written over, or deleted, by what the page sends.
static void check_missed_record(void) {
  static Store store;
  empty_storage();
  put_records();
  persist_load(&store);
  static uint8_t before[sizeof(s_keys)];
  memcpy(before, s_keys, sizeof(s_keys));
  s_missed = 42;
  CHECK_INT(persist_load(&store), LOADED);
  CHECK_INT(store.mask, 0x3b);
  s_missed = -1;
  SettingsMessage message = {.has_format = true, .format = 1};
  message.slots[2].name = "Stretch";
  CHECK(!persist_save(&store, settings_apply(&store, &message, TODAY).touched));
  CHECK(same_keys(before, 0, KEYS - 1));
  message.slots[2].name = "";
  CHECK(!persist_save(&store, settings_apply(&store, &message, TODAY).touched));
  CHECK(same_keys(before, 0, KEYS - 1));
  CHECK_INT(persist_load(&store), LOADED);
  check_habits(&store, 0x3f);

  // Nor while the storage can't be opened, or by a later try.
  message.slots[2].name = "Stretch";
  s_missed = 42;
  persist_load(&store);
  s_missed = -1;
  s_unopened = true;
  CHECK(!persist_save(&store, settings_apply(&store, &message, TODAY).touched));
  s_unopened = false;
  CHECK(persist_save(&store, 1)); // a Select on another habit
  CHECK(!persist_all_saved());
  CHECK(same_keys(before, 0, KEYS - 1));

  // Nor when the second look misses it once more (it asks twice), or misses it and the write fails.
  for (int misses = 2; misses <= 3; misses++) {
    s_missed = 42;
    s_misses = misses;
    s_failing_write = 42;
    persist_load(&store);
    if (misses == 2) s_failing_write = -1;
    CHECK(!persist_save(&store, settings_apply(&store, &message, TODAY).touched));
    s_failing_write = -1;
    CHECK_INT(s_misses, 0);
    CHECK(persist_save(&store, 1));
    CHECK(!persist_all_saved());
    CHECK(same_keys(before, 0, KEYS - 1));
  }

  // A slot that is empty takes a new habit, and later changes to it.
  message.slots[2].name = NULL;
  message.slots[6].name = "Floss";
  CHECK(persist_save(&store, settings_apply(&store, &message, TODAY).touched));
  habit_set_level(&store.habits[6], TODAY, 1);
  CHECK(persist_save(&store, 0x40));
  CHECK_INT(persist_load(&store), LOADED);
  CHECK_INT(habit_level(&store.habits[6], TODAY), 1);
}

// The day a habit was added stays when its window moves, and when the app starts again.
static void check_start_day(void) {
  empty_storage();
  static Store store;
  persist_load(&store);
  SettingsMessage message = {.has_format = true, .format = 1};
  message.slots[6].name = "Floss";
  CHECK(persist_save(&store, settings_apply(&store, &message, TODAY).touched));
  CHECK_INT(persist_load(&store), LOADED);
  CHECK_INT(store.habits[6].start, TODAY);
  CHECK_INT(store.habits[6].anchor, TODAY);

  CHECK(habit_cycle_level(&store.habits[6], TODAY + 1));
  CHECK(persist_save(&store, 0x40));
  CHECK_INT(persist_load(&store), LOADED);
  CHECK_INT(store.habits[6].start, TODAY);
  CHECK_INT(store.habits[6].anchor, TODAY + 1);
}

static void check_days_away(void) {
  empty_storage();
  put_samples(TODAY);
  static Store store;
  persist_load(&store);
  s_writes = 0;
  CHECK_INT(persist_load(&store), LOADED);
  CHECK_INT(s_writes, 0);
  for (int i = 0; i < 6; i++) {
    for (int32_t day = TODAY + 1; day <= TODAY + 3; day++) {
      CHECK_INT(habit_level(&store.habits[i], day), 0);
    }
  }
  CHECK_INT(habit_level(&store.habits[0], TODAY), 1);

  // Select writes that habit's record, once, and no other habit's day moves.
  static uint8_t before[sizeof(s_keys)];
  memcpy(before, s_keys, sizeof(s_keys));
  CHECK(habit_cycle_level(&store.habits[0], TODAY + 3));
  CHECK(persist_save(&store, 1));
  CHECK_INT(s_writes, 1);
  CHECK_INT(s_keys[40].bytes[3], 0x48);
  CHECK_INT(s_keys[40].bytes[4], 0x51);
  CHECK(same_keys(before, 0, 39));
  CHECK(same_keys(before, 41, KEYS - 1));
}

static void check_wrong_clock(void) {
  empty_storage();
  put_samples(TODAY);
  static Store store, ahead, back;
  persist_load(&store);
  s_writes = 0;
  CHECK_INT(persist_load(&ahead), LOADED);
  CHECK_INT(habit_level(&ahead.habits[0], TODAY + 365), 0);
  CHECK_INT(persist_load(&back), LOADED);
  CHECK(memcmp(&back, &store, sizeof(store)) == 0);
  CHECK_INT(s_writes, 0);
}

// 400 days in a row, with a restart after every write.
static void check_long_streak(void) {
  empty_storage();
  put_samples(TODAY);
  static Store store;
  persist_load(&store);
  store.habits[0] = sample_habit(0, TODAY);
  for (int32_t day = TODAY; day < TODAY + 400; day++) {
    habit_set_level(&store.habits[0], day, 1);
    CHECK(persist_save(&store, 1));
    CHECK_INT(persist_load(&store), LOADED);
    CHECK_INT(habit_streaks(&store.habits[0], day).current, day - TODAY + 1);
    CHECK_INT(store.habits[0].start, TODAY);
  }
  CHECK_INT(habit_streaks(&store.habits[0], TODAY + 399).longest, 400);
}

static void check_unreadable(void) {
  for (int damage = 0; damage < 4; damage++) {
    empty_storage();
    put_samples(TODAY);
    static Store store;
    persist_load(&store);
    if (damage == 0) s_keys[42].bytes[0] = 4;
    if (damage == 1) s_keys[42].size = 50;
    if (damage == 2) s_failing_read = 42;
    if (damage == 3) {
      memset(s_keys[42].bytes + s_keys[42].size, 'x', (size_t)(200 - s_keys[42].size));
      s_keys[42].size = 200;
    }
    static uint8_t before[sizeof(s_keys)];
    memcpy(before, s_keys, sizeof(s_keys));
    s_writes = 0;
    CHECK_INT(persist_load(&store), LOADED);
    CHECK_INT(store.mask, 0x3b);
    CHECK_INT(store.unreadable, 4);
    CHECK_STR(store.habits[3].name, "Journal");
    CHECK_INT(s_writes, 0);

    habit_cycle_level(&store.habits[0], TODAY);
    CHECK(persist_save(&store, 1));
    SettingsMessage message = {.has_format = true, .format = 1};
    message.slots[2].name = "Stretch more";
    CHECK_INT(settings_apply(&store, &message, TODAY).touched, 0);
    CHECK(persist_save(&store, 0xffff)); // whatever is asked for
    CHECK(same_keys(before, 42, 42));

    message.slots[2].name = "";
    CHECK(persist_save(&store, settings_apply(&store, &message, TODAY).touched));
    CHECK(!persist_exists(42));
    CHECK_INT(persist_load(&store), LOADED);
    CHECK_INT(store.mask, 0x3b);
    CHECK_INT(store.unreadable, 0);
  }
}

static void check_meta_lost(void) {
  static Store store;
  // Gone: the habits are there, and meta is written again.
  empty_storage();
  put_samples(TODAY);
  persist_load(&store);
  store.mask &= (uint16_t)~1;
  persist_save(&store, 1);
  s_keys[3].size = 0;
  s_writes = 0;
  CHECK_INT(persist_load(&store), LOADED);
  CHECK_INT(store.mask, 0x3e);
  CHECK_INT(store.header, HEADER_DOTS);
  CHECK_INT(s_writes, 1);
  CHECK(persist_exists(3));

  // One lookup misses it: that is no first start, so the header stays and the removed habit too.
  empty_storage();
  put_records();
  persist_load(&store);
  store.mask &= (uint16_t)~1;
  store.header = HEADER_NONE;
  CHECK(persist_save(&store, 1));
  CHECK(persist_save_meta(&store));
  s_writes = 0;
  s_missed = 3;
  s_misses = 1;
  CHECK_INT(persist_load(&store), LOAD_FAILED);
  CHECK_INT(s_writes, 0);
  CHECK(!persist_all_saved());
  CHECK_INT(persist_load(&store), LOADED);
  CHECK(persist_all_saved());
  check_habits(&store, 0x3e);
  CHECK_INT(store.header, HEADER_NONE);

  // Not readable, or its read fails: left as it is.
  for (int damaged = 0; damaged < 2; damaged++) {
    s_failing_read = damaged ? -1 : 3;
    if (damaged) put(3, (const uint8_t[]){9, 9}, 2);
    s_writes = 0;
    CHECK_INT(persist_load(&store), LOADED);
    CHECK_INT(store.mask, 0x3e);
    CHECK_INT(store.header, HEADER_DOTS);
    CHECK_INT(s_writes, 0);
  }

  // Gone with a habit that can't be read: that record stays too.
  empty_storage();
  put_records();
  persist_load(&store);
  habit_set_level(&store.habits[0], TODAY + 1, 2);
  persist_save(&store, 1);
  s_keys[41].bytes[0] = 4;
  s_keys[3].size = 0;
  CHECK_INT(persist_load(&store), LOADED);
  CHECK(persist_all_saved());
  CHECK_INT(habit_level(&store.habits[0], TODAY + 1), 2);
  CHECK_INT(store.mask, 0x3d);
  CHECK_INT(store.unreadable, 2);
  CHECK_INT(s_keys[41].bytes[0], 4);

  // The only record there, and it can't be read: no habits, but not a first start either.
  empty_storage();
  put(40, "\x04", 1);
  CHECK_INT(persist_load(&store), LOADED);
  CHECK(persist_all_saved());
  CHECK_INT(store.mask, 0);
  CHECK_INT(store.unreadable, 1);
  CHECK_INT(s_keys[40].size, 1);
  CHECK_INT(persist_id(), 0);
}

static void check_first_launch(void) {
  empty_storage();
  static Store store;
  static const Store NO_HABITS;
  for (int start = 0; start < 2; start++) {
    CHECK_INT(persist_load(&store), LOADED);
    CHECK(persist_all_saved());
    CHECK(memcmp(&store, &NO_HABITS, sizeof(store)) == 0);
    CHECK_INT(s_writes, 1);
    CHECK_INT(s_written[0], 3);
  }
  CHECK_INT(persist_bytes(&store), META_BYTES);

  // The first habit, and an empty list again once it is removed.
  CHECK(rename_slot(&store, 0, "Run", TODAY));
  CHECK_INT(persist_load(&store), LOADED);
  CHECK_INT(store.mask, 1);
  CHECK(rename_slot(&store, 0, "", TODAY));
  CHECK_INT(persist_load(&store), LOADED);
  CHECK(memcmp(&store, &NO_HABITS, sizeof(store)) == 0);
  CHECK_INT(persist_id(), FIRST_START);
}

// Cut off before or after its one write: the next start has the same empty list.
static void check_first_launch_cut_off(void) {
  for (int writes = 0; writes <= 1; writes++) {
    empty_storage();
    static Store store;
    s_writes_left = writes;
    CHECK_INT(persist_load(&store), LOADED);
    CHECK(persist_all_saved() == (writes == 1));
    s_writes_left = NO_LIMIT;
    CHECK_INT(persist_load(&store), LOADED);
    CHECK(persist_all_saved());
    CHECK_INT(store.mask, 0);
    CHECK_INT(s_writes, 1);
  }
}

// Nothing can be written: a habit added meanwhile is gone, and the next start is a first one again.
static void check_first_launch_without_storage(void) {
  empty_storage();
  static Store store;
  s_writes_left = 0;
  CHECK_INT(persist_load(&store), LOADED);
  CHECK(!persist_all_saved());
  store.header = HEADER_NONE;
  CHECK(!persist_save_meta(&store));
  CHECK(!rename_slot(&store, 0, "Run", TODAY));
  s_writes_left = NO_LIMIT;
  CHECK_INT(persist_load(&store), LOADED);
  CHECK(persist_all_saved());
  CHECK_INT(store.mask, 0);
  CHECK_INT(store.header, HEADER_DOTS);
}

// Only meta can't be written. It is with the first habit that is saved once it can, and has the
// header that was chosen meanwhile. A habit doesn't wait for it.
static void check_first_launch_without_meta(void) {
  empty_storage();
  static Store store;
  s_failing_write = 3;
  CHECK_INT(persist_load(&store), LOADED);
  CHECK(!persist_all_saved());
  store.header = HEADER_NONE;
  CHECK(!persist_save_meta(&store));
  s_failing_write = -1;
  CHECK(rename_slot(&store, 0, "Run", TODAY));
  check_writes(40, 3, 0);
  CHECK(persist_all_saved());
  CHECK_INT(persist_load(&store), LOADED);
  CHECK_INT(store.header, HEADER_NONE);
  CHECK_INT(store.mask, 1);
  CHECK_INT(persist_id(), FIRST_START);

  empty_storage();
  s_failing_write = 3;
  CHECK_INT(persist_load(&store), LOADED);
  CHECK(rename_slot(&store, 0, "Run", TODAY));
  CHECK(!persist_exists(3));
  s_failing_write = -1;
  CHECK_INT(persist_load(&store), LOADED);
  CHECK(persist_all_saved());
  CHECK_INT(store.mask, 1);
}

// The start misses the only habit there is, with meta gone, unreadable or good: that is no empty list. The
// next one finds the habit.
static void check_only_habit_missed(void) {
  for (int meta = 0; meta < 3; meta++) {
    empty_storage();
    put_records();
    for (int key = 40; key < 46; key++) {
      if (key != 41) s_keys[key].size = 0;
    }
    if (meta == 0) s_keys[3].size = 0;
    if (meta == 1) put(3, (const uint8_t[]){9, 9}, 2);
    static uint8_t before[sizeof(s_keys)];
    memcpy(before, s_keys, sizeof(s_keys));
    static Store store;
    s_missed = 41;
    s_misses = 1;
    CHECK_INT(persist_load(&store), LOAD_FAILED);
    CHECK(!persist_all_saved());
    CHECK(!persist_save(&store, 1));
    CHECK_INT(s_writes, 0);
    CHECK(same_keys(before, 0, KEYS - 1));
    CHECK_INT(persist_load(&store), LOADED);
    check_habits(&store, 1 << 1);
  }
}

// The last habit's removal, stopped after any of its deletes: the next start has the habit, until its record
// is gone, or an empty list. What stays behind elsewhere is no habit either.
static void check_last_habit_removed(void) {
  static Store store;
  bool gone = false;
  for (int deletes = 0; !gone; deletes++) {
    add_read(&store, TODAY);
    press_daily(&store, TODAY, TODAY + 800);
    CHECK(archive_records(0) >= 2);
    s_writes_left = deletes;
    gone = rename_slot(&store, 0, "", TODAY + 800);
    s_writes_left = NO_LIMIT;
    CHECK_INT(persist_load(&store), LOADED);
    CHECK_INT(store.mask, gone ? 0 : 1);
    CHECK_INT(store.unreadable, 0);
    CHECK(persist_all_saved());
    CHECK(deletes < 10);
  }

  // A block without its habit, and a habit on the side that isn't in use, which can't be deleted.
  put(20056, "what", 4);
  put_records();
  for (int key = 40; key < 46; key++) {
    s_keys[key + 10] = s_keys[key];
    s_keys[key].size = 0;
  }
  s_failing_write = 50;
  for (int start = 0; start < 2; start++) {
    CHECK_INT(persist_load(&store), LOADED);
    CHECK_INT(store.mask | store.unreadable, 0);
    CHECK(persist_exists(50) && persist_exists(20056));
  }
}

// Records of earlier builds don't count as data, and stay: the trial build's (keys 1, 10-17 and
// 20-27), then version 2 (keys 2 and 30-39).
static void check_old_records(void) {
  for (int version = 1; version <= 2; version++) {
    empty_storage();
    if (version == 1) put_trial_records();
    if (version == 2) put_version_2_records();
    static uint8_t before[sizeof(s_keys)];
    memcpy(before, s_keys, sizeof(s_keys));
    static Store store;
    for (int start = 0; start < 2; start++) {
      CHECK_INT(persist_load(&store), LOADED);
      CHECK_INT(store.mask | store.unreadable, 0);
      CHECK_INT(s_writes, 1);
      CHECK(same_keys(before, 0, 2));
      CHECK(same_keys(before, 4, 39));
    }
  }
}

static void put_trial_records(void) {
  const uint8_t meta[8] = {1, 8, 0x45, 0x51, 0x81, 0x10, 2, 0};
  const uint8_t days[DAYS_BYTES] = {0xff};
  put(1, meta, sizeof(meta));
  for (uint32_t slot = 0; slot < 8; slot += 7) {
    put(10 + slot, "\x06\x02\x00\x00\x00\x00\x03Run", 10);
    put(20 + slot, days, sizeof(days));
  }
}

// Version 2: 9 bytes, the days, the name.
static void put_version_2_records(void) {
  put(2, (const uint8_t[]){2, 1}, 2);
  for (uint32_t slot = 0; slot < 6; slot++) {
    uint8_t bytes[9 + DAYS_BYTES + 3] = {2, 6, 2, 0x45, 0x51, 0, 0, 0, 0, 0xff};
    memcpy(bytes + 9 + DAYS_BYTES, "Run", 3);
    put(30 + slot, bytes, sizeof(bytes));
  }
}

static void check_failed_writes(void) {
  empty_storage();
  put_samples(TODAY);
  static Store store, read;
  persist_load(&store);
  s_failing_write = 40;
  habit_set_level(&store.habits[0], TODAY, 2);
  CHECK(!persist_save(&store, 1));
  s_failing_write = -1;
  habit_set_level(&store.habits[1], TODAY, 1);
  s_writes = 0;
  CHECK(persist_save(&store, 2)); // the next Select, on another habit, writes both
  CHECK_INT(s_writes, 2);
  CHECK_INT(persist_load(&read), LOADED);
  CHECK_INT(habit_level(&read.habits[0], TODAY), 2);
  CHECK_INT(habit_level(&read.habits[1], TODAY), 1);

  // A failed removal is tried again too.
  s_failing_write = 43;
  store.mask &= (uint16_t)~8;
  CHECK(!persist_save(&store, 8));
  s_failing_write = -1;
  CHECK(persist_save(&store, 1));
  CHECK(!persist_exists(43));

  // And a failed header.
  s_failing_write = 3;
  store.header = HEADER_NONE;
  CHECK(!persist_save_meta(&store));
  s_failing_write = -1;
  CHECK(persist_save(&store, 1));
  CHECK_INT(persist_load(&read), LOADED);
  CHECK_INT(read.header, HEADER_NONE);
}

// A save answers for the habits it was asked for, and one that can't be saved holds back nothing else.
static void check_one_unsaved_habit(void) {
  empty_storage();
  put_samples(TODAY);
  static Store store, read;
  persist_load(&store);
  s_failing_write = 40;
  habit_set_level(&store.habits[0], TODAY, 2);
  CHECK(!persist_save(&store, 1));
  habit_set_level(&store.habits[1], TODAY, 1);
  s_writes = 0;
  CHECK(persist_save(&store, 2));
  check_writes(41, 0, 0);
  CHECK(!persist_save(&store, 3));
  CHECK(!persist_all_saved());

  store.header = HEADER_NONE;
  s_writes = 0;
  CHECK(persist_save_meta(&store));
  check_writes(3, 0, 0);
  CHECK(!persist_all_saved());
  CHECK_INT(persist_load(&read), LOADED);
  CHECK_INT(read.header, HEADER_NONE);
  CHECK_INT(habit_level(&read.habits[0], TODAY), 1);
  CHECK_INT(habit_level(&read.habits[1], TODAY), 1);
}

static void check_unsaved_header(void) {
  empty_storage();
  put_samples(TODAY);
  static Store store;
  persist_load(&store);
  s_failing_write = 3;
  store.header = HEADER_NONE;
  CHECK(!persist_save_meta(&store));
  CHECK(persist_save(&store, 1));
  CHECK(!persist_all_saved());
  s_failing_write = -1;
  s_writes = 0;
  CHECK(persist_save(&store, 0)); // asked for no habit, there is none that isn't saved
  check_writes(3, 0, 0);
  CHECK(persist_all_saved());
}

#define IMPORT_ID 0x12345678

// The week start, the list's days and the text size: saved, tried again, and kept by whatever else writes meta.
static void check_choices(void) {
  static Store store;
  empty_storage();
  put_records();
  CHECK_INT(persist_load(&store), LOADED);
  CHECK_INT(store.week_start, WEEK_FROM_MONDAY); // two bytes of meta
  CHECK_INT(store.list_days, LIST_LAST_DAYS);
  CHECK_INT(store.text_size, TEXT_AUTO);
  s_failing_write = 3;
  store.week_start = WEEK_FROM_SATURDAY;
  store.list_days = LIST_THIS_WEEK;
  store.text_size = TEXT_SMALLER;
  int32_t state = persist_state();
  CHECK(!persist_save_meta(&store));
  CHECK_INT(persist_state(), state);
  CHECK_INT(persist_saved()->week_start, WEEK_FROM_MONDAY);
  CHECK_INT(persist_saved()->list_days, LIST_LAST_DAYS);
  CHECK_INT(persist_saved()->text_size, TEXT_AUTO);
  s_failing_write = -1;
  CHECK(persist_save(&store, 1)); // a habit's save writes it too
  CHECK(persist_all_saved());
  CHECK(persist_state() != state);
  CHECK_INT(persist_saved()->week_start, WEEK_FROM_SATURDAY);
  CHECK_INT(persist_saved()->list_days, LIST_THIS_WEEK);
  CHECK_INT(persist_saved()->text_size, TEXT_SMALLER);
  // The list's days alone, there and back.
  for (int list = LIST_LAST_DAYS; list < LIST_VALUES; list++) {
    state = persist_state();
    store.list_days = (uint8_t)list;
    CHECK(persist_save_meta(&store));
    CHECK(persist_state() != state);
    CHECK_INT(s_keys[3].bytes[8], list);
  }
  // And the text size alone: one write each.
  const uint8_t sizes[] = {TEXT_AUTO, TEXT_REGULAR, TEXT_LARGER, TEXT_SMALLER};
  for (int i = 0; i < 4; i++) {
    state = persist_state();
    s_writes = 0;
    store.text_size = sizes[i];
    CHECK(persist_save_meta(&store));
    CHECK_INT(s_writes, 1);
    CHECK(persist_state() != state);
    CHECK_INT(s_keys[3].size, META_BYTES);
    CHECK_INT(s_keys[3].bytes[9], sizes[i]);
  }

  // An import whose last write fails writes the old meta again.
  s_failing_write = 3;
  s_write_failures = 1;
  s_failed_write_arrives = true;
  CHECK_INT(import_backup(IMPORT_ID), IMPORT_NOT_SAVED);
  CHECK_INT(s_keys[3].bytes[7], WEEK_FROM_SATURDAY);
  CHECK_INT(s_keys[3].bytes[8], LIST_THIS_WEEK);
  CHECK_INT(s_keys[3].bytes[9], TEXT_SMALLER);
  // And when that failed too, the next import does, before it empties the other side.
  empty_storage();
  put_records();
  CHECK_INT(persist_load(&store), LOADED);
  store.week_start = WEEK_FROM_SATURDAY;
  store.list_days = LIST_THIS_WEEK;
  store.text_size = TEXT_SMALLER;
  CHECK(persist_save_meta(&store));
  s_failing_write = 3;
  CHECK_INT(import_backup(IMPORT_ID), IMPORT_NOT_SAVED);
  put(3, (const uint8_t[]){3, 1, 1, 0x78, 0x56, 0x34, 0x12, WEEK_FROM_SUNDAY, LIST_THIS_WEEK,
                               TEXT_LARGER}, META_BYTES);
  s_failing_write = -1;
  CHECK_INT(persist_import_begin(), IMPORT_DONE);
  CHECK_INT(s_keys[3].bytes[7], WEEK_FROM_SATURDAY);
  CHECK_INT(s_keys[3].bytes[8], LIST_THIS_WEEK);
  CHECK_INT(s_keys[3].bytes[9], TEXT_SMALLER);
  CHECK_INT(persist_load(&store), LOADED);
  CHECK_INT(store.week_start, WEEK_FROM_SATURDAY);
  CHECK_INT(store.list_days, LIST_THIS_WEEK);
  CHECK_INT(store.text_size, TEXT_SMALLER);
  check_habits(&store, 0x3f);

  // Nine bytes, from before there was a text size: every other choice, the side and the id stay.
  CHECK_INT(import_backup(IMPORT_ID), IMPORT_DONE);
  s_keys[3].size = 9;
  CHECK_INT(persist_load(&store), LOADED);
  CHECK_INT(store.mask, 1);
  CHECK_INT(store.header, HEADER_NONE);
  CHECK_INT(store.week_start, WEEK_FROM_SUNDAY);
  CHECK_INT(store.list_days, LIST_THIS_WEEK);
  CHECK_INT(store.text_size, TEXT_AUTO);
  CHECK_INT(persist_id(), IMPORT_ID);
  CHECK(persist_all_saved());
}

// A settings message with a ninth and a tenth habit and no header, then a restart.
static void check_ten_after_restart(void) {
  empty_storage();
  put_samples(TODAY);
  static Store store, read;
  CHECK_INT(persist_load(&store), LOADED);
  SettingsMessage message = {.has_format = true, .format = 1, .has_header = true, .header = HEADER_NONE};
  for (int i = 6; i < SLOTS; i++) message.slots[i].name = "Floss";
  SettingsResult result = settings_apply(&store, &message, TODAY);
  CHECK(persist_save(&store, result.touched));
  CHECK(result.meta_changed && persist_save_meta(&store));
  CHECK(persist_exists(48) && persist_exists(49) && !persist_exists(50));
  CHECK_INT(persist_load(&read), LOADED);
  CHECK_INT(read.mask, 0x3ff);
  CHECK_INT(read.header, HEADER_NONE);
  CHECK(memcmp(&read, &store, sizeof(store)) == 0);

  // Saving the same settings again changes nothing, but writes what failed the first time.
  s_failing_write = 3;
  store.header = HEADER_DOTS;
  CHECK(!persist_save_meta(&store));
  CHECK(persist_save(&store, 0));
  CHECK(!persist_all_saved());
  s_failing_write = -1;
  persist_save(&store, 0);
  CHECK(persist_all_saved());
  s_writes = 0;
  persist_save(&store, 0);
  CHECK(persist_all_saved());
  CHECK_INT(s_writes, 0);
  CHECK_INT(persist_load(&read), LOADED);
  CHECK_INT(read.header, HEADER_DOTS);
}

// "Read" added on `day` in slot 0, the only habit; one Select a day is level 1.
static void add_read(Store *store, int32_t day) {
  empty_storage();
  put(3, (const uint8_t[]){3, 0}, 2);
  CHECK_INT(persist_load(store), LOADED);
  SettingsMessage message = {.has_format = true, .format = 1};
  message.slots[0] = (SlotSettings){.name = "Read", .has_max_level = true, .max_level = 2};
  CHECK(persist_save(store, settings_apply(store, &message, day).touched));
}

// One Select, as state.c does it: false when it isn't saved.
static bool press(Store *store, int slot, int32_t day) {
  Habit *habit = &store->habits[slot];
  if (day > habit->anchor && !persist_settle(store, slot)) return false;
  return habit_cycle_level(habit, day) && persist_save(store, (uint16_t)(1u << slot));
}

static void press_daily(Store *store, int32_t first, int32_t last) {
  for (int32_t day = first; day <= last; day++) CHECK(press(store, 0, day));
}

static bool rename_slot(Store *store, int slot, const char *name, int32_t today) {
  SettingsMessage message = {.has_format = true, .format = 1};
  message.slots[slot].name = name;
  return persist_save(store, settings_apply(store, &message, today).touched);
}

// The level of any day of slot 0, from the habit or from its archive.
static int level_on(const Store *store, int32_t day) {
  const Habit *habit = &store->habits[0];
  if (day >= window_first_day(habit)) return habit_level(habit, day);
  uint8_t days[DAYS_BYTES];
  ArchiveRead read = persist_read_archive(0, day / BLOCK_DAYS, days);
  CHECK(read == ARCHIVE_FOUND || read == ARCHIVE_NONE);
  return ring_level(days, day);
}

static void check_levels(const Store *store, int32_t first, int32_t last, int level) {
  int wrong = 0;
  for (int32_t day = first; day <= last; day++) wrong += level_on(store, day) != level;
  CHECK_INT(wrong, 0);
}

static void check_streaks(const Store *store, int32_t today, uint32_t current, uint32_t longest) {
  Streaks streaks = habit_streaks(&store->habits[0], today);
  CHECK_INT(streaks.current, current);
  CHECK_INT(streaks.longest, longest);
}

// The writes since s_writes was 0: these keys, in this order; 0 for none.
static void check_writes(uint32_t first, uint32_t second, uint32_t third) {
  const uint32_t keys[] = {first, second, third};
  int count = 0;
  for (int i = 0; i < 3 && keys[i]; i++, count++) CHECK_INT(s_written[i], keys[i]);
  CHECK_INT(s_writes, count);
}

static int archive_records(int slot) {
  int records = 0;
  for (int block = 0; block < BLOCKS; block++) {
    records += s_keys[place(20000 + 1000 * (uint32_t)slot + (uint32_t)block)].size > 0;
  }
  return records;
}

#define HISTORY_DAYS 1200

static void read_history(const Store *store, uint8_t levels[HISTORY_DAYS]) {
  memset(levels, 0, HISTORY_DAYS);
  const Habit *habit = &store->habits[0];
  int32_t since = habit_since(habit);
  for (int32_t day = since; day <= habit->anchor; day++) {
    levels[day - since] = (uint8_t)level_on(store, day);
  }
}

// A Select on slot 0, but first with storage cut off after 0, 1, 2 ... writes and a restart: each
// time no day is lost, and the same press again gives what an uncut one gives.
static void press_with_cuts(Store *store, int32_t day) {
  static uint8_t before[sizeof(s_keys)], after[sizeof(s_keys)];
  static uint8_t levels[HISTORY_DAYS], levels_after_cut[HISTORY_DAYS];
  static Store cut;
  memcpy(before, s_keys, sizeof(s_keys));
  read_history(store, levels);
  s_writes = 0;
  CHECK(press(store, 0, day));
  int writes = s_writes;
  memcpy(after, s_keys, sizeof(s_keys));
  for (int left = 0; left < writes; left++) {
    memcpy(s_keys, before, sizeof(s_keys));
    persist_load(&cut);
    s_writes_left = left;
    CHECK(!press(&cut, 0, day));
    s_writes_left = NO_LIMIT;
    CHECK_INT(persist_load(&cut), LOADED);
    read_history(&cut, levels_after_cut);
    CHECK(memcmp(levels, levels_after_cut, sizeof(levels)) == 0);
    CHECK(press(&cut, 0, day));
    CHECK(same_keys(after, 0, KEYS - 1));
  }
  // Once more without a cut: the caller can look at s_written.
  memcpy(s_keys, before, sizeof(s_keys));
  persist_load(store);
  s_writes = 0;
  CHECK(press(store, 0, day));
  CHECK(same_keys(after, 0, KEYS - 1));
  CHECK_INT(persist_load(store), LOADED);
}

// Day 20805 leaves the window a year later: it goes to the archive, before the habit's own write.
static void check_first_archived_day(void) {
  static Store store;
  add_read(&store, TODAY);
  press_daily(&store, TODAY, TODAY + 364);
  s_writes = 0;
  CHECK(press(&store, 0, TODAY + 365));
  check_writes(20056, 40, 0);
  const uint8_t *record = s_keys[place(20056)].bytes;
  CHECK_INT(s_keys[place(20056)].size, 93);
  CHECK_INT(record[0], 1);
  for (int i = 1; i < 93; i++) CHECK_INT(record[i], i == 50 ? 0x04 : 0);

  // The day's other writes are the habit's only.
  s_writes = 0;
  CHECK(press(&store, 0, TODAY + 365));
  check_writes(40, 0, 0);
  s_writes = 0;
  CHECK(rename_slot(&store, 0, "Read more", TODAY + 365));
  check_writes(40, 0, 0);
}

static void check_undone_day_leaves(void) {
  static Store store;
  add_read(&store, TODAY);
  press_daily(&store, TODAY + 1, TODAY + 364);
  s_writes = 0;
  CHECK(press(&store, 0, TODAY + 365));
  check_writes(40, 0, 0);
  CHECK(!persist_exists(20056));
}

// 560 days in a row, with a restart and every possible cut-off at each of them.
static void check_long_history(void) {
  static Store store;
  add_read(&store, TODAY);
  for (int32_t day = TODAY; day < TODAY + 560; day++) press_with_cuts(&store, day);
  check_levels(&store, TODAY, TODAY + 559, 1);
  check_streaks(&store, TODAY + 559, 560, 560);
  int records = 0;
  for (int key = 64; key < KEYS; key++) records += s_keys[key].size > 0;
  CHECK_INT(records, 2);
  CHECK(persist_exists(20056) && persist_exists(20057));
}

// The first Select after a long pause moves many days at once.
static void check_pauses(void) {
  static Store store;
  add_read(&store, TODAY);
  press_daily(&store, TODAY, TODAY + 10);
  press_with_cuts(&store, 21300);
  check_writes(20056, 40, 0);
  check_levels(&store, TODAY, TODAY + 10, 1);
  check_levels(&store, TODAY + 11, 21299, 0);
  check_streaks(&store, 21300, 1, 11);

  add_read(&store, TODAY);
  press_daily(&store, TODAY, 21000);
  press_with_cuts(&store, 21500);
  check_writes(20056, 20057, 40);
  check_levels(&store, TODAY, 21000, 1);
  check_levels(&store, 21001, 21499, 0);
  check_streaks(&store, 21500, 1, 196);
}

// An edit of an earlier day moves the window as well, when the habit was left alone for a while.
static void check_edit_moves_window(void) {
  static Store store;
  add_read(&store, 20100);
  press_daily(&store, 20100, 20500);
  static uint8_t before[sizeof(s_keys)];
  memcpy(before, s_keys, sizeof(s_keys));
  s_writes = 0;
  CHECK(press(&store, 0, 20800)); // today is 20805
  check_writes(20054, 20055, 40);
  check_levels(&store, 20100, 20500, 1);
  check_streaks(&store, TODAY, 0, 401);
  s_writes = 0;
  CHECK(press(&store, 0, TODAY));
  check_writes(20055, 40, 0);
  check_levels(&store, 20100, 20500, 1);

  memcpy(s_keys, before, sizeof(s_keys));
  persist_load(&store);
  press_with_cuts(&store, 20800);
  press_with_cuts(&store, TODAY);
  check_levels(&store, 20100, 20500, 1);
  check_streaks(&store, TODAY, 1, 401);
}

// A filled-in day before the start is archived like any other, and is the start from then on.
static void check_archive_before_start(void) {
  static Store store;
  add_read(&store, 20750);
  s_writes = 0;
  CHECK(press(&store, 0, 20500));
  check_writes(40, 0, 0);
  CHECK(press(&store, 0, 20864)); // the last day that keeps it in the window
  CHECK_INT(store.habits[0].start, 20750);
  press_with_cuts(&store, 20865);
  check_writes(20055, 40, 0);
  CHECK_INT(store.habits[0].start, 20500);
  CHECK_INT(habit_since(&store.habits[0]), 20500);
  CHECK_INT(s_keys[place(20055)].size, 93);
  CHECK_INT(s_keys[place(20055)].bytes[66], 0x01);
}

#define ADDED 20814 // Sunday 2026-12-27

// A level set while the clock is far ahead takes the whole window along, the filled-in days too.
static void check_filled_in_days_after_wrong_clock(void) {
  static Store store;
  add_read(&store, ADDED);
  CHECK(press(&store, 0, ADDED - 7));
  CHECK(press(&store, 0, ADDED - 4));
  press_with_cuts(&store, ADDED + 1000);
  CHECK_INT(store.habits[0].start, ADDED - 7);
  MonthView view = month_view(ADDED); // the clock is right again
  Month month;
  month_build(&month, &store.habits[0], &view, ADDED, WEEK_FROM_MONDAY, 0, persist_read_archive);
  for (int date = 1; date <= 31; date++) {
    int level = date < 20 ? DAY_BEFORE : date > 27 ? DAY_AHEAD : date == 20 || date == 23;
    CHECK_INT(month.levels[date - 1], level);
  }
}

// The archive has the filled-in day, but the habit's own write, which moves the start, fails.
static void add_read_with_cut_off_start(Store *store) {
  add_read(store, ADDED);
  CHECK(press(store, 0, ADDED - 364));
  s_failing_write = 40;
  CHECK(!press(store, 0, ADDED + 1));
  s_failing_write = -1;
  CHECK(persist_exists(20055));
}

static void check_start_after_failed_write(void) {
  static Store store;
  for (int restart = 0; restart < 2; restart++) {
    add_read_with_cut_off_start(&store);
    if (restart) {
      CHECK_INT(persist_load(&store), LOADED);
      CHECK_INT(store.habits[0].start, ADDED);
      CHECK_INT(habit_since(&store.habits[0]), ADDED - 364);
    }
    CHECK(rename_slot(&store, 0, "", ADDED + 1));
    CHECK_INT(archive_records(0), 0);
    CHECK(!persist_exists(40));
  }

  // Cleared after the restart: it was never the first day.
  add_read_with_cut_off_start(&store);
  CHECK_INT(persist_load(&store), LOADED);
  CHECK(press(&store, 0, ADDED - 364)); // 1 to 2
  CHECK(press(&store, 0, ADDED - 364)); // 2 to 0
  CHECK(press(&store, 0, ADDED + 1));
  CHECK_INT(store.habits[0].start, ADDED);
  CHECK_INT(habit_since(&store.habits[0]), ADDED);
  MonthView view = month_view(ADDED - 364);
  Month month;
  month_build(&month, &store.habits[0], &view, ADDED + 1, WEEK_FROM_MONDAY, 0, persist_read_archive);
  CHECK_INT(month.levels[27], DAY_BEFORE);
}

// With nothing filled in, a new habit's days before its start don't leave: its archive isn't read.
static void check_new_habit_without_archive(void) {
  static Store store;
  add_read(&store, ADDED);
  put(20055, "\x02what", 5); // reading it would fail the save
  put(20056, "\x02what", 5);
  s_writes = 0;
  CHECK(press(&store, 0, ADDED + 1));
  check_writes(40, 0, 0);
}

// The archive got the day but the habit didn't move. The day is still in the window, so it can
// change: the archive then takes it as it is, also when it is 0.
static void check_edit_after_cut_off(void) {
  static Store store;
  add_read(&store, TODAY);
  press_daily(&store, TODAY, TODAY + 364);
  s_writes_left = 1;
  CHECK(!press(&store, 0, TODAY + 365));
  s_writes_left = NO_LIMIT;
  CHECK(persist_exists(20056));
  CHECK_INT(persist_load(&store), LOADED);
  CHECK(press(&store, 0, TODAY)); // 1 to 2
  CHECK(press(&store, 0, TODAY)); // 2 to 0
  CHECK(press(&store, 0, TODAY + 365));
  check_levels(&store, TODAY, TODAY, 0);
  CHECK_INT(s_keys[place(20056)].bytes[50], 0);
  check_streaks(&store, TODAY + 365, 365, 365);
}

static void check_archive_write_fails(void) {
  static Store store;
  static uint8_t before[sizeof(s_keys)];
  add_read(&store, TODAY);
  CHECK(rename_slot(&store, 1, "Meditate", TODAY));
  press_daily(&store, TODAY, TODAY + 364);
  memcpy(before, s_keys, sizeof(s_keys));
  s_failing_write = 20056;
  CHECK(!press(&store, 0, TODAY + 365));
  CHECK(same_keys(before, 0, KEYS - 1));

  // On the next day the window may not move again: that day's levels aren't stored.
  s_writes = 0;
  CHECK(!persist_settle(&store, 0));
  CHECK(!press(&store, 0, TODAY + 366));
  CHECK_INT(s_writes, 0);
  CHECK_INT(store.habits[0].anchor, TODAY + 365);
  s_failing_write = -1;
  CHECK(persist_settle(&store, 0));
  check_writes(20056, 40, 0);
  check_levels(&store, TODAY, TODAY + 365, 1);
  CHECK(press(&store, 0, TODAY + 366));
  check_levels(&store, TODAY, TODAY + 366, 1);
  CHECK_INT(s_keys[place(20056)].bytes[50], 0x14); // days 20805 and 20806
  check_streaks(&store, TODAY + 366, 367, 367);

  // A Select on another habit writes it too.
  memcpy(s_keys, before, sizeof(s_keys));
  persist_load(&store);
  s_failing_write = 20056;
  CHECK(!press(&store, 0, TODAY + 365));
  s_failing_write = -1;
  s_writes = 0;
  CHECK(press(&store, 1, TODAY + 365));
  check_writes(20056, 40, 41);
  check_levels(&store, TODAY, TODAY + 365, 1);

  // While it can't be written, the other habits still are.
  memcpy(s_keys, before, sizeof(s_keys));
  persist_load(&store);
  s_failing_write = 20056;
  CHECK(!press(&store, 0, TODAY + 365));
  s_writes = 0;
  CHECK(press(&store, 1, TODAY + 365));
  CHECK(!persist_all_saved());
  check_writes(41, 0, 0);
  s_failing_write = -1;
}

// "Read" with a day in the archive, and the next one to leave.
static void add_read_with_archive(Store *store) {
  add_read(store, TODAY);
  press_daily(store, TODAY, TODAY + 365);
  CHECK(persist_exists(20056));
}

static void damage_block(uint32_t key, int damage) {
  if (damage == 0) s_keys[place(key)].bytes[0] = 2;
  if (damage == 1) s_keys[place(key)].size = 50;
  if (damage == 2) s_keys[place(key)].size = 200;
  if (damage == 3) s_failing_read = (int)key;
}

// A block that is there but can't be read stays as it is, and the days that belong in it are let go:
// the habit is saved, on the next day and after a long pause.
static void check_archive_unreadable(void) {
  for (int damage = 0; damage < 4; damage++) {
    static Store store;
    add_read_with_archive(&store);
    damage_block(20056, damage);
    static uint8_t before[sizeof(s_keys)];
    memcpy(before, s_keys, sizeof(s_keys));
    s_writes = 0;
    CHECK(press(&store, 0, TODAY + 366));
    check_writes(40, 0, 0);
    CHECK(same_keys(before, place(20056), place(20056)));
    CHECK_INT(persist_load(&store), LOADED);
    check_levels(&store, TODAY + 2, TODAY + 366, 1);
    check_streaks(&store, TODAY + 366, 367, 367);
    uint8_t days[DAYS_BYTES];
    memset(days, 0xff, sizeof(days));
    CHECK_INT(persist_read_archive(0, 56, days), ARCHIVE_UNREADABLE);
    CHECK_INT(days[49], 0);

    CHECK(press(&store, 0, TODAY + 1200));
    CHECK(same_keys(before, place(20056), place(20056)));
    CHECK_INT(persist_load(&store), LOADED);
    check_levels(&store, TODAY + 1200, TODAY + 1200, 1);
    check_streaks(&store, TODAY + 1200, 1, 367);
  }
}

// It is read a second time before its days are let go.
static void check_archive_unreadable_once(void) {
  static Store store;
  add_read_with_archive(&store);
  s_failing_read = 20056;
  s_read_failures = 1;
  s_writes = 0;
  CHECK(press(&store, 0, TODAY + 366));
  check_writes(20056, 40, 0);
  CHECK_INT(s_read_failures, 0);
  CHECK_INT(persist_load(&store), LOADED);
  check_levels(&store, TODAY, TODAY + 366, 1);
  check_streaks(&store, TODAY + 366, 367, 367);
}

// A long pause moves days to two blocks: the one that can be read gets its days, whichever it is.
static void check_one_of_two_blocks_unreadable(void) {
  for (uint32_t key = 20056; key <= 20057; key++) {
    for (int damage = 0; damage < 4; damage++) {
      static Store store;
      add_read(&store, TODAY);
      press_daily(&store, TODAY, 21000);
      put(key, (const uint8_t[ARCHIVE_BYTES]){ARCHIVE_VERSION}, ARCHIVE_BYTES);
      damage_block(key, damage);
      static uint8_t before[sizeof(s_keys)];
      memcpy(before, s_keys, sizeof(s_keys));
      s_writes = 0;
      CHECK(press(&store, 0, 21500));
      check_writes(key == 20056 ? 20057 : 20056, 40, 0);
      CHECK(same_keys(before, place(key), place(key)));
      CHECK_INT(persist_load(&store), LOADED);
      if (key == 20056) check_levels(&store, 57 * 368, 21000, 1);
      if (key == 20057) check_levels(&store, TODAY, 57 * 368 - 1, 1);
      check_streaks(&store, 21500, 1, 196);
    }
  }
}

// Lookups that fail don't make a new block over the one that is there: one that fails for this block
// only, or any number in a row, for all keys.
static void check_archive_missed(void) {
  for (int misses = 0; misses <= 4; misses++) {
    static Store store;
    add_read_with_archive(&store);
    static uint8_t before[sizeof(s_keys)];
    memcpy(before, s_keys, sizeof(s_keys));
    s_missed = misses == 0 ? 20056 : EVERY_KEY;
    s_misses = misses == 0 ? 1 : misses;
    CHECK(!press(&store, 0, TODAY + 366));
    CHECK(same_keys(before, 0, KEYS - 1));
    uint8_t days[DAYS_BYTES];
    if (misses == 4) CHECK_INT(persist_read_archive(0, 56, days), ARCHIVE_UNKNOWN); // the month view
    s_missed = -1;
    persist_save(&store, 0);
    CHECK(persist_all_saved());
    check_levels(&store, TODAY, TODAY + 366, 1);
    check_streaks(&store, TODAY + 366, 367, 367);
  }
}

// A read also fails when the storage can't be opened, which says nothing about the block: no day is
// let go, and the next save is whole.
static void check_archive_not_opened(void) {
  static Store store;
  add_read_with_archive(&store);
  static uint8_t before[sizeof(s_keys)];
  memcpy(before, s_keys, sizeof(s_keys));
  s_unopened = true;
  CHECK(!press(&store, 0, TODAY + 366));
  CHECK(same_keys(before, 0, KEYS - 1));
  uint8_t days[DAYS_BYTES];
  CHECK_INT(persist_read_archive(0, 56, days), ARCHIVE_UNKNOWN);
  s_unopened = false;
  persist_save(&store, 0);
  CHECK(persist_all_saved());
  CHECK_INT(persist_load(&store), LOADED);
  check_levels(&store, TODAY, TODAY + 366, 1);
  check_streaks(&store, TODAY + 366, 367, 367);
}

// A block that was there at the first read isn't gone when the second doesn't find it: no new one is
// made over it.
static void check_archive_unreadable_then_missed(void) {
  static Store store;
  add_read_with_archive(&store);
  static uint8_t before[sizeof(s_keys)];
  memcpy(before, s_keys, sizeof(s_keys));
  s_failing_read = 20056;
  s_missed = 20056;
  s_lookups_first = 2; // the read's own, and the look whether the block is there
  CHECK(!press(&store, 0, TODAY + 366));
  CHECK_INT(s_lookups_first, 0);
  CHECK(same_keys(before, 0, KEYS - 1));
  s_failing_read = s_missed = -1;
  persist_save(&store, 0);
  CHECK(persist_all_saved());
  check_levels(&store, TODAY, TODAY + 366, 1);
  check_streaks(&store, TODAY + 366, 367, 367);
}

static void check_remove_with_archive(void) {
  static Store store;
  add_read(&store, TODAY);
  press_daily(&store, TODAY, TODAY + 599);
  put(23056, "\x01other", 6);
  static uint8_t before[sizeof(s_keys)];
  memcpy(before, s_keys, sizeof(s_keys));
  CHECK_INT(archive_records(0), 2);
  s_writes = 0;
  CHECK(rename_slot(&store, 0, "", TODAY + 599));
  check_writes(20056, 20057, 40);
  CHECK_INT(archive_records(0), 0);
  CHECK(!persist_exists(40));
  CHECK(same_keys(before, place(23056), place(23056)));

  // Cut off after the first delete: the habit is still there, with its last year.
  memcpy(s_keys, before, sizeof(s_keys));
  persist_load(&store);
  s_writes_left = 1;
  CHECK(!rename_slot(&store, 0, "", TODAY + 599));
  s_writes_left = NO_LIMIT;
  CHECK_INT(persist_load(&store), LOADED);
  CHECK_INT(store.mask, 1);
  check_levels(&store, TODAY + 235, TODAY + 599, 1);
  CHECK(!persist_exists(20056));
  CHECK(rename_slot(&store, 0, "", TODAY + 599)); // the phone sends it again
  CHECK_INT(archive_records(0), 0);
  CHECK(!persist_exists(40));
  CHECK_INT(persist_load(&store), LOADED);
  CHECK_INT(store.mask, 0);

  // With only one day over a year old, in the block that the habit's last day is in too.
  add_read(&store, 56 * 368);
  press_daily(&store, 56 * 368, 56 * 368 + 365);
  CHECK(persist_exists(20056));
  CHECK(rename_slot(&store, 0, "", 56 * 368 + 365));
  CHECK_INT(archive_records(0), 0);
}

// The archive stays, and so does the habit's record, whatever is added in its place meanwhile.
static void check_remove_fails(void) {
  static Store store;
  add_read_with_archive(&store);
  static uint8_t before[sizeof(s_keys)];
  memcpy(before, s_keys, sizeof(s_keys));
  s_failing_write = 20056;
  CHECK(!rename_slot(&store, 0, "", TODAY + 365));
  CHECK(!rename_slot(&store, 0, "Run", TODAY + 365));
  CHECK(!press(&store, 0, TODAY + 366));
  CHECK(same_keys(before, 0, KEYS - 1));
  s_failing_write = -1;
  persist_save(&store, 0);
  CHECK(persist_all_saved());
  CHECK_INT(archive_records(0), 0);
  CHECK_INT(persist_load(&store), LOADED);
  CHECK_STR(store.habits[0].name, "Run");
  CHECK_INT(store.habits[0].start, TODAY + 365);
  check_streaks(&store, TODAY + 365, 0, 0);

  // Removed and added again in one run: the new habit keeps its days like any other.
  CHECK(rename_slot(&store, 0, "", TODAY + 365));
  CHECK(rename_slot(&store, 0, "Run", TODAY + 365));
  press_daily(&store, TODAY + 365, TODAY + 729);
  s_writes = 0;
  CHECK(press(&store, 0, TODAY + 730));
  check_writes(20057, 40, 0);
  CHECK(press(&store, 0, TODAY + 731));
  check_levels(&store, TODAY + 365, TODAY + 731, LEVEL_FULL);

  // Also when it comes long after the old one's last day, which then doesn't leave its window.
  CHECK(rename_slot(&store, 0, "", TODAY + 1500));
  CHECK(rename_slot(&store, 0, "Run", TODAY + 1500));
  CHECK_INT(archive_records(0), 0);
}

// Its record doesn't tell which days it had, so every block goes.
static void check_remove_unreadable_with_archive(void) {
  static Store store;
  add_read(&store, TODAY);
  put(42, "\x04what", 5);
  put(22000, "\x01", 1);
  put(22056, "\x01", 1);
  put(22178, "\x01", 1);
  CHECK_INT(persist_load(&store), LOADED);
  CHECK_INT(store.unreadable, 4);
  s_failing_write = 22056;
  CHECK(!rename_slot(&store, 2, "", TODAY));
  CHECK(persist_exists(42));
  s_failing_write = -1;
  persist_save(&store, 0);
  CHECK(persist_all_saved());
  CHECK_INT(archive_records(2), 0);
  CHECK(!persist_exists(42));
  CHECK(persist_exists(40));
}

// Days that an older build left behind, which knows no archive, never show for a new habit.
static void check_leftover_archive(void) {
  static Store store;
  add_read(&store, 20900);
  uint8_t bytes[ARCHIVE_BYTES];
  memset(bytes, 0xaa, sizeof(bytes));
  bytes[0] = 1;
  put(20056, bytes, sizeof(bytes));
  press_daily(&store, 20900, 21300);
  CHECK_INT(store.habits[0].start, 20900);
  check_levels(&store, 20900, 21300, 1);
  check_streaks(&store, 21300, 401, 401);
  MonthView view = month_view(21300);
  Month month;
  do {
    month_build(&month, &store.habits[0], &view, 21300, WEEK_FROM_MONDAY, 0, persist_read_archive);
    for (int i = 0; i < month.count; i++) {
      int32_t day = view.first + i;
      CHECK_INT(month.levels[i], day < 20900 ? DAY_BEFORE : day > 21300 ? DAY_AHEAD : 1);
    }
  } while (month_move(&view, &store.habits[0], 21300, -1));
  CHECK_INT(view.first, day_number(2027, 3, 1));
}

// Meta of the builds before an import existed: the first place, and nothing is written at the load.
static void check_short_meta(void) {
  static Store store;
  empty_storage();
  put_records();
  s_keys[3].bytes[1] = HEADER_NONE;
  CHECK_INT(persist_load(&store), LOADED);
  check_habits(&store, 0x3f);
  CHECK_INT(store.header, HEADER_NONE);
  CHECK_INT(persist_id(), 0);
  CHECK_INT(s_writes, 0);
  CHECK(persist_all_saved());
}

#define SECOND_ID 77
#define IMPORT_WRITES 5
#define LONG_AGO 19844 // 2024-05-01, in block 53

// "Read" since 2024-05-01 and done every day: its window starts in block 55.
static Habit imported_habit(void) {
  Habit habit = sample_habit(0, LONG_AGO);
  habit.max_level = 1;
  for (int32_t day = LONG_AGO; day <= TODAY; day++) habit_set_level(&habit, day, 1);
  return habit;
}

static ImportResult import_habit(int slot, const Habit *habit) {
  uint8_t bytes[HABIT_BYTES_MAX];
  int size = encode_habit(habit, bytes);
  return persist_import_habit(slot, bytes, size);
}

static ImportResult finish_import(uint8_t header, uint8_t week_start, uint8_t list_days,
                                  uint8_t text_size, uint32_t id) {
  return persist_import_finish(
      &(Meta){.header = header, .id = id, .week_start = week_start, .list_days = list_days,
              .text_size = text_size});
}

// The whole backup: that habit in slot 0 with its three blocks, no header, Sunday, this week
// and the larger text. Stops at what goes wrong.
static ImportResult import_backup(uint32_t id) {
  Habit habit = imported_habit();
  uint8_t days[DAYS_BYTES];
  memset(days, 0x55, sizeof(days));
  ImportResult result = persist_import_begin();
  if (result == IMPORT_DONE) result = import_habit(0, &habit);
  for (int32_t block = 53; block <= 55 && result == IMPORT_DONE; block++) {
    // The days in the window are in the habit's record only.
    for (int32_t day = window_first_day(&habit); day / BLOCK_DAYS == block; day++) {
      ring_set_level(days, day, 0);
    }
    result = persist_import_block(0, block, days);
  }
  if (result != IMPORT_DONE) return result;
  return finish_import(HEADER_NONE, WEEK_FROM_SUNDAY, LIST_THIS_WEEK, TEXT_LARGER, id);
}

static void check_imported(const Store *store, uint32_t id) {
  Habit expected = imported_habit();
  CHECK_INT(store->mask, 1);
  CHECK_INT(store->unreadable, 0);
  CHECK_INT(store->header, HEADER_NONE);
  CHECK_INT(store->week_start, WEEK_FROM_SUNDAY);
  CHECK_INT(store->list_days, LIST_THIS_WEEK);
  CHECK_INT(store->text_size, TEXT_LARGER);
  CHECK(memcmp(&store->habits[0], &expected, sizeof(expected)) == 0);
  check_levels(store, LONG_AGO, TODAY, 1);
  CHECK_INT(persist_id(), id);
}

// How many keys of a side hold something, its habits' and its archives'.
static int side_records(int side) {
  int records = 0;
  for (uint32_t slot = 0; slot < SLOTS; slot++) {
    records += s_keys[40 + 10 * side + (int)slot].size > 0;
    for (uint32_t block = 0; block < BLOCKS; block++) {
      records += s_keys[place(20000 + 1000 * slot + 500 * (uint32_t)side + block)].size > 0;
    }
  }
  return records;
}

static void check_import(void) {
  static Store store;
  empty_storage();
  put_records();
  persist_load(&store);
  CHECK_INT(import_backup(IMPORT_ID), IMPORT_DONE);
  const uint32_t keys[IMPORT_WRITES] = {50, 20553, 20554, 20555, 3};
  CHECK_INT(s_writes, IMPORT_WRITES);
  for (int i = 0; i < IMPORT_WRITES; i++) CHECK_INT(s_written[i], keys[i]);
  const uint8_t meta[] = {3, HEADER_NONE, 1, 0x78, 0x56, 0x34, 0x12, WEEK_FROM_SUNDAY, LIST_THIS_WEEK,
                          TEXT_LARGER};
  CHECK_INT(s_keys[3].size, sizeof(meta));
  CHECK(memcmp(s_keys[3].bytes, meta, sizeof(meta)) == 0);

  // The habits from before are no longer what is stored: this run writes nothing until it loads.
  CHECK_INT(persist_id(), IMPORT_ID);
  CHECK(!persist_save(&store, 1));
  CHECK_INT(s_writes, IMPORT_WRITES);
  CHECK_INT(persist_load(&store), LOADED);
  check_imported(&store, IMPORT_ID);
  CHECK(persist_all_saved());
}

// Cut off after any number of writes and deletes, on a second place that is empty or still has an
// import that was cut off: a load gives the old habits or the whole backup, and tidies the other place.
static void check_import_cut_off(void) {
  static uint8_t before[sizeof(s_keys)];
  static Store store;
  for (int leftovers = 0; leftovers < 2; leftovers++) {
    empty_storage();
    put_records();
    persist_load(&store);
    if (leftovers) {
      s_writes_left = 3;
      CHECK_INT(import_backup(SECOND_ID), IMPORT_NOT_SAVED);
      s_writes_left = NO_LIMIT;
      CHECK_INT(side_records(1), 3);
    }
    memcpy(before, s_keys, sizeof(s_keys));
    int writes = IMPORT_WRITES + (leftovers ? 3 : 0);
    for (int left = 0; left <= writes; left++) {
      memcpy(s_keys, before, sizeof(s_keys));
      // Not by a load, which would tidy the second place first.
      s_writes_left = left;
      bool done = import_backup(IMPORT_ID) == IMPORT_DONE;
      s_writes_left = NO_LIMIT;
      CHECK(done == (left == writes));
      if (!done) CHECK(same_keys(before, 0, 49));
      CHECK_INT(persist_load(&store), LOADED);
      if (done) {
        check_imported(&store, IMPORT_ID);
      } else {
        check_habits(&store, 0x3f);
        CHECK(same_keys(before, 0, 49));
      }
      CHECK_INT(side_records(done ? 0 : 1), 0);
      // The next round needs a run that is on the first place again.
      memcpy(s_keys, before, sizeof(s_keys));
      s_writes_left = 0;
      persist_load(&store);
      s_writes_left = NO_LIMIT;
    }
  }
}

static void check_import_write_fails(void) {
  const int failing[IMPORT_WRITES] = {50, 20553, 20554, 20555, 3};
  static uint8_t before[sizeof(s_keys)];
  static Store store;
  for (int i = 0; i < IMPORT_WRITES; i++) {
    empty_storage();
    put_records();
    memcpy(before, s_keys, sizeof(s_keys));
    persist_load(&store);
    s_failing_write = failing[i];
    CHECK_INT(import_backup(IMPORT_ID), IMPORT_NOT_SAVED);
    CHECK_INT(persist_id(), 0);
    s_failing_write = -1;
    CHECK(same_keys(before, 0, 49));
    CHECK_INT(persist_load(&store), LOADED);
    check_habits(&store, 0x3f);
    CHECK_INT(side_records(1), 0);
  }
}

// The one write that switches fails: the app goes on with the old habits, and says so in storage.
static void check_import_meta_fails(void) {
  static Store store;
  empty_storage();
  put_records();
  persist_load(&store);
  s_failing_write = 3;
  CHECK_INT(import_backup(IMPORT_ID), IMPORT_NOT_SAVED);
  CHECK(!persist_all_saved());
  s_failing_write = -1;
  // As if the failed write did arrive.
  put(3, (const uint8_t[]){3, 1, 1, 0x78, 0x56, 0x34, 0x12, WEEK_FROM_SUNDAY, LIST_THIS_WEEK,
                               TEXT_LARGER}, META_BYTES);
  s_writes = 0;
  habit_set_level(&store.habits[0], TODAY, 2);
  CHECK(persist_save(&store, 1));
  check_writes(40, 3, 0);
  const uint8_t meta[] = {3, HEADER_DOTS, 0, 0, 0, 0, 0, WEEK_FROM_MONDAY, LIST_LAST_DAYS, TEXT_AUTO};
  CHECK(memcmp(s_keys[3].bytes, meta, sizeof(meta)) == 0);
  CHECK(persist_all_saved());
  CHECK_INT(persist_load(&store), LOADED);
  CHECK_INT(store.mask, 0x3f);
  CHECK_INT(habit_level(&store.habits[0], TODAY), 2);
}

// The switch did arrive though its write failed. Without any press after it, the next start still has the
// old habits: meta is written again at once.
static void check_restart_after_doubtful_switch(void) {
  static Store store;
  for (int failures = 1; failures <= 2; failures++) {
    empty_storage();
    put_records();
    persist_load(&store);
    s_failing_write = 3;
    s_write_failures = failures;
    s_failed_write_arrives = true;
    CHECK_INT(import_backup(IMPORT_ID), IMPORT_NOT_SAVED);
    CHECK_INT(persist_all_saved(), failures == 1);
    if (failures == 2) { // known: with that write failing too, storage names what arrived last
      CHECK_INT(s_keys[3].bytes[2], 0);
      put(3, (const uint8_t[]){3, 1, 1, 0x78, 0x56, 0x34, 0x12, WEEK_FROM_SUNDAY, LIST_THIS_WEEK,
                               TEXT_LARGER}, META_BYTES); // the second one didn't arrive
      CHECK_INT(persist_load(&store), LOADED);
      check_imported(&store, IMPORT_ID);
      continue;
    }
    CHECK_INT(persist_load(&store), LOADED);
    check_habits(&store, 0x3f);
    CHECK_INT(store.header, HEADER_DOTS);
    CHECK_INT(side_records(1), 0);
  }

  // A header that wasn't saved before the import still waits for its save.
  empty_storage();
  put_records();
  persist_load(&store);
  store.header = HEADER_NONE;
  s_failing_write = 3;
  CHECK(!persist_save_meta(&store));
  s_write_failures = 1;
  CHECK_INT(import_backup(IMPORT_ID), IMPORT_NOT_SAVED);
  CHECK(!persist_all_saved());
  CHECK(persist_save(&store, 0));
  CHECK(persist_all_saved());
  CHECK_INT(persist_load(&store), LOADED);
  CHECK_INT(store.header, HEADER_NONE);
  check_habits(&store, 0x3f);
}

// The switch did arrive though its write failed, so storage names the other side. A next import may
// only empty that one once meta names the side in use again.
static void check_import_after_doubtful_switch(void) {
  static Store store;
  empty_storage();
  put_records();
  persist_load(&store);
  s_failing_write = 3;
  CHECK_INT(import_backup(IMPORT_ID), IMPORT_NOT_SAVED);
  put(3, (const uint8_t[]){3, 1, 1, 0x78, 0x56, 0x34, 0x12, WEEK_FROM_SUNDAY, LIST_THIS_WEEK,
                               TEXT_LARGER}, META_BYTES);
  CHECK_INT(persist_import_begin(), IMPORT_NOT_SAVED);
  CHECK_INT(side_records(0), 6);
  CHECK_INT(side_records(1), 4);

  s_failing_write = -1;
  CHECK_INT(persist_import_begin(), IMPORT_DONE);
  CHECK_INT(s_keys[3].bytes[2], 0);
  CHECK_INT(persist_load(&store), LOADED); // the app closed before the end
  check_habits(&store, 0x3f);
}

// The second one goes back to the first place, over nothing of what was there before. What the first
// one had there and the second doesn't is gone, also when no load could tidy it.
static void check_import_twice(void) {
  static Store store;
  empty_storage();
  put_records();
  persist_load(&store);
  CHECK_INT(import_backup(IMPORT_ID), IMPORT_DONE);
  s_writes_left = 0; // the load can't tidy
  CHECK_INT(persist_load(&store), LOADED);
  s_writes_left = NO_LIMIT;
  CHECK_INT(side_records(0), 6);
  CHECK_INT(import_backup(SECOND_ID), IMPORT_DONE);
  CHECK_INT(s_keys[3].bytes[2], 0);
  CHECK_INT(side_records(0), 4);
  CHECK_INT(persist_load(&store), LOADED);
  check_imported(&store, SECOND_ID);
  CHECK_INT(side_records(1), 0);
}

static void check_second_side_in_use(void) {
  static Store store;
  empty_storage();
  put_records();
  persist_load(&store);
  import_backup(IMPORT_ID);
  persist_load(&store);

  // A day that leaves the window: 2025-12-19, in block 55.
  s_writes = 0;
  CHECK(press(&store, 0, TODAY + 1));
  check_writes(20555, 50, 0);
  check_levels(&store, LONG_AGO, TODAY, 1);
  CHECK_INT(level_on(&store, TODAY + 1), LEVEL_FULL);
  uint8_t days[DAYS_BYTES];
  CHECK_INT(persist_read_archive(0, 53, days), ARCHIVE_FOUND);
  CHECK_INT(persist_read_archive(0, 52, days), ARCHIVE_NONE);

  // Another header keeps the place, the id and the other choices.
  store.header = HEADER_DOTS;
  CHECK(persist_save_meta(&store));
  const uint8_t meta[] = {3, HEADER_DOTS, 1, 0x78, 0x56, 0x34, 0x12, WEEK_FROM_SUNDAY, LIST_THIS_WEEK,
                          TEXT_LARGER};
  CHECK(memcmp(s_keys[3].bytes, meta, sizeof(meta)) == 0);

  // A new habit, one that can't be read and one that the load missed.
  CHECK(rename_slot(&store, 9, "Floss", TODAY + 1));
  CHECK(persist_exists(59));
  s_missed = 59;
  persist_load(&store);
  s_missed = -1;
  CHECK_INT(store.mask, 1);
  CHECK_INT(persist_unreadable(), 1 << 9);
  s_writes = 0;
  CHECK(!rename_slot(&store, 9, "Run", TODAY + 1)); // not over the one that is there
  CHECK_INT(s_writes, 0);
  s_keys[59].bytes[0] = 4;
  persist_load(&store);
  CHECK_INT(store.unreadable, 1 << 9);

  s_writes = 0;
  CHECK(rename_slot(&store, 0, "", TODAY + 1));
  CHECK_INT(s_writes, 4);
  CHECK_INT(s_written[0], 20553);
  CHECK_INT(s_written[3], 50);
  CHECK(rename_slot(&store, 9, "", TODAY + 1));
  CHECK_INT(side_records(0) + side_records(1), 0);
  CHECK_INT(persist_load(&store), LOADED);
  CHECK_INT(store.mask, 0);
}

static void check_meta_lost_on_second_side(void) {
  static uint8_t before[sizeof(s_keys)];
  static Store store;
  empty_storage();
  put_records();
  persist_load(&store);
  import_backup(IMPORT_ID);
  persist_load(&store);
  memcpy(before, s_keys, sizeof(s_keys));

  // A read that fails once.
  s_failing_read = 3;
  s_read_failures = 1;
  s_writes = 0;
  CHECK_INT(persist_load(&store), LOADED);
  check_imported(&store, IMPORT_ID);
  CHECK_INT(s_writes, 0);
  s_failing_read = -1;

  // Gone, or not readable: the place that has habits.
  for (int damaged = 0; damaged < 2; damaged++) {
    memcpy(s_keys, before, sizeof(s_keys));
    s_keys[3].size = damaged ? 5 : 0;
    s_writes = 0;
    CHECK_INT(persist_load(&store), LOADED);
    CHECK_INT(store.mask, 1);
    CHECK_INT(store.header, HEADER_DOTS);
    CHECK_INT(s_writes, damaged ? 0 : 1);
    CHECK_INT(s_keys[3].size, damaged ? 5 : META_BYTES);
    CHECK(same_keys(before, 4, KEYS - 1));
    CHECK(press(&store, 0, TODAY + 1));
    if (!damaged) CHECK_INT(persist_load(&store), LOADED);
    check_levels(&store, LONG_AGO, TODAY, 1);
    CHECK_INT(level_on(&store, TODAY + 1), LEVEL_FULL);
  }

  // Both have habits: which ones count isn't known. Nothing is deleted, and nothing is written.
  for (int damaged = 0; damaged < 2; damaged++) {
    memcpy(s_keys, before, sizeof(s_keys));
    put(41, "\x04", 1);
    s_keys[3].size = damaged ? 5 : 0;
    s_writes = 0;
    CHECK_INT(persist_load(&store), LOAD_FAILED);
    CHECK_INT(store.mask | store.unreadable, 0);
    CHECK_INT(import_backup(SECOND_ID), IMPORT_NOT_SAVED);
    CHECK(!persist_save(&store, 1));
    CHECK(!persist_save_meta(&store));
    CHECK_INT(s_writes, 0);
    CHECK(same_keys(before, 42, KEYS - 1));
  }

  // One lookup misses the second place's habit: no first start, that would hide it for good.
  memcpy(s_keys, before, sizeof(s_keys));
  s_keys[3].size = 0;
  s_missed = 50;
  s_misses = 1;
  CHECK_INT(persist_load(&store), LOADED);
  CHECK_INT(store.mask, 1);

  // Nor do the first place's habits count as gone when a lookup misses them.
  empty_storage();
  put(41, "\x04", 1);
  put(50, "\x04", 1);
  s_missed = 41;
  s_misses = 2;
  CHECK_INT(persist_load(&store), LOAD_FAILED);
  CHECK_INT(s_writes, 0);
}

// Without meta nothing is deleted, however many looks at the first place find nothing.
static void check_meta_lost_and_habit_missed(void) {
  static Store store;
  for (int misses = 1; misses <= 8; misses++) {
    empty_storage();
    put_records();
    persist_load(&store);
    import_backup(IMPORT_ID);
    persist_load(&store);
    put(40, s_keys[place(50)].bytes, s_keys[place(50)].size);
    s_keys[3].size = 5;
    s_missed = 40;
    s_misses = misses;
    persist_load(&store);
    s_missed = -1;
    CHECK(persist_exists(40) && persist_exists(50));
  }
}

// What is in the way can't be deleted, or a lookup says that it isn't there while a read does find it:
// no import, and the old habits stay.
static void check_import_clearing_fails(void) {
  static uint8_t before[sizeof(s_keys)];
  static Store store;
  for (int problem = 0; problem < 5; problem++) {
    empty_storage();
    put_records();
    persist_load(&store);
    uint8_t bytes[HABIT_BYTES_MAX];
    Habit habit = imported_habit();
    put(53, bytes, encode_habit(&habit, bytes));
    put(23554, "\x01", 1);
    memcpy(before, s_keys, sizeof(s_keys));
    if (problem == 0) s_failing_write = 53;
    if (problem == 1) s_failing_write = 23554;
    if (problem == 2) s_missed = 53, s_misses = 1;
    if (problem == 3) s_failing_read = 53, s_failing_write = 23554;
    if (problem == 4) s_unopened = true;
    CHECK_INT(import_backup(IMPORT_ID), IMPORT_NOT_SAVED);
    CHECK(persist_all_saved());
    if (problem != 4) CHECK_INT(persist_exists(53), 1);
    CHECK(same_keys(before, 0, 49));
    s_failing_write = s_failing_read = s_missed = -1;
    s_misses = NO_LIMIT;
    s_unopened = false;
    CHECK_INT(import_backup(IMPORT_ID), IMPORT_DONE);
    CHECK(!persist_exists(53) && !persist_exists(23554));
  }
}

// What can't be part of a backup, and a run that doesn't know what is stored.
static void check_import_refused(void) {
  static Store store;
  empty_storage();
  put_records();
  persist_load(&store);
  Habit habit = imported_habit();
  uint8_t bytes[HABIT_BYTES_MAX + 1] = {0}, days[DAYS_BYTES] = {0};
  int size = encode_habit(&habit, bytes);
  CHECK_INT(persist_import_begin(), IMPORT_DONE);
  CHECK_INT(persist_import_habit(-1, bytes, size), IMPORT_REFUSED);
  CHECK_INT(persist_import_habit(SLOTS, bytes, size), IMPORT_REFUSED);
  CHECK_INT(persist_import_habit(0, bytes, HABIT_FIXED_BYTES), IMPORT_REFUSED);
  CHECK_INT(persist_import_habit(0, bytes, HABIT_BYTES_MAX + 1), IMPORT_REFUSED);
  CHECK_INT(persist_import_block(0, 53, days), IMPORT_REFUSED); // before its habit
  CHECK_INT(s_writes, 0);
  CHECK_INT(persist_import_habit(0, bytes, size), IMPORT_DONE);
  // Its window starts on 2025-12-19, in block 55.
  CHECK_INT(persist_import_block(0, 52, days), IMPORT_REFUSED);
  CHECK_INT(persist_import_block(0, 56, days), IMPORT_REFUSED);
  CHECK_INT(persist_import_block(SLOTS, 53, days), IMPORT_REFUSED);
  CHECK_INT(persist_import_block(1, 53, days), IMPORT_REFUSED);
  CHECK_INT(finish_import(HEADER_VALUES, WEEK_FROM_MONDAY, LIST_LAST_DAYS, TEXT_AUTO, IMPORT_ID), IMPORT_REFUSED);
  CHECK_INT(finish_import(HEADER_DOTS, 3, LIST_LAST_DAYS, TEXT_AUTO, IMPORT_ID), IMPORT_REFUSED);
  CHECK_INT(finish_import(HEADER_DOTS, WEEK_FROM_MONDAY, LIST_VALUES, TEXT_AUTO, IMPORT_ID), IMPORT_REFUSED);
  CHECK_INT(finish_import(HEADER_DOTS, WEEK_FROM_MONDAY, LIST_LAST_DAYS, TEXT_VALUES, IMPORT_ID), IMPORT_REFUSED);
  CHECK_INT(finish_import(HEADER_DOTS, WEEK_FROM_MONDAY, LIST_LAST_DAYS, TEXT_AUTO, 0), IMPORT_REFUSED);
  CHECK_INT(s_writes, 1);

  s_missed = 3;
  s_misses = 1;
  CHECK_INT(persist_load(&store), LOAD_FAILED);
  s_writes = 0;
  CHECK_INT(persist_import_begin(), IMPORT_NOT_SAVED);
  CHECK_INT(persist_import_habit(0, bytes, size), IMPORT_NOT_SAVED);
  CHECK_INT(finish_import(HEADER_DOTS, WEEK_FROM_MONDAY, LIST_LAST_DAYS, TEXT_AUTO, IMPORT_ID), IMPORT_NOT_SAVED);
  CHECK_INT(s_writes, 0);
}

// Without a meta that tells the place in use, an import that is cut off would leave habits in both,
// and the next start couldn't tell which ones count.
static void check_import_needs_meta(void) {
  static Store store;
  for (int problem = 0; problem < 3; problem++) {
    empty_storage();
    put_records();
    if (problem == 0) s_keys[3].size = 0; // can't be written again at the load
    if (problem == 1) s_keys[3].size = 1;
    if (problem == 2) s_failing_read = 3;
    s_failing_write = 3;
    CHECK_INT(persist_load(&store), LOADED);
    CHECK_INT(import_backup(IMPORT_ID), IMPORT_NOT_SAVED);
    CHECK_INT(side_records(1), 0);
    s_failing_write = s_failing_read = -1;
    s_writes = 0;
    s_writes_left = 3; // meta, the habit and a block
    CHECK_INT(import_backup(IMPORT_ID), IMPORT_NOT_SAVED);
    CHECK_INT(s_written[0], 3);
    s_writes_left = NO_LIMIT;
    CHECK_INT(persist_load(&store), LOADED);
    check_habits(&store, 0x3f);
    CHECK_INT(side_records(1), 0);
  }

  // Also on a watch that just had its first start, whose meta couldn't be written then.
  for (int saved = 0; saved < 2; saved++) {
    empty_storage();
    if (!saved) s_failing_write = 3;
    CHECK_INT(persist_load(&store), LOADED);
    if (!saved) CHECK_INT(import_backup(IMPORT_ID), IMPORT_NOT_SAVED);
    CHECK_INT(side_records(1), 0);
    s_failing_write = -1;
    s_writes = 0;
    CHECK_INT(import_two(IMPORT_ID), IMPORT_DONE);
    CHECK_INT(s_written[0], saved ? 51 : 3);
    CHECK_INT(persist_load(&store), LOADED);
    CHECK_INT(store.mask, 1 << 1 | 1 << 4);
    CHECK_INT(persist_id(), IMPORT_ID);
  }
}

// Two habits without older days, in the slots 2 and 5.
static ImportResult import_two(uint32_t id) {
  static Store samples;
  sample_store(&samples, TODAY);
  ImportResult result = persist_import_begin();
  for (int slot = 1; result == IMPORT_DONE && slot < 5; slot += 3) {
    uint8_t bytes[HABIT_BYTES_MAX];
    int size = encode_habit(&samples.habits[slot], bytes);
    result = persist_import_habit(slot, bytes, size);
  }
  if (result != IMPORT_DONE) return result;
  return finish_import(HEADER_DOTS, WEEK_FROM_MONDAY, LIST_LAST_DAYS, TEXT_AUTO, id);
}

static void check_first_launch_id(void) {
  static Store store;
  empty_storage();
  persist_load(&store);
  CHECK_INT(s_keys[3].size, META_BYTES);
  CHECK_INT(s_keys[3].bytes[2], 0);
  CHECK_INT(persist_id(), 1797580800);
  persist_load(&store);
  CHECK_INT(persist_id(), 1797580800);
}

// Over ten habits with archives, one of them unreadable, and no header. One Select on the
// first habit then finishes the day.
static void check_demo(int days, int archives) {
  static Store store, samples;
  empty_storage();
  put_samples(TODAY - 1000);
  persist_load(&store);
  for (int i = 6; i < SLOTS; i++) CHECK(rename_slot(&store, i, "Mine", TODAY - 1000));
  for (int i = 0; i < SLOTS; i++) {
    CHECK(press(&store, i, TODAY - 1000));
    CHECK(press(&store, i, TODAY - 600));
  }
  store.header = HEADER_NONE;
  CHECK(persist_save_meta(&store));
  s_keys[45].size = 1;

  CHECK(demo_seed(TODAY, days, 1));
  CHECK_INT(persist_load(&store), LOADED);
  CHECK_INT(store.mask, 0x3f);
  CHECK_INT(store.unreadable, 0);
  CHECK_INT(store.header, HEADER_DOTS);
  sample_store(&samples, TODAY);
  for (int i = 0; i < 6; i++) {
    CHECK_STR(store.habits[i].name, samples.habits[i].name);
    CHECK_INT(store.habits[i].color, samples.habits[i].color);
    CHECK_INT(store.habits[i].max_level, samples.habits[i].max_level);
    CHECK_INT(store.habits[i].start, i == 2 ? day_number(2026, 11, 15) : TODAY - days + 1);
  }
  int records = 0;
  for (int key = 64; key < KEYS; key++) records += s_keys[key].size > 0;
  CHECK_INT(records, archives);

  // The second habit has every day, also in the archive.
  CHECK_INT(habit_streaks(&store.habits[1], TODAY).current, days);
  MonthView view = month_view(TODAY);
  static Month month;
  do {
    month_build(&month, &store.habits[1], &view, TODAY, WEEK_FROM_MONDAY, 1, persist_read_archive);
    for (int i = 0; i < month.count; i++) CHECK(month.levels[i] == 2 || month.levels[i] < 0);
  } while (month_move(&view, &store.habits[1], TODAY, -1));

  Overview overview;
  overview_build(&overview, &store, TODAY);
  CHECK(!all_full(&overview));
  CHECK(press(&store, 0, TODAY));
  overview_build(&overview, &store, TODAY);
  CHECK(all_full(&overview));
}

// A restart keeps what was changed since; another build starts over.
static void check_demo_once(void) {
  static Store store;
  empty_storage();
  CHECK(demo_seed(TODAY, 120, 1));
  persist_load(&store);
  CHECK(press(&store, 0, TODAY));
  s_writes = 0;
  CHECK(demo_seed(TODAY + 1, 120, 1));
  CHECK_INT(s_writes, 0);
  persist_load(&store);
  CHECK_INT(habit_level(&store.habits[0], TODAY), 2);
  CHECK(demo_seed(TODAY + 1, 120, 2));
  persist_load(&store);
  CHECK_INT(habit_level(&store.habits[0], TODAY + 1), 1);
  // A Saturday: the weekdays' habit is full today too.
  Overview overview;
  CHECK(press(&store, 0, TODAY + 1));
  overview_build(&overview, &store, TODAY + 1);
  CHECK(all_full(&overview));
}

// Cut off after any write or delete, or with one failed write, over other demo data: the next start
// gives the same bytes. The build that seeded before starts over too, once anything has changed.
static void check_demo_cut_off(void) {
  static uint8_t before[sizeof(s_keys)], whole[sizeof(s_keys)], cut_off[sizeof(s_keys)];
  empty_storage();
  CHECK(demo_seed(TODAY - 3, 900, 1));
  memcpy(before, s_keys, sizeof(s_keys));
  s_writes = 0;
  CHECK(demo_seed(TODAY, 1100, 2));
  int writes = s_writes;
  memcpy(whole, s_keys, sizeof(s_keys));
  for (int left = 0; left < writes; left++) {
    memcpy(s_keys, before, sizeof(s_keys));
    s_writes_left = left;
    CHECK(!demo_seed(TODAY, 1100, 2));
    s_writes_left = NO_LIMIT;
    memcpy(cut_off, s_keys, sizeof(s_keys));
    check_seeds_again(TODAY, 1100, 2, whole);
    memcpy(s_keys, cut_off, sizeof(s_keys));
    check_seeds_again(TODAY - 3, 900, 1, before);
  }
  const int failing[] = {3, 40, 45, 60}; // meta, the first and last habit, the marker
  for (int i = 0; i < 4; i++) {
    memcpy(s_keys, before, sizeof(s_keys));
    s_failing_write = failing[i];
    CHECK(!demo_seed(TODAY, 1100, 2));
    s_failing_write = -1;
    check_seeds_again(TODAY, 1100, 2, whole);
  }
}

static void check_seeds_again(int32_t today, int days, int32_t build, const void *expected) {
  CHECK(demo_seed(today, days, build));
  static uint8_t seeded[sizeof(s_keys)];
  memcpy(seeded, s_keys, sizeof(s_keys));
  memcpy(s_keys, expected, sizeof(s_keys));
  for (int key = 0; key < KEYS; key++) {
    // Not the bytes past its size: those are left from an earlier value.
    size_t used = offsetof(__typeof__(s_keys[0]), bytes) + (size_t)s_keys[key].size;
    CHECK(memcmp(seeded + (size_t)key * sizeof(s_keys[0]), &s_keys[key], used) == 0);
  }
}
