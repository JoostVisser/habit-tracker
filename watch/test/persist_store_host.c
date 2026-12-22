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
static int s_good_reads; // of that key, before they fail
static int s_missed = -1;     // a key whose lookup fails: it looks as if nothing is there
static int s_misses = NO_LIMIT; // that many times
static bool s_unopened; // no lookup or read works, as when the storage file can't be opened
static int s_writes;                // writes and deletes that were done
static int s_writes_left = NO_LIMIT; // then storage is cut off, as when the app is killed

static const char *const NAMES[] = {"Read", "Meditate", "Stretch", "Journal", "No social media", "Water"};

static bool missed(uint32_t key);
static bool may_write(uint32_t key);
static void check_format(void);
static void check_upgrade(void);
static void check_upgrade_cut_off(void);
static void check_upgrade_with_failing_write(void);
static void check_upgrade_later(void);
static void check_damaged_spike_records(void);
static void check_failed_spike_read(void);
static void check_storage_not_opened(void);
static void check_missed_record(void);
static void check_days_away(void);
static void check_wrong_clock(void);
static void check_long_streak(void);
static void check_unreadable(void);
static void check_meta_lost(void);
static void check_first_launch(void);
static void check_failed_writes(void);
static void check_ten_after_restart(void);

int main(void) {
  check_format();
  check_upgrade();
  check_upgrade_cut_off();
  check_upgrade_with_failing_write();
  check_upgrade_later();
  check_damaged_spike_records();
  check_failed_spike_read();
  check_storage_not_opened();
  check_missed_record();
  check_days_away();
  check_wrong_clock();
  check_long_streak();
  check_unreadable();
  check_meta_lost();
  check_first_launch();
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
  if ((int)key == s_failing_read && s_good_reads-- <= 0) return -4;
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
  s_good_reads = 0;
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

// The six sample habits as the spike's build wrote them on TODAY, with a carry on the second.
static void put_spike_records(void) {
  static const uint8_t HEADS[6][7] = {
      {6, 2, 0, 0, 0, 0, 4},  {4, 2, 7, 0, 0x2c, 1, 8},  {1, 2, 0, 0, 0, 0, 7},
      {5, 2, 0, 0, 0, 0, 7}, {7, 1, 0, 0, 0, 0, 15}, {2, 1, 0, 0, 0, 0, 5}};
  static const uint8_t WEEKS[6][7] = {{2, 1, 2, 2, 0, 2, 1}, {2, 2, 0, 1, 2, 2, 0},
                                      {0, 1, 1, 2, 2, 1, 0}, {2, 2, 2, 0, 1, 2, 0},
                                      {1, 0, 1, 1, 1, 1, 1}, {1, 1, 1, 0, 1, 1, 1}};
  const uint8_t meta[8] = {1, 8, 0x45, 0x51, 0x3f, 0x10, 2, 0};
  put(1, meta, sizeof(meta));
  for (int i = 0; i < 6; i++) {
    uint8_t habit[55];
    memcpy(habit, HEADS[i], 7);
    memcpy(habit + 7, NAMES[i], strlen(NAMES[i]));
    put(10 + (uint32_t)i, habit, 7 + (int)strlen(NAMES[i]));
    uint8_t days[92] = {0};
    for (int k = 0; k < 7; k++) {
      int place = (TODAY - 6 + k) % 368;
      days[place / 4] |= (uint8_t)(WEEKS[i][k] << (2 * (place % 4)));
    }
    put(20 + (uint32_t)i, days, sizeof(days));
  }
}

// The slots in `slots` hold what put_spike_records wrote, and no other slot holds a habit.
static void check_spike_habits(const Store *store, uint16_t slots) {
  Store expected;
  store_seed(&expected, TODAY); // the same habits and week
  expected.habits[1].carry = 7;
  expected.habits[1].longest_before = 300;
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
  CHECK(persist_save(&store, 1));
  CHECK_INT(s_keys[30].size, 105);
  const uint8_t head[] = {2, 6, 2, 0x45, 0x51, 0, 0, 0, 0};
  CHECK(memcmp(s_keys[30].bytes, head, sizeof(head)) == 0);
  CHECK(memcmp(s_keys[30].bytes + 9, store.habits[0].days, 92) == 0);
  CHECK(memcmp(s_keys[30].bytes + 101, "Read", 4) == 0);

  memset(store.habits[0].name, 'x', NAME_BYTES);
  CHECK(persist_save(&store, 1));
  CHECK_INT(s_keys[30].size, 149);
  CHECK_INT(s_writes, 2);

  store.header = HEADER_DATE;
  CHECK(persist_save_meta(&store));
  CHECK_INT(s_keys[2].size, 2);
  CHECK_INT(s_keys[2].bytes[0], 2);
  CHECK_INT(s_keys[2].bytes[1], 1);
  static Store read;
  CHECK_INT(persist_load(&read, TODAY), LOADED);
  CHECK_INT(read.header, HEADER_DATE);
  CHECK_INT(read.mask, 1);
}

static void check_upgrade(void) {
  empty_storage();
  put_spike_records();
  static uint8_t before[sizeof(s_keys)];
  memcpy(before, s_keys, sizeof(s_keys));
  static Store store;
  CHECK_INT(persist_load(&store, TODAY), LOADED);
  check_spike_habits(&store, 0x3f);
  CHECK_INT(store.unreadable, 0);
  CHECK_INT(store.header, HEADER_DOTS);
  CHECK_INT(habit_streaks(&store.habits[2], TODAY).current, 5);
  CHECK_INT(s_writes, 7);
  CHECK(persist_exists(2));
  for (uint32_t key = 30; key < 36; key++) CHECK(persist_exists(key));
  CHECK(same_keys(before, 0, 1));
  CHECK(same_keys(before, 3, 29)); // the spike's build still finds its own data
  CHECK(same_keys(before, 36, KEYS - 1));

  // The next start reads the new records only, even with the old ones changed by the old build.
  put(10, "x", 1);
  CHECK_INT(persist_load(&store, TODAY), LOADED);
  check_spike_habits(&store, 0x3f);
  CHECK_INT(store.unreadable, 0);
  CHECK_INT(s_writes, 7);

  int bytes = s_keys[2].size;
  for (int key = 30; key < 40; key++) bytes += s_keys[key].size;
  CHECK_INT(persist_bytes(&store), bytes);
}

static void check_upgrade_cut_off(void) {
  for (int writes = 0; writes <= 7; writes++) {
    empty_storage();
    put_spike_records();
    static Store store;
    s_writes_left = writes;
    CHECK_INT(persist_load(&store, TODAY), writes == 7 ? LOADED : LOAD_NOT_SAVED);
    CHECK_INT(s_writes, writes);
    s_writes_left = NO_LIMIT;
    CHECK_INT(persist_load(&store, TODAY), LOADED);
    check_spike_habits(&store, 0x3f);
    CHECK_INT(s_writes, 7); // each habit is written once
  }
}

// One habit can't be written: meta has to wait for it, or the next start would miss it.
static void check_upgrade_with_failing_write(void) {
  static Store store;
  empty_storage();
  put_spike_records();
  s_failing_write = 32;
  CHECK_INT(persist_load(&store, TODAY), LOAD_NOT_SAVED);
  CHECK(!persist_exists(2));
  CHECK(!persist_save(&store, 1)); // still failing
  CHECK(!persist_exists(2));
  s_failing_write = -1;
  static Store restarted;
  CHECK_INT(persist_load(&restarted, TODAY), LOADED);
  check_spike_habits(&restarted, 0x3f);

  // Or the next save completes the upgrade.
  empty_storage();
  put_spike_records();
  s_failing_write = 32;
  CHECK_INT(persist_load(&store, TODAY), LOAD_NOT_SAVED);
  s_failing_write = -1;
  CHECK(persist_save(&store, 1));
  CHECK(persist_exists(32));
  CHECK(persist_exists(2));
}

// The records keep the spike's anchor day; nothing is counted twice or lost.
static void check_upgrade_later(void) {
  empty_storage();
  put_spike_records();
  static Store store;
  CHECK_INT(persist_load(&store, TODAY + 3), LOADED);
  check_spike_habits(&store, 0x3f);
}

static void check_damaged_spike_records(void) {
  static Store store;
  // Its meta damaged or gone: today is the anchor, and the levels are the same.
  for (int damage = 0; damage < 2; damage++) {
    empty_storage();
    put_spike_records();
    if (damage == 0) put(1, "\x09\x09", 2);
    if (damage == 1) s_keys[1].size = 0;
    CHECK_INT(persist_load(&store, TODAY), LOADED);
    check_spike_habits(&store, 0x3f);
    CHECK_INT(store.unreadable, 0);
  }

  // One of its habits damaged, in the head or the days: the others load, and it stays left out,
  // with the notice at every start, until it is removed. The spike's bytes stay for good.
  for (int damage = 0; damage < 7; damage++) {
    empty_storage();
    put_spike_records();
    if (damage == 0) put(12, "\x01\x02", 2);
    if (damage == 1) put(22, "\x01\x02", 2);
    if (damage == 2) s_keys[12].bytes[1] = 0; // max level
    if (damage == 3) s_keys[12].bytes[1] = 3;
    if (damage == 4) s_keys[12].bytes[6] = 6; // name length
    if (damage == 5) {
      uint8_t head[56] = {1, 2, 0, 0, 0, 0, 49};
      memset(head + 7, 'x', 49);
      put(12, head, sizeof(head));
    }
    if (damage == 6) s_keys[22].size = 93;
    static uint8_t before[sizeof(s_keys)];
    memcpy(before, s_keys, sizeof(s_keys));
    SettingsMessage message = {.has_format = true, .format = 1};
    message.slots[2].name = "Stretch more";
    for (int start = 0; start < 3; start++) {
      CHECK_INT(persist_load(&store, TODAY), LOADED);
      check_spike_habits(&store, 0x3b);
      CHECK_INT(store.unreadable, 4);
      CHECK(persist_save(&store, settings_apply(&store, &message, TODAY).touched));
    }
    CHECK(persist_exists(2)); // nothing waits for it
    message.slots[2].name = "";
    CHECK(persist_save(&store, settings_apply(&store, &message, TODAY).touched));
    CHECK_INT(persist_load(&store, TODAY), LOADED);
    check_spike_habits(&store, 0x3b);
    CHECK_INT(store.unreadable, 0);
    CHECK(same_keys(before, 3, 29));
  }

  // Cut off at any write, and then started again: still left out.
  for (int writes = 0; writes <= 7; writes++) {
    empty_storage();
    put_spike_records();
    put(12, "\x01\x02", 2);
    s_writes_left = writes;
    persist_load(&store, TODAY);
    s_writes_left = NO_LIMIT;
    CHECK_INT(persist_load(&store, TODAY), LOADED);
    check_spike_habits(&store, 0x3b);
    CHECK_INT(store.unreadable, 4);
  }

  // A habit removed in the spike's build stays removed, also when its records are still there.
  empty_storage();
  put_spike_records();
  s_keys[1].bytes[4] = 0x3b;
  CHECK_INT(persist_load(&store, TODAY), LOADED);
  check_spike_habits(&store, 0x3b);
  CHECK_INT(store.unreadable, 0);

  // Every habit removed there: no sample habits.
  empty_storage();
  put(1, (const uint8_t[]){1, 0, 0x45, 0x51, 0, 0, 0, 0}, 8);
  CHECK_INT(persist_load(&store, TODAY), LOADED);
  CHECK_INT(store.mask, 0);
}

// A read that fails once doesn't cost the habit: the next start tries again.
static void check_failed_spike_read(void) {
  static Store store;
  for (int key = 12; key <= 22; key += 10) {
    empty_storage();
    put_spike_records();
    s_failing_read = key;
    CHECK_INT(persist_load(&store, TODAY), LOADED);
    CHECK_INT(store.unreadable, 4);
    CHECK(persist_save(&store, 1)); // a Select in between
    s_failing_read = -1;
    CHECK_INT(persist_load(&store, TODAY), LOADED);
    check_spike_habits(&store, 0x3f);
    CHECK_INT(store.unreadable, 0);
    CHECK(persist_exists(2));
  }

  // Nor does a lookup that finds nothing, for a habit its meta names.
  for (int key = 12; key <= 22; key += 10) {
    empty_storage();
    put_spike_records();
    s_missed = key;
    CHECK_INT(persist_load(&store, TODAY), LOADED);
    CHECK_INT(store.unreadable, 4);
    s_missed = -1;
    CHECK_INT(persist_load(&store, TODAY), LOADED);
    check_spike_habits(&store, 0x3f);
  }

  // Its meta's read fails, with the clock a day behind: the next start still finds the last day.
  empty_storage();
  put_spike_records();
  s_failing_read = 1;
  CHECK_INT(persist_load(&store, TODAY - 1), LOAD_FAILED);
  CHECK_INT(store.mask, 0x3f); // shown, but not saved
  CHECK(!persist_save(&store, 1));
  CHECK_INT(s_writes, 0);
  s_failing_read = -1;
  CHECK_INT(persist_load(&store, TODAY), LOADED);
  check_spike_habits(&store, 0x3f);

  // Also when a first read of it goes well: whatever that start does, the last day is still there.
  empty_storage();
  put_spike_records();
  s_failing_read = 1;
  s_good_reads = 1;
  persist_load(&store, TODAY - 1);
  s_failing_read = -1;
  CHECK_INT(persist_load(&store, TODAY), LOADED);
  check_spike_habits(&store, 0x3f);

  // It keeps failing: removing the habit on the page completes the upgrade.
  empty_storage();
  put_spike_records();
  s_failing_read = 12;
  persist_load(&store, TODAY);
  persist_load(&store, TODAY);
  CHECK_INT(store.unreadable, 4);
  store.header = HEADER_DATE;
  CHECK(!persist_save_meta(&store)); // the header has to wait too
  SettingsMessage message = {.has_format = true, .format = 1};
  message.slots[2].name = "";
  CHECK(persist_save(&store, settings_apply(&store, &message, TODAY).touched));
  CHECK_INT(persist_load(&store, TODAY), LOADED);
  check_spike_habits(&store, 0x3b);
  CHECK_INT(store.unreadable, 0);
  CHECK_INT(store.header, HEADER_DATE);
}

// "Not there" and "can't look" differ: nothing is written, and there are no sample habits.
static void check_storage_not_opened(void) {
  static Store store;
  for (int upgraded = 0; upgraded < 2; upgraded++) {
    empty_storage();
    put_spike_records();
    if (upgraded) persist_load(&store, TODAY);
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
    CHECK(same_keys(before, 0, KEYS - 1));
    CHECK_INT(persist_load(&store, TODAY), LOADED);
    check_spike_habits(&store, 0x3f);
  }
}

// A record missed at the start is not written over, or deleted, by what the page sends.
static void check_missed_record(void) {
  static Store store;
  empty_storage();
  put_spike_records();
  persist_load(&store, TODAY);
  static uint8_t before[sizeof(s_keys)];
  memcpy(before, s_keys, sizeof(s_keys));
  s_missed = 32;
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
  check_spike_habits(&store, 0x3f);

  // Nor by a later try, after a save while the storage couldn't be opened.
  s_missed = 32;
  persist_load(&store, TODAY);
  s_missed = -1;
  s_unopened = true;
  s_failing_write = 32;
  message.slots[2].name = "Stretch";
  CHECK(!persist_save(&store, settings_apply(&store, &message, TODAY).touched));
  s_unopened = false;
  s_failing_write = -1;
  CHECK(!persist_save(&store, 1)); // a Select on another habit
  CHECK(same_keys(before, 0, KEYS - 1));

  // Nor by the one byte for a damaged habit of the spike's, when meta is gone too.
  put(12, "\x01\x02", 2);
  s_keys[2].size = 0;
  s_missed = 32;
  s_misses = 1;
  CHECK_INT(persist_load(&store, TODAY), LOAD_NOT_SAVED);
  CHECK(same_keys(before, 32, 32));
  CHECK_INT(persist_load(&store, TODAY), LOADED);
  check_spike_habits(&store, 0x3f);

  // A slot that is empty takes a new habit, and later changes to it.
  message.slots[2].name = NULL;
  message.slots[6].name = "Floss";
  CHECK(persist_save(&store, settings_apply(&store, &message, TODAY).touched));
  habit_set_level(&store.habits[6], TODAY, 1);
  CHECK(persist_save(&store, 0x40));
  CHECK_INT(persist_load(&store, TODAY), LOADED);
  CHECK_INT(habit_level(&store.habits[6], TODAY), 1);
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
  CHECK_INT(s_keys[30].bytes[3], 0x48);
  CHECK_INT(s_keys[30].bytes[4], 0x51);
  CHECK(same_keys(before, 0, 29));
  CHECK(same_keys(before, 31, KEYS - 1));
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
  }
  CHECK_INT(habit_streaks(&store.habits[0], TODAY + 399).longest, 400);
}

