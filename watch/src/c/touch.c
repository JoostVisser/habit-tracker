#include "touch.h"

#include "gesture.h"
#include "layout.h"
#include "moment.h"
#include "month_layout.h"
#include "motion.h"

#define NO_SLOT (-1)

static State *s_state;
static const Saver *s_saver;
static const TouchActions *s_actions;

static Touch s_touch;
static Stopwatch s_since_touch;
static AppTimer *s_hold_timer; // while the finger is down, for HOLD_OPEN_MS at most
static int s_touched_slot;     // the habit under the finger when it came down, or NO_SLOT
static int32_t s_touched_day;  // the day it was then
static int32_t s_month_day;    // in the month: the day nearest to the finger when it came down, or NO_DAY
static int32_t s_edited_day;   // and the one under the cursor then, or NO_DAY
static bool s_touched_notice;  // it came down on a notice
static bool s_covered;         // by a notification: the touches are its own
// In the list, and its release or hold can still act; also in the month, where it only blocks touches.
static bool s_select_is_down;

static void on_down(int x, int y, bool notice);
static void find_touched(int x, int y, bool notice);
static void find_touched_day(int x, int y);
static void on_held(void *data);
static void on_move(int x, int y);
static void on_up(void);
static Press tap_list(void);
static void swipe_month(int step, Stopwatch pressed);
static void stop_hold_timer(void);

void touch_start(State *state, const Saver *saver, const TouchActions *actions) {
  s_state = state;
  s_saver = saver;
  s_actions = actions;
}

void touch_event(const TouchEvent *event, bool notice) {
  switch (event->type) {
    case TouchEvent_Touchdown:
      on_down(event->x, event->y, notice);
      break;
    case TouchEvent_PositionUpdate:
      on_move(event->x, event->y);
      break;
    case TouchEvent_Liftoff:
      on_up();
      break;
  }
}

// A touch that ends the celebration does nothing else. One under a held Select does nothing at all, or
// that one press could step the level twice. One that stops a roll can only drag the list on, or go back.
static void on_down(int x, int y, bool notice) {
  if (motion_rolls()) {
    motion_catch_roll();
  } else {
    touch_cancel(); // one whose lift never came
  }
  if (s_covered || s_select_is_down) return;
  if (motion_end_celebration()) return;
  gesture_down(&s_touch, x, y);
  s_since_touch = moment_now();
  find_touched(x, y, notice);
  s_hold_timer = app_timer_register(HOLD_OPEN_MS, on_held, NULL);
}

// No habit or day while the rows or the months move: the finger was meant for another place.
static void find_touched(int x, int y, bool notice) {
  static Frame frame;
  s_touched_slot = NO_SLOT;
  s_touched_day = s_state->today;
  s_month_day = s_edited_day = NO_DAY;
  if (!motion_stands_still()) return;
  if (s_state->in_month) {
    find_touched_day(x, y);
    return;
  }
  layout_frame(&frame, motion_list(), motion_list(), PROGRESS_ONE, s_state->store.header,
               s_state->overview.today_column);
  int row = layout_touched_row(motion_list(), &frame, x, y);
  if (row != NO_ROW) s_touched_slot = s_state->overview.habits[row].id;
  s_touched_notice = notice && y >= layout_notice_top(&frame);
}

// The cursor's day counts from anywhere inside the circle.
static void find_touched_day(int x, int y) {
  int left = x, right = x + 1;
  if (!clip_to_edge(y, &left, &right)) return;
  s_edited_day = s_state->view.edited;
  int day = month_day_at(motion_month(), x, y);
  if (day != NO_DAY) s_month_day = s_state->view.first + day;
}

// Runs for every touch, also one that moves: the stopwatch needs a reading in the first second.
static void on_held(void *data) {
  s_hold_timer = NULL;
  moment_since(&s_since_touch);
  if (!s_touch.still) return;
  Stopwatch pressed = moment_now();
  Press press = s_state->in_month ? state_hold_day(s_state, s_edited_day, s_saver)
                                 : state_hold(s_state, s_touched_slot, s_touched_day);
  // After either, the finger's way off the screen is no swipe.
  if (press.result == PRESS_OPENED || s_edited_day != NO_DAY) touch_cancel();
  s_actions->carry_out(press, 0, pressed);
}

// In the month a swipe shows only once the finger is off.
static void on_move(int x, int y) {
  Gesture gesture = gesture_move(&s_touch, x, y, moment_since(&s_since_touch));
  if (gesture.kind == GESTURE_DRAG && !s_state->in_month) motion_drag(gesture.distance);
}

static void on_up(void) {
  Stopwatch pressed = moment_now();
  Gesture gesture = gesture_up(&s_touch, moment_since(&s_since_touch));
  stop_hold_timer();
  int selected = s_state->selected;
  Press press;
  if (motion_drags() && gesture.kind != GESTURE_SWIPE_RIGHT) {
    motion_let_go(&gesture, pressed);
    return;
  }
  switch (gesture.kind) {
    case GESTURE_TAP:
      press = s_state->in_month ? state_tap_day(s_state, s_month_day) : tap_list();
      s_actions->carry_out(press, s_state->selected - selected, pressed);
      break;
    case GESTURE_SWIPE_RIGHT:
      touch_cancel(); // a roll that it caught
      s_actions->carry_out(state_back(s_state), 0, pressed);
      break;
    case GESTURE_DRAG_END:
      // The months follow the finger: up brings the later one.
      if (gesture.swipe != 0) swipe_month(-gesture.swipe, pressed);
      break;
    default:
      break;
  }
}

// On a notice the selected habit is hidden, when it stands that low: no level changes unseen.
static Press tap_list(void) {
  if (s_touched_notice && s_touched_slot == state_slot(s_state)) {
    return (Press){.result = PRESS_NOTHING};
  }
  return state_tap(s_state, s_touched_slot, s_touched_day, s_saver);
}

static void swipe_month(int step, Stopwatch pressed) {
  bool was_editing = state_editing(s_state);
  s_actions->carry_out(state_swipe_month(s_state, step), step, pressed);
  if (was_editing && !state_editing(s_state)) s_actions->set_buttons();
}

// A notification keeps the lift to itself: without this, its touch would become a long press. It can
// keep Select's release too. A list that a finger drags, or that rolls on, goes back to its selected habit.
void touch_on_will_focus(bool in_focus) {
  if (in_focus) return; // it still slides away
  s_covered = true;
  bool was_dragging = motion_drags() || motion_rolls();
  touch_cancel();
  if (was_dragging) motion_rest();
  s_select_is_down = false;
}

// Only now, so that the second of two taps that dismiss a notification can't check in a habit.
void touch_on_did_focus(bool in_focus) {
  if (in_focus) s_covered = false;
}

void touch_set_select_down(bool down) {
  s_select_is_down = down;
}

void touch_cancel(void) {
  gesture_cancel(&s_touch);
  stop_hold_timer();
  motion_end_scroll();
}

static void stop_hold_timer(void) {
  if (s_hold_timer) app_timer_cancel(s_hold_timer);
  s_hold_timer = NULL;
}
