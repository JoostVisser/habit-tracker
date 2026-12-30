// The app: one window with the list and a habit's month, its buttons, and the wiring between the
// store, the screen, the settings message and the clock.
#include <pebble.h>

#include "backup.h"
#include "backup_message.h"
#include "draw.h"
#include "gesture.h"
#include "hzlog.h"
#include "layout.h"
#include "metrics.h"
#include "month_layout.h"
#include "overview.h"
#include "persist_store.h"
#include "progress.h"
#include "settings.h"
#include "settings_message.h"
#include "state.h"
#include "stopwatch.h"
#include "storage_error.h"
#ifdef HABITZ_DEMO_DAYS // a demo build (wscript)
#include "../../demo/demo.h"
_Static_assert(HABITZ_DEMO_DAYS >= 60 && HABITZ_DEMO_DAYS <= 1500, "60 to 1500 demo days");
#endif

#ifndef TWEEN_MS // a build can slow the tween down to look at its frames
#define TWEEN_MS 250
#endif
#define OPEN_MS (TWEEN_MS * 32 / 25) // from a row to its month, and back
#define SETTLE_MS (TWEEN_MS / 2) // from where a drag ended to whole rows
#define CELEBRATE_MS (TWEEN_MS * 114 / 25) // the header's dots hopping, on a finished day
#define FRAME_MS 33
#define HOLD_OPEN_MS 500 // Select or a finger held, before the month opens
// Between the steps of a held Up or Down; the firmware waits 400 ms before the first one.
#define HOLD_ROW_MS 150
#define HOLD_DAY_MS 100 // while editing
#define HOLD_MONTH_MS 300
#define NOTICE_MS 3000
// Without a message from the phone during a restore. Longer than it can still be trying: 33 s after one
// that came (backup-link.js).
#define QUIET_MS 35000
// The buzz after Select. All three were felt on a real Round 2.
#define BUZZ_HALF_MS 60
#define BUZZ_FULL_MS 180
#define BUZZ_NOT_SAVED_MS 100 // each of three buzzes, and the pauses between them
#define BUZZ_HELD_MS 40 // not felt on a watch yet
#define INBOX_BYTES 1024 // the largest settings message is 866 B (docs/architecture.md)
#define OUTBOX_BYTES 636 // the largest answer to a backup message is 634 B; always available

#define NO_SLOT (-1)

static const Saver SAVER = {.settle = persist_settle, .save = persist_save};

static Window *s_window;
static Layer *s_screen;

static const Metrics *s_watch_metrics; // of the watch's own text size, at the start
static const Metrics *s_metrics;
static State s_state;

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

static Layout s_drag_start; // the list when the drag began
static int s_drag_top;      // where the first row was then; also not at rest, when it caught a roll
static ListDrag s_drag;     // where the finger, or the list by itself after it, has it
static int s_let_go_top;    // the first row's top where it was let go
static int32_t s_roll_ms;

static const char *s_notice; // or NULL
static AppTimer *s_notice_timer;
static AppTimer *s_quiet_timer; // only during a restore

static const Metrics *watch_metrics(void);
static void init(void);
static void deinit(void);
static void update_glance(void);
static void add_slices(AppGlanceReloadSession *session, size_t limit, void *context);
static void add_slice(AppGlanceReloadSession *session, const char *text, time_t expires);
static bool load_store(void);
static void show_unreadable(void);
static int32_t local_habit_day(void);

static void configure_buttons(void *context);
static void on_select_down(ClickRecognizerRef recognizer, void *context);
static void on_select_down_in_month(ClickRecognizerRef recognizer, void *context);
static void on_select_up(ClickRecognizerRef recognizer, void *context);
static void on_select(ClickRecognizerRef recognizer, void *context);
static void on_select_held(ClickRecognizerRef recognizer, void *context);
static void on_up_or_down(ClickRecognizerRef recognizer, void *context);
static void on_back(ClickRecognizerRef recognizer, void *context);
static void stop_celebrating(void);