static void check_unreadable(void) {
  for (int damage = 0; damage < 4; damage++) {
    empty_storage();
    static Store store;
    persist_load(&store, TODAY);
    if (damage == 0) s_keys[32].bytes[0] = 3;
    if (damage == 1) s_keys[32].size = 50;
    if (damage == 2) s_failing_read = 32;
    if (damage == 3) {
      memset(s_keys[32].bytes + s_keys[32].size, 'x', (size_t)(200 - s_keys[32].size));
      s_keys[32].size = 200;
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
    CHECK(same_keys(before, 32, 32));

    message.slots[2].name = "";
    CHECK(persist_save(&store, settings_apply(&store, &message, TODAY).touched));
    CHECK(!persist_exists(32));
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
  s_keys[2].size = 0;
  s_writes = 0;
  CHECK_INT(persist_load(&store, TODAY), LOADED);
  CHECK_INT(store.mask, 0x3e);
  CHECK_INT(store.header, HEADER_DOTS);
  CHECK_INT(s_writes, 1);
  CHECK(persist_exists(2));

  // One lookup misses it: that is no first start, so the header stays and the removed habit too.
  empty_storage();
  put_spike_records();
  persist_load(&store, TODAY);
  store.mask &= (uint16_t)~1;
  store.header = HEADER_DATE;
  CHECK(persist_save(&store, 1));
  CHECK(persist_save_meta(&store));
  s_writes = 0;
  s_missed = 2;
  s_misses = 1;
  CHECK_INT(persist_load(&store, TODAY), LOAD_FAILED);
  CHECK_INT(s_writes, 0);
  CHECK_INT(persist_load(&store, TODAY), LOADED);
  check_spike_habits(&store, 0x3e);
  CHECK_INT(store.header, HEADER_DATE);

  // Not readable: left as it is.
  put(2, (const uint8_t[]){9, 9}, 2);
  s_writes = 0;
  CHECK_INT(persist_load(&store, TODAY), LOADED);
  CHECK_INT(store.mask, 0x3e);
  CHECK_INT(store.header, HEADER_DOTS);
  CHECK_INT(s_writes, 0);

  // Gone after an upgrade: a slot with a new record keeps it, also one that can't be read.
  empty_storage();
  put_spike_records();
  persist_load(&store, TODAY);
  habit_set_level(&store.habits[0], TODAY + 1, 2);
  persist_save(&store, 1);
  s_keys[31].bytes[0] = 3;
  s_keys[2].size = 0;
  CHECK_INT(persist_load(&store, TODAY + 1), LOADED);
  CHECK_INT(habit_level(&store.habits[0], TODAY + 1), 2);
  CHECK_INT(store.mask, 0x3d);
  CHECK_INT(store.unreadable, 2);
  CHECK_INT(s_keys[31].bytes[0], 3);

  // Every record there, none of them readable: still no sample habits.
  empty_storage();
  put(30, "\x03", 1);
  CHECK_INT(persist_load(&store, TODAY), LOADED);
  CHECK_INT(store.mask, 0);
  CHECK_INT(store.unreadable, 1);
  CHECK_INT(s_keys[30].size, 1);
}

static void check_first_launch(void) {
  empty_storage();
  static Store store, seed;
  store_seed(&seed, TODAY);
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

static void check_failed_writes(void) {
  empty_storage();
  static Store store, read;
  persist_load(&store, TODAY);
  s_failing_write = 30;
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
  s_failing_write = 33;
  store.mask &= (uint16_t)~8;
  CHECK(!persist_save(&store, 8));
  s_failing_write = -1;
  CHECK(persist_save(&store, 1));
  CHECK(!persist_exists(33));

  // And a failed header.
  s_failing_write = 2;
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
  CHECK(persist_exists(38) && persist_exists(39) && !persist_exists(40));
  CHECK_INT(persist_load(&read, TODAY), LOADED);
  CHECK_INT(read.mask, 0x3ff);
  CHECK_INT(read.header, HEADER_DATE);
  CHECK(memcmp(&read, &store, sizeof(store)) == 0);

  // Saving the same settings again changes nothing, but writes what failed the first time.
  s_failing_write = 2;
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
