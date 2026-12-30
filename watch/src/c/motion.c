#include "motion.h"

#include "draw.h"
#include "hzlog.h"
#include "moment.h"
#include "month_layout.h"
#include "overview.h"
#include "persist_store.h"

#ifndef TWEEN_MS // a build can slow the tween down to look at its frames
#define TWEEN_MS 250
#endif
#define OPEN_MS (TWEEN_MS * 32 / 25) // from a row to its month, and back
#define SETTLE_MS (TWEEN_MS / 2) // from where a drag ended to whole rows
#define CELEBRATE_MS (TWEEN_MS * 114 / 25) // the header's dots hopping, on a finished day
#define FRAME_MS 33

static Layer *s_layer;
static const State *s_state;
static const Metrics *s_metrics;

static Layout s_from; // equal to s_to unless a tween runs
static Layout s_to;

static Month s_month;
static Month s_month_from; // the one that slides away for it
static bool s_earlier;     // it slides to an earlier month

typedef enum {
  STILL,
  MOVING,
  LEVEL_CHANGE,
  OPENING,
  CLOSING,
  MONTH_CHANGE,
  CELEBRATING,
  DRAGGING, // the list is where the finger has it: no timer, a frame for each move
  SETTLING, // after that, to whole rows
  ROLLING,  // or after a flick: it goes on, and slows down to whole rows
} Motion;
static Motion s_motion;
static Stopwatch s_since_press; // of the running tween's button
static AppTimer *s_frame_timer;

static Layout s_drag_start; // the list when the drag began
static int s_drag_top;      // where the first row was then; also not at rest, when it caught a roll
static ListDrag s_drag;     // where the finger, or the list by itself after it, has it
static int s_let_go_top;    // the first row's top where it was let go
static int32_t s_roll_ms;

static void begin_tween(Motion motion, TweenKind kind, Stopwatch pressed);
static void end_tween(bool cut);
static void stop_frames(void);
static int32_t motion_ms(void);
static void draw_view(GContext *ctx, int32_t elapsed, int32_t duration, const char *notice);
static void scrolled_frame(Frame *frame);
static void next_frame(void *data);
static void show_levels(void);
static void show_month(void);
static Layout rest_layout(int row);
static int settled_top(const Gesture *gesture);

void motion_start(Layer *layer, const State *state) {
  s_layer = layer;
  s_state = state;
}

void motion_set_metrics(const Metrics *metrics) {
  s_metrics = metrics;
  draw_set_metrics(metrics);
}

void motion_draw(GContext *ctx, const char *notice) {
  uint32_t start = moment_since(&s_since_press);
  bool moves = s_motion != STILL && s_motion != LEVEL_CHANGE;
  int32_t duration = motion_ms();
  int32_t elapsed = moves ? (int32_t)start : duration;
  draw_view(ctx, elapsed, duration, notice);
  uint32_t drawn = moment_since(&s_since_press) - start;

  if (s_motion == STILL || s_motion == DRAGGING) return;
  hz_frame(start, drawn);
  if (elapsed >= duration) {
    end_tween(false);
  } else if (!s_frame_timer) {
    // Counted from this frame's start; a slow frame is followed at once.
    s_frame_timer = app_timer_register(drawn + 1 < FRAME_MS ? FRAME_MS - drawn : 1, next_frame, NULL);
  }
}

static int32_t motion_ms(void) {
  if (s_motion == CELEBRATING) return CELEBRATE_MS;
  if (s_motion == SETTLING) return SETTLE_MS;
  if (s_motion == ROLLING) return s_roll_ms;
  return s_motion == OPENING || s_motion == CLOSING ? OPEN_MS : TWEEN_MS;
}

static void draw_view(GContext *ctx, int32_t elapsed, int32_t duration, const char *notice) {
  static Frame frame;
  int32_t progress = ease_in_out(elapsed, duration);
  if (progress < PROGRESS_ONE && (s_motion == OPENING || s_motion == CLOSING)) {
    layout_frame(&frame, &s_to, &s_to, PROGRESS_ONE, s_state->store.header,
                 s_state->overview.today_column);
    layout_specks(&frame, &s_state->overview);
    int32_t opened = s_motion == OPENING ? progress : PROGRESS_ONE - progress;
    draw_opening(ctx, &frame, s_state->selected, &s_month, opened, notice);
  } else if (s_state->in_month) {
    draw_month(ctx, s_state->selected, &s_month_from, &s_month, s_earlier, progress, notice);
  } else {
    bool goes_on = s_motion == SETTLING || s_motion == ROLLING;
    if (s_motion == ROLLING) progress = ease_out(elapsed, duration);
    if (goes_on) {
      s_drag = layout_list_at(&s_drag_start, lerp(s_let_go_top, s_to.first_top, progress));
    }
    if (goes_on || s_motion == DRAGGING) {
      scrolled_frame(&frame);
    } else {
      layout_frame(&frame, &s_from, &s_to, progress, s_state->store.header,
                   s_state->overview.today_column);
    }
    layout_specks(&frame, &s_state->overview);
    if (s_motion == CELEBRATING) layout_celebrate(&frame, elapsed, duration);
    draw_frame(ctx, &frame, notice);
  }
}

static void scrolled_frame(Frame *frame) {
  Layout from = layout_scrolled(&s_drag_start, s_drag.from);
  Layout to = layout_scrolled(&s_drag_start, s_drag.to);
  layout_frame(frame, &from, &to, s_drag.progress, s_state->store.header, s_state->overview.today_column);
}