static void on_touch(const TouchEvent *event, void *context);
static void on_touch_down(int x, int y);
static void catch_roll(void);
static void find_touched(int x, int y);
static void find_touched_day(int x, int y);
static void on_touch_held(void *data);
static void on_touch_move(int x, int y);
static void drag_list(int distance);
static Press tap_list(void);
static void on_touch_up(void);
static void let_go(const Gesture *gesture, Stopwatch pressed);
static int settled_top(const Gesture *gesture);
static void swipe_month(int step, Stopwatch pressed);
static void on_will_focus(bool in_focus);
static void on_did_focus(bool in_focus);
static void cancel_touch(void);
static void stop_hold_timer(void);

static void carry_out(Press press, int step, Stopwatch pressed);
static void show_month(void);
static void set_buttons(void);
static void play_buzz(Buzz buzz);

static void begin_tween(Motion motion, TweenKind kind, Stopwatch pressed);
static void end_tween(bool cut);
static void stop_frames(void);
static void draw_screen(Layer *layer, GContext *ctx);
static int32_t motion_ms(void);
static void draw_view(GContext *ctx, int32_t elapsed, int32_t duration);
static void next_frame(void *data);
static void scrolled_frame(Frame *frame);
static Stopwatch start_now(void);
static uint32_t time_since(Stopwatch *moment);
static void rebuild(void);
static const Metrics *chosen_metrics(void);
static void show_at_rest(void);
static void show_levels(void);
static Layout rest_layout(int row);

static void on_minute(struct tm *local, TimeUnits changed);
static void on_message(DictionaryIterator *message, void *context);
static bool answer_backup(DictionaryIterator *message);
static void wait_for_next(void);
static void on_quiet(void *data);
static void show_restored(void);
static void check_all_saved(void);
static void show_notice(const char *text);
static void clear_notice(void *data);

int main(void) {
  s_watch_metrics = watch_metrics();
  state_start(&s_state, local_habit_day());
  if (load_store()) {
    init();
    app_event_loop();
    deinit();
  } else {
    storage_error_run(s_watch_metrics); // the chosen size can't be read
  }
  update_glance();
}

// The watch's Text Size menu: on the Round 2 "Smaller" is medium, "Default" large and "Larger" extra
// large. A change counts from the next start.
static const Metrics *watch_metrics(void) {
  PreferredContentSize size = preferred_content_size();
  if (size <= PreferredContentSizeMedium) return &METRICS_SMALLER;
  if (size == PreferredContentSizeLarge) return &METRICS_REGULAR;
  return &METRICS_LARGER;
}

static void init(void) {
  draw_init();

  s_window = window_create();
  window_set_background_color(s_window, GColorBlack);
  window_set_click_config_provider(s_window, configure_buttons);
  Layer *root = window_get_root_layer(s_window);
  s_screen = layer_create(layer_get_bounds(root));
  layer_set_update_proc(s_screen, draw_screen);
  layer_add_child(root, s_screen);
  rebuild();
  window_stack_push(s_window, true);

  touch_service_subscribe(on_touch, NULL);
  app_focus_service_subscribe_handlers(
      (AppFocusHandlers){.will_focus = on_will_focus, .did_focus = on_did_focus});
  tick_timer_service_subscribe(MINUTE_UNIT, on_minute);
  app_message_register_inbox_received(on_message);
  AppMessageResult opened = app_message_open(INBOX_BYTES, OUTBOX_BYTES);
  if (opened != APP_MSG_OK) APP_LOG(APP_LOG_LEVEL_ERROR, "HZ1 error message code=%d", (int)opened);

  hz_start();
  hz_day();
  hz_store(persist_bytes(&s_state.store));
}

static void deinit(void) {
  cancel_touch();
  touch_service_unsubscribe();
  app_focus_service_unsubscribe();
  tick_timer_service_unsubscribe();
  layer_destroy(s_screen);
  window_destroy(s_window);
  draw_deinit();
}

typedef struct {
  bool has_texts;
  GlanceTexts texts;
  time_t expires;
} GlanceUpdate;

// The text under the app's name in the app menu. Once per run: the firmware drops, without telling,
// a second update in the same second. The order matters when 04:00 passes in between: with the
// expiry taken first, yesterday's count has already expired.
static void update_glance(void) {
  GlanceUpdate update;
  update.expires = clock_to_timestamp(TODAY, ROLLOVER_HOUR, 0);
  overview_build(&s_state.overview, &s_state.store, local_habit_day());
  update.has_texts = glance_texts(&s_state.overview, persist_all_saved(), &update.texts);
  app_glance_reload(add_slices, &update);
}

