// The SDK's storage for the host tests: in memory, and it can fail. Include it in one file of a
// program: it holds the calls that persist_store.c makes, and what a test puts there and looks at.
#pragma once
#include <pebble.h>
#include <stdlib.h>

#include "archive.h"
#include "sample_habits.h"
#include "store.h"

#define BLOCKS (LAST_BLOCK + 1)
#define SIDES 2
#define KEYS (64 + SLOTS * SIDES * BLOCKS) // the keys below 64, then the archive's
#define FIRST_START 1797580800 // the id of the samples: fake_time in the tests
#define NO_LIMIT -1
#define EVERY_KEY -2

// The storage: a key holds a value when its size isn't 0.
static struct {
  int size;
  uint8_t bytes[256];
} s_keys[KEYS];
static int s_failing_write = -1; // a key, or -1
static int s_write_failures = NO_LIMIT; // that many times
static bool s_failed_write_arrives;     // it reports a failure, and the value is there all the same
static int s_failing_read = -1;
static int s_read_failures = NO_LIMIT; // that many times
static int s_missed = -1; // a key whose lookup fails, or EVERY_KEY: it looks as if nothing is there
static int s_misses = NO_LIMIT; // that many times
static int s_lookups_first;     // after this many that work
static bool s_unopened; // no lookup or read works, as when the storage file can't be opened
static int s_writes;                // writes and deletes that were done
static uint32_t s_written[16];      // their keys, the last 16
static int s_writes_left = NO_LIMIT; // then storage is cut off, as when the app is killed

static int place(uint32_t key);
static bool missed(uint32_t key);
static bool may_write(uint32_t key);
static bool write_fails(uint32_t key);
static void put(uint32_t key, const void *bytes, int size);

bool persist_exists(uint32_t key) {
  return s_keys[place(key)].size > 0 && !s_unopened && !missed(key);
}

// Where a key's value is in s_keys. A key the app has no use for ends the test.
static int place(uint32_t key) {
  if (key < 64) return (int)key;
  uint32_t slot = (key - 20000) / 1000, side = (key - 20000) % 1000 / 500, block = (key - 20000) % 500;
  if (key < 20000 || slot >= SLOTS || block >= BLOCKS) {
    printf("no such key: %u\n", (unsigned)key);
    exit(1);
  }
  return 64 + (int)((slot * SIDES + side) * BLOCKS + block);
}

static bool missed(uint32_t key) {
  if (((int)key != s_missed && s_missed != EVERY_KEY) || s_misses == 0) return false;
  if (s_lookups_first > 0) {
    s_lookups_first--;
    return false;
  }
  if (s_misses > 0) s_misses--;
  return true;
}

int persist_read_data(uint32_t key, void *buffer, size_t size) {
  if (s_unopened) return -4;
  if (!persist_exists(key)) return E_DOES_NOT_EXIST;
  if ((int)key == s_failing_read && s_read_failures != 0) {
    if (s_read_failures > 0) s_read_failures--;
    return -4;
  }
  size_t count = (size_t)s_keys[place(key)].size < size ? (size_t)s_keys[place(key)].size : size;
  memcpy(buffer, s_keys[place(key)].bytes, count);
  return (int)count;
}

int persist_write_data(uint32_t key, const void *data, size_t size) {
  if (write_fails(key)) {
    if (s_failed_write_arrives) put(key, data, (int)size);
    return -6;
  }
  if (!may_write(key)) return -6;
  memcpy(s_keys[place(key)].bytes, data, size);
  s_keys[place(key)].size = (int)size;
  return (int)size;
}

int32_t persist_delete(uint32_t key) {
  if (s_keys[place(key)].size == 0) return E_DOES_NOT_EXIST;
  if (write_fails(key) || !may_write(key)) return -6;
  s_keys[place(key)].size = 0;
  return 1;
}

static bool write_fails(uint32_t key) {
  if ((int)key != s_failing_write || s_write_failures == 0) return false;
  if (s_write_failures > 0) s_write_failures--;
  return true;
}

static bool may_write(uint32_t key) {
  if (s_writes_left == 0) return false;
  if (s_writes_left > 0) s_writes_left--;
  s_written[s_writes++ % 16] = key;
  return true;
}

// The sample habits as an earlier run left them.
static void put_samples(int32_t today) {
  Store store;
  sample_store(&store, today);
  uint8_t bytes[HABIT_BYTES_MAX];
  for (int i = 0; i < SAMPLE_HABITS; i++) {
    put(40 + (uint32_t)i, bytes, encode_habit(&store.habits[i], bytes));
  }
  encode_meta(&(Meta){.header = HEADER_DOTS, .id = FIRST_START}, bytes);
  put(3, bytes, META_BYTES);
}

static void put(uint32_t key, const void *bytes, int size) {
  memset(&s_keys[place(key)], 0, sizeof(s_keys[place(key)]));
  memcpy(s_keys[place(key)].bytes, bytes, (size_t)size);
  s_keys[place(key)].size = size;
}

static void empty_storage(void) {
  memset(s_keys, 0, sizeof(s_keys));
  s_failing_write = s_failing_read = s_missed = -1;
  s_misses = s_read_failures = s_write_failures = NO_LIMIT;
  s_failed_write_arrives = false;
  s_lookups_first = 0;
  s_unopened = false;
  s_writes = 0;
  s_writes_left = NO_LIMIT;
}
