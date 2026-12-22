#include "stopwatch.h"

Stopwatch stopwatch_start(int32_t seconds, uint16_t ms) {
  return (Stopwatch){.elapsed = 0, .seconds = seconds, .ms = ms};
}

uint32_t stopwatch_read(Stopwatch *stopwatch, int32_t seconds, uint16_t ms) {
  int32_t whole_seconds = seconds - stopwatch->seconds - (ms < stopwatch->ms ? 1 : 0);
  stopwatch->elapsed += (uint32_t)(ms + 1000 - stopwatch->ms) % 1000;
  if (whole_seconds >= 2) stopwatch->elapsed += (uint32_t)whole_seconds * 1000;
  stopwatch->seconds = seconds;
  stopwatch->ms = ms;
  return stopwatch->elapsed;
}