// Without slices the menu shows no text, also not an earlier one.
static void add_slices(AppGlanceReloadSession *session, size_t limit, void *context) {
  const GlanceUpdate *update = context;
  if (!update->has_texts) return;
  add_slice(session, update->texts.now, update->expires);
  add_slice(session, update->texts.reset, APP_GLANCE_SLICE_NO_EXPIRATION);
}

static void add_slice(AppGlanceReloadSession *session, const char *text, time_t expires) {
  AppGlanceSlice slice = {
      .layout = {.icon = APP_GLANCE_SLICE_DEFAULT_ICON, .subtitle_template_string = text},
      .expiration_time = expires,
  };
  AppGlanceResult result = app_glance_add_slice(session, slice);
  if (result == APP_GLANCE_RESULT_SUCCESS || result == APP_GLANCE_RESULT_EXPIRES_IN_THE_PAST) return;
  APP_LOG(APP_LOG_LEVEL_ERROR, "HZ1 error glance code=%d", (int)result);
}

// False when the storage can't be read. No notice then: only the list shows them.
static bool load_store(void) {
  bool demo_saved = true;
#ifdef HABITZ_DEMO_DAYS
  demo_saved = demo_seed(s_state.today, HABITZ_DEMO_DAYS, HABITZ_DEMO_BUILD);
#endif
  LoadResult result = persist_load(&s_state.store, s_state.today);
  if (result == LOAD_FAILED) return false;
  if (!demo_saved) show_notice("Demo not saved");
  check_all_saved();
  if (s_state.store.unreadable) show_unreadable();
  return true;
}

static void show_unreadable(void) {
  static char text[32];
  int count = 0;
  for (int i = 0; i < SLOTS; i++) count += (s_state.store.unreadable >> i) & 1;
  snprintf(text, sizeof(text), "%d habit%s can't be read", count, count == 1 ? "" : "s");
  show_notice(text);
}

static int32_t local_habit_day(void) {
  time_t now = time(NULL);
  struct tm *local = localtime(&now);
  return habit_day(local->tm_year + 1900, local->tm_mon + 1, local->tm_mday, local->tm_hour);
}

// The buttons act on the press itself. Only Select in the list waits for its release: until then it
// can still become a hold.
static void configure_buttons(void *context) {
  s_select_is_down = false; // the firmware forgets it, and its release never comes
  uint16_t month_repeat_ms = state_editing(&s_state) ? HOLD_DAY_MS : HOLD_MONTH_MS;
  uint16_t repeat_ms = s_state.in_month ? month_repeat_ms : HOLD_ROW_MS;
  window_single_repeating_click_subscribe(BUTTON_ID_UP, repeat_ms, on_up_or_down);
  window_single_repeating_click_subscribe(BUTTON_ID_DOWN, repeat_ms, on_up_or_down);
  window_single_click_subscribe(BUTTON_ID_SELECT, on_select);
  if (s_state.in_month) {
    // Only for the touches: on_select acts on the press all the same.
    window_raw_click_subscribe(BUTTON_ID_SELECT, on_select_down_in_month, on_select_up, NULL);
  } else {
    window_raw_click_subscribe(BUTTON_ID_SELECT, on_select_down, on_select_up, NULL);
    window_long_click_subscribe(BUTTON_ID_SELECT, HOLD_OPEN_MS, on_select_held, NULL);
  }
  // In the list too: a window that has handled Back once never gets the firmware's own back.
  window_single_click_subscribe(BUTTON_ID_BACK, on_back);
}

static void on_select_down(ClickRecognizerRef recognizer, void *context) {
  Stopwatch pressed = start_now();
  bool rolled = s_motion == ROLLING; // then it only goes back, whatever is in view
  cancel_touch();
  stop_celebrating();
  int step = s_state.selected <= s_to.hidden_above ? -1 : 1;
  bool in_view = !rolled && layout_shows(&s_to, s_state.selected);
  carry_out(state_select_down(&s_state, in_view), step, pressed);
  s_select_is_down = true;
}

