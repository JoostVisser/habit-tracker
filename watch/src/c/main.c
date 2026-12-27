// The app: one window with the list and a habit's month, its buttons, and the wiring between the
// store, the screen, the settings message and the clock.
#include <pebble.h>

#include "draw.h"
#include "hzlog.h"
#include "layout.h"
#include "overview.h"
#include "persist_store.h"
#include "progress.h"
#include "settings.h"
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
#define CELEBRATE_MS (TWEEN_MS * 114 / 25) // the header's dots hopping, on a finished day
#define FRAME_MS 33
#define HOLD_OPEN_MS 500 // Select held, before the month opens
// Between the steps of a held Up or Down; the firmware waits 400 ms before the first one.
#define HOLD_ROW_MS 150
#define HOLD_DAY_MS 100 // while editing
#define HOLD_MONTH_MS 300
#define NOTICE_MS 3000
// The buzz after Select. All three were felt on a real Round 2.
#define BUZZ_HALF_MS 60
#define BUZZ_FULL_MS 180
#define BUZZ_NOT_SAVED_MS 100 // each of three buzzes, and the pauses between them
#define INBOX_BYTES 1024 // the largest settings message is 833 B (docs/architecture.md)
#define OUTBOX_BYTES 64  // nothing is sent

static Window *s_window;
static Layer *s_screen;

static Store s_store;
static Overview s_overview;
static int32_t s_today;
static bool s_stored; // storage holds the habits the screen shows

static int s_selected;
static Layout s_from; // equal to s_to unless a tween runs
static Layout s_to;

static int s_pressed_slot = -1; // the habit and the day on screen when Select went down in the list
static int32_t s_pressed_day;

static bool s_in_month; // the selected habit's month covers the list
static MonthView s_view;
static Month s_month;
static Month s_month_from; // the one that slides away for it
static bool s_earlier;     // it slides to an earlier month

typedef enum { STILL, MOVING, LEVEL_CHANGE, OPENING, CLOSING, MONTH_CHANGE, CELEBRATING } Motion;
static Motion s_motion;
static Stopwatch s_since_press; // of the running tween's button
static AppTimer *s_frame_timer;

static const char *s_notice;
static AppTimer *s_notice_timer;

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
static void on_select(ClickRecognizerRef recognizer, void *context);
static void on_select_held(ClickRecognizerRef recognizer, void *context);
static bool is_as_pressed(void);
static void on_up_or_down(ClickRecognizerRef recognizer, void *context);
static void on_back(ClickRecognizerRef recognizer, void *context);
static void stop_celebrating(void);
static bool is_editing(void);
static void open_month(Stopwatch pressed);
static void close_month(Stopwatch pressed);
static void edit_month(void);
static void stop_editing(void);
static void move_month(int step, Stopwatch pressed);
static void show_month(void);
static const Habit *selected_habit(void);
static int selected_slot(void);
static void move_selection(int step, Stopwatch pressed);
static void step_level(int32_t day, Stopwatch pressed);
static bool finishes_day(void);
static void show_too_early(const Habit *habit);
static void play_buzz(Buzz buzz);

static void begin_tween(Motion motion, TweenKind kind, Stopwatch pressed);
static void end_tween(bool cut);
static void draw_screen(Layer *layer, GContext *ctx);
static int32_t motion_ms(void);
static void draw_view(GContext *ctx, int32_t elapsed, int32_t duration);
static void next_frame(void *data);
static Stopwatch start_now(void);
static uint32_t since_press(void);
static void show_at_rest(void);
static void rebuild(void);

static void on_minute(struct tm *local, TimeUnits changed);
static void on_message(DictionaryIterator *message, void *context);
static SettingsMessage read_message(DictionaryIterator *message);
static const char *read_text(DictionaryIterator *message, uint32_t key);
static bool read_max_level(DictionaryIterator *message, uint32_t key, int32_t *value);
static bool read_int(DictionaryIterator *message, uint32_t key, int32_t *value);
static void check_saved(bool saved);
static void show_notice(const char *text);
static void clear_notice(void *data);

