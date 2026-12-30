#include "check.h"
#include "store.h"

#define DAY 20805

static void check_ring(void) {
  Habit habit = {.max_level = 2, .anchor = DAY};
  CHECK(habit_set_level(&habit, DAY, 2));
  CHECK_INT(habit_level(&habit, DAY), 2);
  CHECK_INT(habit.days[197 >> 2], 2 << (2 * (197 & 3))); // slot 197

  CHECK(habit_set_level(&habit, DAY - 364, 1));
  CHECK_INT(window_first_day(&habit), DAY - 364);
  CHECK(!habit_set_level(&habit, DAY - 365, 1));
  CHECK_INT(habit_level(&habit, DAY - 365), 0);
  CHECK_INT(habit_level(&habit, DAY + 1), 0);
  CHECK_INT(habit.anchor, DAY);
}

// Setting a level for a day after the anchor moves that habit's window there.
static void check_window_moves(void) {
  Habit habit = {.max_level = 1, .anchor = DAY};
  for (int32_t day = 20441; day <= 20443; day++) habit_set_level(&habit, day, 1);
  habit_set_level(&habit, DAY, 1);

  CHECK(habit_set_level(&habit, DAY + 3, 1));
  CHECK_INT(habit.anchor, DAY + 3);
  CHECK_INT(habit_level(&habit, DAY), 1);
  CHECK_INT(habit_level(&habit, DAY + 1), 0);
  CHECK_INT(habit_level(&habit, DAY + 2), 0);
  CHECK_INT(habit_level(&habit, DAY + 3), 1);
  CHECK_INT(habit.carry, 3);
  CHECK_INT(habit.longest_before, 3);

  // One more day: 20444 was not done, which ends the carried run.
  habit_set_level(&habit, DAY + 4, 1);
  CHECK_INT(habit.carry, 0);
  CHECK_INT(habit.longest_before, 3);

  // The clock going back leaves the window.
  CHECK(habit_set_level(&habit, DAY, 0));
  CHECK_INT(habit.anchor, DAY + 4);
  CHECK_INT(habit_level(&habit, DAY + 4), 1);
}

#define ADDED 20814 // Sunday 2026-12-27
#define DEC_20 20807
#define DEC_23 20810

static Habit added_habit(void) {
  Habit habit;
  store_default_habit(&habit, 0, ADDED);
  return habit;
}

// The day the habit was added stays; its first day is an earlier one that is done.
static void check_start(void) {
  Habit habit = added_habit();
  CHECK_INT(habit.start, ADDED);
  CHECK_INT(habit.anchor, ADDED);
  CHECK_INT(habit_since(&habit), ADDED);
  for (int32_t day = ADDED + 1; day <= ADDED + 400; day++) habit_set_level(&habit, day, 1);
  CHECK_INT(habit.start, ADDED);
  CHECK_INT(habit_since(&habit), ADDED);
  CHECK_INT(habit.anchor, ADDED + 400);

  habit = added_habit();
  CHECK(habit_set_level(&habit, DEC_20, 0));
  CHECK_INT(habit_since(&habit), ADDED);
  CHECK(habit_cycle_level(&habit, DEC_20));
  CHECK(habit_set_level(&habit, DEC_23, 2));
  CHECK_INT(habit.start, ADDED);
  CHECK_INT(habit.anchor, ADDED);
  CHECK_INT(habit_since(&habit), DEC_20);
  habit_set_level(&habit, DEC_20, 0);
  CHECK_INT(habit_since(&habit), DEC_23);
  habit_set_level(&habit, DEC_23, 0);
  CHECK_INT(habit_since(&habit), ADDED);
  CHECK(!habit_set_level(&habit, ADDED - 365, 1)); // before the window: nothing changes
  CHECK_INT(habit_since(&habit), ADDED);
  CHECK(habit_set_level(&habit, ADDED - 364, 1));
  CHECK_INT(habit_since(&habit), ADDED - 364);
  CHECK_INT(habit.start, ADDED);
}

