// The app: one window with the list and a habit's month, its buttons, and the wiring between the
// store, the screen, the settings message and the clock.
#include <pebble.h>

#include "backup.h"
#include "backup_message.h"
#include "draw.h"
#include "hzlog.h"
#include "layout.h"
#include "metrics.h"
#include "moment.h"
#include "motion.h"
#include "overview.h"
#include "persist_store.h"
#include "progress.h"
#include "settings.h"
#include "settings_message.h"
#include "state.h"
#include "stopwatch.h"
#include "storage_error.h"
#include "touch.h"
#ifdef HABITZ_DEMO_DAYS // a demo build (wscript)
#include "../../demo/demo.h"
_Static_assert(HABITZ_DEMO_DAYS >= 60 && HABITZ_DEMO_DAYS <= 1500, "60 to 1500 demo days");
#endif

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

static const Saver SAVER = {.settle = persist_settle, .save = persist_save};

static Window *s_window;
static Layer *s_screen;

static const Metrics *s_watch_metrics; // of the watch's own text size, at the start
static State s_state;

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

static void on_touch(const TouchEvent *event, void *context);

static void carry_out(Press press, int step, Stopwatch pressed);
static void set_buttons(void);
static void play_buzz(Buzz buzz);

static void draw_screen(Layer *layer, GContext *ctx);
static void rebuild(void);
static const Metrics *chosen_metrics(void);

static void on_minute(struct tm *local, TimeUnits changed);
static void on_message(DictionaryIterator *message, void *context);
static bool answer_backup(DictionaryIterator *message);
static void wait_for_next(void);
static void on_quiet(void *data);
static void show_restored(void);
static void check_all_saved(void);
static void show_notice(const char *text);
static void clear_notice(void *data);

static const TouchActions TOUCH_ACTIONS = {.carry_out = carry_out, .set_buttons = set_buttons};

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
// large. On the Time 2 it hasn't been seen; pebble.h gives it the same three. A change counts from the
// next start.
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
  motion_start(s_screen, &s_state);
  touch_start(&s_state, &SAVER, &TOUCH_ACTIONS);
  rebuild();
  window_stack_push(s_window, true);

  touch_service_subscribe(on_touch, NULL);
  app_focus_service_subscribe_handlers(
      (AppFocusHandlers){.will_focus = touch_on_will_focus, .did_focus = touch_on_did_focus});
  tick_timer_service_subscribe(MINUTE_UNIT, on_minute);
  app_message_register_inbox_received(on_message);
  AppMessageResult opened = app_message_open(INBOX_BYTES, OUTBOX_BYTES);
  if (opened != APP_MSG_OK) APP_LOG(APP_LOG_LEVEL_ERROR, "HZ1 error message code=%d", (int)opened);

  hz_start();
  hz_day();
  hz_store(persist_bytes(&s_state.store));
}

static void deinit(void) {
  touch_cancel();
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
  touch_set_select_down(false); // the firmware forgets it, and its release never comes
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
  Stopwatch pressed = moment_now();
  bool rolled = motion_rolls(); // then it only goes back, whatever is in view
  touch_cancel();
  motion_end_celebration();
  int step = s_state.selected <= motion_list()->hidden_above ? -1 : 1;
  bool in_view = !rolled && layout_shows(motion_list(), s_state.selected);
  carry_out(state_select_down(&s_state, in_view), step, pressed);
  touch_set_select_down(true);
}

static void on_select_down_in_month(ClickRecognizerRef recognizer, void *context) {
  touch_set_select_down(true);
}

static void on_select_up(ClickRecognizerRef recognizer, void *context) {
  touch_set_select_down(false);
}

static void on_select(ClickRecognizerRef recognizer, void *context) {
  Stopwatch pressed = moment_now();
  touch_cancel();
  carry_out(state_select(&s_state, &SAVER), 0, pressed);
}

static void on_select_held(ClickRecognizerRef recognizer, void *context) {
  Stopwatch pressed = moment_now();
  touch_cancel();
  carry_out(state_hold_select(&s_state), 0, pressed);
}

static void on_up_or_down(ClickRecognizerRef recognizer, void *context) {
  Stopwatch pressed = moment_now();
  bool rolled = motion_rolls();
  touch_cancel();
  motion_end_celebration();
  int step = click_recognizer_get_button_id(recognizer) == BUTTON_ID_DOWN ? 1 : -1;
  // A roll goes on from where it was seen.
  Layout seen = rolled ? motion_last_seen() : *motion_list();
  bool in_view = s_state.in_month || (!rolled && layout_shows(&seen, s_state.selected));
  Press press = in_view ? state_up_or_down(&s_state, step)
                        : state_step_from(&s_state, layout_middle_row(&seen), step);
  carry_out(press, step, pressed);
}

static void on_back(ClickRecognizerRef recognizer, void *context) {
  Stopwatch pressed = moment_now();
  touch_cancel();
  motion_end_celebration();
  carry_out(state_back(&s_state), 0, pressed);
}

// The touch service goes on when the window is gone, until the app ends.
static void on_touch(const TouchEvent *event, void *context) {
  if (event->non_navigational || window_stack_get_top_window() != s_window) return;
  touch_event(event, s_notice != NULL);
}

// `step`: below 0 when it goes up or to an earlier month, above 0 for the other way, else 0. The save
// is already done; the buzz comes last.
static void carry_out(Press press, int step, Stopwatch pressed) {
  if (press.result != PRESS_NOTHING && press.result != PRESS_LEAVE) motion_end();
  if (press.notice) show_notice(press.notice);
  motion_show(press.result, step, pressed);
  bool other_buttons = press.result == PRESS_OPENED || press.result == PRESS_CLOSED ||
                       press.result == PRESS_EDITING;
  if (other_buttons) set_buttons();
  if (press.result == PRESS_LEAVE) window_stack_pop(true);
  if (press.has_buzz) play_buzz(press.buzz);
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

static void draw_screen(Layer *layer, GContext *ctx) {
  motion_draw(ctx, s_notice);
}

// After every change to the store or the day, with no tween running.
static void rebuild(void) {
  motion_set_metrics(chosen_metrics());
  bool closed_month = state_refresh(&s_state);
  motion_rest();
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

// Nothing is saved when the day changes: a habit's record moves to today with its next level.
static void on_minute(struct tm *local, TimeUnits changed) {
  int32_t today = local_habit_day();
  if (today == s_state.today) return;
  touch_cancel();
  motion_end();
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
  touch_cancel();
  motion_end();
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
  show_notice("Reopen app to restore"); // 163 px wide at 24 px: in 18 px on the Round 2
}

// The habits that are stored now, as at a start: the list, on its first habit.
static void show_restored(void) {
  touch_cancel();
  motion_end();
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
