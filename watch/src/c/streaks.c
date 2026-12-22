#include "streaks.h"

Streaks habit_streaks(const Habit *habit, int32_t today) {
  int32_t anchor = habit->anchor;
  int32_t first = anchor - WINDOW_DAYS + 1;
  int32_t last = today < anchor ? today : anchor;
  Streaks streaks = {.current = 0, .longest = habit->longest_before};
  // The run that ends on the day before `day`. A run still going at the window's first day
  // started before it, so it begins with the carry.
  uint32_t run = habit->carry;
  for (int32_t day = first; day <= last; day++) {
    bool done = habit_level(habit, day) > 0;
    if (done) run++;
    // Today not done is still open: it doesn't end the run yet.
    if (day == today) streaks.current = run;
    if (!done) run = 0;
    if (run > streaks.longest) streaks.longest = run;
  }
  // The anchor was yesterday, and nothing is stored for today yet.
  if (today == anchor + 1) streaks.current = run;
  return streaks;
}
