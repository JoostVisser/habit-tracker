// Reads what the spike's build stored, for the first start over it. It never writes: that build
// still finds its own data. To be deleted, with its tests, before the store release: only one
// watch ever had that build.
//
// Its records, little-endian; the days are as in store.h:
//   key 1       8 B: u8 version = 1, u8 look, u16 anchor day of all habits, u8 slot mask, 3 B look
//   key 10 + i  7 + n B: u8 colour, u8 max level, u16 carry, u16 longest before, u8 n, name
//   key 20 + i  92 B: the days
#pragma once
#include <stdbool.h>

#include "store.h"

typedef enum { V1_NONE, V1_STORED, V1_FAILED } V1State;

// What its meta says. When that can't be read: every habit there is, with today as the anchor.
typedef struct {
  V1State state; // V1_FAILED when the read failed: what it stored isn't known
  int32_t anchor;
  uint16_t mask;
} V1Meta;

V1Meta persist_v1_meta(int32_t today);
// Adds its habits to the slots whose bit is set in `slots`, and returns the slots it filled. A
// habit that can't be read whole gets its `unreadable` bit instead, and its bit in `failed_reads`
// when a read failed or found nothing, which can go well the next time.
uint16_t persist_v1_load(Store *store, uint16_t slots, const V1Meta *meta, uint16_t *failed_reads);
