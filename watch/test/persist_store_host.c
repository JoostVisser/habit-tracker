#include "persist_store.h"

#include <pebble.h>

#include "check.h"
#include "settings.h"
#include "streaks.h"

#define TODAY 20805
#define KEYS 64
#define NO_LIMIT -1

// The storage: a key holds a value when its size isn't 0.
static struct {
  int size;
  uint8_t bytes[256];
} s_keys[KEYS];
static int s_failing_write = -1; // a key, or -1
static int s_failing_read = -1;
static int s_missed = -1;     // a key whose lookup fails: it looks as if nothing is there
static int s_misses = NO_LIMIT; // that many times
static bool s_unopened; // no lookup or read works, as when the storage file can't be opened
static int s_writes;                // writes and deletes that were done
static int s_writes_left = NO_LIMIT; // then storage is cut off, as when the app is killed

static const char *const NAMES[] = {"Read", "Meditate", "Stretch", "Journal", "No social media", "Water"};

static bool missed(uint32_t key);
static bool may_write(uint32_t key);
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
static void check_first_launch_with_failing_write(void);
static void check_old_records(void);
static void put_trial_records(void);
static void put_version_2_records(void);
static void check_failed_writes(void);
static void check_ten_after_restart(void);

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
  check_first_launch_with_failing_write();
  check_old_records();
  check_failed_writes();
  check_ten_after_restart();
  return checks_done("persist_store");
}

bool persist_exists(uint32_t key) {
  return s_keys[key].size > 0 && !s_unopened && !missed(key);
}

static bool missed(uint32_t key) {
  if ((int)key != s_missed || s_misses == 0) return false;
  if (s_misses > 0) s_misses--;
  return true;
}

int persist_read_data(uint32_t key, void *buffer, size_t size) {
  if (s_unopened) return -4;
  if (!persist_exists(key)) return E_DOES_NOT_EXIST;
  if ((int)key == s_failing_read) return -4;
  size_t count = (size_t)s_keys[key].size < size ? (size_t)s_keys[key].size : size;
  memcpy(buffer, s_keys[key].bytes, count);
  return (int)count;
}

int persist_write_data(uint32_t key, const void *data, size_t size) {
  if (!may_write(key)) return -6;
  memcpy(s_keys[key].bytes, data, size);
  s_keys[key].size = (int)size;
  return (int)size;
}

int32_t persist_delete(uint32_t key) {
  if (s_keys[key].size == 0) return E_DOES_NOT_EXIST;
  if (!may_write(key)) return -6;
  s_keys[key].size = 0;
  return 1;
}

static bool may_write(uint32_t key) {
  if ((int)key == s_failing_write || s_writes_left == 0) return false;
  if (s_writes_left > 0) s_writes_left--;
  s_writes++;
  return true;
}

static void put(uint32_t key, const void *bytes, int size) {
  memset(&s_keys[key], 0, sizeof(s_keys[key]));
  memcpy(s_keys[key].bytes, bytes, (size_t)size);
  s_keys[key].size = size;
}

static void empty_storage(void) {
  memset(s_keys, 0, sizeof(s_keys));
  s_failing_write = s_failing_read = s_missed = -1;
  s_misses = NO_LIMIT;
  s_unopened = false;
  s_writes = 0;
  s_writes_left = NO_LIMIT;
}

// Which of keys `first` to `last` hold the same bytes as in `before`.
static bool same_keys(const void *before, int first, int last) {
  size_t key = sizeof(s_keys[0]);
  return memcmp((const uint8_t *)before + (size_t)first * key, &s_keys[first],
                (size_t)(last - first + 1) * key) == 0;
}

