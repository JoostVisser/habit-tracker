#include "persist_store.h"

#include <pebble.h>

#define KEY_META 1
#define KEY_HABIT 10
#define KEY_DAYS 20

// A write failed since the last complete save.
static bool s_incomplete;

static bool write_slots(const Store *store, uint8_t slots);
static bool write_meta(const Store *store);
static bool write_habit(const Store *store, int slot);
static bool write_days(const Store *store, int slot);
static bool write_key(uint32_t key, const void *data, int size);

bool persist_load(Store *store) {
  uint8_t bytes[HABIT_BYTES_MAX];
  memset(store, 0, sizeof(*store));
  int size = persist_read_data(KEY_META, bytes, sizeof(bytes));
  if (size < 0 || !decode_meta(store, bytes, size)) return false;
  for (int i = 0; i < SLOTS; i++) {
    if (!store_has(store, i)) continue;
    Habit *habit = &store->habits[i];
    size = persist_read_data(KEY_HABIT + i, bytes, sizeof(bytes));
    if (size < 0 || !decode_habit(habit, bytes, size)) {
      store->mask &= (uint8_t)~(1u << i);
      continue;
    }
    if (persist_read_data(KEY_DAYS + i, habit->days, DAYS_BYTES) != DAYS_BYTES) {
      memset(habit->days, 0, DAYS_BYTES);
    }
  }
  return true;
}

bool persist_save_all(const Store *store) {
  s_incomplete = !write_slots(store, 0xFF);
  return !s_incomplete;
}

bool persist_save_slots(const Store *store, uint8_t slots) {
  if (s_incomplete) return persist_save_all(store);
  s_incomplete = !write_slots(store, slots);
  return !s_incomplete;
}

bool persist_save_meta(const Store *store) {
  if (s_incomplete) return persist_save_all(store);
  s_incomplete = !write_meta(store);
  return !s_incomplete;
}

bool persist_save_days(const Store *store, int slot) {
  if (s_incomplete) return persist_save_all(store);
  s_incomplete = !write_days(store, slot);
  return !s_incomplete;
}

static bool write_slots(const Store *store, uint8_t slots) {
  bool saved = true;
  for (int i = 0; i < SLOTS; i++) {
    if (!((slots >> i) & 1) || !store_has(store, i)) continue;
    saved &= write_habit(store, i);
    saved &= write_days(store, i);
  }
  saved &= write_meta(store);
  for (int i = 0; i < SLOTS; i++) {
    if (!((slots >> i) & 1) || store_has(store, i)) continue;
    persist_delete(KEY_HABIT + i);
    persist_delete(KEY_DAYS + i);
  }
  return saved;
}

static bool write_meta(const Store *store) {
  uint8_t bytes[META_BYTES];
  encode_meta(store, bytes);
  return write_key(KEY_META, bytes, META_BYTES);
}

static bool write_habit(const Store *store, int slot) {
  uint8_t bytes[HABIT_BYTES_MAX];
  int size = encode_habit(&store->habits[slot], bytes);
  return write_key(KEY_HABIT + slot, bytes, size);
}

static bool write_days(const Store *store, int slot) {
  return write_key(KEY_DAYS + slot, store->habits[slot].days, DAYS_BYTES);
}

static bool write_key(uint32_t key, const void *data, int size) {
  int written = persist_write_data(key, data, (size_t)size);
  if (written == size) return true;
  APP_LOG(APP_LOG_LEVEL_ERROR, "HZ1 error store key=%d code=%d", (int)key, written);
  return false;
}

void persist_wipe(void) {
  persist_delete(KEY_META);
  for (int i = 0; i < SLOTS; i++) {
    persist_delete(KEY_HABIT + i);
    persist_delete(KEY_DAYS + i);
  }
}

int persist_bytes(const Store *store) {
  int bytes = META_BYTES;
  for (int i = 0; i < SLOTS; i++) {
    if (store_has(store, i)) {
      bytes += HABIT_HEAD_BYTES + (int)strlen(store->habits[i].name) + DAYS_BYTES;
    }
  }
  return bytes;
}
