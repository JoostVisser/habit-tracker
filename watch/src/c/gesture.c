#include "gesture.h"

static bool is_swipe(int along, int beside);
static int size(int distance);

void gesture_down(Touch *touch, int x, int y) {
  *touch = (Touch){.down = true, .still = true, .start_x = x, .start_y = y, .x = x, .y = y};
}

Gesture gesture_move(Touch *touch, int x, int y) {
  if (!touch->down) return (Gesture){.kind = GESTURE_NONE};
  touch->x = x;
  touch->y = y;
  int across = size(x - touch->start_x), up_down = size(y - touch->start_y);
  if (across > TOUCH_SLOP || up_down > TOUCH_SLOP) {
    touch->still = false;
    if (touch->axis == AXIS_NONE && across >= 2 * up_down) touch->axis = AXIS_ACROSS;
    if (touch->axis == AXIS_NONE && up_down >= 2 * across) touch->axis = AXIS_UP_DOWN;
  }
  if (touch->axis != AXIS_UP_DOWN) return (Gesture){.kind = GESTURE_NONE};
  return (Gesture){.kind = GESTURE_DRAG, .distance = y - touch->start_y};
}

Gesture gesture_up(Touch *touch, uint32_t ms) {
  if (!touch->down) return (Gesture){.kind = GESTURE_NONE};
  touch->down = false;
  int across = touch->x - touch->start_x, up_down = touch->y - touch->start_y;
  if (touch->axis == AXIS_UP_DOWN) {
    int swipe = !is_swipe(up_down, across) ? 0 : up_down < 0 ? -1 : 1;
    return (Gesture){.kind = GESTURE_DRAG_END,
                     .distance = up_down,
                     .swipe = swipe,
                     .quick = swipe != 0 && ms <= TAP_MS};
  }
  if (touch->axis == AXIS_ACROSS && is_swipe(across, up_down)) {
    return (Gesture){.kind = across < 0 ? GESTURE_SWIPE_LEFT : GESTURE_SWIPE_RIGHT};
  }
  return (Gesture){.kind = touch->still && ms <= TAP_MS ? GESTURE_TAP : GESTURE_NONE};
}

void gesture_cancel(Touch *touch) {
  touch->down = false;
}

// Where it ends counts too: a finger that starts to the side and then goes down is no swipe right.
static bool is_swipe(int along, int beside) {
  return size(along) >= SWIPE_PX && size(along) >= 2 * size(beside);
}

static int size(int distance) {
  return distance < 0 ? -distance : distance;
}
