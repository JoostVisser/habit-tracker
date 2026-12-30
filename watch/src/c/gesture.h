// What a finger on the screen means: a tap, a drag up or down, or a swipe to the side. Pure: it gets
// the positions and the time since the finger came down. Where it is and what it does is touch.c's.
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define TOUCH_SLOP 10 // px off its start, in x or y, that still count as lying still
#define TAP_MS 300    // the longest tap, and the longest quick drag
#define FLICK_SPEED 250      // px/s at the lift: a slower drag is no flick. Both as in the firmware
#define FLICK_SPEED_MAX 3600 // a faster one counts as this
#define SWIPE_PX 30   // the shortest swipe, which ends at least twice as far along as beside its axis

typedef enum {
  GESTURE_NONE,     // nothing, or nothing yet
  GESTURE_TAP,
  GESTURE_DRAG,     // up or down, with the finger still on the screen
  GESTURE_DRAG_END, // and off it
  GESTURE_SWIPE_LEFT,
  GESTURE_SWIPE_RIGHT,
} GestureKind;

typedef struct {
  GestureKind kind;
  int distance; // of a drag, from where the finger came down: below 0 is up
  int swipe;    // of a drag that ended: -1 up, 1 down, 0 when it is no swipe
  bool quick;   // such a swipe within TAP_MS
  int speed;    // of a drag that ended with a flick: px/s, below 0 is up; else 0
} Gesture;

typedef enum { AXIS_NONE, AXIS_ACROSS, AXIS_UP_DOWN } Axis;

#define TOUCH_SAMPLES 3

typedef struct {
  bool down;  // a finger is on the screen, and its touch isn't cancelled
  bool still; // it was never more than TOUCH_SLOP off
  Axis axis;  // the direction, once that is clear; then it stays
  int start_x, start_y;
  int x, y; // the last position
  int sample_y[TOUCH_SAMPLES]; // the last positions, the last one first
  uint32_t sample_ms[TOUCH_SAMPLES];
  int samples;
} Touch;

// A new touch, whatever became of the one before.
void gesture_down(Touch *touch, int x, int y);
// Without a touch, and after a cancelled one, these two give GESTURE_NONE. `ms`: since the finger came down.
Gesture gesture_move(Touch *touch, int x, int y, uint32_t ms);
// It lifts from the last position: the firmware's own can be (0, 0).
Gesture gesture_up(Touch *touch, uint32_t ms);
// The rest of this touch does nothing.
void gesture_cancel(Touch *touch);