// The six sample habits, with a carry on the second: a first launch would write other bytes.
static Store stored_habits(void) {
  Store store;
  store_seed(&store, TODAY);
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
  store_seed(&store, TODAY);
  store_default_habit(&store.habits[0], 0, TODAY);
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

  store.header = HEADER_DATE;
  CHECK(persist_save_meta(&store));
  CHECK_INT(s_keys[3].size, 2);
  CHECK_INT(s_keys[3].bytes[0], 3);
  CHECK_INT(s_keys[3].bytes[1], 1);
  static Store read;
  CHECK_INT(persist_load(&read, TODAY), LOADED);
  CHECK_INT(read.header, HEADER_DATE);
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
  CHECK_INT(persist_load(&store, TODAY), LOAD_FAILED);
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
  CHECK_INT(persist_load(&store, TODAY), LOADED);
  check_habits(&store, 0x3f);
}

// A record missed at the start is not written over, or deleted, by what the page sends.
static void check_missed_record(void) {
  static Store store;
  empty_storage();
  put_records();
  persist_load(&store, TODAY);
  static uint8_t before[sizeof(s_keys)];
  memcpy(before, s_keys, sizeof(s_keys));
  s_missed = 42;
  CHECK_INT(persist_load(&store, TODAY), LOADED);
  CHECK_INT(store.mask, 0x3b);
  s_missed = -1;
  SettingsMessage message = {.has_format = true, .format = 1};
  message.slots[2].name = "Stretch";
  CHECK(!persist_save(&store, settings_apply(&store, &message, TODAY).touched));
  CHECK(same_keys(before, 0, KEYS - 1));
  message.slots[2].name = "";
  CHECK(!persist_save(&store, settings_apply(&store, &message, TODAY).touched));
  CHECK(same_keys(before, 0, KEYS - 1));
  CHECK_INT(persist_load(&store, TODAY), LOADED);
  check_habits(&store, 0x3f);

  // Nor while the storage can't be opened, or by a later try.
  message.slots[2].name = "Stretch";
  s_missed = 42;
  persist_load(&store, TODAY);
  s_missed = -1;
  s_unopened = true;
  CHECK(!persist_save(&store, settings_apply(&store, &message, TODAY).touched));
  s_unopened = false;
  CHECK(!persist_save(&store, 1)); // a Select on another habit
  CHECK(same_keys(before, 0, KEYS - 1));

  // Nor when the second look misses it once more (it asks twice), or misses it and the write fails.
  for (int misses = 2; misses <= 3; misses++) {
    s_missed = 42;
    s_misses = misses;
    s_failing_write = 42;
    persist_load(&store, TODAY);
    if (misses == 2) s_failing_write = -1;
    CHECK(!persist_save(&store, settings_apply(&store, &message, TODAY).touched));
    s_failing_write = -1;
    CHECK_INT(s_misses, 0);
    CHECK(!persist_save(&store, 1));
    CHECK(same_keys(before, 0, KEYS - 1));
  }

  // Nor by a sample habit, when it is the only record and meta is gone too. (Slot 1: it
  // isn't the sample's own bytes.)
  empty_storage();
  put_records();
  for (int key = 40; key < 46; key++) {
    if (key != 41) s_keys[key].size = 0;
  }
  s_keys[3].size = 0;
  memcpy(before, s_keys, sizeof(s_keys));
  s_missed = 41;
  s_misses = 1;
  CHECK_INT(persist_load(&store, TODAY), LOAD_NOT_SAVED);
  CHECK(same_keys(before, 41, 41));
  CHECK_INT(persist_load(&store, TODAY), LOADED);
  CHECK_INT(store.unreadable, 0);
  CHECK(store_has(&store, 1));

  // A slot that is empty takes a new habit, and later changes to it.
  message.slots[2].name = NULL;
  message.slots[6].name = "Floss";
  CHECK(persist_save(&store, settings_apply(&store, &message, TODAY).touched));
  habit_set_level(&store.habits[6], TODAY, 1);
  CHECK(persist_save(&store, 0x40));
  CHECK_INT(persist_load(&store, TODAY), LOADED);
  CHECK_INT(habit_level(&store.habits[6], TODAY), 1);
}

