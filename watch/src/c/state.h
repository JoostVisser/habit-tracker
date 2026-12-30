// What the app shows, and what a press changes in it. Pure: main.c carries out the answer.
#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "month.h"
#include "overview.h"
#include "progress.h"
#include "store.h"

#define NOTICE_NOT_SAVED "Not saved"

typedef struct {
  Store store;
  Overview overview;
  int32_t today;
  int selected;
  bool in_month; // the selected habit's month covers the list
  MonthView view;
  int pressed_slot; // the habit and the day on screen when Select went down in the list
  int32_t pressed_day;
} State;

typedef enum {
  PRESS_NOTHING,  // nowhere to go, or refused: then with a notice and a buzz
  PRESS_SELECTED, // another habit
  PRESS_TAPPED,   // another habit too, by a finger: the list stays where it is
  PRESS_LEVEL,    // a level was set, saved or not
  PRESS_FINISHED, // the same, and it filled today's last habit, with the header's dots to show it
  PRESS_OPENED,   // the month
  PRESS_CLOSED,
  PRESS_EDITING, // editing started or stopped
  PRESS_DAY,     // another day, in the same month
  PRESS_MONTH,   // another month, also while editing
  PRESS_LEAVE,   // the app
} PressResult;

typedef struct {
  PressResult result;
  const char *notice; // or NULL
  bool has_buzz;      // BUZZ_NONE stops a running buzz; without this it goes on
  Buzz buzz;
} Press;

// How a level is stored: persist_settle and persist_save.
typedef struct {
  bool (*settle)(const Store *store, int slot);
  bool (*save)(const Store *store, uint16_t slots);
} Saver;

// The list without habits. The caller fills `store`, and then refreshes.
void state_start(State *state, int32_t today);
// After every change to the store or the day. The selection stays on its habit, or moves to the one
// after it when that habit is gone, which also closes its month: then true.
bool state_refresh(State *state);

// Select went down in the list. What it does waits for `state_select` (its release) or
// `state_hold_select`, and by then another button, 04:00 or a settings message can have put another
// habit or day under it: both then do nothing. So they do when the selected habit was scrolled out of
// view (not `in_view`) as it went down: that only selects it again, for the list to go back to it.
Press state_select_down(State *state, bool in_view);
// In the list and while editing it steps the level and saves it; in the month it starts editing.
Press state_select(State *state, const Saver *saver);
// Opens today's month.
Press state_hold_select(State *state);
// -1 for Up, 1 for Down: a habit, a month, or a day while editing.
Press state_up_or_down(State *state, int step);
// The same in the list, from the habit in `row` instead of the selected one.
Press state_step_from(State *state, int row, int step);
// Undoes one thing: editing, then the month, then the app.
Press state_back(State *state);

// Touch in the list: `slot` was under the finger when it came down (-1 for none), on `day`. Both do
// nothing in a month, on another day, or when the habit is gone.
// Steps the level of the selected habit and saves it; selects another one.
Press state_tap(State *state, int slot, int32_t day, const Saver *saver);
// Selects the habit and opens today's month.
Press state_hold(State *state, int slot, int32_t day);
// One month earlier (-1) or later (1), also while editing, which it ends. Editing goes on when there
// is no such month.
Press state_swipe_month(State *state, int step);

// Touch in the month: `day` is a day number, or NO_DAY for none. Both do nothing in the list.
// Puts the cursor on the day, or on the nearest one that can be changed, and never changes a level.
Press state_tap_day(State *state, int32_t day);
// Steps the level of the edited day and saves it, when that is still `day`: the one the cursor was on
// when the finger came down.
Press state_hold_day(State *state, int32_t day, const Saver *saver);

bool state_editing(const State *state);
// The selected habit's slot; -1 without habits.
int state_slot(const State *state);
// The selected habit, when there is one.
const Habit *state_habit(const State *state);
