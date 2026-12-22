#include "check.h"
#include "store.h"

#define DAY 20805

static void check_ring(void) {
  Habit habit = {.max_level = 2};
  CHECK(habit_set_level(&habit, DAY, DAY, 2));
  CHECK_INT(habit_level(&habit, DAY, DAY), 2);
  CHECK_INT(habit.days[197 >> 2], 2 << (2 * (197 & 3))); // slot 197

  CHECK(habit_set_level(&habit, DAY, DAY - 364, 1));
  CHECK(!habit_set_level(&habit, DAY, DAY - 365, 1));
  CHECK(!habit_set_level(&habit, DAY, DAY + 1, 1));
  CHECK_INT(habit_level(&habit, DAY, DAY + 1), 0);
}

static void check_advance(void) {
  Store store = {.anchor = DAY, .mask = 1};
  Habit *habit = &store.habits[0];
  habit->max_level = 1;
  for (int32_t day = 20441; day <= 20443; day++) habit_set_level(habit, DAY, day, 1);
  habit_set_level(habit, DAY, DAY, 1);

  CHECK(store_advance(&store, DAY + 3));
  CHECK_INT(store.anchor, DAY + 3);
  for (int32_t day = DAY + 1; day <= DAY + 3; day++) {
    CHECK_INT(habit_level(habit, store.anchor, day), 0);
  }
  CHECK_INT(habit_level(habit, store.anchor, DAY), 1);
  CHECK_INT(habit->carry, 3);
  CHECK_INT(habit->longest_before, 3);

  // One more day: 20444 was not done, which ends the carried run.
  store_advance(&store, DAY + 4);
  CHECK_INT(habit->carry, 0);
  CHECK_INT(habit->longest_before, 3);

  // The clock going back leaves the anchor.
  CHECK(!store_advance(&store, DAY));
  CHECK_INT(store.anchor, DAY + 4);
}

static void check_long_jump(int32_t jump, int carry) {
  Store store = {.anchor = DAY, .mask = 1};
  store.habits[0].max_level = 1;
  for (int32_t day = DAY - 19; day <= DAY; day++) {
    habit_set_level(&store.habits[0], DAY, day, 1);
  }
  store_advance(&store, DAY + jump);
  CHECK_INT(store.habits[0].carry, carry);
  CHECK_INT(store.habits[0].longest_before, 20);
  for (int32_t day = store.anchor - 364; day <= store.anchor; day++) {
    CHECK_INT(habit_level(&store.habits[0], store.anchor, day), 0);
  }
}

static void check_cycle(void) {
  Habit habit = {.max_level = 2};
  const int expected[] = {1, 2, 0, 1};
  for (int i = 0; i < 4; i++) {
    CHECK(habit_cycle_level(&habit, DAY, DAY));
    CHECK_INT(habit_level(&habit, DAY, DAY), expected[i]);
  }
  habit.max_level = 1;
  habit_set_level(&habit, DAY, DAY, 2); // from when the max was 2: reads 1
  CHECK_INT(capped_level(habit_level(&habit, DAY, DAY), 1), 1);
  habit_cycle_level(&habit, DAY, DAY);
  CHECK_INT(habit_level(&habit, DAY, DAY), 0);
  habit_cycle_level(&habit, DAY, DAY);
  CHECK_INT(habit_level(&habit, DAY, DAY), 1);
}

static void check_codec(void) {
  Store store;
  store_seed(&store, DAY);
  uint8_t meta[META_BYTES];
  encode_meta(&store, meta);
  const uint8_t expected_meta[META_BYTES] = {1, 0, 0x45, 0x51, 0x3f, 0, 0, 0};
  CHECK(memcmp(meta, expected_meta, META_BYTES) == 0);
  Store read = {0};
  // The spike's build stored its look in the bytes that are zero now.
  const uint8_t spike_meta[META_BYTES] = {1, 8, 0x45, 0x51, 0x3f, 0x10, 2, 0};
  CHECK(decode_meta(&read, spike_meta, META_BYTES));
  CHECK_INT(read.anchor, DAY);
  CHECK_INT(read.mask, 0x3f);
  encode_meta(&read, meta);
  CHECK(memcmp(meta, expected_meta, META_BYTES) == 0);
  meta[0] = 2;
  CHECK(!decode_meta(&read, meta, META_BYTES));

  Habit habit = {.name = "Crème", .color = 6, .max_level = 2, .carry = 300, .longest_before = 700};
  uint8_t bytes[HABIT_BYTES_MAX];
  int size = encode_habit(&habit, bytes);
  const uint8_t expected[] = {6, 2, 0x2c, 1, 0xbc, 2, 6, 'C', 'r', 0xc3, 0xa8, 'm', 'e'};
  CHECK_INT(size, sizeof(expected));
  CHECK(memcmp(bytes, expected, sizeof(expected)) == 0);
  Habit back = {0};
  CHECK(decode_habit(&back, bytes, size));
  CHECK(memcmp(&back, &habit, sizeof(habit)) == 0);
  CHECK(!decode_habit(&back, bytes, size - 1));
  bytes[1] = 3;
  CHECK(!decode_habit(&back, bytes, size));

  // The largest record still fits in a 256-byte key.
  memset(habit.name, 'x', NAME_BYTES);
  CHECK_INT(encode_habit(&habit, bytes), 55);
}

int main(void) {
  CHECK_INT(DAYS_BYTES, 92);
  check_ring();
  check_advance();
  check_long_jump(365, 20); // every day of the old window folded in, the run carried on
  check_long_jump(366, 0);
  check_long_jump(5000, 0);
  check_cycle();
  check_codec();
  return checks_done("store");
}