// The day a habit was added stays when its window moves, and when the app starts again.
static void check_start_day(void) {
  empty_storage();
  static Store store;
  persist_load(&store, TODAY);
  SettingsMessage message = {.has_format = true, .format = 1};
  message.slots[6].name = "Floss";
  CHECK(persist_save(&store, settings_apply(&store, &message, TODAY).touched));
  CHECK_INT(persist_load(&store, TODAY + 1), LOADED);
  CHECK_INT(store.habits[6].start, TODAY);
  CHECK_INT(store.habits[6].anchor, TODAY);

  CHECK(habit_cycle_level(&store.habits[6], TODAY + 1));
  CHECK(persist_save(&store, 0x40));
  CHECK_INT(persist_load(&store, TODAY + 1), LOADED);
  CHECK_INT(store.habits[6].start, TODAY);
  CHECK_INT(store.habits[6].anchor, TODAY + 1);
}

static void check_days_away(void) {
  empty_storage();
  static Store store;
  persist_load(&store, TODAY);
  s_writes = 0;
  CHECK_INT(persist_load(&store, TODAY + 3), LOADED);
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
  static Store store, ahead, back;
  persist_load(&store, TODAY);
  s_writes = 0;
  CHECK_INT(persist_load(&ahead, TODAY + 365), LOADED);
  CHECK_INT(habit_level(&ahead.habits[0], TODAY + 365), 0);
  CHECK_INT(persist_load(&back, TODAY), LOADED);
  CHECK(memcmp(&back, &store, sizeof(store)) == 0);
  CHECK_INT(s_writes, 0);
}

// 400 days in a row, with a restart after every write.
static void check_long_streak(void) {
  empty_storage();
  static Store store;
  persist_load(&store, TODAY);
  store_default_habit(&store.habits[0], 0, TODAY);
  for (int32_t day = TODAY; day < TODAY + 400; day++) {
    habit_set_level(&store.habits[0], day, 1);
    CHECK(persist_save(&store, 1));
    CHECK_INT(persist_load(&store, day), LOADED);
    CHECK_INT(habit_streaks(&store.habits[0], day).current, day - TODAY + 1);
    CHECK_INT(store.habits[0].start, TODAY);
  }
  CHECK_INT(habit_streaks(&store.habits[0], TODAY + 399).longest, 400);
}

static void check_unreadable(void) {
  for (int damage = 0; damage < 4; damage++) {
    empty_storage();
    static Store store;
    persist_load(&store, TODAY);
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
    CHECK_INT(persist_load(&store, TODAY), LOADED);
    CHECK_INT(store.mask, 0x3b);
    CHECK_INT(store.unreadable, 4);
    CHECK_STR(store.habits[3].name, "Journal");
    CHECK_INT(s_writes, 0);

    habit_cycle_level(&store.habits[0], TODAY);
    CHECK(persist_save(&store, 1));
    SettingsMessage message = {.has_format = true, .format = 1};
    message.slots[2].name = "Stretch more";
    CHECK(persist_save(&store, settings_apply(&store, &message, TODAY).touched));
    CHECK(persist_save(&store, 0xffff)); // whatever is asked for
    CHECK(same_keys(before, 42, 42));

    message.slots[2].name = "";
    CHECK(persist_save(&store, settings_apply(&store, &message, TODAY).touched));
    CHECK(!persist_exists(42));
    CHECK_INT(persist_load(&store, TODAY), LOADED);
    CHECK_INT(store.mask, 0x3b);
    CHECK_INT(store.unreadable, 0);
  }
}

