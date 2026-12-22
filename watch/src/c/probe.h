// Test hook: how much fits in the watch's persistent storage. It works in small steps between
// the app's other events, since a megabyte takes a while.
#pragma once
#include <stdbool.h>

// Fills the storage with 256-byte blocks until a write fails and logs `HZ1 store probe`. Then
// deletes them, or with `keep` tops up the rest, so that the next write fails.
void probe_start(bool keep);
// Deletes the blocks of an earlier probe, if any; there is room to write again when it returns.
// Called at launch too, since leaving the app stops a probe half-way.
void probe_clear(void);
