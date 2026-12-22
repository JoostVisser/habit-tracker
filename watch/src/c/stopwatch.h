// Milliseconds since a moment, from readings of time_ms(). Pure.
//
// On the emulator the seconds and the milliseconds of time_ms() step at different moments, so
// their sum jumps a second ahead or back for part of every second. The stopwatch adds up the
// milliseconds alone, and needs a reading at least once a second. A longer pause shows in the
// seconds and is counted, except that one of 1 to 2 s can't be told from such a jump and reads
// a second short.
#pragma once
#include <stdint.h>

typedef struct {
  uint32_t elapsed;
  int32_t seconds;
  uint16_t ms;
} Stopwatch;

Stopwatch stopwatch_start(int32_t seconds, uint16_t ms);
uint32_t stopwatch_read(Stopwatch *stopwatch, int32_t seconds, uint16_t ms);