int main(void) {
  s_today = local_habit_day();
  if (load_store()) {
    init();
    app_event_loop();
    deinit();
  } else {
    storage_error_run();
  }
  update_glance();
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

  tick_timer_service_subscribe(MINUTE_UNIT, on_minute);
  app_message_register_inbox_received(on_message);
  app_message_open(INBOX_BYTES, OUTBOX_BYTES);

  hz_start();
  hz_day();
  hz_store(persist_bytes(&s_store));
}

static void deinit(void) {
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
  overview_build(&s_overview, &s_store, local_habit_day());
  update.has_texts = glance_texts(&s_overview, s_stored, &update.texts);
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
  demo_saved = demo_seed(s_today, HABITZ_DEMO_DAYS, HABITZ_DEMO_BUILD);
#endif
  LoadResult result = persist_load(&s_store, s_today);
  s_stored = result == LOADED;
  if (result == LOAD_FAILED) return false;
  if (!demo_saved) show_notice("Demo not saved");
  check_saved(s_stored);
  if (s_store.unreadable) show_unreadable();
  return true;
}

static void show_unreadable(void) {
  static char text[32];
  int count = 0;
  for (int i = 0; i < SLOTS; i++) count += (s_store.unreadable >> i) & 1;
  snprintf(text, sizeof(text), "%d habit%s can't be read", count, count == 1 ? "" : "s");
  show_notice(text);
}

static int32_t local_habit_day(void) {
  time_t now = time(NULL);
  struct tm *local = localtime(&now);
  return habit_day(local->tm_year + 1900, local->tm_mon + 1, local->tm_mday, local->tm_hour);
}

// Set again when the month opens or closes and when editing starts or stops, which also makes the
// firmware forget a button that is still down. The buttons act on the press itself, and a held Up
// or Down goes on to the end. Only Select in the list waits for its release: until then it can
// still become a hold.
static void configure_buttons(void *context) {
  uint16_t repeat_ms = !s_in_month ? HOLD_ROW_MS : is_editing() ? HOLD_DAY_MS : HOLD_MONTH_MS;
  window_single_repeating_click_subscribe(BUTTON_ID_UP, repeat_ms, on_up_or_down);
  window_single_repeating_click_subscribe(BUTTON_ID_DOWN, repeat_ms, on_up_or_down);
  window_single_click_subscribe(BUTTON_ID_SELECT, on_select);
  if (!s_in_month) {
    window_raw_click_subscribe(BUTTON_ID_SELECT, on_select_down, NULL, NULL);
    window_long_click_subscribe(BUTTON_ID_SELECT, HOLD_OPEN_MS, on_select_held, NULL);
  }
  // In the list too: a window that has handled Back once never gets the firmware's own back.
  window_single_click_subscribe(BUTTON_ID_BACK, on_back);
}

static void on_select_down(ClickRecognizerRef recognizer, void *context) {
  stop_celebrating();
  s_pressed_slot = selected_slot();
  s_pressed_day = s_today;
}

static void on_select(ClickRecognizerRef recognizer, void *context) {
  if (is_editing()) {
    step_level(s_view.edited, start_now());
  } else if (s_in_month) {
    edit_month();
  } else if (is_as_pressed()) {
    step_level(s_today, start_now());
  }
}

static void on_select_held(ClickRecognizerRef recognizer, void *context) {
  if (is_as_pressed()) open_month(start_now());
}

// While Select is down in the list, another button, 04:00 or a settings message can put another
// habit or day under it. It then does nothing.
static bool is_as_pressed(void) {
  return s_overview.count > 0 && selected_slot() == s_pressed_slot && s_today == s_pressed_day;
}

static void on_up_or_down(ClickRecognizerRef recognizer, void *context) {
  Stopwatch pressed = start_now();
  stop_celebrating();
  int step = click_recognizer_get_button_id(recognizer) == BUTTON_ID_DOWN ? 1 : -1;
  if (s_in_month) {
    move_month(step, pressed);
  } else {
    move_selection(step, pressed);
  }
}

