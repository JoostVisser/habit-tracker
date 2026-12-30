#include "state.h"

#include <string.h>

#define NO_ROW (-1)

static bool is_as_pressed(const State *state);
static Press step_level(State *state, int32_t day, const Saver *saver);
static bool finishes_day(const State *state);
static Press start_editing(State *state);
static Press too_early(const State *state);
static Press open_month(State *state);
static int touched_row(const State *state, int slot, int32_t day);
static Press refused(const char *notice);

void state_start(State *state, int32_t today) {
  memset(state, 0, sizeof(*state));
  state->today = today;
  state->view = month_view(today);
  state->pressed_slot = -1;
}

bool state_refresh(State *state) {
  int slot = state_slot(state);
  const Overview *overview = &state->overview;
  overview_build(&state->overview, &state->store, state->today);
  state->selected = 0;
  while (state->selected < overview->count - 1 && overview->habits[state->selected].id < slot) {
    state->selected++;
  }
  if (!state->in_month) return false;
  if (state_slot(state) == slot) {
    month_limit(&state->view, state_habit(state), state->today);
    return false;
  }
  state->in_month = false;
  return true;
}

Press state_select_down(State *state, bool in_view) {
  state->pressed_slot = in_view ? state_slot(state) : -1;
  state->pressed_day = state->today;
  return (Press){.result = in_view ? PRESS_NOTHING : PRESS_SELECTED};
}

Press state_select(State *state, const Saver *saver) {
  if (state_editing(state)) return step_level(state, state->view.edited, saver);
  if (state->in_month) return start_editing(state);
  if (is_as_pressed(state)) return step_level(state, state->today, saver);
  return (Press){.result = PRESS_NOTHING};
}

Press state_hold_select(State *state) {
  if (!is_as_pressed(state)) return (Press){.result = PRESS_NOTHING};
  return open_month(state);
}

static Press open_month(State *state) {
  state->in_month = true;
  state->view = month_view(state->today);
  return (Press){.result = PRESS_OPENED};
}

static bool is_as_pressed(const State *state) {
  return state->overview.count > 0 && state_slot(state) == state->pressed_slot &&
         state->today == state->pressed_day;
}

static Press step_level(State *state, int32_t day, const Saver *saver) {
  int slot = state_slot(state);
  Habit *habit = &state->store.habits[slot];
  if (day > habit->anchor && !saver->settle(&state->store, slot)) return refused(NOTICE_NOT_SAVED);
  if (!habit_cycle_level(habit, day)) return too_early(state);
  // The change stays in memory either way.
  bool saved = saver->save(&state->store, (uint16_t)(1u << slot));
  state_refresh(state);
  return (Press){
      .result = saved && finishes_day(state) ? PRESS_FINISHED : PRESS_LEVEL,
      .notice = saved ? NULL : NOTICE_NOT_SAVED,
      .has_buzz = true,
      .buzz = buzz_for_level(habit_level(habit, day), habit->max_level, saved),
  };
}

static bool finishes_day(const State *state) {
  return !state->in_month && state->store.header == HEADER_DOTS && all_full(&state->overview);
}

static Press start_editing(State *state) {
  if (!month_edit(&state->view, state_habit(state), state->today)) return too_early(state);
  return (Press){.result = PRESS_EDITING};
}

// For a day before the window. Today itself is one only when a level was set, or the habit added,
// while the clock was far ahead.
static Press too_early(const State *state) {
  bool wrong_date = state->today < window_first_day(state_habit(state));
  return refused(wrong_date ? "Wrong date? Not saved" : "Too old to change");
}

static Press refused(const char *notice) {
  return (Press){
      .result = PRESS_NOTHING, .notice = notice, .has_buzz = true, .buzz = BUZZ_NOT_SAVED};
}

Press state_up_or_down(State *state, int step) {
  if (state->in_month) {
    int32_t first = state->view.first;
    bool moved = month_move(&state->view, state_habit(state), state->today, step);
    if (!moved) return (Press){.result = PRESS_NOTHING};
    return (Press){.result = state->view.first == first ? PRESS_DAY : PRESS_MONTH};
  }
  return state_step_from(state, state->selected, step);
}

// From another row there is always somewhere to go: at an end of the list, to that row itself.
Press state_step_from(State *state, int row, int step) {
  int selected = row + step;
  if (selected < 0 || selected >= state->overview.count) selected = row;
  if (selected == row && row == state->selected) return (Press){.result = PRESS_NOTHING};
  state->selected = selected;
  return (Press){.result = PRESS_SELECTED};
}

Press state_back(State *state) {
  if (state_editing(state)) {
    state->view.edited = NO_DAY;
    month_limit(&state->view, state_habit(state), state->today);
    return (Press){.result = PRESS_EDITING};
  }
  if (!state->in_month) return (Press){.result = PRESS_LEAVE};
  // Always from today's month, the one that has the row's days.
  state->view = month_view(state->today);
  state->in_month = false;
  return (Press){.result = PRESS_CLOSED};
}

Press state_tap(State *state, int slot, int32_t day, const Saver *saver) {
  int row = touched_row(state, slot, day);
  if (row == NO_ROW) return (Press){.result = PRESS_NOTHING};
  if (row == state->selected) return step_level(state, day, saver);
  state->selected = row;
  return (Press){.result = PRESS_TAPPED};
}

Press state_hold(State *state, int slot, int32_t day) {
  int row = touched_row(state, slot, day);
  if (row == NO_ROW) return (Press){.result = PRESS_NOTHING};
  state->selected = row;
  Press press = open_month(state);
  press.has_buzz = true;
  press.buzz = BUZZ_HELD;
  return press;
}

static int touched_row(const State *state, int slot, int32_t day) {
  if (state->in_month || day != state->today) return NO_ROW;
  for (int i = 0; i < state->overview.count; i++) {
    if (state->overview.habits[i].id == slot) return i;
  }
  return NO_ROW;
}

Press state_swipe_month(State *state, int step) {
  if (!state->in_month) return (Press){.result = PRESS_NOTHING};
  MonthView view = {.first = state->view.first, .edited = NO_DAY};
  if (!month_move(&view, state_habit(state), state->today, step)) {
    return (Press){.result = PRESS_NOTHING};
  }
  state->view = view;
  return (Press){.result = PRESS_MONTH};
}

Press state_tap_day(State *state, int32_t day) {
  if (!state->in_month || day == NO_DAY) return (Press){.result = PRESS_NOTHING};
  int32_t edited = state->view.edited;
  if (!month_edit_at(&state->view, state_habit(state), state->today, day)) return too_early(state);
  if (edited == NO_DAY) return (Press){.result = PRESS_EDITING};
  return (Press){.result = state->view.edited == edited ? PRESS_NOTHING : PRESS_DAY};
}

Press state_hold_day(State *state, int32_t day, const Saver *saver) {
  if (!state_editing(state) || day != state->view.edited) return (Press){.result = PRESS_NOTHING};
  Press press = step_level(state, day, saver);
  // The finger is still down: a clear is felt too, to tell that it is done.
  if (press.buzz == BUZZ_NONE) press.buzz = BUZZ_HELD;
  return press;
}

bool state_editing(const State *state) {
  return state->in_month && state->view.edited != NO_DAY;
}

int state_slot(const State *state) {
  return state->overview.count > 0 ? state->overview.habits[state->selected].id : -1;
}

const Habit *state_habit(const State *state) {
  return &state->store.habits[state_slot(state)];
}
