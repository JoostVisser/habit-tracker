#include "archive.h"

#include <string.h>

DaySpan leaving_days(const Habit *stored, const Habit *next) {
  DaySpan span = {window_first_day(stored), window_first_day(next) - 1};
  int32_t since = habit_since(stored);
  if (span.first < since) span.first = since;
  if (span.last > stored->anchor) span.last = stored->anchor;
  return span;
}

bool archive_days(uint8_t days[DAYS_BYTES], int32_t block, const Habit *stored, DaySpan span) {
  bool changed = false;
  for (int32_t day = span.first; day <= span.last; day++) {
    int level = habit_level(stored, day);
    if (day / BLOCK_DAYS != block || ring_level(days, day) == level) continue;
    ring_set_level(days, day, level);
    changed = true;
  }
  return changed;
}

void encode_archive(const uint8_t days[DAYS_BYTES], uint8_t out[ARCHIVE_BYTES]) {
  out[0] = ARCHIVE_VERSION;
  memcpy(out + 1, days, DAYS_BYTES);
}

bool decode_archive(uint8_t days[DAYS_BYTES], const uint8_t *in, int size) {
  if (size != ARCHIVE_BYTES || in[0] != ARCHIVE_VERSION) return false;
  memcpy(days, in + 1, DAYS_BYTES);
  return true;
}
