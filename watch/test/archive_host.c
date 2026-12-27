#include "archive.h"
#include "check.h"

#define FIRST 20805 // the habit's first day, in block 56

static Habit habit_from(int32_t start, int32_t anchor) {
  Habit habit = {.max_level = 2, .anchor = start, .start = start};
  for (int32_t day = start; day <= anchor; day++) habit_set_level(&habit, day, 1 + day % 2);
  return habit;
}

static void check_span(int32_t start, int32_t anchor, int32_t next, int32_t first, int32_t last) {
  Habit stored = habit_from(start, anchor);
  Habit moved = stored;
  habit_set_level(&moved, next, 1);
  DaySpan span = leaving_days(&stored, &moved);
  if (last < first) {
    CHECK(span.last < span.first);
    return;
  }
  CHECK_INT(span.first, first);
  CHECK_INT(span.last, last);
}

static void check_leaving_days(void) {
  check_span(FIRST, FIRST + 364, FIRST + 364, 0, -1);
  check_span(FIRST, FIRST + 364, FIRST + 100, 0, -1);
  check_span(FIRST, FIRST + 364, FIRST + 365, FIRST, FIRST);
  check_span(FIRST, FIRST + 400, FIRST + 403, FIRST + 36, FIRST + 38);
  // The window starts before the habit does: only its own days leave.
  check_span(FIRST, FIRST + 10, FIRST + 364, 0, -1);
  check_span(FIRST, FIRST + 10, FIRST + 367, FIRST, FIRST + 2);
  // And ends with its last level.
  check_span(FIRST, FIRST + 10, FIRST + 5000, FIRST, FIRST + 10);
}

// Days that were filled in before the start leave with the rest, from the earliest done one on.
static void check_leaving_days_before_start(void) {
  Habit stored = habit_from(FIRST, FIRST);
  Habit next = stored;
  habit_set_level(&next, FIRST + 361, 1);
  DaySpan span = leaving_days(&stored, &next); // nothing done before the start
  CHECK(span.last < span.first);

  habit_set_level(&stored, FIRST - 7, 1);
  habit_set_level(&stored, FIRST - 4, 1);
  next = stored;
  habit_set_level(&next, FIRST + 361, 1);
  span = leaving_days(&stored, &next);
  CHECK_INT(span.first, FIRST - 7);
  CHECK_INT(span.last, FIRST - 4);

  // The start hasn't moved yet, and the days after it leave too.
  next = stored;
  habit_set_level(&next, FIRST + 1000, 1);
  span = leaving_days(&stored, &next);
  CHECK_INT(span.first, FIRST - 7);
  CHECK_INT(span.last, FIRST);
}

static int days_in(const uint8_t days[DAYS_BYTES]) {
  int count = 0;
  for (int32_t place = 0; place < BLOCK_DAYS; place++) count += ring_level(days, place) > 0;
  return count;
}

// Day 20975 is the last of block 56, day 20976 the first of block 57.
static void check_block_edge(void) {
  Habit stored = habit_from(FIRST, FIRST + 300);
  DaySpan span = {20970, 20980};
  uint8_t days[DAYS_BYTES] = {0};
  CHECK(archive_days(days, 56, &stored, span));
  CHECK_INT(days_in(days), 6);
  CHECK_INT(ring_level(days, 20975), 2);
  CHECK_INT(ring_level(days, 20970), 1);
  CHECK_INT(ring_level(days, 20969), 0);
  CHECK(!archive_days(days, 56, &stored, span)); // the same again

  uint8_t next[DAYS_BYTES] = {0};
  CHECK(archive_days(next, 57, &stored, span));
  CHECK_INT(days_in(next), 5);
  CHECK_INT(next[0], 0x99); // days 20976 to 20979
  CHECK(!archive_days(next, 58, &stored, span));
  CHECK(!archive_days(next, 57, &stored, (DaySpan){20976, 20975}));
}

// A day that was cleared again after a first try clears its old level; days outside the span stay.
static void check_zero_over_old_level(void) {
  Habit stored = habit_from(FIRST, FIRST + 5);
  habit_set_level(&stored, FIRST + 1, 0);
  uint8_t days[DAYS_BYTES];
  memset(days, 0xff, sizeof(days));
  CHECK(archive_days(days, 56, &stored, (DaySpan){FIRST + 1, FIRST + 1}));
  CHECK_INT(ring_level(days, FIRST), 3);
  CHECK_INT(ring_level(days, FIRST + 1), 0);
  CHECK_INT(ring_level(days, FIRST + 2), 3);
}

static void check_record(void) {
  uint8_t days[DAYS_BYTES], read[DAYS_BYTES], bytes[ARCHIVE_BYTES];
  for (int i = 0; i < DAYS_BYTES; i++) days[i] = (uint8_t)(i + 1);
  encode_archive(days, bytes);
  CHECK_INT(sizeof(bytes), 93);
  CHECK_INT(bytes[0], 1);
  CHECK(decode_archive(read, bytes, 93));
  CHECK(memcmp(read, days, sizeof(days)) == 0);
  CHECK(!decode_archive(read, bytes, 92));
  CHECK(!decode_archive(read, bytes, 94));
  CHECK(!decode_archive(read, bytes, -9));
  bytes[0] = 2;
  CHECK(!decode_archive(read, bytes, 93));
}

int main(void) {
  check_leaving_days();
  check_leaving_days_before_start();
  check_block_edge();
  check_zero_over_old_level();
  check_record();
  return checks_done("archive");
}
