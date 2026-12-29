#include "store.h"

#include <string.h>

// Earlier builds': with only a header, up to the side and its id, up to the week start, and up to the
// list's days.
#define SHORT_META_BYTES 2
#define SIDE_META_BYTES 7
#define WEEK_META_BYTES 8
#define LIST_META_BYTES 9

const char *const PALETTE[PALETTE_COUNT] = {"red",  "orange", "yellow", "green",
                                            "teal", "blue",   "purple", "pink"};

typedef struct {
  const char *name;
  const char *color;
  uint8_t max_level;
  uint8_t week[7]; // oldest first, ending today
} SeedHabit;

// The design's sample data. The last four slots start empty.
static const SeedHabit SEED[SLOTS] = {
    {"Read", "purple", 2, {2, 1, 2, 2, 0, 2, 1}},
    {"Meditate", "teal", 2, {2, 2, 0, 1, 2, 2, 0}},
    {"Stretch", "orange", 2, {0, 1, 1, 2, 2, 1, 0}},
    {"Journal", "blue", 2, {2, 2, 2, 0, 1, 2, 0}},
    {"No social media", "pink", 1, {1, 0, 1, 1, 1, 1, 1}},
    {"Water", "yellow", 1, {1, 1, 1, 0, 1, 1, 1}},
    {"", "red", 1, {0}},
    {"", "green", 1, {0}},
    {"", "purple", 1, {0}},
    {"", "teal", 1, {0}},
};

static bool before_window(const Habit *habit, int32_t day);
static void move_window(Habit *habit, int32_t to);
static void fold_into_carry(Habit *habit, bool done);

static void put_u16(uint8_t *out, uint16_t value);
static uint16_t get_u16(const uint8_t *in);

void store_seed(Store *store, int32_t today) {
  memset(store, 0, sizeof(*store));
  for (int i = 0; i < SLOTS; i++) {
    if (SEED[i].name[0] == '\0') continue;
    store_default_habit(&store->habits[i], i, today - 6);
    store->mask |= (uint16_t)(1u << i);
    for (int k = 0; k < 7; k++) {
      habit_set_level(&store->habits[i], today - 6 + k, SEED[i].week[k]);
    }
  }
}

