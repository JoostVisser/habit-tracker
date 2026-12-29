#include "gesture.h"

#define SAMPLES_MS 100 // from the first to the last position that count for the speed, as in the firmware
#define STILL_MS 50    // without a movement before the lift: it had stopped

static void add_sample(Touch *touch, uint32_t ms);
static int flick_speed(const Touch *touch, uint32_t ms);
static bool is_swipe(int along, int beside);
static int size(int distance);

void gesture_down(Touch *touch, int x, int y) {
  *touch = (Touch){.down = true, .still = true, .start_x = x, .start_y = y, .x = x, .y = y};
  add_sample(touch, 0);
}

Gesture gesture_move(Touch *touch, int x, int y, uint32_t ms) {
  if (!touch->down) return (Gesture){.kind = GESTURE_NONE};
  touch->x = x;
  touch->y = y;
  add_sample(touch, ms);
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
                     .quick = swipe != 0 && ms <= TAP_MS,
                     .speed = flick_speed(touch, ms)};
  }
  if (touch->axis == AXIS_ACROSS && is_swipe(across, up_down)) {
    return (Gesture){.kind = across < 0 ? GESTURE_SWIPE_LEFT : GESTURE_SWIPE_RIGHT};
  }
  return (Gesture){.kind = touch->still && ms <= TAP_MS ? GESTURE_TAP : GESTURE_NONE};
}

void gesture_cancel(Touch *touch) {
  touch->down = false;
}

static void add_sample(Touch *touch, uint32_t ms) {
  for (int i = TOUCH_SAMPLES - 1; i > 0; i--) {
    touch->sample_y[i] = touch->sample_y[i - 1];
    touch->sample_ms[i] = touch->sample_ms[i - 1];
  }
  touch->sample_y[0] = touch->y;
  touch->sample_ms[0] = ms;
  if (touch->samples < TOUCH_SAMPLES) touch->samples++;
}

static int flick_speed(const Touch *touch, uint32_t ms) {
  uint32_t last_ms = touch->sample_ms[0];
  if (ms - last_ms > STILL_MS) return 0;
  int first = touch->samples - 1;
  while (last_ms - touch->sample_ms[first] > SAMPLES_MS) first--;
  int passed = (int)(last_ms - touch->sample_ms[first]);
  if (passed == 0) return 0;
  int speed = (touch->sample_y[0] - touch->sample_y[first]) * 1000 / passed;
  if (size(speed) < FLICK_SPEED) return 0;
  if (size(speed) > FLICK_SPEED_MAX) return speed < 0 ? -FLICK_SPEED_MAX : FLICK_SPEED_MAX;
  return speed;
}

// Where it ends counts too: a finger that starts to the side and then goes down is no swipe right.
static bool is_swipe(int along, int beside) {
  return size(along) >= SWIPE_PX && size(along) >= 2 * size(beside);
}

static int size(int distance) {
  return distance < 0 ? -distance : distance;
}
