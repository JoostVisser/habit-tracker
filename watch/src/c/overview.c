#include "overview.h"

#include <string.h>

#include "streaks.h"

static void build_habit(OverviewHabit *out, const Store *store, int slot, int32_t today);

void overview_build(Overview *overview, const Store *store, int32_t today) {
  format_iso_date(today, overview->today);
  overview->days = WEEK_DAYS;
  bool this_week = store->list_days == LIST_THIS_WEEK;
  overview->today_column = (int8_t)(this_week ? week_place(today, store->week_start) : ROW_TODAY);
  for (int k = 0; k < ROW_DAYS; k++) {
    overview->letters[k][0] = weekday_letter(today - ROW_TODAY + k);
    overview->letters[k][1] = '\0';
  }
  overview->unreadable = store->unreadable != 0;
  overview->count = 0;
  for (int i = 0; i < SLOTS; i++) {
    if (store_has(store, i)) build_habit(&overview->habits[overview->count++], store, i, today);
  }
}

static void build_habit(OverviewHabit *out, const Store *store, int slot, int32_t today) {
  const Habit *habit = &store->habits[slot];
  out->id = (uint8_t)slot;
  strcpy(out->name, habit->name);
  out->max_level = habit->max_level;
  out->color = habit->color < PALETTE_COUNT ? PALETTE[habit->color] : "";
  int32_t since = habit_since(habit);
  for (int k = 0; k < WEEK_DAYS; k++) {
    int32_t day = today - ROW_TODAY + k;
    // Today can be before the first day (flown west, or a clock set back), and Select still sets it.
    bool before = day < since && day != today;
    int level = before ? DAY_BEFORE : habit_level(habit, day);
    out->levels[k] = (int8_t)capped_level(level, habit->max_level);
  }
  out->level = (uint8_t)out->levels[ROW_TODAY];
  out->streak = habit_streaks(habit, today).current;
}

int overview_level(const OverviewHabit *habit, int k) {
  return k <= ROW_TODAY ? habit->levels[k] : DAY_AHEAD;
}

void format_streak(uint32_t streak, char out[STREAK_TEXT_SIZE]) {
  if (streak == 0) {
    out[0] = '\0';
    return;
  }
  char digits[10];
  int count = 0;
  for (uint32_t rest = streak; rest > 0; rest /= 10) digits[count++] = (char)('0' + rest % 10);
  for (int i = 0; i < count; i++) out[i] = digits[count - 1 - i];
  strcpy(out + count, streak == 1 ? " day" : " days");
}