// Undoes one thing: editing, then the month, then the app.
static void on_back(ClickRecognizerRef recognizer, void *context) {
  stop_celebrating();
  if (is_editing()) {
    stop_editing();
  } else if (s_in_month) {
    close_month(start_now());
  } else {
    window_stack_pop(true);
  }
}

// Any button ends it on the press: also one with nowhere to go, and Select before its release.
static void stop_celebrating(void) {
  if (s_motion != CELEBRATING) return;
  end_tween(true);
  layer_mark_dirty(s_screen);
}

static bool is_editing(void) {
  return s_in_month && s_view.edited != NO_DAY;
}

static void open_month(Stopwatch pressed) {
  end_tween(true);
  s_in_month = true;
  s_view = month_view(s_today);
  show_month();
  window_set_click_config_provider(s_window, configure_buttons);
  begin_tween(OPENING, TWEEN_OPEN, pressed);
}

// Always from today's month, the one that has the row's days.
static void close_month(Stopwatch pressed) {
  end_tween(true);
  s_view = month_view(s_today);
  show_month();
  s_in_month = false;
  window_set_click_config_provider(s_window, configure_buttons);
  begin_tween(CLOSING, TWEEN_CLOSE, pressed);
}

static void edit_month(void) {
  if (!month_edit(&s_view, selected_habit(), s_today)) {
    show_too_early(selected_habit());
    return;
  }
  end_tween(true);
  show_month();
  window_set_click_config_provider(s_window, configure_buttons);
}

static void stop_editing(void) {
  end_tween(true);
  s_view.edited = NO_DAY;
  month_limit(&s_view, selected_habit(), s_today);
  show_month();
  window_set_click_config_provider(s_window, configure_buttons);
}

// While editing it moves a day, which only sometimes leads to another month.
static void move_month(int step, Stopwatch pressed) {
  int32_t first = s_view.first;
  if (!month_move(&s_view, selected_habit(), s_today, step)) return;
  end_tween(true);
  s_month_from = s_month;
  s_earlier = step < 0;
  show_month();
  if (s_view.first == first) return;
  begin_tween(MONTH_CHANGE, TWEEN_MONTH, pressed);
}

static void show_month(void) {
  month_build(&s_month, selected_habit(), &s_view, s_today, selected_slot(), persist_read_archive);
  layer_mark_dirty(s_screen);
}

static const Habit *selected_habit(void) {
  return &s_store.habits[selected_slot()];
}

// -1 without habits.
static int selected_slot(void) {
  return s_overview.count > 0 ? s_overview.habits[s_selected].id : -1;
}

static void move_selection(int step, Stopwatch pressed) {
  int selected = s_selected + step;
  if (selected < 0 || selected >= s_overview.count) return;
  end_tween(true);
  s_selected = selected;
  s_to = layout_at_rest(s_overview.count, selected, s_store.header);
  begin_tween(MOVING, step > 0 ? TWEEN_DOWN : TWEEN_UP, pressed);
}

static void step_level(int32_t day, Stopwatch pressed) {
  int slot = selected_slot();
  Habit *habit = &s_store.habits[slot];
  if (day > habit->anchor && !persist_settle(&s_store, slot)) {
    check_saved(false);
    play_buzz(BUZZ_NOT_SAVED);
    return;
  }
  if (!habit_cycle_level(habit, day)) {
    show_too_early(habit);
    return;
  }
  end_tween(true);
  check_saved(persist_save(&s_store, (uint16_t)(1u << slot)));
  rebuild();
  if (finishes_day()) {
    begin_tween(CELEBRATING, TWEEN_HOP, pressed);
  } else {
    begin_tween(LEVEL_CHANGE, TWEEN_SELECT, pressed);
  }
  play_buzz(buzz_for_level(habit_level(habit, day), habit->max_level, s_stored));
}

// The press just filled today's last habit, with the header's dots on screen to show it.
static bool finishes_day(void) {
  return !s_in_month && s_store.header == HEADER_DOTS && s_stored && all_full(&s_overview);
}

