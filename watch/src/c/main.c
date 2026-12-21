// The app: one window with the list, its buttons, and the wiring between the store, the
// screen, the settings message and the clock.
#include <pebble.h>

#include "demo.h"
#include "draw.h"
#include "hzlog.h"
#include "layout.h"
#include "look.h"
#include "overview.h"
#include "persist_store.h"
#include "probe.h"
#include "settings.h"
#include "stopwatch.h"

#ifndef TWEEN_MS // a build can slow the tween down to look at its frames
#define TWEEN_MS 250
#endif
#define FRAME_MS 33
#define LONG_CLICK_MS 500
#define DEMO_HOLD_MS 2000
#define NOTICE_MS 3000
#define INBOX_BYTES 1024 // a full settings message is about 660 B
#define OUTBOX_BYTES 64  // nothing is sent

static Window *s_window;
static Layer *s_list;

static Store s_store;
static Overview s_overview;
static int32_t s_today;

static int s_selected;
static Layout s_from; // equal to s_to unless a tween runs
static Layout s_to;

typedef enum { STILL, MOVING, LEVEL_CHANGE } Motion;
static Motion s_motion;
static Stopwatch s_since_press; // of the running tween's button
static AppTimer *s_frame_timer;

// What a hold of Select will do on release.
typedef enum { HOLD_NOTHING, HOLD_TUNING, HOLD_DEMO } Hold;
static Hold s_hold;
static AppTimer *s_hold_timer;
static const char *s_notice;
static AppTimer *s_notice_timer;

// The tuning overlay: while it is open, the buttons switch the look instead of the habits.
static bool s_tuning;
static LookOption s_option; // kept when it closes, to compare on another habit

static void init(void);
static void deinit(void);
static void load_store(void);
static int32_t local_habit_day(void);

static void configure_buttons(void *context);
static void on_button(ClickRecognizerRef recognizer, void *context);
static void on_back(ClickRecognizerRef recognizer, void *context);
static void on_hold(ClickRecognizerRef recognizer, void *context);
static void on_held_long(void *data);
static void on_hold_released(ClickRecognizerRef recognizer, void *context);
static bool press(ButtonId button);
static bool move_selection(int step, bool demo, Stopwatch pressed);
static bool step_level(bool demo, Stopwatch pressed);
static void tune(ButtonId button);
static void show_tuning(bool open);
static void start_demo(void);

static void begin_tween(Motion motion, TweenKind kind, bool demo, Stopwatch pressed);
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
static const char *read_text(DictionaryIterator *message, uint32_t key);
static bool read_max_level(DictionaryIterator *message, uint32_t key, int32_t *value);
static bool read_int(DictionaryIterator *message, uint32_t key, int32_t *value);
static void check_saved(bool saved);
static void clear_notice(void *data);

int main(void) {
  init();
  app_event_loop();
  deinit();
}

static void init(void) {
  s_today = local_habit_day();
  probe_clear();
  load_store();
  draw_init(s_store.look);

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
  APP_LOG(APP_LOG_LEVEL_INFO, "HZ1 store bytes=%d", persist_bytes(&s_store));
}

static void deinit(void) {
  tick_timer_service_unsubscribe();
  layer_destroy(s_list);
  window_destroy(s_window);
  draw_deinit();
}

// The first launch starts with the sample habits.
static void load_store(void) {
  if (!persist_load(&s_store)) {
    store_seed(&s_store, s_today);
    check_saved(persist_save_all(&s_store));
  } else if (store_advance(&s_store, s_today)) {
    check_saved(persist_save_all(&s_store));
  }
}

static int32_t local_habit_day(void) {
  time_t now = time(NULL);
  struct tm *local = localtime(&now);
  return habit_day(local->tm_year + 1900, local->tm_mon + 1, local->tm_mday, local->tm_hour);
}

// Up and Down act on the press itself: a long click on them would delay it to the release.
static void configure_buttons(void *context) {
  window_single_click_subscribe(BUTTON_ID_UP, on_button);
  window_single_click_subscribe(BUTTON_ID_DOWN, on_button);
  window_single_click_subscribe(BUTTON_ID_SELECT, on_button);
  window_single_click_subscribe(BUTTON_ID_BACK, on_back);
  window_long_click_subscribe(BUTTON_ID_SELECT, LONG_CLICK_MS, on_hold, on_hold_released);
}

static void on_button(ClickRecognizerRef recognizer, void *context) {
  if (demo_running()) {
    demo_cancel();
    return;
  }
  ButtonId button = click_recognizer_get_button_id(recognizer);
  if (s_tuning) {
    tune(button);
  } else {
    press(button);
  }
}

// Closes the tuning overlay, else the app.
static void on_back(ClickRecognizerRef recognizer, void *context) {
  if (s_tuning) {
    show_tuning(false);
  } else {
    window_stack_pop(true);
  }
}

static void on_hold(ClickRecognizerRef recognizer, void *context) {
  if (demo_running()) {
    demo_cancel();
    s_hold = HOLD_NOTHING;
    return;
  }
  s_hold = HOLD_TUNING;
  s_hold_timer = app_timer_register(DEMO_HOLD_MS - LONG_CLICK_MS, on_held_long, NULL);
}

