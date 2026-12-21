#include "persist_store.h"

#include <pebble.h>

#include "check.h"

#define TODAY 20805
#define KEYS 64

static struct {
  int size;
  uint8_t bytes[256];
} s_keys[KEYS];
static int s_failing_key = -1;

int persist_read_data(uint32_t key, void *buffer, size_t size) {
  if (s_keys[key].size == 0) return -9;
  size_t count = (size_t)s_keys[key].size < size ? (size_t)s_keys[key].size : size;
  memcpy(buffer, s_keys[key].bytes, count);
  return (int)count;
}

int persist_write_data(uint32_t key, const void *data, size_t size) {
  if ((int)key == s_failing_key) return -6;
  memcpy(s_keys[key].bytes, data, size);
  s_keys[key].size = (int)size;
  return (int)size;
}

int32_t persist_delete(uint32_t key) {
  s_keys[key].size = 0;
  return 0;
}

static int stored_bytes(void) {
  int bytes = 0;
  for (int i = 0; i < KEYS; i++) bytes += s_keys[i].size;
  return bytes;
}

int main(void) {
  static Store store, read;
  CHECK(!persist_load(&read)); // nothing yet

  store_seed(&store, TODAY);
  store.habits[1].carry = 7;
  CHECK(persist_save_all(&store));
  CHECK(persist_load(&read));
  CHECK_INT(read.anchor, TODAY);
  CHECK_INT(read.mask, 0x3f);
  for (int i = 0; i < 6; i++) CHECK(memcmp(&read.habits[i], &store.habits[i], sizeof(Habit)) == 0);
  CHECK_INT(stored_bytes(), persist_bytes(&store));

  // A removed habit's records go.
  store.mask &= (uint8_t)~4;
  CHECK(persist_save_slots(&store, 4));
  CHECK_INT(stored_bytes(), persist_bytes(&store));

  // The rollover can't write meta. The next Select writes everything, so its level is still
  // there after a restart; with the days alone, the rollover would run again and clear it.
  store_advance(&store, TODAY + 1);
  s_failing_key = 1;
  CHECK(!persist_save_all(&store));
  s_failing_key = -1;
  habit_set_level(&store.habits[0], store.anchor, TODAY + 1, 1);
  CHECK(persist_save_days(&store, 0));
  CHECK(persist_load(&read));
  store_advance(&read, TODAY + 1);
  CHECK_INT(habit_level(&read.habits[0], read.anchor, TODAY + 1), 1);

  // A failed Select is saved by the next save of anything.
  s_failing_key = 20;
  habit_set_level(&store.habits[0], store.anchor, TODAY + 1, 2);
  CHECK(!persist_save_days(&store, 0));
  s_failing_key = -1;
  CHECK(persist_save_meta(&store));
  CHECK(persist_load(&read));
  CHECK_INT(habit_level(&read.habits[0], read.anchor, TODAY + 1), 2);
  return checks_done("persist_store");
}
