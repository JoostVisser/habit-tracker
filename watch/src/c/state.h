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
  // Storage holds the habits the screen shows. A press sets it here; whoever else saves sets it too,
  // as main.c does after a settings message.
  bool stored;
  int selected;
  bool in_month; // the selected habit's month covers the list
  MonthView view;
  int pressed_slot; // the habit and the day on screen when Select went down in the list
  int32_t pressed_day;
} State;

typedef enum {
  PRESS_NOTHING,  // nowhere to go, or refused: then with a notice and a buzz
  PRESS_SELECTED, // another habit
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

// The list without habits. The caller fills `store` and `stored`, and then refreshes.
void state_start(State *state, int32_t today);
// After every change to the store or the day. The selection stays on its habit, or moves to the one
// after it when that habit is gone, which also closes its month: then true.
bool state_refresh(State *state);

// Select went down in the list. What it does waits for `state_select` (its release) or
// `state_hold_select`, and by then another button, 04:00 or a settings message can have put another
// habit or day under it: both then do nothing.
void state_select_down(State *state);
// In the list and while editing it steps the level and saves it; in the month it starts editing.
Press state_select(State *state, const Saver *saver);
// Opens today's month.
Press state_hold_select(State *state);
// -1 for Up, 1 for Down: a habit, a month, or a day while editing.
Press state_up_or_down(State *state, int step);
// Undoes one thing: editing, then the month, then the app.
Press state_back(State *state);

bool state_editing(const State *state);
// The selected habit's slot; -1 without habits.
int state_slot(const State *state);
// The selected habit, when there is one.
const Habit *state_habit(const State *state);
