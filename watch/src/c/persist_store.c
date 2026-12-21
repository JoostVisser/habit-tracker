#include "persist_store.h"

#include <pebble.h>

#define KEY_META 1
#define KEY_HABIT 10
#define KEY_DAYS 20
#define KEY_PROBE 1000
#define PROBE_BLOCK PERSIST_DATA_MAX_LENGTH
#define PROBE_BLOCKS_MAX 8192 // stops the probe if the storage never fills up

static bool save_habit(const Store *store, int slot);
static bool write_key(uint32_t key, const void *data, int size);
static void delete_probe(void);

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
  return persist_save_slots(store, 0xFF);
}

bool persist_save_slots(const Store *store, uint8_t slots) {
  bool saved = true;
  for (int i = 0; i < SLOTS; i++) {
    if (!((slots >> i) & 1) || !store_has(store, i)) continue;
    saved &= save_habit(store, i);
    saved &= persist_save_days(store, i);
  }
  saved &= persist_save_meta(store);
  for (int i = 0; i < SLOTS; i++) {
    if (!((slots >> i) & 1) || store_has(store, i)) continue;
    persist_delete(KEY_HABIT + i);
    persist_delete(KEY_DAYS + i);
  }
  return saved;
}

bool persist_save_meta(const Store *store) {
  uint8_t bytes[META_BYTES];
  encode_meta(store, bytes);
  return write_key(KEY_META, bytes, META_BYTES);
}

static bool save_habit(const Store *store, int slot) {
  uint8_t bytes[HABIT_BYTES_MAX];
  int size = encode_habit(&store->habits[slot], bytes);
  return write_key(KEY_HABIT + slot, bytes, size);
}

bool persist_save_days(const Store *store, int slot) {
  return write_key(KEY_DAYS + slot, store->habits[slot].days, DAYS_BYTES);
}

static bool write_key(uint32_t key, const void *data, int size) {
  int written = persist_write_data(key, data, (size_t)size);
  if (written == size) return true;
  APP_LOG(APP_LOG_LEVEL_ERROR, "HZ1 error store key=%d code=%d", (int)key, written);
  return false;
}

void persist_wipe(void) {
  delete_probe();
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

void persist_probe(bool keep) {
  static uint8_t block[PROBE_BLOCK];
  memset(block, 0xA5, sizeof(block));
  delete_probe();
  int keys = 0;
  int code = 0;
  while (keys < PROBE_BLOCKS_MAX) {
    code = persist_write_data(KEY_PROBE + keys, block, PROBE_BLOCK);
    if (code != PROBE_BLOCK) break;
    keys++;
  }
  APP_LOG(APP_LOG_LEVEL_INFO, "HZ1 store probe bytes=%d keys=%d max=%d err=%d",
          keys * PROBE_BLOCK, keys, (int)persist_get_max_size(), code);
  if (!keep) {
    delete_probe();
    return;
  }
  // What is left is less than a block, and could still take a small record.
  for (int size = PROBE_BLOCK / 2; size > 0; size /= 2) {
    if (persist_write_data(KEY_PROBE + keys, block, (size_t)size) == size) keys++;
  }
}

static void delete_probe(void) {
  for (int i = 0; persist_exists(KEY_PROBE + i); i++) persist_delete(KEY_PROBE + i);
}