static void check_meta_lost(void) {
  static Store store;
  // Gone: the habits are there, and meta is written again.
  empty_storage();
  persist_load(&store, TODAY);
  store.mask &= (uint16_t)~1;
  persist_save(&store, 1);
  s_keys[3].size = 0;
  s_writes = 0;
  CHECK_INT(persist_load(&store, TODAY), LOADED);
  CHECK_INT(store.mask, 0x3e);
  CHECK_INT(store.header, HEADER_DOTS);
  CHECK_INT(s_writes, 1);
  CHECK(persist_exists(3));

  // One lookup misses it: that is no first start, so the header stays and the removed habit too.
  empty_storage();
  put_records();
  persist_load(&store, TODAY);
  store.mask &= (uint16_t)~1;
  store.header = HEADER_DATE;
  CHECK(persist_save(&store, 1));
  CHECK(persist_save_meta(&store));
  s_writes = 0;
  s_missed = 3;
  s_misses = 1;
  CHECK_INT(persist_load(&store, TODAY), LOAD_FAILED);
  CHECK_INT(s_writes, 0);
  CHECK_INT(persist_load(&store, TODAY), LOADED);
  check_habits(&store, 0x3e);
  CHECK_INT(store.header, HEADER_DATE);

  // Not readable, or its read fails: left as it is.
  for (int damaged = 0; damaged < 2; damaged++) {
    s_failing_read = damaged ? -1 : 3;
    if (damaged) put(3, (const uint8_t[]){9, 9}, 2);
    s_writes = 0;
    CHECK_INT(persist_load(&store, TODAY), LOADED);
    CHECK_INT(store.mask, 0x3e);
    CHECK_INT(store.header, HEADER_DOTS);
    CHECK_INT(s_writes, 0);
  }

  // Gone with a habit that can't be read: that record stays too.
  empty_storage();
  put_records();
  persist_load(&store, TODAY);
  habit_set_level(&store.habits[0], TODAY + 1, 2);
  persist_save(&store, 1);
  s_keys[41].bytes[0] = 4;
  s_keys[3].size = 0;
  CHECK_INT(persist_load(&store, TODAY + 1), LOADED);
  CHECK_INT(habit_level(&store.habits[0], TODAY + 1), 2);
  CHECK_INT(store.mask, 0x3d);
  CHECK_INT(store.unreadable, 2);
  CHECK_INT(s_keys[41].bytes[0], 4);

  // Every record there, none of them readable: still no sample habits.
  empty_storage();
  put(40, "\x04", 1);
  CHECK_INT(persist_load(&store, TODAY), LOADED);
  CHECK_INT(store.mask, 0);
  CHECK_INT(store.unreadable, 1);
  CHECK_INT(s_keys[40].size, 1);
}

static void check_first_launch(void) {
  empty_storage();
  static Store store, seed;
  store_seed(&seed, TODAY);
  CHECK_INT(persist_load(&store, TODAY), LOADED);
  CHECK(memcmp(&store, &seed, sizeof(store)) == 0);
  CHECK_INT(s_writes, 7);
  int bytes = s_keys[3].size;
  for (int key = 40; key < 50; key++) bytes += s_keys[key].size;
  CHECK_INT(persist_bytes(&store), bytes);
  CHECK_INT(persist_load(&store, TODAY), LOADED);
  CHECK(memcmp(&store, &seed, sizeof(store)) == 0);
  CHECK_INT(s_writes, 7);

  SettingsMessage message = {.has_format = true, .format = 1};
  for (int i = 0; i < SLOTS; i++) message.slots[i].name = "";
  SettingsResult result = settings_apply(&store, &message, TODAY);
  CHECK_INT(result.removed, 6);
  CHECK(persist_save(&store, result.touched));
  CHECK_INT(persist_load(&store, TODAY), LOADED);
  CHECK_INT(store.mask, 0);
  CHECK_INT(store.unreadable, 0);
}

