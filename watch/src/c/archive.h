// Days older than a habit's window, kept in blocks of 368 days. Pure: persist_store.c reads and
// writes the records, whose layout and rules are in docs/architecture.md, Storage.
#pragma once
#include "store.h"

#define BLOCK_DAYS RING_SLOTS
#define LAST_BLOCK (UINT16_MAX / BLOCK_DAYS) // of the last day a habit's record can have
#define ARCHIVE_VERSION 1
#define ARCHIVE_BYTES (1 + DAYS_BYTES)

typedef enum {
  ARCHIVE_FOUND,
  ARCHIVE_NONE,       // no day of the block was done
  ARCHIVE_UNREADABLE, // the block is there, but what it holds can't be read
  ARCHIVE_UNKNOWN,    // whether the block is there isn't known
} ArchiveRead;
// Fills `days`, a ring like Habit's, with a block's levels: all 0 unless found.
typedef ArchiveRead ArchiveReader(int slot, int32_t block, uint8_t days[DAYS_BYTES]);

typedef struct {
  int32_t first;
  int32_t last; // before `first` when there is none
} DaySpan;

// The days in the window of the habit as it is stored that aren't in its next record.
DaySpan leaving_days(const Habit *stored, const Habit *next);
// Puts the levels of the span's days that are in this block in `days`, 0 included. False when
// nothing changed.
bool archive_days(uint8_t days[DAYS_BYTES], int32_t block, const Habit *stored, DaySpan span);
void encode_archive(const uint8_t days[DAYS_BYTES], uint8_t out[ARCHIVE_BYTES]);
// False for another version or size.
bool decode_archive(uint8_t days[DAYS_BYTES], const uint8_t *in, int size);
