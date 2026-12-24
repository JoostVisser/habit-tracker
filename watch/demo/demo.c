#include "demo.h"

#include <pebble.h>
#include <string.h>

#include "../src/c/days.h"
#include "../src/c/persist_store.h"

// Holds the build whose demo data was stored last. A normal build never reads or writes it.
#define KEY_DEMO 60

#define ALL_SLOTS ((1u << SLOTS) - 1)
#define DEMO_HABITS 6

typedef struct {
  const char *name;
  const char *color;
  uint8_t max_level;
} DemoHabit;

static bool is_seeded(int32_t build);
static bool clear_seeded(void);
static bool replace_all(Store *store, int32_t today, int days);
static bool add_habit(Store *store, int slot, int32_t today, int days);
static int32_t start_day(int slot, int32_t today, int days);
static int demo_level(int slot, int32_t day, int32_t today);

// The settings page's own defaults, so saving an untouched page changes nothing. Only the first
// isn't full today: one Select on the opening screen finishes the day.
static const DemoHabit HABITS[DEMO_HABITS] = {
    {"Read", "purple", 2},  {"Meditate", "teal", 2},        {"Stretch", "orange", 2},
    {"Journal", "blue", 2}, {"No social media", "pink", 1}, {"Water", "yellow", 1},
};

bool demo_seed(int32_t today, int days, int32_t build) {
  if (is_seeded(build)) return true;
  static Store store;
  bool saved = persist_load(&store, today) != LOAD_FAILED && clear_seeded() &&
               replace_all(&store, today, days) &&
               persist_write_data(KEY_DEMO, &build, sizeof(build)) == sizeof(build);
  APP_LOG(APP_LOG_LEVEL_INFO, "HZ1 demo days=%d saved=%d", days, saved);
  return saved;
}

static bool is_seeded(int32_t build) {
  int32_t seeded;
  return persist_read_data(KEY_DEMO, &seeded, sizeof(seeded)) == sizeof(seeded) && seeded == build;
}

// Before anything goes: an older demo build may not take half-replaced data for its own.
static bool clear_seeded(void) {
  int32_t status = persist_delete(KEY_DEMO);
  return status >= 0 || status == E_DOES_NOT_EXIST;
}

// Removed first, as the settings page does it: that takes the archives along.
static bool replace_all(Store *store, int32_t today, int days) {
  store->mask = 0;
  store->unreadable = 0;
  if (!persist_save(store, ALL_SLOTS)) return false;
  for (int i = 0; i < DEMO_HABITS; i++) {
    if (!add_habit(store, i, today, days)) return false;
  }
  store->header = HEADER_DOTS;
  return persist_save_meta(store);
}

// Day by day, as if they were set then. Saved before the window moves past a stored day: what
// leaves it goes to the archive from there.
static bool add_habit(Store *store, int slot, int32_t today, int days) {
  const DemoHabit *demo = &HABITS[slot];
  Habit *habit = &store->habits[slot];
  int32_t start = start_day(slot, today, days);
  store_default_habit(habit, slot, start);
  strcpy(habit->name, demo->name);
  habit->color = color_index(demo->color);
  habit->max_level = demo->max_level;
  store->mask |= (uint16_t)(1u << slot);
  for (int32_t day = start; day <= today; day++) {
    habit_set_level(habit, day, demo_level(slot, day, today));
    bool due = (day - start) % WINDOW_DAYS == WINDOW_DAYS - 1;
    if ((due || day == today) && !persist_save(store, (uint16_t)(1u << slot))) return false;
  }
  return true;
}

// The third is a newer habit: from the 15th of a month, 21 to 51 days ago.
static int32_t start_day(int slot, int32_t today, int days) {
  return slot == 2 ? month_start(today - 35) + 14 : today - days + 1;
}

static int demo_level(int slot, int32_t day, int32_t today) {
  static const uint8_t MIXED[] = {1, 2, 2, 1, 0, 2, 1, 2, 2, 0, 1};
  int32_t ago = today - day;
  switch (slot) {
    case 0: return MIXED[ago % 11];                        // half and full, with gaps
    case 1: return 2;                                      // never missed
    case 2: return ago % 5 == 3 ? 0 : 2;                   // most days
    case 3: return ago == 0 || weekday(day) < 5 ? 2 : 0;   // on weekdays, and today
    case 4: return ago % 40 != 12;                         // a streak, broken now and then
    default: return ago % 45 == 0;                         // mostly empty
  }
}
