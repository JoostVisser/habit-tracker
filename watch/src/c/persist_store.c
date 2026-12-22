#include "persist_store.h"

#include <pebble.h>

#include "persist_v1.h"

#define KEY_META 2
#define KEY_HABIT 30
#define ALL_SLOTS ((1u << SLOTS) - 1)

// What a save still has to write or delete: a bit per slot, and meta.
static uint16_t s_unsaved;
static bool s_meta_unsaved;
// The load couldn't tell what is stored: nothing is written until the next start.
static bool s_load_failed;
// The slots where the load found no record, and nothing is written yet. A lookup that failed looks
// the same.
static uint16_t s_not_seen;
// The slots of the spike's habits whose read failed at this start, and of its damaged ones.
static uint16_t s_failed_reads;
static uint16_t s_damaged;

static uint16_t read_habits(Store *store);
static Header read_meta(void);
static bool meta_unknown(void);
static bool save_unsaved(const Store *store);
static bool save_slot(const Store *store, int slot);
static bool write_slot(int slot, const uint8_t *bytes, int size);
static bool free_to_write(int slot);
static bool write_meta(const Store *store);
static bool write_key(uint32_t key, const void *data, int size);

LoadResult persist_load(Store *store, int32_t today) {
  memset(store, 0, sizeof(*store));
  s_unsaved = 0;
  s_meta_unsaved = false;
  s_load_failed = false;
  s_failed_reads = s_damaged = 0;
  uint16_t stored = read_habits(store);
  s_not_seen = (uint16_t)~stored;
  if (persist_exists(KEY_META)) {
    store->header = read_meta();
    return LOADED;
  }
  V1Meta v1 = persist_v1_meta(today);
  if (meta_unknown() || v1.state == V1_FAILED) s_load_failed = true;
  if (stored || v1.state != V1_NONE) {
    s_unsaved = persist_v1_load(store, s_not_seen, &v1, &s_failed_reads);
    s_damaged = store->unreadable & s_not_seen & (uint16_t)~s_failed_reads;
    s_unsaved |= s_damaged;
  } else if (!s_load_failed) {
    store_seed(store, today);
    s_unsaved = store->mask;
  }
  s_meta_unsaved = true;
  if (s_load_failed) return LOAD_FAILED;
  return save_unsaved(store) ? LOADED : LOAD_NOT_SAVED;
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

// Meta wasn't seen, but only "does not exist" means that it isn't there.
static bool meta_unknown(void) {
  uint8_t bytes[META_BYTES];
  return persist_read_data(KEY_META, bytes, sizeof(bytes)) != E_DOES_NOT_EXIST;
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
  if (s_load_failed) return false;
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
  if ((store->unreadable >> slot) & 1) {
    // A damaged habit of the spike's gets a record too short to read: like any other that can't be
    // read, it is left out until it is removed.
    static const uint8_t DAMAGED[1] = {0};
    if (!((s_damaged >> slot) & 1)) return true;
    return write_slot(slot, DAMAGED, sizeof(DAMAGED));
  }
  if (store_has(store, slot)) {
    uint8_t bytes[HABIT_BYTES_MAX];
    int size = encode_habit(&store->habits[slot], bytes);
    return write_slot(slot, bytes, size);
  }
  if (!free_to_write(slot)) return false;
  uint32_t key = KEY_HABIT + (uint32_t)slot;
  int32_t status = persist_delete(key);
  if (status >= 0 || status == E_DOES_NOT_EXIST) return true;
  APP_LOG(APP_LOG_LEVEL_ERROR, "HZ1 error store key=%d code=%d", (int)key, (int)status);
  return false;
}

static bool write_slot(int slot, const uint8_t *bytes, int size) {
  if (!free_to_write(slot)) return false;
  if (!write_key(KEY_HABIT + (uint32_t)slot, bytes, size)) return false;
  s_not_seen &= (uint16_t)~(1u << slot);
  return true;
}

// Looks again, until a first write went well, in a slot where the load saw nothing. A record that
// turns up was missed then: it stays, and the next start finds it.
static bool free_to_write(int slot) {
  if (!((s_not_seen >> slot) & 1)) return true;
  uint8_t byte;
  int status = persist_read_data(KEY_HABIT + slot, &byte, sizeof(byte));
  if (status == E_DOES_NOT_EXIST && !persist_exists(KEY_HABIT + slot)) return true;
  APP_LOG(APP_LOG_LEVEL_ERROR, "HZ1 error store key=%d code=%d", KEY_HABIT + slot, status);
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