// For a day before the window. Today itself is one only when a level was set, or the habit added,
// while the clock was far ahead.
static void show_too_early(const Habit *habit) {
  show_notice(s_today < window_first_day(habit) ? "Wrong date? Not saved" : "Too old to change");
  play_buzz(BUZZ_NOT_SAVED);
}

// Tells the new level, or that nothing was changed or saved, without looking. The firmware ignores a
// buzz during another one, so the app's own running one stops first, also when the new level has
// none. During a notification's or an alarm's buzz, this one is lost.
static void play_buzz(Buzz buzz) {
  static const uint32_t HALF[] = {BUZZ_HALF_MS};
  static const uint32_t FULL[] = {BUZZ_FULL_MS};
  static const uint32_t NOT_SAVED[] = {BUZZ_NOT_SAVED_MS, BUZZ_NOT_SAVED_MS, BUZZ_NOT_SAVED_MS,
                                      BUZZ_NOT_SAVED_MS, BUZZ_NOT_SAVED_MS};
  static const VibePattern PATTERNS[] = {
      [BUZZ_HALF] = {.durations = HALF, .num_segments = ARRAY_LENGTH(HALF)},
      [BUZZ_FULL] = {.durations = FULL, .num_segments = ARRAY_LENGTH(FULL)},
      [BUZZ_NOT_SAVED] = {.durations = NOT_SAVED, .num_segments = ARRAY_LENGTH(NOT_SAVED)},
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
  s_motion = STILL;
  if (s_frame_timer) app_timer_cancel(s_frame_timer);
  s_frame_timer = NULL;
  s_from = s_to;
  hz_tween_end(cut);
}

static void draw_screen(Layer *layer, GContext *ctx) {
  uint32_t start = since_press();
  bool moves = s_motion != STILL && s_motion != LEVEL_CHANGE;
  int32_t duration = motion_ms();
  int32_t elapsed = moves ? (int32_t)start : duration;
  draw_view(ctx, elapsed, duration);
  uint32_t drawn = since_press() - start;

  if (s_motion == STILL) return;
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
  return s_motion == OPENING || s_motion == CLOSING ? OPEN_MS : TWEEN_MS;
}

static void draw_view(GContext *ctx, int32_t elapsed, int32_t duration) {
  static Frame frame;
  int32_t progress = ease_in_out(elapsed, duration);
  if (progress < PROGRESS_ONE && (s_motion == OPENING || s_motion == CLOSING)) {
    layout_frame(&frame, &s_to, &s_to, PROGRESS_ONE, s_store.header);
    layout_specks(&frame, &s_overview);
    int32_t opened = s_motion == OPENING ? progress : PROGRESS_ONE - progress;
    draw_opening(ctx, &frame, s_selected, &s_month, opened, s_notice);
  } else if (s_in_month) {
    draw_month(ctx, s_selected, &s_month_from, &s_month, s_earlier, progress, s_notice);
  } else {
    layout_frame(&frame, &s_from, &s_to, progress, s_store.header);
    layout_specks(&frame, &s_overview);
    if (s_motion == CELEBRATING) layout_celebrate(&frame, elapsed, duration);
    draw_frame(ctx, &frame, s_notice);
  }
}

static Stopwatch start_now(void) {
  time_t seconds;
  uint16_t ms;
  time_ms(&seconds, &ms);
  return stopwatch_start((int32_t)seconds, ms);
}

static uint32_t since_press(void) {
  time_t seconds;
  uint16_t ms;
  time_ms(&seconds, &ms);
  return stopwatch_read(&s_since_press, (int32_t)seconds, ms);
}

static void next_frame(void *data) {
  s_frame_timer = NULL;
  layer_mark_dirty(s_screen);
}

static void show_at_rest(void) {
  s_to = layout_at_rest(s_overview.count, s_selected, s_store.header);
  s_from = s_to;
  layer_mark_dirty(s_screen);
}

// After every change to the store or the day, with no tween running. The selection stays on its
// habit, or moves to the one after it when that habit is gone, which also closes its month.
static void rebuild(void) {
  int slot = selected_slot();
  overview_build(&s_overview, &s_store, s_today);
  s_selected = 0;
  while (s_selected < s_overview.count - 1 && s_overview.habits[s_selected].id < slot) s_selected++;
  draw_set_overview(&s_overview);
  show_at_rest();
  if (!s_in_month) return;
  if (selected_slot() == slot) {
    month_limit(&s_view, selected_habit(), s_today);
    show_month();
  } else {
    s_in_month = false;
    window_set_click_config_provider(s_window, configure_buttons);
  }
}

// Nothing is saved when the day changes: a habit's record moves to today with its next level.
static void on_minute(struct tm *local, TimeUnits changed) {
  int32_t today = local_habit_day();
  if (today == s_today) return;
  end_tween(true);
  s_today = today;
  rebuild();
  hz_day();
}

static void on_message(DictionaryIterator *message, void *context) {
  SettingsMessage settings = read_message(message);
  SettingsResult result = settings_apply(&s_store, &settings, s_today);
  if (result.ignored) {
    if (settings.has_format) {
      APP_LOG(APP_LOG_LEVEL_WARNING, "HZ1 settings ignored format=%d", (int)settings.format);
    } else {
      APP_LOG(APP_LOG_LEVEL_WARNING, "HZ1 settings ignored format=none");
    }
    return;
  }
  end_tween(true);
  // Each also tries again what an earlier save couldn't write, so the last one tells.
  bool saved = persist_save(&s_store, result.touched);
  if (result.header_changed) saved = persist_save_meta(&s_store);
  check_saved(saved);
  rebuild();
  APP_LOG(APP_LOG_LEVEL_INFO, "HZ1 settings applied added=%d removed=%d changed=%d", result.added,
          result.removed, result.changed);
  hz_store(persist_bytes(&s_store));
}

// The texts point into the message: use them before the handler returns.
static SettingsMessage read_message(DictionaryIterator *message) {
  SettingsMessage settings = {0};
  settings.has_format = read_int(message, MESSAGE_KEY_Format, &settings.format);
  settings.has_header = read_int(message, MESSAGE_KEY_Header, &settings.header);
  for (int i = 0; i < SLOTS; i++) {
    SlotSettings *slot = &settings.slots[i];
    slot->name = read_text(message, MESSAGE_KEY_Name + i);
    slot->color = read_text(message, MESSAGE_KEY_Color + i);
    slot->has_max_level = read_max_level(message, MESSAGE_KEY_MaxLevel + i, &slot->max_level);
  }
  return settings;
}

static const char *read_text(DictionaryIterator *message, uint32_t key) {
  const Tuple *tuple = dict_find(message, key);
  if (!tuple || tuple->type != TUPLE_CSTRING || tuple->length == 0) return NULL;
  const char *text = tuple->value->cstring;
  return text[tuple->length - 1] == '\0' ? text : NULL;
}

// A number, or a digit string.
static bool read_max_level(DictionaryIterator *message, uint32_t key, int32_t *value) {
  const char *text = read_text(message, key);
  if (!text) return read_int(message, key, value);
  *value = parse_max_level(text);
  return true;
}

// Integers of any width.
static bool read_int(DictionaryIterator *message, uint32_t key, int32_t *value) {
  const Tuple *tuple = dict_find(message, key);
  if (!tuple || (tuple->type != TUPLE_INT && tuple->type != TUPLE_UINT)) return false;
  bool is_signed = tuple->type == TUPLE_INT;
  if (tuple->length == 1) {
    *value = is_signed ? tuple->value->int8 : tuple->value->uint8;
  } else if (tuple->length == 2) {
    *value = is_signed ? tuple->value->int16 : tuple->value->uint16;
  } else {
    *value = tuple->value->int32;
  }
  return true;
}

// The change stays in memory either way.
static void check_saved(bool saved) {
  s_stored = saved;
  if (!saved) show_notice("Not saved");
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