static void on_held_long(void *data) {
  s_hold_timer = NULL;
  s_hold = HOLD_DEMO;
}

static void on_hold_released(ClickRecognizerRef recognizer, void *context) {
  if (s_hold_timer) app_timer_cancel(s_hold_timer);
  s_hold_timer = NULL;
  if (s_hold == HOLD_TUNING) show_tuning(true);
  if (s_hold == HOLD_DEMO) start_demo();
  s_hold = HOLD_NOTHING;
}

// A press, by hand or by the demo. True when it started a tween.
static bool press(ButtonId button) {
  Stopwatch pressed = start_now();
  bool demo = demo_running();
  if (button == BUTTON_ID_UP) return move_selection(-1, demo, pressed);
  if (button == BUTTON_ID_DOWN) return move_selection(1, demo, pressed);
  return step_level(demo, pressed);
}

static bool move_selection(int step, bool demo, Stopwatch pressed) {
  int selected = s_selected + step;
  if (selected < 0 || selected >= s_overview.count) return false;
  end_tween(true);
  s_selected = selected;
  s_to = layout_at_rest(s_overview.count, selected, s_store.look);
  begin_tween(MOVING, step > 0 ? TWEEN_DOWN : TWEEN_UP, demo, pressed);
  return true;
}

static bool step_level(bool demo, Stopwatch pressed) {
  if (s_overview.count == 0) return false;
  int slot = s_overview.habits[s_selected].id;
  if (!habit_cycle_level(&s_store.habits[slot], s_store.anchor, s_today)) return false;
  end_tween(true);
  check_saved(persist_save_days(&s_store, slot));
  rebuild();
  begin_tween(LEVEL_CHANGE, TWEEN_SELECT, demo, pressed);
  return true;
}

// Up and Down pick the option, Select steps through its values.
static void tune(ButtonId button) {
  if (button == BUTTON_ID_SELECT) {
    s_store.look[s_option] = look_next(s_option, s_store.look[s_option]);
    draw_set_look(s_store.look);
    check_saved(persist_save_meta(&s_store));
    show_at_rest(); // the header moves the list
  } else {
    int step = button == BUTTON_ID_DOWN ? 1 : LOOK_OPTIONS - 1;
    s_option = (LookOption)((s_option + step) % LOOK_OPTIONS);
    layer_mark_dirty(s_list);
  }
}

static void show_tuning(bool open) {
  end_tween(true);
  s_tuning = open;
  layer_mark_dirty(s_list);
}

static void start_demo(void) {
  show_tuning(false);
  s_selected = 0;
  show_at_rest();
  demo_start(press);
}

static void begin_tween(Motion motion, TweenKind kind, bool demo, Stopwatch pressed) {
  s_motion = motion;
  s_since_press = pressed;
  hz_tween_begin(kind, demo);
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
  layout_frame(&frame, &s_from, &s_to, progress, s_store.look);
  char tuning[LOOK_TEXT_SIZE];
  if (s_tuning) look_text(s_option, s_store.look[s_option], tuning);
  draw_frame(ctx, &frame, s_tuning ? tuning : NULL, s_notice);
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
  s_to = layout_at_rest(s_overview.count, s_selected, s_store.look);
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

static void on_minute(struct tm *local, TimeUnits changed) {
  int32_t today = local_habit_day();
  if (today == s_today) return;
  end_tween(true);
  s_today = today;
  if (store_advance(&s_store, today)) check_saved(persist_save_all(&s_store));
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
  if (result.reset) {
    s_overview.count = 0; // back to the first habit
    draw_set_look(s_store.look);
    probe_clear();
    persist_wipe();
    check_saved(persist_save_all(&s_store));
  } else if (result.touched) {
    check_saved(persist_save_slots(&s_store, result.touched));
  }
  rebuild();
  APP_LOG(APP_LOG_LEVEL_INFO, "HZ1 settings applied added=%d removed=%d changed=%d", result.added,
          result.removed, result.changed);
  APP_LOG(APP_LOG_LEVEL_INFO, "HZ1 store bytes=%d", persist_bytes(&s_store));
  if (settings.probe == PROBE_MEASURE || settings.probe == PROBE_KEEP) {
    probe_start(settings.probe == PROBE_KEEP);
  }
}

// The texts point into the message: use them before the handler returns.
static SettingsMessage read_message(DictionaryIterator *message) {
  SettingsMessage settings = {0};
  settings.has_format = read_int(message, MESSAGE_KEY_Format, &settings.format);
  read_int(message, MESSAGE_KEY_Reset, &settings.reset);
  read_int(message, MESSAGE_KEY_Probe, &settings.probe);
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
  if (saved) return;
  s_notice = "Not saved";
  if (s_notice_timer) app_timer_cancel(s_notice_timer);
  s_notice_timer = app_timer_register(NOTICE_MS, clear_notice, NULL);
  if (s_list) layer_mark_dirty(s_list);
}

static void clear_notice(void *data) {
  s_notice_timer = NULL;
  s_notice = NULL;
  layer_mark_dirty(s_list);
}
