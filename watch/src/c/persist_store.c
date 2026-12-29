#include "persist_store.h"

#include <pebble.h>

#define KEY_META 3
#define KEY_HABIT 40 // + 10 * side + slot
#define KEY_ARCHIVE 20000 // + 1000 * slot + 500 * side + block
#define ARCHIVE_KEYS_PER_SLOT 1000
#define ARCHIVE_KEYS_PER_SIDE 500
#define ALL_SLOTS ((1u << SLOTS) - 1)

// The place in storage that is in use, and the id of what is in it. An import goes to the other place.
static uint8_t s_side;
static uint32_t s_id;
// Storage may not tell which side is in use: its meta can't be read, or an import's last write failed.
static bool s_meta_doubtful;
// What a save still has to write or delete: a bit per slot, and meta.
static uint16_t s_unsaved;
static bool s_meta_unsaved;
// From a first launch until meta is written: it then waits for every habit.
static bool s_first_launch;
// The load couldn't tell what is stored: nothing is written until the next start. Or an import just
// replaced it: nothing is written until the next load.
static bool s_load_failed;
// The slots where the load found no record, and nothing is written yet. A lookup that failed looks
// the same.
static uint16_t s_not_seen;
// The habits, the header and the week start as storage holds them: the days that leave a window are in
// here and not in the habit to write.
static Store s_saved;
static int32_t s_state; // persist_state
// The slots whose habit was removed while storage still has some of it.
static uint16_t s_removed;

static LoadResult load_failed(Store *store);
static bool read_meta(Meta *meta);
static uint16_t read_habits(Store *store);
static bool side_empty(int side);
static bool nothing_there(uint32_t key);
static bool meta_unknown(void);
static bool clear_side(int side);
static bool clear_slot(int side, int slot);
static void save_unsaved(const Store *store);
static bool save_unsaved_slot(const Store *store, int slot);
static bool save_slot(const Store *store, int slot);
static bool free_to_write(int slot);
static bool remove_slot(int slot);
static bool delete_habit(int side, int slot, const Habit *habit);
static bool archive_leaving_days(const Habit *next, int slot);
static bool no_block(int slot, uint32_t key);
static bool block_there(uint32_t key, int size);
static uint32_t habit_key(int side, int slot);
static uint32_t archive_key(int side, int slot, int32_t block);
static bool delete_key(uint32_t key);
static bool write_meta(const Store *store);
static bool write_key(uint32_t key, const void *data, int size);

LoadResult persist_load(Store *store, int32_t today) {
  s_unsaved = 0;
  s_meta_unsaved = false;
  s_first_launch = false;
  s_load_failed = false;
  bool meta_there = persist_exists(KEY_META);
  Meta meta = {0};
  bool meta_read = meta_there && read_meta(&meta);
  s_meta_doubtful = !meta_read;
  s_side = meta.side;
  uint16_t stored = read_habits(store);
  if (!meta_there && meta_unknown()) return load_failed(store);
  // Without meta, the side that has habits is the one in use. An import that was cut off can have left
  // some on both, but then meta is there.
  if (!meta_read && !side_empty(1)) {
    s_side = 1;
    stored = side_empty(0) ? read_habits(store) : 0;
    if (!stored) return load_failed(store);
  }
  s_id = meta.id;
  store->header = meta.header;
  store->week_start = meta.week_start;
  store->list_days = meta.list_days;
  store->text_size = meta.text_size;
  s_not_seen = (uint16_t)~stored;
  s_saved = *store;
  s_removed = 0;
  // Also another one than before when this run loads again within a second.
  int32_t now = (int32_t)time(NULL);
  s_state = now > s_state ? now : s_state + 1;
  // What an import left behind, or replaced. Only meta tells which side that is; a failure is for the
  // next start.
  if (meta_read) clear_side(!s_side);
  if (meta_there) return LOADED;
  // With a habit stored, a first launch was cut off or meta got lost, and meta waits for none of them.
  // Known: when meta can't be written at this start, and then every stored habit is removed while the
  // ones added can't be written and meta can, the next start shows an empty list, not the samples.
  if (!stored) {
    store_seed(store, today);
    s_unsaved = store->mask;
    s_first_launch = true;
    s_id = now > 0 ? (uint32_t)now : 1;
  }
  s_meta_unsaved = true;
  save_unsaved(store);
  return LOADED;
}

static LoadResult load_failed(Store *store) {
  memset(store, 0, sizeof(*store));
  s_saved = *store;
  s_load_failed = true;
  return LOAD_FAILED;
}

