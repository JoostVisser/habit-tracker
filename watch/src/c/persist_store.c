#include "persist_store.h"

#include <pebble.h>

#define KEY_META 3
#define KEY_HABIT 40
#define KEY_ARCHIVE 20000 // + 1000 * slot + block
#define ARCHIVE_KEYS_PER_SLOT 1000
#define ALL_SLOTS ((1u << SLOTS) - 1)

// What a save still has to write or delete: a bit per slot, and meta.
static uint16_t s_unsaved;
static bool s_meta_unsaved;
// From a first launch until meta is written: it then waits for every habit.
static bool s_first_launch;
// The load couldn't tell what is stored: nothing is written until the next start.
static bool s_load_failed;
// The slots where the load found no record, and nothing is written yet. A lookup that failed looks
// the same.
static uint16_t s_not_seen;
// The habits and the header as storage holds them: the days that leave a window are in here and not in
// the habit to write.
static Store s_saved;
static int32_t s_state; // persist_state
// The slots whose habit was removed while storage still has some of it.
static uint16_t s_removed;

static uint16_t read_habits(Store *store);
static Header read_meta(void);
static bool meta_unknown(void);
static void save_unsaved(const Store *store);
static bool save_unsaved_slot(const Store *store, int slot);
static bool save_slot(const Store *store, int slot);
static bool free_to_write(int slot);
static bool remove_slot(int slot);
static bool archive_leaving_days(const Habit *next, int slot);
static bool no_block(int slot, uint32_t key);
static bool block_there(uint32_t key, int size);
static uint32_t archive_key(int slot, int32_t block);
static bool delete_key(uint32_t key);
static bool write_meta(const Store *store);
static bool write_key(uint32_t key, const void *data, int size);

LoadResult persist_load(Store *store, int32_t today) {
  memset(store, 0, sizeof(*store));
  s_unsaved = 0;
  s_meta_unsaved = false;
  s_first_launch = false;
  s_load_failed = false;
  uint16_t stored = read_habits(store);
  s_not_seen = (uint16_t)~stored;
  s_saved = *store;
  s_removed = 0;
  // Also another one than before when this run loads again within a second.
  int32_t now = (int32_t)time(NULL);
  s_state = now > s_state ? now : s_state + 1;
  if (persist_exists(KEY_META)) {
    store->header = read_meta();
    s_saved.header = store->header;
    return LOADED;
  }
  if (meta_unknown()) {
    s_load_failed = true;
    return LOAD_FAILED;
  }
  // With a habit stored, a first launch was cut off or meta got lost, and meta waits for none of them.
  // Known: when meta can't be written at this start, and then every stored habit is removed while the
  // ones added can't be written and meta can, the next start shows an empty list, not the samples.
  if (!stored) {
    store_seed(store, today);
    s_unsaved = store->mask;
    s_first_launch = true;
  }
  s_meta_unsaved = true;
  save_unsaved(store);
  return LOADED;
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
  s_removed |= slots & ALL_SLOTS & (uint16_t)~(store->mask | store->unreadable);
  save_unsaved(store);
  return !(s_unsaved & slots);
}

bool persist_save_meta(const Store *store) {
  s_meta_unsaved = true;
  save_unsaved(store);
  return !s_meta_unsaved;
}

bool persist_all_saved(void) {
  return !s_load_failed && !s_unsaved && !s_meta_unsaved;
}

bool persist_settle(const Store *store, int slot) {
  return !s_load_failed && save_unsaved_slot(store, slot);
}

// Meta comes last. On a first launch it waits for every habit: it marks that the app ran before,
// and a launch that wrote nothing starts over at the next start.
static void save_unsaved(const Store *store) {
  if (s_load_failed) return;
  for (int i = 0; i < SLOTS; i++) save_unsaved_slot(store, i);
  if (!s_meta_unsaved || (s_first_launch && s_unsaved)) return;
  if (!write_meta(store)) return;
  s_meta_unsaved = false;
  s_first_launch = false;
}

static bool save_unsaved_slot(const Store *store, int slot) {
  uint16_t bit = (uint16_t)(1u << slot);
  if ((s_unsaved & bit) && save_slot(store, slot)) s_unsaved &= (uint16_t)~bit;
  return !(s_unsaved & bit);
}

