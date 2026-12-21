// The store in the watch's persistent storage: keys 1 = meta, 10 + i = habit i,
// 20 + i = days i. A failed write logs `HZ1 error store` and returns false.
#pragma once
#include <stdbool.h>

#include "store.h"

// False when there is nothing (readable) yet.
bool persist_load(Store *store);
bool persist_save_all(const Store *store);
// Meta, and the slots whose bit is set in `slots`: written, or deleted when empty.
bool persist_save_slots(const Store *store, uint8_t slots);
bool persist_save_meta(const Store *store);
bool persist_save_days(const Store *store, int slot);
// Deletes everything, the probe's blocks too.
void persist_wipe(void);
int persist_bytes(const Store *store);
// Fills the storage with 256-byte blocks until a write fails and logs how many fitted. Then
// deletes them, or with `keep` tops up the rest, so that the next write fails.
void persist_probe(bool keep);
