#include "check.h"
#include "store.h"

#define DAY 20805

static void check_ring(void) {
  Habit habit = {.max_level = 2, .anchor = DAY};
  CHECK(habit_set_level(&habit, DAY, 2));
  CHECK_INT(habit_level(&habit, DAY), 2);
  CHECK_INT(habit.days[197 >> 2], 2 << (2 * (197 & 3))); // slot 197

  CHECK(habit_set_level(&habit, DAY - 364, 1));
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
  const uint8_t expected[META_BYTES] = {2, 1};
  CHECK(memcmp(bytes, expected, META_BYTES) == 0);
  CHECK_INT(decode_meta(bytes, META_BYTES), HEADER_DATE);

  // What can't be read gives the dots.
  CHECK_INT(decode_meta(bytes, 1), HEADER_DOTS);
  CHECK_INT(decode_meta(bytes, -9), HEADER_DOTS);
  CHECK_INT(decode_meta((const uint8_t[]){3, 1}, META_BYTES), HEADER_DOTS);
  CHECK_INT(decode_meta((const uint8_t[]){2, HEADER_VALUES}, META_BYTES), HEADER_DOTS);
}

static void check_habit_codec(void) {
  Habit habit;
  memset(&habit, 0, sizeof(habit));
  strcpy(habit.name, "Crème");
  habit.color = 6;
  habit.max_level = 2;
  habit.anchor = DAY;
  habit.carry = 300;
  habit.longest_before = 700;
  habit_set_level(&habit, DAY, 2);
  uint8_t bytes[HABIT_BYTES_MAX];
  int size = encode_habit(&habit, bytes);
  const uint8_t head[] = {2, 6, 2, 0x45, 0x51, 0x2c, 1, 0xbc, 2};
  const uint8_t name[] = {'C', 'r', 0xc3, 0xa8, 'm', 'e'};
  CHECK_INT(size, 107);
  CHECK(memcmp(bytes, head, sizeof(head)) == 0);
  CHECK(memcmp(bytes + 9, habit.days, DAYS_BYTES) == 0);
  CHECK(memcmp(bytes + 101, name, sizeof(name)) == 0);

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

  // Not readable: another version, a size that can't be, a name that isn't one.
  CHECK(!decode_habit(&back, bytes, 101));
  CHECK(!decode_habit(&back, bytes, 0));
  CHECK(!decode_habit(&back, bytes, -9));
  CHECK(!decode_habit(&back, bytes, HABIT_BYTES_MAX + 1));
  bytes[103] = 0;
  CHECK(!decode_habit(&back, bytes, size));
  bytes[103] = 'e';
  bytes[0] = 3;
  CHECK(!decode_habit(&back, bytes, size));

  // The largest record still fits in a 256-byte key.
  memset(habit.name, 'x', NAME_BYTES);
  CHECK_INT(encode_habit(&habit, bytes), 149);
}

int main(void) {
  CHECK_INT(DAYS_BYTES, 92);
  check_ring();
  check_window_moves();
  check_long_jump(365, 20); // every day of the old window folded in, the run carried on
  check_long_jump(366, 0);
  check_long_jump(5000, 0);
  check_cycle();
  check_meta_codec();
  check_habit_codec();
  return checks_done("store");
}