// The first done day that leaves the window becomes the start: it can't be cleared any more.
static void check_start_leaves_window(void) {
  Habit habit = added_habit();
  habit_set_level(&habit, ADDED - 364, 1);
  habit_set_level(&habit, ADDED - 362, 1);
  habit_set_level(&habit, ADDED + 1, 1);
  CHECK_INT(habit.start, ADDED - 364);
  CHECK_INT(habit_since(&habit), ADDED - 364);
  habit_set_level(&habit, ADDED + 2, 1);
  habit_set_level(&habit, ADDED + 3, 1);
  CHECK_INT(habit.start, ADDED - 364);

  // A day that isn't done leaves without a trace.
  habit = added_habit();
  habit_set_level(&habit, ADDED - 362, 1);
  for (int32_t day = ADDED + 1; day <= ADDED + 3; day++) {
    CHECK_INT(habit.start, ADDED);
    CHECK_INT(habit_since(&habit), ADDED - 362);
    habit_set_level(&habit, day, 1);
  }
  CHECK_INT(habit.start, ADDED - 362);
  CHECK_INT(habit_since(&habit), ADDED - 362);
}

// Many days leave at once, the whole window too.
static void check_start_after_jump(int32_t jump) {
  Habit habit = added_habit();
  habit_set_level(&habit, DEC_20, 1);
  habit_set_level(&habit, DEC_23, 1);
  habit_set_level(&habit, ADDED + jump, 1);
  CHECK_INT(habit.start, DEC_20);
  CHECK_INT(habit_since(&habit), DEC_20);
}

static void check_start_codec(void) {
  Habit habit = added_habit();
  strcpy(habit.name, "Read");
  habit_set_level(&habit, DEC_20, 1);
  uint8_t bytes[HABIT_BYTES_MAX];
  int size = encode_habit(&habit, bytes);
  Habit back;
  CHECK(decode_habit(&back, bytes, size));
  CHECK_INT(back.start, ADDED);
  CHECK_INT(habit_since(&back), DEC_20);
}

// A new habit gets its slot's colour. The settings page has the same ones: message-keys.test.js.
static void check_default_habits(void) {
  static const char *const COLORS[SLOTS] = {"purple", "teal", "orange", "blue", "pink",
                                            "yellow", "red", "green", "purple", "teal"};
  for (int i = 0; i < SLOTS; i++) {
    Habit habit, expected = {.color = color_index(COLORS[i]), .max_level = 1, .start = DAY, .anchor = DAY};
    store_default_habit(&habit, i, DAY);
    CHECK(memcmp(&habit, &expected, sizeof(habit)) == 0);
  }
}

static void check_long_jump(int32_t jump, int carry) {
  Habit habit = {.max_level = 1, .anchor = DAY};
  for (int32_t day = DAY - 19; day <= DAY; day++) habit_set_level(&habit, day, 1);
  habit_set_level(&habit, DAY + jump, 1);
  CHECK_INT(habit.carry, carry);
  CHECK_INT(habit.longest_before, 20);
  for (int32_t day = habit.anchor - 364; day < habit.anchor; day++) {
    CHECK_INT(habit_level(&habit, day), 0);
  }
  CHECK_INT(habit_level(&habit, DAY + jump), 1);
}

static void check_cycle(void) {
  Habit habit = {.max_level = 2, .anchor = DAY};
  const int expected[] = {1, 2, 0, 1};
  for (int i = 0; i < 4; i++) {
    CHECK(habit_cycle_level(&habit, DAY));
    CHECK_INT(habit_level(&habit, DAY), expected[i]);
  }
  habit.max_level = 1;
  habit_set_level(&habit, DAY, 2); // from when the max was 2: reads 1
  CHECK_INT(capped_level(habit_level(&habit, DAY), 1), 1);
  // With one step: done, stored as a full day, and empty in turn.
  const int one_step[] = {0, LEVEL_FULL, 0, LEVEL_FULL};
  for (int i = 0; i < 4; i++) {
    CHECK(habit_cycle_level(&habit, DAY));
    CHECK_INT(habit_level(&habit, DAY), one_step[i]);
  }
  habit_set_level(&habit, DAY, 1); // a half day from when the max was 2: shows as done
  habit_cycle_level(&habit, DAY);
  CHECK_INT(habit_level(&habit, DAY), 0);

  // The first Select of a new day starts from 0.
  habit_cycle_level(&habit, DAY + 1);
  CHECK_INT(habit_level(&habit, DAY + 1), LEVEL_FULL);
  CHECK_INT(habit.anchor, DAY + 1);
}