// Twice: a read that failed once can go well the next time.
static bool read_meta(Meta *meta) {
  uint8_t bytes[META_BYTES];
  for (int i = 0; i < 2; i++) {
    int size = persist_read_data(KEY_META, bytes, sizeof(bytes));
    if (decode_meta(meta, bytes, size)) return true;
  }
  return false;
}

// Only the habits of the side in use. Returns the slots that have a record, readable or not.
static uint16_t read_habits(Store *store) {
  memset(store, 0, sizeof(*store));
  uint16_t stored = 0;
  uint8_t bytes[HABIT_BYTES_MAX + 1]; // a longer record fills it, and doesn't decode
  for (int i = 0; i < SLOTS; i++) {
    if (!persist_exists(habit_key(s_side, i))) continue;
    uint16_t bit = (uint16_t)(1u << i);
    stored |= bit;
    int size = persist_read_data(habit_key(s_side, i), bytes, sizeof(bytes));
    if (decode_habit(&store->habits[i], bytes, size)) {
      store->mask |= bit;
    } else {
      store->unreadable |= bit;
    }
  }
  return stored;
}

static bool side_empty(int side) {
  for (int i = 0; i < SLOTS; i++) {
    if (!nothing_there(habit_key(side, i))) return false;
  }
  return true;
}

// Either look alone can fail and say the same.
static bool nothing_there(uint32_t key) {
  uint8_t byte;
  int status = persist_read_data(key, &byte, sizeof(byte));
  if (status == E_DOES_NOT_EXIST && !persist_exists(key)) return true;
  if (status < 0) APP_LOG(APP_LOG_LEVEL_ERROR, "HZ1 error store key=%d code=%d", (int)key, status);
  return false;
}

// Meta wasn't seen, but only "does not exist" means that it isn't there.
static bool meta_unknown(void) {
  uint8_t bytes[META_BYTES];
  return persist_read_data(KEY_META, bytes, sizeof(bytes)) != E_DOES_NOT_EXIST;
}

// Deletes every habit of a side, with its archive.
static bool clear_side(int side) {
  for (int i = 0; i < SLOTS; i++) {
    if (!clear_slot(side, i)) return false;
  }
  return true;
}

static bool clear_slot(int side, int slot) {
  uint32_t key = habit_key(side, slot);
  uint8_t bytes[HABIT_BYTES_MAX + 1];
  Habit habit;
  int size = persist_read_data(key, bytes, sizeof(bytes));
  if (size == E_DOES_NOT_EXIST) return !persist_exists(key); // or one of the two looks was wrong
  return delete_habit(side, slot, decode_habit(&habit, bytes, size) ? &habit : NULL);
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
  if (!write_key(habit_key(s_side, slot), bytes, size)) return false;
  s_not_seen &= (uint16_t)~bit;
  if (!store_has(&s_saved, slot)) s_state++;
  s_saved.habits[slot] = *habit;
  s_saved.mask |= bit;
  return true;
}

// Looks again, until a first write went well, in a slot where the load saw nothing. A record that
// turns up was missed then: it stays, and the next start finds it.
static bool free_to_write(int slot) {
  return !((s_not_seen >> slot) & 1) || nothing_there(habit_key(s_side, slot));
}

static bool remove_slot(int slot) {
  uint16_t bit = (uint16_t)(1u << slot);
  s_state++; // also when it fails halfway: some days are gone then
  if ((s_saved.mask | s_saved.unreadable) & bit) {
    const Habit *habit = store_has(&s_saved, slot) ? &s_saved.habits[slot] : NULL;
    if (!delete_habit(s_side, slot, habit)) return false;
  }
  s_saved.mask &= (uint16_t)~bit;
  s_saved.unreadable &= (uint16_t)~bit;
  return true;
}

// The archive's blocks, then the habit's record, which tells which blocks there are. NULL for a record
// that can't be read: any block can be there.
static bool delete_habit(int side, int slot, const Habit *habit) {
  int32_t first = habit ? habit_since(habit) / BLOCK_DAYS : 0;
  int32_t last = habit ? habit->anchor / BLOCK_DAYS : LAST_BLOCK;
  for (int32_t block = first; block <= last; block++) {
    if (!delete_key(archive_key(side, slot, block))) return false;
  }
  return delete_key(habit_key(side, slot));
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
    if (!write_key(archive_key(s_side, slot, block), bytes, ARCHIVE_BYTES)) return false;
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
  uint32_t key = archive_key(s_side, slot, block);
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
  return persist_exists(habit_key(s_side, slot)) && !persist_exists(key);
}