static void on_select_down_in_month(ClickRecognizerRef recognizer, void *context) {
  s_select_is_down = true;
}

static void on_select_up(ClickRecognizerRef recognizer, void *context) {
  s_select_is_down = false;
}

static void on_select(ClickRecognizerRef recognizer, void *context) {
  Stopwatch pressed = start_now();
  cancel_touch();
  carry_out(state_select(&s_state, &SAVER), 0, pressed);
}

static void on_select_held(ClickRecognizerRef recognizer, void *context) {
  Stopwatch pressed = start_now();
  cancel_touch();
  carry_out(state_hold_select(&s_state), 0, pressed);
}

static void on_up_or_down(ClickRecognizerRef recognizer, void *context) {
  Stopwatch pressed = start_now();
  bool rolled = s_motion == ROLLING;
  cancel_touch();
  stop_celebrating();
  int step = click_recognizer_get_button_id(recognizer) == BUTTON_ID_DOWN ? 1 : -1;
  // A roll goes on from where it was seen.
  Layout seen = rolled ? layout_scrolled(&s_drag_start, s_drag.top) : s_to;
  bool in_view = s_state.in_month || (!rolled && layout_shows(&seen, s_state.selected));
  Press press = in_view ? state_up_or_down(&s_state, step)
                        : state_step_from(&s_state, layout_middle_row(&seen), step);
  carry_out(press, step, pressed);
}

static void on_back(ClickRecognizerRef recognizer, void *context) {
  Stopwatch pressed = start_now();
  cancel_touch();
  stop_celebrating();
  carry_out(state_back(&s_state), 0, pressed);
}

// Any button ends it on the press: also one with nowhere to go, and Select before its release.
static void stop_celebrating(void) {
  if (s_motion != CELEBRATING) return;
  end_tween(true);
  layer_mark_dirty(s_screen);
}

// The touch service goes on when the window is gone, until the app ends.
static void on_touch(const TouchEvent *event, void *context) {
  if (event->non_navigational || window_stack_get_top_window() != s_window) return;
  switch (event->type) {
    case TouchEvent_Touchdown:
      on_touch_down(event->x, event->y);
      break;
    case TouchEvent_PositionUpdate:
      on_touch_move(event->x, event->y);
      break;
    case TouchEvent_Liftoff:
      on_touch_up();
      break;
  }
}

// A touch that ends the celebration does nothing else. One under a held Select does nothing at all, or
// that one press could step the level twice. One that stops a roll can only drag the list on, or go back.
static void on_touch_down(int x, int y) {
  if (s_motion == ROLLING) {
    catch_roll();
  } else {
    cancel_touch(); // one whose lift never came
  }
  if (s_covered || s_select_is_down) return;
  if (s_motion == CELEBRATING) {
    stop_celebrating();
    return;
  }
  gesture_down(&s_touch, x, y);
  s_since_touch = start_now();
  find_touched(x, y);
  s_hold_timer = app_timer_register(HOLD_OPEN_MS, on_touch_held, NULL);
}

// The list stays where it was last drawn, under the finger.
static void catch_roll(void) {
  stop_frames();
  s_motion = DRAGGING;
  s_drag_top = s_drag.top;
}

// No habit or day while the rows or the months move: the finger was meant for another place.
static void find_touched(int x, int y) {
  static Frame frame;
  s_touched_slot = NO_SLOT;
  s_touched_day = s_state.today;
  s_month_day = s_edited_day = NO_DAY;
  bool stands_still = s_motion == STILL || s_motion == LEVEL_CHANGE;
  if (!stands_still) return;
  if (s_state.in_month) {
    find_touched_day(x, y);
    return;
  }
  layout_frame(&frame, &s_to, &s_to, PROGRESS_ONE, s_state.store.header,
               s_state.overview.today_column);
  int row = layout_touched_row(&s_to, &frame, x, y);
  if (row != NO_ROW) s_touched_slot = s_state.overview.habits[row].id;
  s_touched_notice = s_notice && y >= layout_notice_top(&frame);
}

