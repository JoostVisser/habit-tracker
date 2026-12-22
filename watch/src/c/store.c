#include "store.h"

#include <string.h>

#define META_LOOK_VERSION 1 // the look's bytes in meta
#define META_LOOK 5

const char *const PALETTE[PALETTE_COUNT] = {"red",  "orange", "yellow", "green",
                                            "teal", "blue",   "purple", "pink"};

typedef struct {
  const char *name;
  const char *color;
  uint8_t max_level;
  uint8_t week[7]; // oldest first, ending today
} SeedHabit;

// The design's sample data. The last two slots start empty.
static const SeedHabit SEED[SLOTS] = {
    {"Read", "purple", 2, {2, 1, 2, 2, 0, 2, 1}},
    {"Meditate", "teal", 2, {2, 2, 0, 1, 2, 2, 0}},
    {"Stretch", "orange", 2, {0, 1, 1, 2, 2, 1, 0}},
    {"Journal", "blue", 2, {2, 2, 2, 0, 1, 2, 0}},
    {"No social media", "pink", 1, {1, 0, 1, 1, 1, 1, 1}},
    {"Water", "yellow", 1, {1, 1, 1, 0, 1, 1, 1}},
    {"", "red", 1, {0}},
    {"", "green", 1, {0}},
};

static void fold_into_carry(Habit *habit, bool done);
static void write_slot(Habit *habit, int32_t day, int level);
static int read_slot(const Habit *habit, int32_t day);
static void put_u16(uint8_t *out, uint16_t value);
static uint16_t get_u16(const uint8_t *in);

void store_seed(Store *store, int32_t today) {
  memset(store, 0, sizeof(*store));
  store->anchor = today;
  for (int i = 0; i < SLOTS; i++) {
    store_default_habit(&store->habits[i], i);
    if (SEED[i].name[0] == '\0') continue;
    store->mask |= (uint8_t)(1u << i);
    for (int k = 0; k < 7; k++) {
      habit_set_level(&store->habits[i], today, today - 6 + k, SEED[i].week[k]);
    }
  }
}

void store_default_habit(Habit *habit, int slot) {
  memset(habit, 0, sizeof(*habit));
  strcpy(habit->name, SEED[slot].name);
  habit->color = color_index(SEED[slot].color);
  habit->max_level = SEED[slot].max_level;
}

uint8_t color_index(const char *hue) {
  for (int i = 0; i < PALETTE_COUNT; i++) {
    if (strcmp(PALETTE[i], hue) == 0) return (uint8_t)i;
  }
  return COLOR_UNKNOWN;
}

bool store_has(const Store *store, int slot) {
  return (store->mask >> slot) & 1;
}

bool store_advance(Store *store, int32_t today) {
  if (today <= store->anchor) return false;
  int32_t from = store->anchor;
  bool all_new = today - from > WINDOW_DAYS;
  int32_t last_fold = all_new ? from + WINDOW_DAYS : today;
  for (int i = 0; i < SLOTS; i++) {
    if (!store_has(store, i)) continue;
    Habit *habit = &store->habits[i];
    for (int32_t day = from + 1; day <= last_fold; day++) {
      fold_into_carry(habit, read_slot(habit, day - WINDOW_DAYS) > 0);
      write_slot(habit, day, 0);
    }
    if (all_new) {
      memset(habit->days, 0, sizeof(habit->days));
      habit->carry = 0;
    }
  }
  store->anchor = today;
  return true;
}

// The day leaving the window extends the run that ends just before it, or breaks it.
static void fold_into_carry(Habit *habit, bool done) {
  if (!done) {
    habit->carry = 0;
  } else if (habit->carry < UINT16_MAX) {
    habit->carry++;
  }
  if (habit->carry > habit->longest_before) habit->longest_before = habit->carry;
}

bool habit_cycle_level(Habit *habit, int32_t anchor, int32_t day) {
  int level = capped_level(habit_level(habit, anchor, day), habit->max_level);
  return habit_set_level(habit, anchor, day, (level + 1) % (habit->max_level + 1));
}