// Meta has to tell the side in use before anything is on the other one: without it, an import that is
// cut off would leave two sides with habits, and nothing to choose by. And after a switch that failed
// it may tell the side that is emptied here. On a first launch meta still waits for the sample habits.
ImportResult persist_import_begin(void) {
  if (s_load_failed || s_first_launch) return IMPORT_NOT_SAVED;
  if (s_meta_doubtful && !write_meta(&s_saved)) return IMPORT_NOT_SAVED;
  return clear_side(!s_side) ? IMPORT_DONE : IMPORT_NOT_SAVED;
}

ImportResult persist_import_habit(int slot, const uint8_t *bytes, int size) {
  Habit habit;
  if (slot < 0 || slot >= SLOTS || !decode_habit(&habit, bytes, size)) return IMPORT_REFUSED;
  if (s_load_failed) return IMPORT_NOT_SAVED;
  return write_key(habit_key(!s_side, slot), bytes, size) ? IMPORT_DONE : IMPORT_NOT_SAVED;
}

ImportResult persist_import_block(int slot, int32_t block, const uint8_t days[DAYS_BYTES]) {
  if (slot < 0 || slot >= SLOTS) return IMPORT_REFUSED;
  if (s_load_failed) return IMPORT_NOT_SAVED;
  uint8_t bytes[HABIT_BYTES_MAX + 1];
  Habit habit;
  int size = persist_read_data(habit_key(!s_side, slot), bytes, sizeof(bytes));
  if (size == E_DOES_NOT_EXIST) return IMPORT_REFUSED;
  if (!decode_habit(&habit, bytes, size)) return IMPORT_NOT_SAVED;
  int32_t first = habit_since(&habit), last = window_first_day(&habit) - 1;
  if (last < first || block < first / BLOCK_DAYS || block > last / BLOCK_DAYS) return IMPORT_REFUSED;
  uint8_t record[ARCHIVE_BYTES];
  encode_archive(days, record);
  return write_key(archive_key(!s_side, slot, block), record, ARCHIVE_BYTES) ? IMPORT_DONE
                                                                            : IMPORT_NOT_SAVED;
}

// The other side becomes the one in use with this one write.
ImportResult persist_import_finish(const Meta *import) {
  if (import->header >= HEADER_VALUES || !is_week_start(import->week_start) ||
      import->list_days >= LIST_VALUES || import->text_size >= TEXT_VALUES || import->id == 0) {
    return IMPORT_REFUSED;
  }
  if (s_load_failed) return IMPORT_NOT_SAVED;
  Meta meta = *import;
  meta.side = !s_side;
  uint8_t bytes[META_BYTES];
  encode_meta(&meta, bytes);
  if (!write_key(KEY_META, bytes, META_BYTES)) {
    // It can have arrived all the same, and the next start would take the import. So the side in use is
    // written again: now, or else by the next save or the next import.
    s_meta_doubtful = true;
    if (!write_meta(&s_saved)) s_meta_unsaved = true;
    return IMPORT_NOT_SAVED;
  }
  s_id = import->id;
  s_load_failed = true;
  return IMPORT_DONE;
}

static uint32_t habit_key(int side, int slot) {
  return KEY_HABIT + (uint32_t)(SLOTS * side + slot);
}

static uint32_t archive_key(int side, int slot, int32_t block) {
  return KEY_ARCHIVE + ARCHIVE_KEYS_PER_SLOT * (uint32_t)slot +
         ARCHIVE_KEYS_PER_SIDE * (uint32_t)side + (uint32_t)block;
}

static bool write_meta(const Store *store) {
  Meta meta = {.header = store->header, .side = s_side, .id = s_id, .week_start = store->week_start,
               .list_days = store->list_days, .text_size = store->text_size};
  uint8_t bytes[META_BYTES];
  encode_meta(&meta, bytes);
  if (!write_key(KEY_META, bytes, META_BYTES)) return false;
  s_meta_doubtful = false;
  if (store->header != s_saved.header || store->week_start != s_saved.week_start ||
      store->list_days != s_saved.list_days || store->text_size != s_saved.text_size) {
    s_state++;
  }
  s_saved.header = store->header;
  s_saved.week_start = store->week_start;
  s_saved.list_days = store->list_days;
  s_saved.text_size = store->text_size;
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
    if ((s_not_seen & bit) && persist_exists(habit_key(s_side, i))) slots |= bit;
  }
  return slots;
}

uint32_t persist_id(void) {
  return s_id;
}

int persist_bytes(const Store *store) {
  int bytes = META_BYTES;
  for (int i = 0; i < SLOTS; i++) {
    if (store_has(store, i)) bytes += HABIT_FIXED_BYTES + (int)strlen(store->habits[i].name);
  }
  return bytes;
}