// The cursor's day counts from anywhere inside the circle.
static void find_touched_day(int x, int y) {
  int left = x, right = x + 1;
  if (!clip_to_edge(y, &left, &right)) return;
  s_edited_day = s_state.view.edited;
  int day = month_day_at(&s_month, x, y);
  if (day != NO_DAY) s_month_day = s_state.view.first + day;
}

// Runs for every touch, also one that moves: the stopwatch needs a reading in the first second.
static void on_touch_held(void *data) {
  s_hold_timer = NULL;
  time_since(&s_since_touch);
  if (!s_touch.still) return;
  Stopwatch pressed = start_now();
  Press press = s_state.in_month ? state_hold_day(&s_state, s_edited_day, &SAVER)
                                 : state_hold(&s_state, s_touched_slot, s_touched_day);
  // After either, the finger's way off the screen is no swipe.
  if (press.result == PRESS_OPENED || s_edited_day != NO_DAY) cancel_touch();
  carry_out(press, 0, pressed);
}

// In the month a swipe shows only once the finger is off.
static void on_touch_move(int x, int y) {
  Gesture gesture = gesture_move(&s_touch, x, y, time_since(&s_since_touch));
  if (gesture.kind == GESTURE_DRAG && !s_state.in_month) drag_list(gesture.distance);
}

// Only the list moves: the selection stays, also out of view.
static void drag_list(int distance) {
  if (s_motion != DRAGGING) {
    if (layout_shows_all(&s_to)) return;
    end_tween(true);
    s_drag_start = s_to;
    s_drag_top = s_to.first_top;
    s_motion = DRAGGING;
  }
  s_drag = layout_drag(&s_drag_start, s_drag_top, distance);
  layer_mark_dirty(s_screen);
}

