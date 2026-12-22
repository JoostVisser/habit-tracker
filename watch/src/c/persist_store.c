#include "persist_store.h"

#include <pebble.h>

#include "persist_v1.h"

#define KEY_META 2
#define KEY_HABIT 30
#define ALL_SLOTS ((1u << SLOTS) - 1)

// What a save still has to write or delete: a bit per slot, and meta.
static uint16_t s_unsaved;
static bool s_meta_unsaved;
// The slots of the spike's habits whose read failed at this start.
static uint16_t s_failed_reads;

static Header read_meta(void);
static uint16_t read_habits(Store *store);
static bool save_unsaved(const Store *store);
static bool save_slot(const Store *store, int slot);
static bool write_meta(const Store *store);
static bool write_key(uint32_t key, const void *data, int size);

bool persist_load(Store *store, int32_t today) {
  memset(store, 0, sizeof(*store));
  s_unsaved = 0;
  s_meta_unsaved = false;
  s_failed_reads = 0;
  uint16_t stored = read_habits(store);
  if (persist_exists(KEY_META)) {
    store->header = read_meta();
    return true;
  }
  if (stored || persist_v1_exists()) {
    s_unsaved = persist_v1_load(store, (uint16_t)~stored, today, &s_failed_reads);
  } else {
    store_seed(store, today);
    s_unsaved = store->mask;
  }
  s_meta_unsaved = true;
  return save_unsaved(store);
}

// The slots that have a record, readable or not.
static uint16_t read_habits(Store *store) {
  uint16_t stored = 0;
  uint8_t bytes[HABIT_BYTES_MAX + 1]; // a longer record fills it, and doesn't decode
  for (int i = 0; i < SLOTS; i++) {
    if (!persist_exists(KEY_HABIT + i)) continue;
    uint16_t bit = (uint16_t)(1u << i);
    stored |= bit;
    int size = persist_read_data(KEY_HABIT + i, bytes, sizeof(bytes));
    if (decode_habit(&store->habits[i], bytes, size)) {
      store->mask |= bit;
    } else {
      store->unreadable |= bit;
    }
  }
  return stored;
}

static Header read_meta(void) {
  uint8_t bytes[META_BYTES + 1];
  int size = persist_read_data(KEY_META, bytes, sizeof(bytes));
  return decode_meta(bytes, size);
}

bool persist_save(const Store *store, uint16_t slots) {
  s_unsaved |= slots & ALL_SLOTS;
  return save_unsaved(store);
}

bool persist_save_meta(const Store *store) {
  s_meta_unsaved = true;
  return save_unsaved(store) && !s_meta_unsaved;
}

// Meta comes last: until it is there, a start takes the habits without a record from the spike's.
// So it also waits while the read of one of those failed, for the next start to try again.
static bool save_unsaved(const Store *store) {
  for (int i = 0; i < SLOTS; i++) {
    uint16_t bit = (uint16_t)(1u << i);
    if ((s_unsaved & bit) && save_slot(store, i)) s_unsaved &= (uint16_t)~bit;
  }
  if (s_unsaved) return false;
  if (!s_meta_unsaved || (s_failed_reads & store->unreadable)) return true;
  s_meta_unsaved = !write_meta(store);
  return !s_meta_unsaved;
}

static bool save_slot(const Store *store, int slot) {
  uint32_t key = KEY_HABIT + (uint32_t)slot;
  if ((store->unreadable >> slot) & 1) return true;
  if (store_has(store, slot)) {
    uint8_t bytes[HABIT_BYTES_MAX];
    int size = encode_habit(&store->habits[slot], bytes);
    return write_key(key, bytes, size);
  }
  if (!persist_exists(key)) return true;
  int32_t status = persist_delete(key);
  if (!persist_exists(key)) return true;
  APP_LOG(APP_LOG_LEVEL_ERROR, "HZ1 error store key=%d code=%d", (int)key, (int)status);
  return false;
}

static bool write_meta(const Store *store) {
  uint8_t bytes[META_BYTES];
  encode_meta(store->header, bytes);
  return write_key(KEY_META, bytes, META_BYTES);
}

static bool write_key(uint32_t key, const void *data, int size) {
  int written = persist_write_data(key, data, (size_t)size);
  if (written == size) return true;
  APP_LOG(APP_LOG_LEVEL_ERROR, "HZ1 error store key=%d code=%d", (int)key, written);
  return false;
}

int persist_bytes(const Store *store) {
  int bytes = META_BYTES;
  for (int i = 0; i < SLOTS; i++) {
    if (store_has(store, i)) bytes += HABIT_FIXED_BYTES + (int)strlen(store->habits[i].name);
  }
  return bytes;
}
