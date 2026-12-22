#include "persist_v1.h"

#include <pebble.h>

#define KEY_META 1
#define KEY_HABIT 10
#define KEY_DAYS 20
#define V1_SLOTS 8
#define V1_META_BYTES 8
#define V1_HEAD_BYTES 7

static bool read_meta(int32_t *anchor, uint16_t *mask);
static uint16_t stored_habits(void);
static bool read_habit(Habit *habit, int slot, bool *failed);
static int read_key(uint32_t key, void *buffer, size_t size, bool *failed);
static bool decode_head(Habit *habit, const uint8_t *in, int size);
static uint16_t get_u16(const uint8_t *in);

bool persist_v1_exists(void) {
  return persist_exists(KEY_META) || stored_habits();
}

uint16_t persist_v1_load(Store *store, uint16_t slots, int32_t today, uint16_t *failed_reads) {
  int32_t anchor;
  uint16_t mask;
  if (!read_meta(&anchor, &mask)) {
    // A day's place doesn't depend on the anchor, and this data is far younger than the window.
    anchor = today;
    mask = stored_habits();
  }
  uint16_t filled = 0;
  for (int i = 0; i < V1_SLOTS; i++) {
    uint16_t bit = (uint16_t)(1u << i);
    if (!(slots & mask & bit)) continue;
    Habit habit;
    memset(&habit, 0, sizeof(habit));
    bool failed = false;
    if (!read_habit(&habit, i, &failed)) {
      store->unreadable |= bit;
      if (failed) *failed_reads |= bit;
      continue;
    }
    habit.anchor = anchor;
    store->habits[i] = habit;
    store->mask |= bit;
    filled |= bit;
  }
  return filled;
}

static bool read_meta(int32_t *anchor, uint16_t *mask) {
  uint8_t bytes[V1_META_BYTES + 1];
  int size = persist_read_data(KEY_META, bytes, sizeof(bytes));
  if (size != V1_META_BYTES || bytes[0] != 1) return false;
  *anchor = get_u16(bytes + 2);
  *mask = bytes[4];
  return true;
}

static uint16_t stored_habits(void) {
  uint16_t slots = 0;
  for (int i = 0; i < V1_SLOTS; i++) {
    if (persist_exists(KEY_HABIT + i)) slots |= (uint16_t)(1u << i);
  }
  return slots;
}

static bool read_habit(Habit *habit, int slot, bool *failed) {
  uint8_t head[V1_HEAD_BYTES + NAME_BYTES + 1];
  int size = read_key(KEY_HABIT + (uint32_t)slot, head, sizeof(head), failed);
  if (!decode_head(habit, head, size)) return false;
  uint8_t days[DAYS_BYTES + 1];
  size = read_key(KEY_DAYS + (uint32_t)slot, days, sizeof(days), failed);
  if (size != DAYS_BYTES) return false;
  memcpy(habit->days, days, DAYS_BYTES);
  return true;
}

static int read_key(uint32_t key, void *buffer, size_t size, bool *failed) {
  int read = persist_read_data(key, buffer, size);
  if (read < 0 && persist_exists(key)) *failed = true;
  return read;
}

static bool decode_head(Habit *habit, const uint8_t *in, int size) {
  if (size <= V1_HEAD_BYTES || size > V1_HEAD_BYTES + NAME_BYTES) return false;
  int name_bytes = size - V1_HEAD_BYTES;
  if (in[6] != name_bytes || in[1] < 1 || in[1] > 2) return false;
  if (memchr(in + V1_HEAD_BYTES, 0, (size_t)name_bytes)) return false;
  habit->color = in[0] < PALETTE_COUNT ? in[0] : COLOR_UNKNOWN;
  habit->max_level = in[1];
  habit->carry = get_u16(in + 2);
  habit->longest_before = get_u16(in + 4);
  memcpy(habit->name, in + V1_HEAD_BYTES, (size_t)name_bytes);
  habit->name[name_bytes] = '\0';
  return true;
}

static uint16_t get_u16(const uint8_t *in) {
  return (uint16_t)(in[0] | (in[1] << 8));
}
