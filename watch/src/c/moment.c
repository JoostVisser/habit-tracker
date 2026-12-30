#include "moment.h"

#include <pebble.h>

Stopwatch moment_now(void) {
  time_t seconds;
  uint16_t ms;
  time_ms(&seconds, &ms);
  return stopwatch_start((int32_t)seconds, ms);
}

uint32_t moment_since(Stopwatch *moment) {
  time_t seconds;
  uint16_t ms;
  time_ms(&seconds, &ms);
  return stopwatch_read(moment, (int32_t)seconds, ms);
}