static void check_meta(const Meta *meta, int header, int side, uint32_t id, int week_start,
                       int list_days, int text_size) {
  CHECK_INT(meta->header, header);
  CHECK_INT(meta->side, side);
  CHECK_INT(meta->id, id);
  CHECK_INT(meta->week_start, week_start);
  CHECK_INT(meta->list_days, list_days);
  CHECK_INT(meta->text_size, text_size);
}

static void check_meta_codec(void) {
  uint8_t bytes[META_BYTES + 1] = {0};
  encode_meta(&(Meta){.header = HEADER_NONE, .side = 1, .id = 0x7a1b2c3d, .week_start = WEEK_FROM_SUNDAY,
                      .list_days = LIST_THIS_WEEK, .text_size = TEXT_LARGER},
              bytes);
  // The first seven, eight, and nine, are those of earlier builds' meta, which read them from this one too.
  const uint8_t expected[] = {3, 1, 1, 0x3d, 0x2c, 0x1b, 0x7a, 6, 1, 3};
  CHECK_INT(META_BYTES, sizeof(expected));
  CHECK(memcmp(bytes, expected, sizeof(expected)) == 0);
  Meta meta;
  // Also with bytes after it, which a later build adds.
  for (int size = META_BYTES; size <= META_BYTES + 1; size++) {
    CHECK(decode_meta(&meta, bytes, size));
    check_meta(&meta, HEADER_NONE, 1, 0x7a1b2c3d, WEEK_FROM_SUNDAY, LIST_THIS_WEEK, TEXT_LARGER);
  }

  // Earlier builds' nine bytes, without a text size, eight, without the list's days, seven, without a
  // week start, and two: the first place, without an id.
  CHECK(decode_meta(&meta, bytes, 9));
  check_meta(&meta, HEADER_NONE, 1, 0x7a1b2c3d, WEEK_FROM_SUNDAY, LIST_THIS_WEEK, TEXT_AUTO);
  CHECK(decode_meta(&meta, bytes, 8));
  check_meta(&meta, HEADER_NONE, 1, 0x7a1b2c3d, WEEK_FROM_SUNDAY, LIST_LAST_DAYS, TEXT_AUTO);
  CHECK(decode_meta(&meta, bytes, 7));
  check_meta(&meta, HEADER_NONE, 1, 0x7a1b2c3d, WEEK_FROM_MONDAY, LIST_LAST_DAYS, TEXT_AUTO);
  CHECK(decode_meta(&meta, (const uint8_t[]){3, 1, 1, 1, 1, 1, 1, 6, 1, 3}, 2));
  check_meta(&meta, HEADER_NONE, 0, 0, WEEK_FROM_MONDAY, LIST_LAST_DAYS, TEXT_AUTO);

  // An unknown value gives the default of that choice only.
  CHECK(decode_meta(&meta, (const uint8_t[]){3, HEADER_VALUES, 1, 5, 0, 0, 0, 5, 1, 2}, META_BYTES));
  check_meta(&meta, HEADER_DOTS, 1, 5, WEEK_FROM_SATURDAY, LIST_THIS_WEEK, TEXT_REGULAR);
  const uint8_t unknown[] = {1, 4, 7, 200};
  for (int i = 0; i < 4; i++) {
    bytes[7] = unknown[i];
    CHECK(decode_meta(&meta, bytes, META_BYTES));
    check_meta(&meta, HEADER_NONE, 1, 0x7a1b2c3d, WEEK_FROM_MONDAY, LIST_THIS_WEEK, TEXT_LARGER);
  }
  bytes[7] = WEEK_FROM_SUNDAY;
  const uint8_t unknown_lists[] = {LIST_VALUES, 9, 255};
  for (int i = 0; i < 3; i++) {
    bytes[8] = unknown_lists[i];
    CHECK(decode_meta(&meta, bytes, META_BYTES));
    check_meta(&meta, HEADER_NONE, 1, 0x7a1b2c3d, WEEK_FROM_SUNDAY, LIST_LAST_DAYS, TEXT_LARGER);
  }

  bytes[8] = LIST_THIS_WEEK;
  const uint8_t unknown_sizes[] = {TEXT_VALUES, 9, 255};
  for (int i = 0; i < 3; i++) {
    bytes[9] = unknown_sizes[i];
    CHECK(decode_meta(&meta, bytes, META_BYTES));
    check_meta(&meta, HEADER_NONE, 1, 0x7a1b2c3d, WEEK_FROM_SUNDAY, LIST_THIS_WEEK, TEXT_AUTO);
  }

  for (int size = -9; size < 7; size++) {
    if (size != 2) CHECK(!decode_meta(&meta, bytes, size));
  }
  CHECK(!decode_meta(&meta, (const uint8_t[]){2, 1}, 2));
  CHECK(!decode_meta(&meta, (const uint8_t[]){4, 1, 0, 5, 0, 0, 0, 0, 0, 0}, META_BYTES));
  CHECK(!decode_meta(&meta, (const uint8_t[]){3, 1, 2, 5, 0, 0, 0, 0, 0, 0}, META_BYTES));
}