// The order keeps every day in storage at all times: a day leaves the habit's record only once the
// archive has it (or its block can't be read, see below), and a removed habit's archive goes before
// the record that tells where it is.
static bool save_slot(const Store *store, int slot) {
  if ((store->unreadable >> slot) & 1) return true;
  if (!free_to_write(slot)) return false;
  uint16_t bit = (uint16_t)(1u << slot);
  if (s_removed & bit) {
    if (!remove_slot(slot)) return false;
    s_removed &= (uint16_t)~bit;
  }
  if (!store_has(store, slot)) return true;
  const Habit *habit = &store->habits[slot];
  if (!archive_leaving_days(habit, slot)) return false;
  uint8_t bytes[HABIT_BYTES_MAX];
  int size = encode_habit(habit, bytes);
  if (!write_key(KEY_HABIT + (uint32_t)slot, bytes, size)) return false;
  s_not_seen &= (uint16_t)~bit;
  if (!store_has(&s_saved, slot)) s_state++;
  s_saved.habits[slot] = *habit;
  s_saved.mask |= bit;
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

// The archive's blocks, then the habit's record. A record that can't be read doesn't tell its days.
static bool remove_slot(int slot) {
  uint16_t bit = (uint16_t)(1u << slot);
  int32_t first = 0, last = -1;
  if (s_saved.unreadable & bit) last = LAST_BLOCK;
  if (store_has(&s_saved, slot)) {
    first = habit_since(&s_saved.habits[slot]) / BLOCK_DAYS;
    last = s_saved.habits[slot].anchor / BLOCK_DAYS;
  }
  s_state++; // also when it fails halfway: some days are gone then
  for (int32_t block = first; block <= last; block++) {
    if (!delete_key(archive_key(slot, block))) return false;
  }
  if (!delete_key(KEY_HABIT + (uint32_t)slot)) return false;
  s_saved.mask &= (uint16_t)~bit;
  s_saved.unreadable &= (uint16_t)~bit;
  return true;
}

// The days that the next record no longer has, a block at a time. Writing the same ones again, after
// a cut-off, changes nothing. A block that can't be read keeps its bytes, and its days are let go:
// otherwise the habit could never be saved for a later day. When it isn't known whether the block is
// there, or a write fails, a later try can still go well: false, and the days stay in the habit's
// record.
static bool archive_leaving_days(const Habit *next, int slot) {
  if (!store_has(&s_saved, slot)) return true;
  const Habit *stored = &s_saved.habits[slot];
  DaySpan span = leaving_days(stored, next);
  if (span.last < span.first) return true; // most saves: nothing is read
  for (int32_t block = span.first / BLOCK_DAYS; block <= span.last / BLOCK_DAYS; block++) {
    uint8_t days[DAYS_BYTES];
    ArchiveRead read = persist_read_block(slot, block, days);
    if (read == ARCHIVE_UNKNOWN) return false;
    if (read == ARCHIVE_UNREADABLE) continue;
    if (!archive_days(days, block, stored, span)) continue;
    uint8_t bytes[ARCHIVE_BYTES];
    encode_archive(days, bytes);
    if (!write_key(archive_key(slot, block), bytes, ARCHIVE_BYTES)) return false;
  }
  return true;
}

// A read that failed once can go well the next time. A block that was there and then isn't found is
// not gone.
ArchiveRead persist_read_block(int slot, int32_t block, uint8_t days[DAYS_BYTES]) {
  ArchiveRead read = persist_read_archive(slot, block, days);
  if (read != ARCHIVE_UNREADABLE) return read;
  read = persist_read_archive(slot, block, days);
  return read == ARCHIVE_NONE ? ARCHIVE_UNKNOWN : read;
}

ArchiveRead persist_read_archive(int slot, int32_t block, uint8_t days[DAYS_BYTES]) {
  uint32_t key = archive_key(slot, block);
  uint8_t bytes[ARCHIVE_BYTES + 1]; // a longer record fills it, and doesn't decode
  int size = persist_read_data(key, bytes, sizeof(bytes));
  if (decode_archive(days, bytes, size)) return ARCHIVE_FOUND;
  memset(days, 0, DAYS_BYTES);
  if (size == E_DOES_NOT_EXIST && no_block(slot, key)) return ARCHIVE_NONE;
  APP_LOG(APP_LOG_LEVEL_ERROR, "HZ1 error store key=%d code=%d", (int)key, size);
  return block_there(key, size) ? ARCHIVE_UNREADABLE : ARCHIVE_UNKNOWN;
}

// Whether a block that didn't give its days is there after all: a read gave its size, or it failed
// while a lookup does find the block. The failed read alone doesn't tell: it fails the same way when
// the storage can't be opened. After "not found" the block may be there or not, whatever a lookup says.
static bool block_there(uint32_t key, int size) {
  return size >= 0 || (size != E_DOES_NOT_EXIST && persist_exists(key));
}

// A lookup that fails says "not found" too. So the habit's own record, which is there, has to be found
// as well, and between the two looks for the block: lookups that fail in a row can't hide the block
// both times without hiding that record. A habit without a record (not saved yet, or just removed)
// never gets here: its window can't move before it is stored, so no days have left it.
static bool no_block(int slot, uint32_t key) {
  return persist_exists(KEY_HABIT + (uint32_t)slot) && !persist_exists(key);
}

static uint32_t archive_key(int slot, int32_t block) {
  return KEY_ARCHIVE + ARCHIVE_KEYS_PER_SLOT * (uint32_t)slot + (uint32_t)block;
}

static bool write_meta(const Store *store) {
  uint8_t bytes[META_BYTES];
  encode_meta(store->header, bytes);
  if (!write_key(KEY_META, bytes, META_BYTES)) return false;
  if (store->header != s_saved.header) s_state++;
  s_saved.header = store->header;
  return true;
}

static bool write_key(uint32_t key, const void *data, int size) {
  int written = persist_write_data(key, data, (size_t)size);
  if (written == size) return true;
  APP_LOG(APP_LOG_LEVEL_ERROR, "HZ1 error store key=%d code=%d", (int)key, written);
  return false;
}

static bool delete_key(uint32_t key) {
  int32_t status = persist_delete(key);
  if (status >= 0 || status == E_DOES_NOT_EXIST) return true;
  APP_LOG(APP_LOG_LEVEL_ERROR, "HZ1 error store key=%d code=%d", (int)key, (int)status);
  return false;
}

const Store *persist_saved(void) {
  return &s_saved;
}

int32_t persist_state(void) {
  return s_state;
}

uint16_t persist_unreadable(void) {
  uint16_t slots = s_saved.unreadable;
  for (int i = 0; i < SLOTS; i++) {
    uint16_t bit = (uint16_t)(1u << i);
    if ((s_not_seen & bit) && persist_exists(KEY_HABIT + i)) slots |= bit;
  }
  return slots;
}

uint32_t persist_id(void) {
  return 0;
}

int persist_bytes(const Store *store) {
  int bytes = META_BYTES;
  for (int i = 0; i < SLOTS; i++) {
    if (store_has(store, i)) bytes += HABIT_FIXED_BYTES + (int)strlen(store->habits[i].name);
  }
  return bytes;
}
