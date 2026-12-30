#include "month.h"

#include <stdio.h>
#include <string.h>

#include "streaks.h"

// A habit's archive, with the block that was read last.
typedef struct {
  ArchiveReader *read;
  int slot;
  int32_t block; // -1 before the first read
  ArchiveRead result;
  uint8_t days[DAYS_BYTES];
} Archive;

static int archived_level(Archive *archive, int32_t day);
static bool can_move(const MonthView *view, const Habit *habit, int32_t today, int step);
static int32_t earliest_day(const Habit *habit, int32_t today);
static int8_t index_of(const Month *month, int32_t first, int32_t day);
static void write_summary(Month *month, const Habit *habit, int32_t today);

MonthView month_view(int32_t today) {
  return (MonthView){.first = month_start(today), .edited = NO_DAY};
}

bool month_edit(MonthView *view, const Habit *habit, int32_t today) {
  return month_edit_at(view, habit, today, next_month_start(view->first) - 1);
}

bool month_edit_at(MonthView *view, const Habit *habit, int32_t today, int32_t day) {
  int32_t last = next_month_start(view->first) - 1;
  if (last > today) last = today;
  int32_t window = window_first_day(habit);
  if (last < window) return false;
  int32_t oldest = earliest_day(habit, today);
  if (oldest < window) oldest = window;
  // Clearing the habit's first day can put the edited day itself out of Up's reach.
  if (view->edited != NO_DAY && view->edited < oldest) oldest = view->edited;
  if (day < oldest) day = oldest;
  view->edited = day < last ? day : last;
  return true;
}

bool month_move(MonthView *view, const Habit *habit, int32_t today, int step) {
  if (!can_move(view, habit, today, step)) return false;
  if (view->edited != NO_DAY) {
    view->edited += step;
    view->first = month_start(view->edited);
  } else {
    view->first = step < 0 ? month_start(view->first - 1) : next_month_start(view->first);
  }
  return true;
}

void month_limit(MonthView *view, const Habit *habit, int32_t today) {
  if (view->edited != NO_DAY) {
    bool too_old = view->edited < window_first_day(habit);
    if (view->edited > today || too_old) view->edited = today;
    view->first = month_start(view->edited);
    return;
  }
  int32_t earliest = earliest_day(habit, today);
  if (view->first > today) {
    view->first = month_start(today);
  } else if (next_month_start(view->first) <= earliest) {
    view->first = month_start(earliest < today ? earliest : today);
  }
}

void month_build(Month *month, const Habit *habit, const MonthView *view, int32_t today,
                 int week_start, int slot, ArchiveReader *read) {
  memset(month, 0, sizeof(*month));
  month->count = (int8_t)(next_month_start(view->first) - view->first);
  month->lead = (int8_t)week_place(view->first, week_start);
  for (int k = 0; k < WEEK_DAYS; k++) month->letters[k][0] = week_letter(k, week_start);
  month->today = index_of(month, view->first, today);
  month->edited = index_of(month, view->first, view->edited);
  Archive archive = {.read = read, .slot = slot, .block = -1};
  int32_t since = habit_since(habit);
  bool unknown = false;
  for (int i = 0; i < month->count; i++) {
    int32_t day = view->first + i;
    int level;
    if (day > today) {
      level = DAY_AHEAD;
    } else if (day < since) {
      level = day == view->edited ? 0 : DAY_BEFORE; // it can be filled in
    } else if (day < window_first_day(habit)) {
      level = archived_level(&archive, day);
      if (level == DAY_BEFORE) unknown = true;
    } else {
      level = habit_level(habit, day);
    }
    month->levels[i] = (int8_t)capped_level(level, habit->max_level);
  }
  month->earlier = can_move(view, habit, today, -1);
  month->later = can_move(view, habit, today, 1);
  if (view->edited != NO_DAY) {
    format_day(view->edited, today, month->title);
    strcpy(month->summary, "Edit days");
  } else {
    format_month(view->first, today, month->title);
    write_summary(month, habit, today);
    if (unknown) strcpy(month->summary, "Days can't be read");
  }
}

// DAY_BEFORE when the day's block can't be read.
static int archived_level(Archive *archive, int32_t day) {
  int32_t block = day / BLOCK_DAYS;
  if (block != archive->block) {
    archive->block = block;
    archive->result = archive->read(archive->slot, block, archive->days);
  }
  bool known = archive->result == ARCHIVE_FOUND || archive->result == ARCHIVE_NONE;
  return known ? ring_level(archive->days, day) : DAY_BEFORE;
}

static bool can_move(const MonthView *view, const Habit *habit, int32_t today, int step) {
  bool editing = view->edited != NO_DAY;
  if (step > 0) return (editing ? view->edited : next_month_start(view->first) - 1) < today;
  int32_t earliest = earliest_day(habit, today);
  if (!editing) return view->first > earliest;
  return view->edited > earliest && view->edited > window_first_day(habit);
}

// How far back Up goes: a year before today, so that days before the habit's first one can be
// filled in, or to that first day when it is older. The window can start later (a clock that ran
// ahead).
static int32_t earliest_day(const Habit *habit, int32_t today) {
  int32_t since = habit_since(habit);
  int32_t year_ago = today - (WINDOW_DAYS - 1);
  int32_t oldest = window_first_day(habit);
  int32_t fillable = year_ago > oldest ? year_ago : oldest;
  return since < fillable ? since : fillable;
}

static int8_t index_of(const Month *month, int32_t first, int32_t day) {
  return day >= first && day < first + month->count ? (int8_t)(day - first) : NO_DAY;
}

static void write_summary(Month *month, const Habit *habit, int32_t today) {
  if (month->today != NO_DAY) {
    Streaks streaks = habit_streaks(habit, today);
    snprintf(month->summary, SUMMARY_SIZE, "Streak %u, best %u", (unsigned)streaks.current,
             (unsigned)streaks.longest);
    return;
  }
  int done = 0, days = 0;
  for (int i = 0; i < month->count; i++) {
    if (month->levels[i] > 0) done++;
    if (month->levels[i] >= 0) days++;
  }
  if (days == 0) {
    strcpy(month->summary, "Not started yet");
    return;
  }
  snprintf(month->summary, SUMMARY_SIZE, "%d of %d day%s", done, days, days == 1 ? "" : "s");
}
