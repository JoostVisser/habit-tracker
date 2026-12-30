// Six habits with their last seven days, for the tests to start from. The app itself starts without
// habits.
#pragma once
#include <string.h>

#include "store.h"

#define SAMPLE_HABITS 6

typedef struct {
  const char *name;
  const char *color;
  uint8_t max_level;
  uint8_t week[7]; // oldest first, ending today
} SampleHabit;

static const SampleHabit SAMPLES[SAMPLE_HABITS] = {
    {"Read", "purple", 2, {2, 1, 2, 2, 0, 2, 1}},
    {"Meditate", "teal", 2, {2, 2, 0, 1, 2, 2, 0}},
    {"Stretch", "orange", 2, {0, 1, 1, 2, 2, 1, 0}},
    {"Journal", "blue", 2, {2, 2, 2, 0, 1, 2, 0}},
    {"No social media", "pink", 1, {1, 0, 1, 1, 1, 1, 1}},
    {"Water", "yellow", 1, {1, 1, 1, 0, 1, 1, 1}},
};

static inline Habit sample_habit(int i, int32_t start);

// In the first six slots, added on the first of those days.
static void sample_store(Store *store, int32_t today) {
  memset(store, 0, sizeof(*store));
  for (int i = 0; i < SAMPLE_HABITS; i++) {
    store->habits[i] = sample_habit(i, today - 6);
    for (int k = 0; k < 7; k++) habit_set_level(&store->habits[i], today - 6 + k, SAMPLES[i].week[k]);
    store->mask |= (uint16_t)(1u << i);
  }
}

// Without days.
static inline Habit sample_habit(int i, int32_t start) {
  Habit habit = {.max_level = SAMPLES[i].max_level, .start = start, .anchor = start};
  strcpy(habit.name, SAMPLES[i].name);
  habit.color = color_index(SAMPLES[i].color);
  return habit;
}
