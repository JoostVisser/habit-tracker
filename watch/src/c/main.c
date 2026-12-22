// The app: one window with the list, its buttons, and the wiring between the store, the
// screen, the settings message and the clock.
#include <pebble.h>

#include "draw.h"
#include "hzlog.h"
#include "layout.h"
#include "overview.h"
#include "persist_store.h"
#include "progress.h"
#include "settings.h"
#include "stopwatch.h"

#ifndef TWEEN_MS // a build can slow the tween down to look at its frames
#define TWEEN_MS 250
#endif
#define FRAME_MS 33
#define HOLD_STEP_MS 150 // a held button; the firmware waits 400 ms before the first repeat
#define NOTICE_MS 3000
// The buzz after Select. To be tuned on the wrist.
#define BUZZ_HALF_MS 60
#define BUZZ_FULL_MS 180
#define INBOX_BYTES 1024 // the largest settings message is 833 B (docs/architecture.md)
#define SLOTS_FIRST 8 // what the first versions had: the later slots' message keys came after
#define OUTBOX_BYTES 64  // nothing is sent

static Window *s_window;
static Layer *s_list;

static Store s_store;
static Overview s_overview;
static int32_t s_today;
static bool s_stored; // storage holds the habits the screen shows

static int s_selected;
static Layout s_from; // equal to s_to unless a tween runs
static Layout s_to;

typedef enum { STILL, MOVING, LEVEL_CHANGE } Motion;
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
static void load_store(void);
static void show_unreadable(void);
static int32_t local_habit_day(void);

static void configure_buttons(void *context);
static void on_button(ClickRecognizerRef recognizer, void *context);
static void move_selection(int step, Stopwatch pressed);
static void step_level(Stopwatch pressed);
static void play_buzz(Buzz buzz);

static void begin_tween(Motion motion, TweenKind kind, Stopwatch pressed);
static void end_tween(bool cut);
static void draw_list(Layer *layer, GContext *ctx);
static void next_frame(void *data);
static Stopwatch start_now(void);
static uint32_t since_press(void);
static void show_at_rest(void);
static void rebuild(void);

static void on_minute(struct tm *local, TimeUnits changed);
static void on_message(DictionaryIterator *message, void *context);
static SettingsMessage read_message(DictionaryIterator *message);
static uint32_t slot_key(uint32_t first, uint32_t more, int slot);
static const char *read_text(DictionaryIterator *message, uint32_t key);
static bool read_max_level(DictionaryIterator *message, uint32_t key, int32_t *value);
static bool read_int(DictionaryIterator *message, uint32_t key, int32_t *value);
static void check_saved(bool saved);
static void show_notice(const char *text);
static void clear_notice(void *data);

int main(void) {
  init();
  app_event_loop();
  deinit();
}