// Cut off after any write: the next start keeps the habits that were written, or starts over when
// there are none.
static void check_first_launch_cut_off(void) {
  for (int writes = 0; writes <= 7; writes++) {
    empty_storage();
    static Store store, seed;
    store_seed(&seed, TODAY);
    s_writes_left = writes;
    CHECK_INT(persist_load(&store, TODAY), writes == 7 ? LOADED : LOAD_NOT_SAVED);
    CHECK_INT(s_writes, writes);
    s_writes_left = NO_LIMIT;
    CHECK_INT(persist_load(&store, TODAY), LOADED);
    int habits = writes == 0 || writes > 6 ? 6 : writes;
    CHECK_INT(store.mask, (1 << habits) - 1);
    for (int i = 0; i < habits; i++) {
      CHECK(memcmp(&store.habits[i], &seed.habits[i], sizeof(Habit)) == 0);
    }
    CHECK(persist_exists(3));
  }
}

// One habit can't be written: meta waits for it, and the next save completes the first launch.
static void check_first_launch_with_failing_write(void) {
  empty_storage();
  static Store store;
  s_failing_write = 42;
  CHECK_INT(persist_load(&store, TODAY), LOAD_NOT_SAVED);
  CHECK(!persist_exists(3));
  CHECK(!persist_save(&store, 1)); // still failing
  CHECK(!persist_exists(3));
  s_failing_write = -1;
  CHECK(persist_save(&store, 1));
  CHECK(persist_exists(42));
  CHECK(persist_exists(3));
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
    static Store store, seed;
    store_seed(&seed, TODAY);
    for (int start = 0; start < 2; start++) {
      CHECK_INT(persist_load(&store, TODAY), LOADED);
      CHECK(memcmp(&store, &seed, sizeof(store)) == 0);
      CHECK_INT(s_writes, 7);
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
  static Store store, read;
  persist_load(&store, TODAY);
  s_failing_write = 40;
  habit_set_level(&store.habits[0], TODAY, 2);
  CHECK(!persist_save(&store, 1));
  s_failing_write = -1;
  habit_set_level(&store.habits[1], TODAY, 1);
  s_writes = 0;
  CHECK(persist_save(&store, 2)); // the next Select, on another habit, writes both
  CHECK_INT(s_writes, 2);
  CHECK_INT(persist_load(&read, TODAY), LOADED);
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
  store.header = HEADER_DATE;
  CHECK(!persist_save_meta(&store));
  s_failing_write = -1;
  CHECK(persist_save(&store, 1));
  CHECK_INT(persist_load(&read, TODAY), LOADED);
  CHECK_INT(read.header, HEADER_DATE);
}

// A settings message with a ninth and a tenth habit and the date header, then a restart.
static void check_ten_after_restart(void) {
  memset(s_keys, 0, sizeof(s_keys));
  static Store store, read;
  CHECK_INT(persist_load(&store, TODAY), LOADED);
  SettingsMessage message = {.has_format = true, .format = 1, .has_header = true, .header = HEADER_DATE};
  for (int i = 6; i < SLOTS; i++) message.slots[i].name = "Floss";
  SettingsResult result = settings_apply(&store, &message, TODAY);
  CHECK(persist_save(&store, result.touched));
  CHECK(result.header_changed && persist_save_meta(&store));
  CHECK(persist_exists(48) && persist_exists(49) && !persist_exists(50));
  CHECK_INT(persist_load(&read, TODAY), LOADED);
  CHECK_INT(read.mask, 0x3ff);
  CHECK_INT(read.header, HEADER_DATE);
  CHECK(memcmp(&read, &store, sizeof(store)) == 0);

  // Saving the same settings again changes nothing, but writes what failed the first time.
  s_failing_write = 3;
  store.header = HEADER_DOTS;
  CHECK(!persist_save_meta(&store));
  CHECK(!persist_save(&store, 0));
  s_failing_write = -1;
  CHECK(persist_save(&store, 0));
  s_writes = 0;
  CHECK(persist_save(&store, 0));
  CHECK_INT(s_writes, 0);
  CHECK_INT(persist_load(&read, TODAY), LOADED);
  CHECK_INT(read.header, HEADER_DOTS);
}
