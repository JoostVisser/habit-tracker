#include "check.h"
#include "store.h"

#define DAY 20805

static void check_ring(void) {
  Habit habit = {.max_level = 2, .anchor = DAY};
  CHECK(habit_set_level(&habit, DAY, 2));
  CHECK_INT(habit_level(&habit, DAY), 2);
  CHECK_INT(habit.days[197 >> 2], 2 << (2 * (197 & 3))); // slot 197

  CHECK(habit_set_level(&habit, DAY - 364, 1));
  CHECK_INT(habit_first_day(&habit), DAY - 364);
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

// The day the habit was added: only a level above 0 before it moves it.
static void check_start(void) {
  Habit habit;
  store_default_habit(&habit, 0, DAY);
  CHECK_INT(habit.start, DAY);
  CHECK_INT(habit.anchor, DAY);
  for (int32_t day = DAY + 1; day <= DAY + 400; day++) habit_set_level(&habit, day, 1);
  CHECK_INT(habit.start, DAY);
  CHECK_INT(habit.anchor, DAY + 400);

  // The clock set back.
  store_default_habit(&habit, 0, DAY);
  CHECK(habit_set_level(&habit, DAY - 3, 0));
  CHECK_INT(habit.start, DAY);
  CHECK(habit_cycle_level(&habit, DAY - 3));
  CHECK_INT(habit.start, DAY - 3);
  CHECK_INT(habit.anchor, DAY);
  CHECK(habit_set_level(&habit, DAY - 2, 2));
  CHECK_INT(habit.start, DAY - 3);
  CHECK(!habit_set_level(&habit, DAY - 365, 1)); // before the window: nothing changes
  CHECK_INT(habit.start, DAY - 3);
}

static void check_seed_start(void) {
  Store store;
  store_seed(&store, DAY);
  for (int i = 0; i < 6; i++) {
    CHECK_INT(store.habits[i].start, DAY - 6);
    CHECK_INT(store.habits[i].anchor, DAY);
  }
  CHECK_INT(habit_level(&store.habits[2], DAY - 6), 0); // Stretch wasn't done that day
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
  habit_cycle_level(&habit, DAY);
  CHECK_INT(habit_level(&habit, DAY), 0);
  habit_cycle_level(&habit, DAY);
  CHECK_INT(habit_level(&habit, DAY), 1);

  // The first Select of a new day starts from 0.
  habit_cycle_level(&habit, DAY + 1);
  CHECK_INT(habit_level(&habit, DAY + 1), 1);
  CHECK_INT(habit.anchor, DAY + 1);
}

static void check_meta_codec(void) {
  uint8_t bytes[META_BYTES];
  encode_meta(HEADER_DATE, bytes);
  const uint8_t expected[META_BYTES] = {3, 1};
  CHECK(memcmp(bytes, expected, META_BYTES) == 0);
  CHECK_INT(decode_meta(bytes, META_BYTES), HEADER_DATE);

  // What can't be read gives the dots.
  CHECK_INT(decode_meta(bytes, 1), HEADER_DOTS);
  CHECK_INT(decode_meta(bytes, -9), HEADER_DOTS);
  CHECK_INT(decode_meta((const uint8_t[]){2, 1}, META_BYTES), HEADER_DOTS);
  CHECK_INT(decode_meta((const uint8_t[]){3, HEADER_VALUES}, META_BYTES), HEADER_DOTS);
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
  check_seed_start();
  check_long_jump(365, 20); // every day of the old window folded in, the run carried on
  check_long_jump(366, 0);
  check_long_jump(5000, 0);
  check_cycle();
  check_meta_codec();
  check_habit_codec();
  return checks_done("store");
}
