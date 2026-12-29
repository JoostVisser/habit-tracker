// What a finger's positions and times make of a touch.
#include "check.h"
#include "gesture.h"

#define X 130
#define Y 138

static void check_tap(void);
static void check_tap_that_moves(void);
static void check_drag(void);
static void check_quick_drag(void);
static void check_side_swipes(void);
static void check_curves(void);
static void check_speed(void);
static void check_direction(void);
static void check_cancelled(void);
static void check_without_touchdown(void);
static Gesture straight(int across, int up_down, uint32_t ms);
static Gesture curve(int turn, int side);
static int speed_of(const int (*moves)[2], int count, uint32_t up_ms);

static Touch s_touch;

int main(void) {
  check_tap();
  check_tap_that_moves();
  check_drag();
  check_quick_drag();
  check_side_swipes();
  check_curves();
  check_speed();
  check_direction();
  check_cancelled();
  check_without_touchdown();
  return checks_done("gesture");
}

static void check_tap(void) {
  CHECK_INT(straight(0, 0, 0).kind, GESTURE_TAP);
  CHECK_INT(straight(0, 0, 300).kind, GESTURE_TAP);
  CHECK_INT(straight(0, 0, 301).kind, GESTURE_NONE);
}

static void check_tap_that_moves(void) {
  static const int SIDES[][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
  for (int i = 0; i < 4; i++) {
    int x = SIDES[i][0], y = SIDES[i][1];
    CHECK_INT(straight(10 * x, 10 * y, 100).kind, GESTURE_TAP);
    CHECK(straight(11 * x, 11 * y, 100).kind != GESTURE_TAP);
    // Also when the finger comes back.
    gesture_down(&s_touch, X, Y);
    gesture_move(&s_touch, X + 11 * x, Y + 11 * y, 0);
    CHECK(!s_touch.still);
    gesture_move(&s_touch, X, Y, 0);
    CHECK(!s_touch.still);
    CHECK(gesture_up(&s_touch, 100).kind != GESTURE_TAP);
  }
  CHECK_INT(straight(10, -10, 100).kind, GESTURE_TAP);
}

static void check_drag(void) {
  gesture_down(&s_touch, X, Y);
  CHECK_INT(gesture_move(&s_touch, X, Y - 10, 0).kind, GESTURE_NONE);
  Gesture drag = gesture_move(&s_touch, X, Y - 11, 0);
  CHECK_INT(drag.kind, GESTURE_DRAG);
  CHECK_INT(drag.distance, -11);
  // It stays one, also back at its start and past it, and whatever it does sideways.
  CHECK_INT(gesture_move(&s_touch, X, Y, 0).distance, 0);
  drag = gesture_move(&s_touch, X + 60, Y + 29, 0);
  CHECK_INT(drag.kind, GESTURE_DRAG);
  CHECK_INT(drag.distance, 29);
  drag = gesture_up(&s_touch, 900);
  CHECK_INT(drag.kind, GESTURE_DRAG_END);
  CHECK_INT(drag.distance, 29);
  CHECK_INT(drag.swipe, 0);

  CHECK_INT(straight(0, -29, 900).swipe, 0);
  CHECK_INT(straight(0, -30, 900).swipe, -1);
  CHECK_INT(straight(0, 30, 900).swipe, 1);
}

static void check_quick_drag(void) {
  CHECK(straight(0, -30, 300).quick);
  CHECK(!straight(0, -30, 301).quick);
  CHECK(!straight(0, -29, 100).quick);
}

static void check_side_swipes(void) {
  CHECK_INT(straight(30, 0, 100).kind, GESTURE_SWIPE_RIGHT);
  CHECK_INT(straight(30, 15, 2000).kind, GESTURE_SWIPE_RIGHT);
  CHECK_INT(straight(29, 0, 100).kind, GESTURE_NONE);
  CHECK_INT(straight(-30, 0, 100).kind, GESTURE_SWIPE_LEFT);
  // It counts where the finger ends.
  gesture_down(&s_touch, X, Y);
  CHECK_INT(gesture_move(&s_touch, X + 60, Y, 0).kind, GESTURE_NONE);
  gesture_move(&s_touch, X + 20, Y, 0);
  CHECK_INT(gesture_up(&s_touch, 100).kind, GESTURE_NONE);
}

// Starts in one direction and ends in another: no swipe either way.
static void check_curves(void) {
  for (int side = -1; side <= 1; side += 2) {
    CHECK_INT(curve(0, side).kind, GESTURE_NONE);
    Gesture drag = curve(1, side);
    CHECK_INT(drag.kind, GESTURE_DRAG_END);
    CHECK_INT(drag.swipe, 0);
    CHECK(!drag.quick);
  }
  // Twice as far one way as the other is still enough at the end.
  for (int side = -1; side <= 1; side += 2) {
    for (int beside = 20; beside <= 21; beside++) {
      gesture_down(&s_touch, X, Y);
      gesture_move(&s_touch, X + 12 * side, Y, 0);
      gesture_move(&s_touch, X + 40 * side, Y + beside, 0);
      GestureKind swipe = side < 0 ? GESTURE_SWIPE_LEFT : GESTURE_SWIPE_RIGHT;
      CHECK_INT(gesture_up(&s_touch, 100).kind, beside == 20 ? swipe : GESTURE_NONE);

      gesture_down(&s_touch, X, Y);
      gesture_move(&s_touch, X, Y + 12 * side, 0);
      gesture_move(&s_touch, X + beside, Y + 40 * side, 0);
      CHECK_INT(gesture_up(&s_touch, 100).swipe, beside == 20 ? side : 0);
    }
  }
}

// In px/s, from the last three positions, no more than 100 ms apart.
static void check_speed(void) {
  // {y, ms}, from where the finger came down.
  CHECK_INT(speed_of((const int[][2]){{-30, 50}}, 1, 50), -600);
  CHECK_INT(speed_of((const int[][2]){{30, 50}}, 1, 60), 600);
  CHECK_INT(speed_of((const int[][2]){{20, 80}, {25, 100}, {30, 120}}, 3, 120), 250);
  CHECK_INT(speed_of((const int[][2]){{21, 80}, {25, 100}, {30, 120}}, 3, 120), 0); // 225
  CHECK_INT(speed_of((const int[][2]){{-60, 10}}, 1, 10), -3600);
  // Only the last two are within 100 ms.
  CHECK_INT(speed_of((const int[][2]){{80, 60}, {100, 120}, {130, 180}}, 3, 180), 500);
  // Only one is.
  CHECK_INT(speed_of((const int[][2]){{80, 101}}, 1, 101), 0);
  // It turned back.
  CHECK_INT(speed_of((const int[][2]){{-60, 60}, {-50, 80}, {-40, 100}}, 3, 100), 500);
  // It lies still before the lift, whether the watch reports that or not.
  CHECK_INT(speed_of((const int[][2]){{20, 20}, {40, 40}, {60, 60}}, 3, 110), 1000);
  CHECK_INT(speed_of((const int[][2]){{20, 20}, {40, 40}, {60, 60}}, 3, 111), 0);
  CHECK_INT(speed_of((const int[][2]){{40, 40}, {60, 60}, {60, 80}, {60, 100}}, 4, 100), 0);
  // All at one moment.
  CHECK_INT(speed_of((const int[][2]){{40, 0}}, 1, 0), 0);
}

static void check_direction(void) {
  CHECK_INT(straight(40, 25, 100).kind, GESTURE_NONE);
  CHECK_INT(straight(25, 40, 100).kind, GESTURE_NONE);
  CHECK_INT(straight(20, 40, 100).kind, GESTURE_DRAG_END);
  // Not clear yet at first, and then it is.
  gesture_down(&s_touch, X, Y);
  CHECK_INT(gesture_move(&s_touch, X + 12, Y + 12, 0).kind, GESTURE_NONE);
  CHECK_INT(gesture_move(&s_touch, X + 12, Y + 24, 0).kind, GESTURE_DRAG);
}

static void check_cancelled(void) {
  gesture_down(&s_touch, X, Y);
  gesture_cancel(&s_touch);
  CHECK_INT(gesture_move(&s_touch, X, Y + 50, 0).kind, GESTURE_NONE);
  CHECK_INT(gesture_up(&s_touch, 100).kind, GESTURE_NONE);
  CHECK_INT(straight(0, 0, 100).kind, GESTURE_TAP);
  // One whose lift never came.
  gesture_down(&s_touch, X, Y);
  gesture_move(&s_touch, X, Y + 50, 0);
  CHECK_INT(straight(0, 0, 100).kind, GESTURE_TAP);
}

static void check_without_touchdown(void) {
  Touch touch = {0};
  CHECK_INT(gesture_move(&touch, X, Y, 0).kind, GESTURE_NONE);
  CHECK_INT(gesture_up(&touch, 0).kind, GESTURE_NONE);
  // After a lift too.
  straight(0, 50, 100);
  CHECK_INT(gesture_move(&s_touch, X, Y, 0).kind, GESTURE_NONE);
  CHECK_INT(gesture_up(&s_touch, 100).kind, GESTURE_NONE);
}

// A touch with one move, that ends after `ms`.
static Gesture straight(int across, int up_down, uint32_t ms) {
  gesture_down(&s_touch, X, Y);
  gesture_move(&s_touch, X + across, Y + up_down, ms);
  return gesture_up(&s_touch, ms);
}

// It starts across and bends down, or with `turn` the other way round; `side` -1 mirrors its start.
static Gesture curve(int turn, int side) {
  static const int POINTS[][2] = {{12, 2}, {20, 50}, {35, 150}};
  gesture_down(&s_touch, X, Y);
  for (int i = 0; i < 3; i++) {
    int first = side * POINTS[i][0], second = POINTS[i][1];
    gesture_move(&s_touch, X + (turn ? second : first), Y + (turn ? first : second), 0);
  }
  return gesture_up(&s_touch, 200);
}

static int speed_of(const int (*moves)[2], int count, uint32_t up_ms) {
  gesture_down(&s_touch, X, Y);
  for (int i = 0; i < count; i++) gesture_move(&s_touch, X, Y + moves[i][0], (uint32_t)moves[i][1]);
  return gesture_up(&s_touch, up_ms).speed;
}