static void next_frame(void *data) {
  s_frame_timer = NULL;
  layer_mark_dirty(s_layer);
}

void motion_rest(void) {
  s_to = rest_layout(s_state->selected);
  s_from = s_to;
  show_levels();
}

// The list stays where it is.
static void show_levels(void) {
  draw_set_overview(&s_state->overview);
  layer_mark_dirty(s_layer);
  if (s_state->in_month) show_month();
}

static void show_month(void) {
  month_build(&s_month, state_habit(s_state), &s_state->view, s_state->today,
              s_state->store.week_start, state_slot(s_state), persist_read_archive);
  layer_mark_dirty(s_layer);
}

static Layout rest_layout(int row) {
  return layout_at_rest(s_state->overview.count, row, s_state->store.header, s_metrics);
}

void motion_end(void) {
  end_tween(true);
}

// The next tween starts from where this one would have ended.
static void end_tween(bool cut) {
  if (s_motion == STILL) return;
  if (s_motion == DRAGGING || s_motion == ROLLING) s_to = layout_scrolled(&s_drag_start, s_drag.nearest);
  s_motion = STILL;
  stop_frames();
  s_from = s_to;
  hz_tween_end(cut);
}

static void stop_frames(void) {
  if (s_frame_timer) app_timer_cancel(s_frame_timer);
  s_frame_timer = NULL;
}

void motion_show(PressResult result, int step, Stopwatch pressed) {
  switch (result) {
    case PRESS_NOTHING:
    case PRESS_LEAVE:
      break;
    case PRESS_SELECTED:
      s_to = rest_layout(s_state->selected);
      begin_tween(MOVING, step > 0 ? TWEEN_DOWN : TWEEN_UP, pressed);
      break;
    case PRESS_TAPPED:
      s_to = layout_tapped(&s_to, s_state->selected);
      begin_tween(MOVING, step > 0 ? TWEEN_DOWN : TWEEN_UP, pressed);
      break;
    case PRESS_LEVEL:
      show_levels();
      begin_tween(LEVEL_CHANGE, TWEEN_SELECT, pressed);
      break;
    case PRESS_FINISHED:
      show_levels();
      begin_tween(CELEBRATING, TWEEN_HOP, pressed);
      break;
    case PRESS_OPENED:
      motion_rest(); // a finger can open the month of another row
      begin_tween(OPENING, TWEEN_OPEN, pressed);
      break;
    case PRESS_CLOSED:
      show_month();
      begin_tween(CLOSING, TWEEN_CLOSE, pressed);
      break;
    case PRESS_EDITING:
    case PRESS_DAY:
      show_month();
      break;
    case PRESS_MONTH:
      s_month_from = s_month;
      s_earlier = step < 0;
      show_month();
      begin_tween(MONTH_CHANGE, TWEEN_MONTH, pressed);
      break;
  }
}

static void begin_tween(Motion motion, TweenKind kind, Stopwatch pressed) {
  s_motion = motion;
  s_since_press = pressed;
  hz_tween_begin(kind);
  layer_mark_dirty(s_layer);
}

bool motion_end_celebration(void) {
  if (s_motion != CELEBRATING) return false;
  motion_end();
  layer_mark_dirty(s_layer);
  return true;
}

bool motion_end_scroll(void) {
  if (s_motion != DRAGGING && s_motion != ROLLING) return false;
  motion_end();
  layer_mark_dirty(s_layer);
  return true;
}

bool motion_stands_still(void) {
  return s_motion == STILL || s_motion == LEVEL_CHANGE;
}

bool motion_rolls(void) {
  return s_motion == ROLLING;
}

bool motion_drags(void) {
  return s_motion == DRAGGING;
}

const Layout *motion_list(void) {
  return &s_to;
}

Layout motion_last_seen(void) {
  return layout_scrolled(&s_drag_start, s_drag.top);
}

const Month *motion_month(void) {
  return &s_month;
}

void motion_catch_roll(void) {
  stop_frames();
  s_motion = DRAGGING;
  s_drag_top = s_drag.top;
}

// Only the list moves: the selection stays, also out of view.
void motion_drag(int distance) {
  if (s_motion != DRAGGING) {
    if (layout_shows_all(&s_to)) return;
    motion_end();
    s_drag_start = s_to;
    s_drag_top = s_to.first_top;
    s_motion = DRAGGING;
  }
  s_drag = layout_drag(&s_drag_start, s_drag_top, distance);
  layer_mark_dirty(s_layer);
}

void motion_let_go(const Gesture *gesture, Stopwatch pressed) {
  int top = gesture->speed != 0 ? layout_roll_to(&s_drag_start, s_drag.top, gesture->speed)
                                : settled_top(gesture);
  if (top == s_drag.top) {
    end_tween(false);
    return;
  }
  s_let_go_top = s_drag.top;
  s_to = layout_scrolled(&s_drag_start, top);
  s_roll_ms = gesture->speed != 0 ? layout_roll_ms(top - s_drag.top, gesture->speed) : 0;
  s_motion = gesture->speed != 0 ? ROLLING : SETTLING;
  s_since_press = pressed;
  layer_mark_dirty(s_layer);
}

// At the nearest place to rest, or at the next one when a quick drag hasn't got halfway to it.
static int settled_top(const Gesture *gesture) {
  if (gesture->quick && gesture->swipe < 0 && s_drag.nearest >= s_drag_top) return s_drag.to;
  if (gesture->quick && gesture->swipe > 0 && s_drag.nearest <= s_drag_top) return s_drag.from;
  return s_drag.nearest;
}
