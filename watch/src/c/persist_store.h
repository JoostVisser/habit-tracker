// The store in the watch's persistent storage: keys 3 = meta, 40 + i = habit i (40-49, for
// ten habits), 20000 + 1000 * i + b = its archive's block b (days 368 * b to 368 * b + 367). Each
// habit is one record and one write; before that write, days that leave its window go to the archive,
// except those of a block that can't be read.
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
// Without meta it's a first start: it starts with the sample habits when there is no record at all,
// and saves that; persist_all_saved tells whether that went well.
LoadResult persist_load(Store *store, int32_t today);
// The slots whose bit is set in `slots`: written, or deleted with their archive when empty. An
// unreadable slot is left alone. False when one of these isn't saved. What an earlier save couldn't
// write is tried again too, but doesn't count here.
bool persist_save(const Store *store, uint16_t slots);
// The header. Also over a meta that can't be read: it holds nothing else. False when it isn't saved:
// on a first launch it also waits for every habit.
bool persist_save_meta(const Store *store);
// Storage holds all of the store, the header too.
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
// The habits and the header as storage holds them, without what isn't saved yet.
const Store *persist_saved(void);
// Changes when a habit is added or removed in storage, for another header, and at a load; not for a
// habit's days or settings.
int32_t persist_state(void);
// The slots with a record that can't be read, or that the load didn't see and that is there after all.
uint16_t persist_unreadable(void);
// Tells one set of stored habits from another: 0 for the one that every build so far keeps.
uint32_t persist_id(void);
// What meta and the habits take; the archive doesn't count.
int persist_bytes(const Store *store);