void store_default_habit(Habit *habit, int slot, int32_t today) {
  memset(habit, 0, sizeof(*habit));
  strcpy(habit->name, SEED[slot].name);
  habit->color = color_index(SEED[slot].color);
  habit->max_level = SEED[slot].max_level;
  habit->anchor = today;
  habit->start = today;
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

bool habit_cycle_level(Habit *habit, int32_t day) {
  int level = capped_level(habit_level(habit, day), habit->max_level);
  return habit_set_level(habit, day, (level + 1) % (habit->max_level + 1));
}

int capped_level(int level, int max_level) {
  return level < max_level ? level : max_level;
}

int32_t window_first_day(const Habit *habit) {
  return habit->anchor - WINDOW_DAYS + 1;
}

int32_t habit_since(const Habit *habit) {
  for (int32_t day = window_first_day(habit); day < habit->start; day++) {
    if (ring_level(habit->days, day) > 0) return day;
  }
  return habit->start;
}

int habit_level(const Habit *habit, int32_t day) {
  return day > habit->anchor || before_window(habit, day) ? 0 : ring_level(habit->days, day);
}

bool habit_set_level(Habit *habit, int32_t day, int level) {
  if (before_window(habit, day)) return false;
  if (day > habit->anchor) move_window(habit, day);
  ring_set_level(habit->days, day, level);
  return true;
}

static bool before_window(const Habit *habit, int32_t day) {
  return day < window_first_day(habit);
}

// A done day that leaves before the start becomes the start: the window can't tell it any more. The
// oldest leaves first, so this never changes `habit_since`.
static void move_window(Habit *habit, int32_t to) {
  int32_t from = habit->anchor;
  bool all_new = to - from > WINDOW_DAYS;
  int32_t last_fold = all_new ? from + WINDOW_DAYS : to;
  for (int32_t day = from + 1; day <= last_fold; day++) {
    int32_t leaving = day - WINDOW_DAYS;
    bool done = ring_level(habit->days, leaving) > 0;
    if (done && leaving < habit->start) habit->start = leaving;
    fold_into_carry(habit, done);
    ring_set_level(habit->days, day, 0);
  }
  if (all_new) {
    memset(habit->days, 0, sizeof(habit->days));
    habit->carry = 0;
  }
  habit->anchor = to;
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

// Day numbers are never negative here: anchors are stored unsigned, and the watch's clock
// starts after 1971.
int ring_level(const uint8_t days[DAYS_BYTES], int32_t day) {
  uint32_t slot = (uint32_t)day % RING_SLOTS;
  return (days[slot >> 2] >> (2 * (slot & 3))) & 3;
}

void ring_set_level(uint8_t days[DAYS_BYTES], int32_t day, int level) {
  uint32_t slot = (uint32_t)day % RING_SLOTS;
  uint8_t *byte = &days[slot >> 2];
  int shift = 2 * (slot & 3);
  *byte = (uint8_t)((*byte & ~(3 << shift)) | ((level & 3) << shift));
}

bool is_week_start(int32_t day) {
  return day == WEEK_FROM_MONDAY || day == WEEK_FROM_SATURDAY || day == WEEK_FROM_SUNDAY;
}

void encode_meta(const Meta *meta, uint8_t out[META_BYTES]) {
  out[0] = STORE_VERSION;
  out[1] = meta->header;
  out[2] = meta->side;
  put_u16(out + 3, (uint16_t)meta->id);
  put_u16(out + 5, (uint16_t)(meta->id >> 16));
  out[7] = meta->week_start;
  out[8] = meta->list_days;
  out[9] = meta->text_size;
}

bool decode_meta(Meta *meta, const uint8_t *in, int size) {
  bool with_side = size >= SIDE_META_BYTES;
  if ((size != SHORT_META_BYTES && !with_side) || in[0] != STORE_VERSION) return false;
  if (with_side && in[2] > 1) return false;
  meta->header = in[1] < HEADER_VALUES ? in[1] : HEADER_DOTS;
  meta->side = with_side ? in[2] : 0;
  meta->id = with_side ? get_u16(in + 3) | (uint32_t)get_u16(in + 5) << 16 : 0;
  meta->week_start = size >= WEEK_META_BYTES && is_week_start(in[7]) ? in[7] : WEEK_FROM_MONDAY;
  meta->list_days = size >= LIST_META_BYTES && in[8] < LIST_VALUES ? in[8] : LIST_LAST_DAYS;
  meta->text_size = size >= META_BYTES && in[9] < TEXT_VALUES ? in[9] : TEXT_AUTO;
  return true;
}

int encode_habit(const Habit *habit, uint8_t out[HABIT_BYTES_MAX]) {
  size_t name_bytes = strlen(habit->name);
  out[0] = STORE_VERSION;
  out[1] = habit->color;
  out[2] = habit->max_level;
  put_u16(out + 3, (uint16_t)habit->anchor);
  put_u16(out + 5, (uint16_t)habit->start);
  put_u16(out + 7, habit->carry);
  put_u16(out + 9, habit->longest_before);
  memcpy(out + 11, habit->days, DAYS_BYTES);
  memcpy(out + HABIT_FIXED_BYTES, habit->name, name_bytes);
  return HABIT_FIXED_BYTES + (int)name_bytes;
}

bool decode_habit(Habit *habit, const uint8_t *in, int size) {
  int name_bytes = size - HABIT_FIXED_BYTES;
  if (name_bytes < 1 || name_bytes > NAME_BYTES || in[0] != STORE_VERSION) return false;
  if (memchr(in + HABIT_FIXED_BYTES, 0, (size_t)name_bytes)) return false;
  habit->color = in[1] < PALETTE_COUNT ? in[1] : COLOR_UNKNOWN;
  habit->max_level = in[2] < 1 ? 1 : in[2] > 2 ? 2 : in[2];
  habit->anchor = get_u16(in + 3);
  habit->start = get_u16(in + 5);
  if (habit->start > habit->anchor) habit->start = habit->anchor;
  habit->carry = get_u16(in + 7);
  habit->longest_before = get_u16(in + 9);
  memcpy(habit->days, in + 11, DAYS_BYTES);
  memcpy(habit->name, in + HABIT_FIXED_BYTES, (size_t)name_bytes);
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
