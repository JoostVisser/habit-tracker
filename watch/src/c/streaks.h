// The streak rule over a habit's window and its carry. Pure.
// The rule is pinned by the shared cases, copied in test/fixtures/streak_cases.json.
#pragma once
#include "store.h"

typedef struct {
  uint32_t current;
  uint32_t longest;
} Streaks;

// The runs of done days ending on or before `today`, which is `anchor`, or a day before it when
// the clock went back. While today isn't done, the current streak counts back from yesterday.
Streaks habit_streaks(const Habit *habit, int32_t anchor, int32_t today);
