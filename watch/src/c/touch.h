// The finger on the screen: which press a touch is, and when it ends without one.
#pragma once
#include <pebble.h>

#include "state.h"
#include "stopwatch.h"

#define HOLD_OPEN_MS 500 // Select or a finger held, before the month opens or a finger changes a day

// What the window does with a touch: main.c's.
typedef struct {
  void (*carry_out)(Press press, int step, Stopwatch pressed);
  void (*set_buttons)(void);
} TouchActions;

// All three must stay.
void touch_start(State *state, const Saver *saver, const TouchActions *actions);
// `notice`: one is on the screen.
void touch_event(const TouchEvent *event, bool notice);
// What is left of the touch does nothing. A dragged or rolling list goes to the nearest place to rest.
void touch_cancel(void);
// While it is, a touch does nothing.
void touch_set_select_down(bool down);
void touch_on_will_focus(bool in_focus);
void touch_on_did_focus(bool in_focus);