static void check_habit_codec(void) {
  Habit habit;
  memset(&habit, 0, sizeof(habit));
  strcpy(habit.name, "Crème");
  habit.color = 6;
  habit.max_level = 2;
  habit.anchor = DAY;
  habit.start = DAY - 1000;
  habit.carry = 300;
  habit.longest_before = 700;
  habit_set_level(&habit, DAY, 2);
  uint8_t bytes[HABIT_BYTES_MAX];
  int size = encode_habit(&habit, bytes);
  const uint8_t head[] = {3, 6, 2, 0x45, 0x51, 0x5d, 0x4d, 0x2c, 1, 0xbc, 2};
  const uint8_t name[] = {'C', 'r', 0xc3, 0xa8, 'm', 'e'};
  CHECK_INT(size, 109);
  CHECK(memcmp(bytes, head, sizeof(head)) == 0);
  CHECK(memcmp(bytes + 11, habit.days, DAYS_BYTES) == 0);
  CHECK(memcmp(bytes + 103, name, sizeof(name)) == 0);

  Habit back;
  memset(&back, 0, sizeof(back));
  CHECK(decode_habit(&back, bytes, size));
  CHECK(memcmp(&back, &habit, sizeof(habit)) == 0);

  // An unknown colour is grey and the steps are clamped.
  bytes[1] = 200;
  bytes[2] = 9;
  CHECK(decode_habit(&back, bytes, size));
  CHECK_INT(back.color, COLOR_UNKNOWN);
  CHECK_INT(back.max_level, 2);
  bytes[2] = 0;
  CHECK(decode_habit(&back, bytes, size));
  CHECK_INT(back.max_level, 1);

  // A start after the anchor can't be: it reads as the anchor.
  bytes[5] = 0x46;
  bytes[6] = 0x51;
  CHECK(decode_habit(&back, bytes, size));
  CHECK_INT(back.start, DAY);
  CHECK_INT(back.anchor, DAY);

  // Not readable: another version, a size that can't be, a name that isn't one.
  CHECK(!decode_habit(&back, bytes, 103));
  CHECK(!decode_habit(&back, bytes, 0));
  CHECK(!decode_habit(&back, bytes, -9));
  CHECK(!decode_habit(&back, bytes, HABIT_BYTES_MAX + 1));
  bytes[105] = 0;
  CHECK(!decode_habit(&back, bytes, size));
  bytes[105] = 'e';
  for (int version = 0; version <= 4; version++) {
    bytes[0] = (uint8_t)version;
    CHECK(decode_habit(&back, bytes, size) == (version == 3));
  }

  // The largest record still fits in a 256-byte key.
  memset(habit.name, 'x', NAME_BYTES);
  CHECK_INT(encode_habit(&habit, bytes), 151);
}

int main(void) {
  CHECK_INT(DAYS_BYTES, 92);
  check_ring();
  check_window_moves();
  check_start();
  check_start_leaves_window();
  check_start_after_jump(1000);
  check_start_after_jump(365);
  check_start_after_jump(366);
  check_start_codec();
  check_default_habits();
  check_long_jump(365, 20); // every day of the old window folded in, the run carried on
  check_long_jump(366, 0);
  check_long_jump(5000, 0);
  check_cycle();
  check_meta_codec();
  check_habit_codec();
  return checks_done("store");
}
