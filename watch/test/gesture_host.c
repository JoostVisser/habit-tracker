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
static void check_direction(void);
static void check_cancelled(void);
static void check_without_touchdown(void);
static Gesture straight(int across, int up_down, uint32_t ms);
static Gesture curve(int turn, int side);

static Touch s_touch;

int main(void) {
  check_tap();
  check_tap_that_moves();
  check_drag();
  check_quick_drag();
  check_side_swipes();
  check_curves();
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
    gesture_move(&s_touch, X + 11 * x, Y + 11 * y);
    CHECK(!s_touch.still);
    gesture_move(&s_touch, X, Y);
    CHECK(!s_touch.still);
    CHECK(gesture_up(&s_touch, 100).kind != GESTURE_TAP);
  }
  CHECK_INT(straight(10, -10, 100).kind, GESTURE_TAP);
}

static void check_drag(void) {
  gesture_down(&s_touch, X, Y);
  CHECK_INT(gesture_move(&s_touch, X, Y - 10).kind, GESTURE_NONE);
  Gesture drag = gesture_move(&s_touch, X, Y - 11);
  CHECK_INT(drag.kind, GESTURE_DRAG);
  CHECK_INT(drag.distance, -11);
  // It stays one, also back at its start and past it, and whatever it does sideways.
  CHECK_INT(gesture_move(&s_touch, X, Y).distance, 0);
  drag = gesture_move(&s_touch, X + 60, Y + 29);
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
  CHECK_INT(gesture_move(&s_touch, X + 60, Y).kind, GESTURE_NONE);
  gesture_move(&s_touch, X + 20, Y);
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
      gesture_move(&s_touch, X + 12 * side, Y);
      gesture_move(&s_touch, X + 40 * side, Y + beside);
      GestureKind swipe = side < 0 ? GESTURE_SWIPE_LEFT : GESTURE_SWIPE_RIGHT;
      CHECK_INT(gesture_up(&s_touch, 100).kind, beside == 20 ? swipe : GESTURE_NONE);

      gesture_down(&s_touch, X, Y);
      gesture_move(&s_touch, X, Y + 12 * side);
      gesture_move(&s_touch, X + beside, Y + 40 * side);
      CHECK_INT(gesture_up(&s_touch, 100).swipe, beside == 20 ? side : 0);
    }
  }
}

static void check_direction(void) {
  CHECK_INT(straight(40, 25, 100).kind, GESTURE_NONE);
  CHECK_INT(straight(25, 40, 100).kind, GESTURE_NONE);
  CHECK_INT(straight(20, 40, 100).kind, GESTURE_DRAG_END);
  // Not clear yet at first, and then it is.
  gesture_down(&s_touch, X, Y);
  CHECK_INT(gesture_move(&s_touch, X + 12, Y + 12).kind, GESTURE_NONE);
  CHECK_INT(gesture_move(&s_touch, X + 12, Y + 24).kind, GESTURE_DRAG);
}

static void check_cancelled(void) {
  gesture_down(&s_touch, X, Y);
  gesture_cancel(&s_touch);
  CHECK_INT(gesture_move(&s_touch, X, Y + 50).kind, GESTURE_NONE);
  CHECK_INT(gesture_up(&s_touch, 100).kind, GESTURE_NONE);
  CHECK_INT(straight(0, 0, 100).kind, GESTURE_TAP);
  // One whose lift never came.
  gesture_down(&s_touch, X, Y);
  gesture_move(&s_touch, X, Y + 50);
  CHECK_INT(straight(0, 0, 100).kind, GESTURE_TAP);
}

static void check_without_touchdown(void) {
  Touch touch = {0};
  CHECK_INT(gesture_move(&touch, X, Y).kind, GESTURE_NONE);
  CHECK_INT(gesture_up(&touch, 0).kind, GESTURE_NONE);
  // After a lift too.
  straight(0, 50, 100);
  CHECK_INT(gesture_move(&s_touch, X, Y).kind, GESTURE_NONE);
  CHECK_INT(gesture_up(&s_touch, 100).kind, GESTURE_NONE);
}

// A touch with one move, that ends after `ms`.
static Gesture straight(int across, int up_down, uint32_t ms) {
  gesture_down(&s_touch, X, Y);
  gesture_move(&s_touch, X + across, Y + up_down);
  return gesture_up(&s_touch, ms);
}

// It starts across and bends down, or with `turn` the other way round; `side` -1 mirrors its start.
static Gesture curve(int turn, int side) {
  static const int POINTS[][2] = {{12, 2}, {20, 50}, {35, 150}};
  gesture_down(&s_touch, X, Y);
  for (int i = 0; i < 3; i++) {
    int first = side * POINTS[i][0], second = POINTS[i][1];
    gesture_move(&s_touch, X + (turn ? second : first), Y + (turn ? first : second));
  }
  return gesture_up(&s_touch, 200);
}
