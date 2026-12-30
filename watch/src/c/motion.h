// What the screen shows of the list and the month: at rest, in a tween, or where a finger or a roll has the
// list. It reads the state, and never changes it.
#pragma once
#include <pebble.h>

#include "gesture.h"
#include "layout.h"
#include "metrics.h"
#include "month.h"
#include "state.h"
#include "stopwatch.h"

// `state` and `layer` must stay. Before every other call here.
void motion_start(Layer *layer, const State *state);
// The next motion_rest() uses them.
void motion_set_metrics(const Metrics *metrics);
// The update proc of the layer.
void motion_draw(GContext *ctx, const char *notice);

// Shows the state as it is, the list at the place of its selected habit. With no motion running.
void motion_rest(void);
// Jumps to the end of what runs: the next motion starts from there.
void motion_end(void);
// Shows what a press did, after motion_end(). `step`: below 0 when it goes up or to an earlier month,
// above 0 for the other way, else 0. `pressed`: when.
void motion_show(PressResult result, int step, Stopwatch pressed);
// Any button ends it on the press: also one with nowhere to go, and Select before its release. So does a
// touch. True when there was one.
bool motion_end_celebration(void);
// Ends a drag or a roll, at the nearest place to rest. True when there was one.
bool motion_end_scroll(void);

// No row, day or month moves.
bool motion_stands_still(void);
bool motion_rolls(void);
bool motion_drags(void);
// The list at rest, or where the motion ends.
const Layout *motion_list(void);
// Where the last drag or roll was last seen, also once it has ended.
Layout motion_last_seen(void);
const Month *motion_month(void);

// The finger is on a rolling list: it stays where it was last drawn.
void motion_catch_roll(void);
// `distance` px from where the finger came down. A list that shows whole stays.
void motion_drag(int distance);
void motion_let_go(const Gesture *gesture, Stopwatch pressed);
