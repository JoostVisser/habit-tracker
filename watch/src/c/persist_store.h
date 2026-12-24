// The store in the watch's persistent storage: keys 3 = meta, 40 + i = habit i (40-49 are kept for
// ten habits). Each habit is one record and one write, and no record depends on another. Keys 1, 2,
// 10-17, 20-27 and 30-39 are never used: they can still hold an earlier build's records.
// A failed write logs `HZ1 error store`; the next save of anything tries it again.
#pragma once
#include <stdbool.h>

#include "store.h"

typedef enum {
  LOADED,
  LOAD_NOT_SAVED, // loaded, but what a first start has to write isn't all written
  LOAD_FAILED,    // what is stored isn't known: this run saves nothing
} LoadResult;

// Reads the store. A record that can't be read sets its slot's `unreadable` bit and stays as it is.
// Without meta it's a first start: it starts with the sample habits when there is no record at all,
// and saves that.
LoadResult persist_load(Store *store, int32_t today);
// The slots whose bit is set in `slots`: written, or deleted when empty. An unreadable slot is
// left alone. False when anything, also from an earlier save, isn't saved.
bool persist_save(const Store *store, uint16_t slots);
// The header. Also over a meta that can't be read: it holds nothing else.
bool persist_save_meta(const Store *store);
int persist_bytes(const Store *store);
