// The store in the watch's persistent storage: keys 3 = meta, 40 + i = habit i (40-49, for
// ten habits), 20000 + 1000 * i + b = its archive's block b (days 368 * b to 368 * b + 367). Each
// habit is one record and one write; before that write, days that leave its window go to the archive,
// except those of a block that can't be read.
// The habits have two places, or sides: those keys are side 0, and side 1 is 50 + i and
// 20500 + 1000 * i + b. Meta tells which one is in use; an import fills the other.
// Keys 1, 2, 10-17, 20-27, 30-39 and 1000-9200 are never used: they can still hold an earlier
// build's records. Nor is key 60: only a demo build (demo/) uses it.
// A failed write logs `HZ1 error store`; the next save of anything tries it again.
#pragma once
#include <stdbool.h>

#include "archive.h"
#include "store.h"

typedef enum {
  LOADED,
  LOAD_FAILED, // what is stored isn't known: this run saves nothing
} LoadResult;

// Reads the store. A record that can't be read sets its slot's `unreadable` bit and stays as it is.
// Whatever is on the side that meta says isn't in use is deleted. When meta can't be read, the side
// with habits counts, and LOAD_FAILED when both have some.
// Without any record it's a first start: no habits. That writes meta; persist_all_saved tells whether
// it went well. LOAD_FAILED when the load saw no habit but a second look finds a record, whether meta is
// good, isn't there or can't be read: a watch with habits may not look new.
// Known: habits that both looks miss look like an empty list.
LoadResult persist_load(Store *store);
// The slots whose bit is set in `slots`: written, or deleted with their archive when empty. An
// unreadable slot is left alone. False when one of these isn't saved. What an earlier save couldn't
// write is tried again too, but doesn't count here.
bool persist_save(const Store *store, uint16_t slots);
// The header, the week start, the list's days and the text size, with the side in use and its id. Also
// over a meta that can't be read: the id is 0 then. False when it isn't saved.
bool persist_save_meta(const Store *store);
// False after a load that failed, when the store is empty whatever is stored.
bool persist_loaded(void);
// Storage holds all of the store, those four choices too.
bool persist_all_saved(void);
// Tries again what this slot's last save couldn't write. While it is false the habit's window may
// not move: levels that would leave it aren't stored yet, and the archive takes only stored ones.
bool persist_settle(const Store *store, int slot);
// Reads storage every time. ARCHIVE_NONE only when two looks find no block and the habit's record is
// found: without that record it is ARCHIVE_UNKNOWN. ARCHIVE_UNREADABLE only when the block is found.
ArchiveRead persist_read_archive(int slot, int32_t block, uint8_t days[DAYS_BYTES]);
// The same after a second try when the block can't be read. A block that was found and then isn't is
// ARCHIVE_UNKNOWN.
ArchiveRead persist_read_block(int slot, int32_t block, uint8_t days[DAYS_BYTES]);
// The habits and these four choices as storage holds them, without what isn't saved yet.
const Store *persist_saved(void);
// Changes when a habit is added or removed in storage, for another one of these choices, and at a
// load; not for a habit's days or settings.
int32_t persist_state(void);
// The slots with a record that can't be read, or that the load didn't see and that is there after all.
uint16_t persist_unreadable(void);
// Tells one set of stored habits from another: the time of the first start, or the id of the import
// that brought them. 0 for one from before there were ids, or when meta was lost.
uint32_t persist_id(void);

// An import replaces every habit, the archives and these choices. It is built on the side that isn't in
// use: until persist_import_finish is done, which is one write, storage loads as if there were none.
typedef enum {
  IMPORT_DONE,
  IMPORT_REFUSED, // it can't be part of a backup; nothing was written
  IMPORT_NOT_SAVED,
} ImportResult;
// Empties the other side.
ImportResult persist_import_begin(void);
// The bytes of encode_habit.
ImportResult persist_import_habit(int slot, const uint8_t *bytes, int size);
// Only after its habit, and a block with days from the habit's first one to the last before its window.
ImportResult persist_import_block(int slot, int32_t block, const uint8_t days[DAYS_BYTES]);
// Its id and choices; the side is worked out here. Once done, nothing is saved until
// persist_load. When it isn't saved, the habits from before are still the ones in use.
ImportResult persist_import_finish(const Meta *import);

// What meta and the habits take; the archive doesn't count.
int persist_bytes(const Store *store);