static void on_touch_up(void) {
  Stopwatch pressed = start_now();
  Gesture gesture = gesture_up(&s_touch, time_since(&s_since_touch));
  stop_hold_timer();
  int selected = s_state.selected;
  Press press;
  if (s_motion == DRAGGING && gesture.kind != GESTURE_SWIPE_RIGHT) {
    let_go(&gesture, pressed);
    return;
  }
  switch (gesture.kind) {
    case GESTURE_TAP:
      press = s_state.in_month ? state_tap_day(&s_state, s_month_day) : tap_list();
      carry_out(press, s_state.selected - selected, pressed);
      break;
    case GESTURE_SWIPE_RIGHT:
      cancel_touch(); // a roll that it caught
      carry_out(state_back(&s_state), 0, pressed);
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
  if (s_touched_notice && s_touched_slot == state_slot(&s_state)) {
    return (Press){.result = PRESS_NOTHING};
  }
  return state_tap(&s_state, s_touched_slot, s_touched_day, &SAVER);
}

static void let_go(const Gesture *gesture, Stopwatch pressed) {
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
  layer_mark_dirty(s_screen);
}

// At the nearest place to rest, or at the next one when a quick drag hasn't got halfway to it.
static int settled_top(const Gesture *gesture) {
  if (gesture->quick && gesture->swipe < 0 && s_drag.nearest >= s_drag_top) return s_drag.to;
  if (gesture->quick && gesture->swipe > 0 && s_drag.nearest <= s_drag_top) return s_drag.from;
  return s_drag.nearest;
}

static void swipe_month(int step, Stopwatch pressed) {
  bool was_editing = state_editing(&s_state);
  carry_out(state_swipe_month(&s_state, step), step, pressed);
  if (was_editing && !state_editing(&s_state)) set_buttons();
}

// A notification keeps the lift to itself: without this, its touch would become a long press. It can
// keep Select's release too. A list that a finger drags, or that rolls on, goes back to its selected habit.
static void on_will_focus(bool in_focus) {
  if (in_focus) return; // it still slides away
  s_covered = true;
  bool was_dragging = s_motion == DRAGGING || s_motion == ROLLING;
  cancel_touch();
  if (was_dragging) show_at_rest();
  s_select_is_down = false;
}

// Only now, so that the second of two taps that dismiss a notification can't check in a habit.
static void on_did_focus(bool in_focus) {
  if (in_focus) s_covered = false;
}

// What is left of the touch does nothing. A dragged or rolling list goes to the nearest place to rest.
static void cancel_touch(void) {
  gesture_cancel(&s_touch);
  stop_hold_timer();
  if (s_motion != DRAGGING && s_motion != ROLLING) return;
  end_tween(true);
  layer_mark_dirty(s_screen);
}

static void stop_hold_timer(void) {
  if (s_hold_timer) app_timer_cancel(s_hold_timer);
  s_hold_timer = NULL;
}

// `step`: below 0 when it goes up or to an earlier month, above 0 for the other way, else 0. The save
// is already done; the buzz comes last.
static void carry_out(Press press, int step, Stopwatch pressed) {
  if (press.result != PRESS_NOTHING && press.result != PRESS_LEAVE) end_tween(true);
  if (press.notice) show_notice(press.notice);
  switch (press.result) {
    case PRESS_NOTHING:
      break;
    case PRESS_SELECTED:
      s_to = rest_layout(s_state.selected);
      begin_tween(MOVING, step > 0 ? TWEEN_DOWN : TWEEN_UP, pressed);
      break;
    case PRESS_TAPPED:
      s_to = layout_tapped(&s_to, s_state.selected);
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
      show_at_rest(); // a finger can open the month of another row
      set_buttons();
      begin_tween(OPENING, TWEEN_OPEN, pressed);
      break;
    case PRESS_CLOSED:
      show_month();
      set_buttons();
      begin_tween(CLOSING, TWEEN_CLOSE, pressed);
      break;
    case PRESS_EDITING:
      show_month();
      set_buttons();
      break;
    case PRESS_DAY:
      show_month();
      break;
    case PRESS_MONTH:
      s_month_from = s_month;
      s_earlier = step < 0;
      show_month();
      begin_tween(MONTH_CHANGE, TWEEN_MONTH, pressed);
      break;
    case PRESS_LEAVE:
      window_stack_pop(true);
      break;
  }
  if (press.has_buzz) play_buzz(press.buzz);
}

static void show_month(void) {
  month_build(&s_month, state_habit(&s_state), &s_state.view, s_state.today,
              s_state.store.week_start, state_slot(&s_state), persist_read_archive);
  layer_mark_dirty(s_screen);
}

// Only when the month opens or closes and when editing starts or stops: it also makes the firmware
// forget a button that is still down, while a held Up or Down must go on to the end.
static void set_buttons(void) {
  window_set_click_config_provider(s_window, configure_buttons);
}

// Tells the new level, or that nothing was changed or saved, without looking. The firmware ignores a
// buzz during another one, so the app's own running one stops first, also when the new level has
// none. During a notification's or an alarm's buzz, this one is lost.
static void play_buzz(Buzz buzz) {
  static const uint32_t HALF[] = {BUZZ_HALF_MS};
  static const uint32_t FULL[] = {BUZZ_FULL_MS};
  static const uint32_t NOT_SAVED[] = {BUZZ_NOT_SAVED_MS, BUZZ_NOT_SAVED_MS, BUZZ_NOT_SAVED_MS,
                                      BUZZ_NOT_SAVED_MS, BUZZ_NOT_SAVED_MS};
  static const uint32_t HELD[] = {BUZZ_HELD_MS};
  static const VibePattern PATTERNS[] = {
      [BUZZ_HALF] = {.durations = HALF, .num_segments = ARRAY_LENGTH(HALF)},
      [BUZZ_FULL] = {.durations = FULL, .num_segments = ARRAY_LENGTH(FULL)},
      [BUZZ_NOT_SAVED] = {.durations = NOT_SAVED, .num_segments = ARRAY_LENGTH(NOT_SAVED)},
      [BUZZ_HELD] = {.durations = HELD, .num_segments = ARRAY_LENGTH(HELD)},
  };
  vibes_cancel();
  if (buzz == BUZZ_NONE || quiet_time_is_active()) return;
  vibes_enqueue_custom_pattern(PATTERNS[buzz]);
}

static void begin_tween(Motion motion, TweenKind kind, Stopwatch pressed) {
  s_motion = motion;
  s_since_press = pressed;
  hz_tween_begin(kind);
  layer_mark_dirty(s_screen);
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

static void draw_screen(Layer *layer, GContext *ctx) {
  uint32_t start = time_since(&s_since_press);
  bool moves = s_motion != STILL && s_motion != LEVEL_CHANGE;
  int32_t duration = motion_ms();
  int32_t elapsed = moves ? (int32_t)start : duration;
  draw_view(ctx, elapsed, duration);
  uint32_t drawn = time_since(&s_since_press) - start;

  if (s_motion == STILL || s_motion == DRAGGING) return;
  hz_frame(start, drawn);
  if (elapsed >= duration) {
    end_tween(false);
  } else if (!s_frame_timer) {
    // Counted from this frame's start; a slow frame is followed at once.
    s_frame_timer = app_timer_register(drawn + 1 < FRAME_MS ? FRAME_MS - drawn : 1, next_frame, NULL);
  }
}

static void stop_frames(void) {
  if (s_frame_timer) app_timer_cancel(s_frame_timer);
  s_frame_timer = NULL;
}

static int32_t motion_ms(void) {
  if (s_motion == CELEBRATING) return CELEBRATE_MS;
  if (s_motion == SETTLING) return SETTLE_MS;
  if (s_motion == ROLLING) return s_roll_ms;
  return s_motion == OPENING || s_motion == CLOSING ? OPEN_MS : TWEEN_MS;
}

static void draw_view(GContext *ctx, int32_t elapsed, int32_t duration) {
  static Frame frame;
  int32_t progress = ease_in_out(elapsed, duration);
  if (progress < PROGRESS_ONE && (s_motion == OPENING || s_motion == CLOSING)) {
    layout_frame(&frame, &s_to, &s_to, PROGRESS_ONE, s_state.store.header,
                 s_state.overview.today_column);
    layout_specks(&frame, &s_state.overview);
    int32_t opened = s_motion == OPENING ? progress : PROGRESS_ONE - progress;
    draw_opening(ctx, &frame, s_state.selected, &s_month, opened, s_notice);
  } else if (s_state.in_month) {
    draw_month(ctx, s_state.selected, &s_month_from, &s_month, s_earlier, progress, s_notice);
  } else {
    bool goes_on = s_motion == SETTLING || s_motion == ROLLING;
    if (s_motion == ROLLING) progress = ease_out(elapsed, duration);
    if (goes_on) {
      s_drag = layout_list_at(&s_drag_start, lerp(s_let_go_top, s_to.first_top, progress));
    }
    if (goes_on || s_motion == DRAGGING) {
      scrolled_frame(&frame);
    } else {
      layout_frame(&frame, &s_from, &s_to, progress, s_state.store.header,
                   s_state.overview.today_column);
    }
    layout_specks(&frame, &s_state.overview);
    if (s_motion == CELEBRATING) layout_celebrate(&frame, elapsed, duration);
    draw_frame(ctx, &frame, s_notice);
  }
}

static void scrolled_frame(Frame *frame) {
  Layout from = layout_scrolled(&s_drag_start, s_drag.from);
  Layout to = layout_scrolled(&s_drag_start, s_drag.to);
  layout_frame(frame, &from, &to, s_drag.progress, s_state.store.header, s_state.overview.today_column);
}

static Stopwatch start_now(void) {
  time_t seconds;
  uint16_t ms;
  time_ms(&seconds, &ms);
  return stopwatch_start((int32_t)seconds, ms);
}

static uint32_t time_since(Stopwatch *moment) {
  time_t seconds;
  uint16_t ms;
  time_ms(&seconds, &ms);
  return stopwatch_read(moment, (int32_t)seconds, ms);
}

static void next_frame(void *data) {
  s_frame_timer = NULL;
  layer_mark_dirty(s_screen);
}

// After every change to the store or the day, with no tween running.
static void rebuild(void) {
  s_metrics = chosen_metrics();
  draw_set_metrics(s_metrics);
  bool closed_month = state_refresh(&s_state);
  show_at_rest();
  if (closed_month) set_buttons();
}

static const Metrics *chosen_metrics(void) {
  switch (s_state.store.text_size) {
    case TEXT_SMALLER: return &METRICS_SMALLER;
    case TEXT_REGULAR: return &METRICS_REGULAR;
    case TEXT_LARGER: return &METRICS_LARGER;
    default: return s_watch_metrics;
  }
}

static void show_at_rest(void) {
  s_to = rest_layout(s_state.selected);
  s_from = s_to;
  show_levels();
}

// The list stays where it is.
static void show_levels(void) {
  draw_set_overview(&s_state.overview);
  layer_mark_dirty(s_screen);
  if (s_state.in_month) show_month();
}

static Layout rest_layout(int row) {
  return layout_at_rest(s_state.overview.count, row, s_state.store.header, s_metrics);
}

// Nothing is saved when the day changes: a habit's record moves to today with its next level.
static void on_minute(struct tm *local, TimeUnits changed) {
  int32_t today = local_habit_day();
  if (today == s_state.today) return;
  cancel_touch();
  end_tween(true);
  s_state.today = today;
  rebuild();
  hz_day();
}

static void on_message(DictionaryIterator *message, void *context) {
  if (answer_backup(message)) return;
  SettingsMessage settings = settings_read(message);
  SettingsResult result = settings_apply(&s_state.store, &settings, s_state.today);
  if (result.ignored) {
    if (settings.has_format) {
      APP_LOG(APP_LOG_LEVEL_WARNING, "HZ1 settings ignored format=%d", (int)settings.format);
    } else {
      APP_LOG(APP_LOG_LEVEL_WARNING, "HZ1 settings ignored format=none");
    }
    return;
  }
  cancel_touch();
  end_tween(true);
  persist_save(&s_state.store, result.touched);
  if (result.meta_changed) persist_save_meta(&s_state.store);
  // Everything, not only what these two saved: the page sends every habit each time, and one that
  // doesn't differ from memory can still wait for storage.
  check_all_saved();
  rebuild();
  APP_LOG(APP_LOG_LEVEL_INFO, "HZ1 settings applied added=%d removed=%d changed=%d", result.added,
          result.removed, result.changed);
  hz_store(persist_bytes(&s_state.store));
}

// False for any other message. Until the last one of a restore nothing changes on the screen, and a
// running tween goes on.
static bool answer_backup(DictionaryIterator *message) {
  static BackupAnswer answer; // too large for the stack
  BackupRequest request;
  if (!backup_read(message, &request)) return false;
  BackupEvent event = backup_answer(&request, &s_state.store, s_state.today, &answer);
  backup_send(&answer);
  if (event == BACKUP_RESTORED) show_restored();
  if (event == BACKUP_NOT_RESTORED) show_notice("Not restored, try again");
  wait_for_next();
  return true;
}

// After each message, as the watch only answers: a phone that stops halfway is noticed by nothing else.
static void wait_for_next(void) {
  if (s_quiet_timer) app_timer_cancel(s_quiet_timer);
  s_quiet_timer = backup_importing() ? app_timer_register(QUIET_MS, on_quiet, NULL) : NULL;
}

// At the next start, or when the settings are opened, the phone goes on or gives it up.
static void on_quiet(void *data) {
  s_quiet_timer = NULL;
  show_notice("Reopen app to restore"); // 163 px wide at 24 px: drawn in 18 px
}

// The habits that are stored now, as at a start: the list, on its first habit.
static void show_restored(void) {
  cancel_touch();
  end_tween(true);
  state_start(&s_state, s_state.today);
  show_notice("Backup restored"); // a notice of the load goes before it
  if (!load_store()) show_notice("Close and reopen the app");
  set_buttons();
  rebuild();
  hz_store(persist_bytes(&s_state.store));
}

// The change stays in memory either way.
static void check_all_saved(void) {
  if (!persist_all_saved()) show_notice(NOTICE_NOT_SAVED);
}

static void show_notice(const char *text) {
  s_notice = text;
  if (s_notice_timer) app_timer_cancel(s_notice_timer);
  s_notice_timer = app_timer_register(NOTICE_MS, clear_notice, NULL);
  if (s_screen) layer_mark_dirty(s_screen);
}

static void clear_notice(void *data) {
  s_notice_timer = NULL;
  s_notice = NULL;
  layer_mark_dirty(s_screen);
}