int capped_level(int level, int max_level) {
  return level < max_level ? level : max_level;
}

static bool in_window(int32_t anchor, int32_t day) {
  return day <= anchor && day > anchor - WINDOW_DAYS;
}

int habit_level(const Habit *habit, int32_t anchor, int32_t day) {
  return in_window(anchor, day) ? read_slot(habit, day) : 0;
}

bool habit_set_level(Habit *habit, int32_t anchor, int32_t day, int level) {
  if (!in_window(anchor, day)) return false;
  write_slot(habit, day, level);
  return true;
}

// Day numbers are never negative here: the anchor is stored unsigned, and the watch's clock
// starts after 1971.
static int read_slot(const Habit *habit, int32_t day) {
  uint32_t slot = (uint32_t)day % RING_SLOTS;
  return (habit->days[slot >> 2] >> (2 * (slot & 3))) & 3;
}

static void write_slot(Habit *habit, int32_t day, int level) {
  uint32_t slot = (uint32_t)day % RING_SLOTS;
  uint8_t *byte = &habit->days[slot >> 2];
  int shift = 2 * (slot & 3);
  *byte = (uint8_t)((*byte & ~(3 << shift)) | ((level & 3) << shift));
}

void encode_meta(const Store *store, uint8_t out[META_BYTES]) {
  memset(out, 0, META_BYTES);
  out[0] = STORE_VERSION;
  out[META_LOOK_VERSION] = LOOK_VERSION;
  put_u16(out + 2, (uint16_t)store->anchor);
  out[4] = store->mask;
  for (int i = 0; i < LOOK_OPTIONS; i++) {
    out[META_LOOK + i / 2] |= (uint8_t)(store->look[i] << (4 * (i % 2)));
  }
}

bool decode_meta(Store *store, const uint8_t *in, int size) {
  if (size != META_BYTES || in[0] != STORE_VERSION) return false;
  store->anchor = get_u16(in + 2);
  store->mask = in[4];
  bool known = in[META_LOOK_VERSION] == LOOK_VERSION;
  for (int i = 0; i < LOOK_OPTIONS; i++) {
    uint8_t value = (in[META_LOOK + i / 2] >> (4 * (i % 2))) & 0xF;
    store->look[i] = known && value < look_values(i) ? value : 0;
  }
  return true;
}

int encode_habit(const Habit *habit, uint8_t out[HABIT_BYTES_MAX]) {
  size_t name_bytes = strlen(habit->name);
  out[0] = habit->color;
  out[1] = habit->max_level;
  put_u16(out + 2, habit->carry);
  put_u16(out + 4, habit->longest_before);
  out[6] = (uint8_t)name_bytes;
  memcpy(out + HABIT_HEAD_BYTES, habit->name, name_bytes);
  return HABIT_HEAD_BYTES + (int)name_bytes;
}

bool decode_habit(Habit *habit, const uint8_t *in, int size) {
  if (size < HABIT_HEAD_BYTES) return false;
  int name_bytes = in[6];
  if (name_bytes == 0 || name_bytes > NAME_BYTES) return false;
  if (size != HABIT_HEAD_BYTES + name_bytes) return false;
  if (in[1] < 1 || in[1] > 2) return false;
  habit->color = in[0] < PALETTE_COUNT ? in[0] : COLOR_UNKNOWN;
  habit->max_level = in[1];
  habit->carry = get_u16(in + 2);
  habit->longest_before = get_u16(in + 4);
  memcpy(habit->name, in + HABIT_HEAD_BYTES, (size_t)name_bytes);
  habit->name[name_bytes] = '\0';
  return true;
}

static void put_u16(uint8_t *out, uint16_t value) {
  out[0] = (uint8_t)(value & 0xff);
  out[1] = (uint8_t)(value >> 8);
}

static uint16_t get_u16(const uint8_t *in) {
  return (uint16_t)(in[0] | (in[1] << 8));
}
