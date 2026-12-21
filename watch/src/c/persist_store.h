// The store in the watch's persistent storage: keys 1 = meta, 10 + i = habit i,
// 20 + i = days i. A failed write logs `HZ1 error store` and returns false; the next save of
// anything then writes everything, so the records never drift apart.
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
// Deletes every record, not the probe's blocks (probe.h).
void persist_wipe(void);
int persist_bytes(const Store *store);