static void init(void) {
  s_today = local_habit_day();
  load_store();
  draw_init();

  s_window = window_create();
  window_set_background_color(s_window, GColorBlack);
  window_set_click_config_provider(s_window, configure_buttons);
  Layer *root = window_get_root_layer(s_window);
  s_list = layer_create(layer_get_bounds(root));
  layer_set_update_proc(s_list, draw_list);
  layer_add_child(root, s_list);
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
  update_glance();
  tick_timer_service_unsubscribe();
  layer_destroy(s_list);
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

static void load_store(void) {
  LoadResult result = persist_load(&s_store, s_today);
  check_saved(result != LOAD_NOT_SAVED);
  s_stored = result == LOADED;
  if (s_store.unreadable) show_unreadable();
  if (result == LOAD_FAILED) show_notice("Storage can't be read");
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

// The buttons act on the press itself: a long click on one would delay it to the release. Holding
// Up or Down keeps scrolling, until the end of the list.
static void configure_buttons(void *context) {
  window_single_repeating_click_subscribe(BUTTON_ID_UP, HOLD_STEP_MS, on_button);
  window_single_repeating_click_subscribe(BUTTON_ID_DOWN, HOLD_STEP_MS, on_button);
  window_single_click_subscribe(BUTTON_ID_SELECT, on_button);
}

static void on_button(ClickRecognizerRef recognizer, void *context) {
  Stopwatch pressed = start_now();
  ButtonId button = click_recognizer_get_button_id(recognizer);
  if (button == BUTTON_ID_SELECT) {
    step_level(pressed);
  } else {
    move_selection(button == BUTTON_ID_DOWN ? 1 : -1, pressed);
  }
}

static void move_selection(int step, Stopwatch pressed) {
  int selected = s_selected + step;
  if (selected < 0 || selected >= s_overview.count) return;
  end_tween(true);
  s_selected = selected;
  s_to = layout_at_rest(s_overview.count, selected, s_store.header);
  begin_tween(MOVING, step > 0 ? TWEEN_DOWN : TWEEN_UP, pressed);
}

static void step_level(Stopwatch pressed) {
  if (s_overview.count == 0) return;
  int slot = s_overview.habits[s_selected].id;
  if (!habit_cycle_level(&s_store.habits[slot], s_today)) return;
  end_tween(true);
  check_saved(persist_save(&s_store, (uint16_t)(1u << slot)));
  rebuild();
  begin_tween(LEVEL_CHANGE, TWEEN_SELECT, pressed);
  const OverviewHabit *habit = &s_overview.habits[s_selected];
  play_buzz(buzz_for_level(habit->level, habit->max_level, s_stored));
}

// Tells the new level without looking. The firmware ignores a buzz during another one, so the
// app's own running one stops first, also when the new level has none. During a notification's or
// an alarm's buzz, this one is lost.
static void play_buzz(Buzz buzz) {
  static const uint32_t HALF[] = {BUZZ_HALF_MS};
  static const uint32_t FULL[] = {BUZZ_FULL_MS};
  vibes_cancel();
  if (buzz == BUZZ_NONE || quiet_time_is_active()) return;
  vibes_enqueue_custom_pattern(
      (VibePattern){.durations = buzz == BUZZ_FULL ? FULL : HALF, .num_segments = 1});
}

static void begin_tween(Motion motion, TweenKind kind, Stopwatch pressed) {
  s_motion = motion;
  s_since_press = pressed;
  hz_tween_begin(kind);
  layer_mark_dirty(s_list);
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

static void draw_list(Layer *layer, GContext *ctx) {
  static Frame frame;
  uint32_t start = since_press();
  int32_t elapsed = s_motion == MOVING ? (int32_t)start : TWEEN_MS;
  int32_t progress = ease_in_out(elapsed, TWEEN_MS);
  layout_frame(&frame, &s_from, &s_to, progress, s_store.header);
  draw_frame(ctx, &frame, s_notice);
  uint32_t drawn = since_press() - start;

  if (s_motion == STILL) return;
  hz_frame(start, drawn);
  if (elapsed >= TWEEN_MS) {
    end_tween(false);
  } else if (!s_frame_timer) {
    // Counted from this frame's start; a slow frame is followed at once.
    s_frame_timer = app_timer_register(drawn + 1 < FRAME_MS ? FRAME_MS - drawn : 1, next_frame, NULL);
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
  layer_mark_dirty(s_list);
}

static void show_at_rest(void) {
  s_to = layout_at_rest(s_overview.count, s_selected, s_store.header);
  s_from = s_to;
  layer_mark_dirty(s_list);
}

// After every change to the store or the day. The selection stays on its habit, or moves to the
// one after it when that habit is gone.
static void rebuild(void) {
  int slot = s_overview.count > 0 ? s_overview.habits[s_selected].id : 0;
  overview_build(&s_overview, &s_store, s_today);
  s_selected = 0;
  while (s_selected < s_overview.count - 1 && s_overview.habits[s_selected].id < slot) s_selected++;
  draw_set_overview(&s_overview);
  show_at_rest();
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
    slot->name = read_text(message, slot_key(MESSAGE_KEY_Name, MESSAGE_KEY_NameMore, i));
    slot->color = read_text(message, slot_key(MESSAGE_KEY_Color, MESSAGE_KEY_ColorMore, i));
    slot->has_max_level = read_max_level(
        message, slot_key(MESSAGE_KEY_MaxLevel, MESSAGE_KEY_MaxLevelMore, i), &slot->max_level);
  }
  return settings;
}

// The first eight slots have the keys from `first` on, the later ones those from `more` on.
static uint32_t slot_key(uint32_t first, uint32_t more, int slot) {
  return slot < SLOTS_FIRST ? first + (uint32_t)slot : more + (uint32_t)(slot - SLOTS_FIRST);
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
  if (s_list) layer_mark_dirty(s_list);
}

static void clear_notice(void *data) {
  s_notice_timer = NULL;
  s_notice = NULL;
  layer_mark_dirty(s_list);
}
