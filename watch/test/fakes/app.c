#include "app.h"

#include <stdlib.h>

#include "draw.h"
#include "storage_error.h"

#define PRESS_MS 40
#define TAP_FAKE_MS 100
#define REPEAT_AFTER_MS 400 // the firmware's
#define DAY_S 86400
#define TIMERS 2000
#define STALE_BYTE 0xAA
#define MESSAGE_HEADER_BYTES 1 // the count of its fields

typedef struct {
  ClickHandler click;
  uint16_t repeat_ms; // 0 for none
  ClickHandler down;
  ClickHandler up;
  ClickHandler held;
  uint16_t held_ms;
  bool is_down;     // until its hold
  bool is_pressed;  // until its release
  uint32_t down_ms; // for how long
  uint32_t next_ms; // when its next repeat comes
} Button;

struct AppTimer {
  AppTimerCallback callback;
  void *data;
  uint64_t due;
  bool runs;
};

struct DictionaryIterator {
  size_t size; // of its fields
  uint8_t bytes[2048];
};

struct Window {
  Layer *root;
};

struct Layer {
  Layer *parent;
  LayerUpdateProc update;
};

struct AppGlanceReloadSession {
  AppMenu *menu;
};

void (*app_scenario)(void);
bool app_opened;
bool app_open;
Shown shown = {.notice = ""};
Buzzed buzzed;
bool quiet_time;
bool touch_ignored;
bool touch_listened;
PreferredContentSize text_size = PreferredContentSizeLarge;
AppMenu app_menu;
Sent sent;

static Layer s_root;
static Layer s_layer;
static Window s_window = {.root = &s_root};
static bool s_dirty;
static Overview s_overview; // what the next frame reads
static bool s_overview_stale;
static const Metrics *s_metrics; // the last that draw_set_metrics got

static ClickConfigProvider s_configure;
static Button s_buttons[NUM_BUTTONS];

static TouchServiceHandler s_on_touch;
static AppFocusHandlers s_on_focus;

static uint64_t s_uptime;  // in ms; timers and buttons count in it
static int64_t s_clock_ms; // since 1970, in UTC
static TickHandler s_on_tick;
static AppTimer s_timers[TIMERS]; // one for each time a timer started: a handle is never reused
static int s_timer_count;
static uint64_t s_buzz_end;

static AppMessageInboxReceived s_on_message;
static DictionaryIterator s_message;
static uint32_t s_inbox_size; // 0 until the inbox is opened
static DictionaryIterator s_answer;
static uint32_t s_outbox_size;

static void subscribe_buttons(void);
static void hold_buttons(void);
static ClickRecognizerRef recognizer(ButtonId button);
static void add_tuple(DictionaryIterator *message, uint32_t key, TupleType type, const void *value,
                      size_t length);
static DictionaryResult write_field(DictionaryIterator *iter, uint32_t key, TupleType type,
                                    const void *value, size_t length);
static void send_touch(TouchEventType type, int x, int y);
static void draw(void);
static void show(View view, const char *notice);
static bool is_hopping(const Frame *frame);
static void run_timers(void);
static void tick(void);
static void stop_test(const char *reason);

// The app's start and end.

void window_stack_push(Window *window, bool animated) {
  (void)window, (void)animated;
  app_open = app_opened = true;
  s_dirty = true;
  subscribe_buttons();
}

void app_event_loop(void) {
  draw();
  app_scenario();
}

// The window still slides away with what it shows.
Window *window_stack_pop(bool animated) {
  (void)animated;
  app_open = false;
  return &s_window;
}

Window *window_stack_get_top_window(void) {
  return app_open ? &s_window : NULL;
}

void storage_error_run(const Metrics *metrics) {
  shown.metrics = metrics;
  shown.view = STORAGE_ERROR;
}

// Buttons. Setting them again forgets one that is down, as the firmware does.

void window_set_click_config_provider(Window *window, ClickConfigProvider click_config_provider) {
  (void)window;
  s_configure = click_config_provider;
  if (app_open) subscribe_buttons();
}

static void subscribe_buttons(void) {
  memset(s_buttons, 0, sizeof(s_buttons));
  s_configure(NULL);
}

void window_single_click_subscribe(ButtonId button_id, ClickHandler handler) {
  window_single_repeating_click_subscribe(button_id, 0, handler);
}

void window_single_repeating_click_subscribe(ButtonId button_id, uint16_t repeat_interval_ms,
                                             ClickHandler handler) {
  s_buttons[button_id].click = handler;
  s_buttons[button_id].repeat_ms = repeat_interval_ms;
}

void window_raw_click_subscribe(ButtonId button_id, ClickHandler down_handler,
                                ClickHandler up_handler, void *context) {
  if (context) stop_test("the fake has no context for a raw click");
  s_buttons[button_id].down = down_handler;
  s_buttons[button_id].up = up_handler;
}

void window_long_click_subscribe(ButtonId button_id, uint16_t delay_ms, ClickHandler down_handler,
                                 ClickHandler up_handler) {
  if (up_handler) stop_test("the fake has no release after a long click");
  s_buttons[button_id].held = down_handler;
  s_buttons[button_id].held_ms = delay_ms;
}

void press(ButtonId button) {
  hold(button, PRESS_MS);
}

void hold(ButtonId button, uint32_t ms) {
  button_down(button);
  wait_ms(ms);
  button_up(button);
}

// Without a handler for holding it, a button clicks when it goes down, and otherwise when it is let
// go before the hold.
void button_down(ButtonId button) {
  if (!app_open) return;
  Button *b = &s_buttons[button];
  b->is_down = b->is_pressed = true;
  b->down_ms = 0;
  b->next_ms = REPEAT_AFTER_MS;
  if (b->down) b->down(recognizer(button), NULL);
  if (b->is_down && !b->held && b->click) b->click(recognizer(button), NULL);
  draw();
}

void button_up(ButtonId button) {
  Button *b = &s_buttons[button];
  if (!app_open || !b->is_pressed) return;
  bool clicks = b->is_down && b->held && b->click;
  b->is_down = b->is_pressed = false;
  if (b->up) b->up(recognizer(button), NULL);
  if (clicks) b->click(recognizer(button), NULL);
  draw();
}

// One ms more for the buttons that are down.
static void hold_buttons(void) {
  for (int i = 0; i < NUM_BUTTONS; i++) {
    Button *b = &s_buttons[i];
    if (!app_open || !b->is_down) continue;
    b->down_ms++;
    if (b->held) {
      if (b->down_ms < b->held_ms) continue;
      b->is_down = false; // its release does nothing
      b->held(recognizer((ButtonId)i), NULL);
    } else if (b->repeat_ms > 0 && b->down_ms == b->next_ms) {
      b->next_ms += b->repeat_ms;
      b->click(recognizer((ButtonId)i), NULL);
    }
  }
}

static ClickRecognizerRef recognizer(ButtonId button) {
  return &s_buttons[button];
}

ButtonId click_recognizer_get_button_id(ClickRecognizerRef recognizer) {
  return (ButtonId)((Button *)recognizer - s_buttons);
}

// Touch.

void touch_service_subscribe(TouchServiceHandler handler, void *context) {
  if (context) stop_test("the fake has no context for touch");
  s_on_touch = handler;
  touch_listened = true;
}

void touch_service_unsubscribe(void) {
  s_on_touch = NULL;
}

void app_focus_service_subscribe_handlers(AppFocusHandlers handlers) {
  s_on_focus = handlers;
}

void app_focus_service_unsubscribe(void) {
  s_on_focus = (AppFocusHandlers){0};
}

void tap(int x, int y) {
  touch_down(x, y);
  wait_ms(TAP_FAKE_MS);
  touch_up();
}

void touch_down(int x, int y) {
  send_touch(TouchEvent_Touchdown, x, y);
}

void touch_move(int x, int y) {
  send_touch(TouchEvent_PositionUpdate, x, y);
}

void touch_up(void) {
  send_touch(TouchEvent_Liftoff, 0, 0);
}

static void send_touch(TouchEventType type, int x, int y) {
  if (!s_on_touch) return;
  TouchEvent event = {
      .type = type, .non_navigational = touch_ignored, .x = (int16_t)x, .y = (int16_t)y};
  s_on_touch(&event, NULL);
  draw();
}

void lose_focus(void) {
  if (s_on_focus.will_focus) s_on_focus.will_focus(false);
  if (s_on_focus.did_focus) s_on_focus.did_focus(false);
  draw();
}

void uncover(void) {
  if (s_on_focus.will_focus) s_on_focus.will_focus(true);
  draw();
}

void regain_focus(void) {
  if (s_on_focus.did_focus) s_on_focus.did_focus(true);
  draw();
}

// The screen: a frame is drawn only after layer_mark_dirty, and of a layer in the window.

Window *window_create(void) {
  return &s_window;
}

void window_destroy(Window *window) {
  (void)window;
}

void window_set_background_color(Window *window, GColor background_color) {
  (void)window, (void)background_color;
}

Layer *window_get_root_layer(const Window *window) {
  return window->root;
}

Layer *layer_create(GRect frame) {
  (void)frame;
  return &s_layer;
}

void layer_destroy(Layer *layer) {
  (void)layer;
}

GRect layer_get_bounds(const Layer *layer) {
  (void)layer;
  return (GRect){.size = {SCREEN_WIDTH, SCREEN_HEIGHT}};
}

void layer_add_child(Layer *parent, Layer *child) {
  child->parent = parent;
}

void layer_set_update_proc(Layer *layer, LayerUpdateProc update_proc) {
  layer->update = update_proc;
}

void layer_mark_dirty(Layer *layer) {
  if (!layer) stop_test("a layer that doesn't exist is marked dirty");
  s_dirty = true;
}

static void draw(void) {
  if (!s_dirty || s_layer.parent != &s_root) return;
  s_dirty = false;
  s_layer.update(&s_layer, NULL);
}

// In the place of draw.c.

void draw_init(void) {}

// Like the fonts in draw.c, the overview's widths are of the metrics before it.
void draw_set_metrics(const Metrics *metrics) {
  s_metrics = metrics;
  s_overview_stale = true;
}

void draw_deinit(void) {}

void draw_set_overview(const Overview *overview) {
  if (!s_metrics) stop_test("an overview is measured without metrics");
  s_overview_stale = false;
  s_overview = *overview;
}

void draw_frame(GContext *ctx, const Frame *frame, const char *notice) {
  (void)ctx;
  show(LIST, notice);
  shown.list = *frame;
  shown.hopping = is_hopping(frame);
  shown.row = NO_ROW;
  for (int i = 0; i < frame->count; i++) {
    if (frame->rows[i].filled) shown.row = i;
  }
  if (frame->header_line.shown) shown.row = frame->header_line.row; // also when its row is out of view
}

void draw_month(GContext *ctx, int row, const Month *from, const Month *to, bool earlier,
                int32_t progress, const char *notice) {
  (void)ctx;
  show(MONTH, notice);
  shown.progress = progress;
  shown.row = row;
  shown.month = *to;
  shown.month_before = *from;
  shown.earlier = earlier;
}

void draw_opening(GContext *ctx, const Frame *list, int row, const Month *month, int32_t progress,
                  const char *notice) {
  (void)ctx;
  show(OPENING, notice);
  shown.progress = progress;
  shown.row = row;
  shown.list = *list;
  shown.month = *month;
}

static void show(View view, const char *notice) {
  if (s_overview_stale) stop_test("a frame is drawn with widths of other metrics");
  shown.metrics = s_metrics;
  shown.view = view;
  shown.frames++;
  shown.notice = notice ? notice : "";
  shown.overview = s_overview;
}

// The list's header scrolls with the selection: a dot hops when it is further above the line than
// at rest.
static bool is_hopping(const Frame *frame) {
  static Frame rest;
  if (frame->count == 0 || !frame->header_line.shown) return false;
  Layout layout = layout_at_rest(frame->count, 0, HEADER_DOTS, shown.metrics);
  layout_frame(&rest, &layout, &layout, PROGRESS_ONE, HEADER_DOTS, ROW_TODAY);
  int above = rest.header_line.top - rest.header_dots[0].top;
  for (int i = 0; i < frame->count; i++) {
    if (frame->header_line.top - frame->header_dots[i].top != above) return true;
  }
  return false;
}

// Time.

void wait_ms(uint32_t ms) {
  while (ms-- > 0) {
    s_uptime++;
    s_clock_ms++;
    if (s_uptime >= s_buzz_end) buzzed.running = false;
    run_timers();
    if (s_clock_ms % 60000 == 0) tick();
    hold_buttons();
    draw();
  }
}

void set_clock(int32_t date, int hour, int minute, int second) {
  int64_t local = (int64_t)date * DAY_S + hour * 3600 + minute * 60 + second;
  s_clock_ms = (local - UTC_OFFSET_S) * 1000;
  tick();
  draw();
}

static void tick(void) {
  time_t now = fake_time(NULL);
  if (s_on_tick) s_on_tick(fake_localtime(&now), MINUTE_UNIT);
}

void tick_timer_service_subscribe(TimeUnits tick_units, TickHandler handler) {
  if (tick_units != MINUTE_UNIT) stop_test("the fake ticks only on minutes");
  s_on_tick = handler;
}

void tick_timer_service_unsubscribe(void) {
  s_on_tick = NULL;
}

time_t fake_time(time_t *tloc) {
  time_t now = (time_t)(s_clock_ms / 1000);
  if (tloc) *tloc = now;
  return now;
}

struct tm *fake_localtime(const time_t *time) {
  time_t local = *time + UTC_OFFSET_S;
  return gmtime(&local);
}

uint16_t time_ms(time_t *tloc, uint16_t *out_ms) {
  uint16_t ms = (uint16_t)(s_clock_ms % 1000);
  fake_time(tloc);
  if (out_ms) *out_ms = ms;
  return ms;
}

// The next time that it is this late.
time_t clock_to_timestamp(WeekDay day, int hour, int minute) {
  (void)day;
  time_t now = fake_time(NULL) + UTC_OFFSET_S;
  time_t then = now - now % DAY_S + hour * 3600 + minute * 60;
  return (then > now ? then : then + DAY_S) - UTC_OFFSET_S;
}

AppTimer *app_timer_register(uint32_t timeout_ms, AppTimerCallback callback, void *callback_data) {
  if (s_timer_count == TIMERS) stop_test("too many timers for the fake");
  AppTimer *timer = &s_timers[s_timer_count++];
  *timer = (AppTimer){callback, callback_data, s_uptime + timeout_ms, true};
  return timer;
}

// Stricter than the SDK, on purpose: that only says that an elapsed timer needs no cancelling. Here
// it ends the test, as the app must forget a handle once its timer has run.
void app_timer_cancel(AppTimer *timer_handle) {
  if (!timer_handle->runs) stop_test("a timer is cancelled that doesn't run");
  timer_handle->runs = false;
}

static void run_timers(void) {
  for (int i = 0; i < s_timer_count; i++) {
    if (!s_timers[i].runs || s_timers[i].due > s_uptime) continue;
    s_timers[i].runs = false;
    s_timers[i].callback(s_timers[i].data);
  }
}

// Buzzes.

void vibes_cancel(void) {
  buzzed.running = false;
}

void vibes_enqueue_custom_pattern(VibePattern pattern) {
  if (buzzed.running) return; // as on the watch
  buzzed.started++;
  buzzed.running = true;
  buzzed.writes = writes_done();
  buzzed.pattern[0] = '\0';
  s_buzz_end = s_uptime;
  for (uint32_t i = 0; i < pattern.num_segments; i++) {
    size_t used = strlen(buzzed.pattern);
    snprintf(buzzed.pattern + used, sizeof(buzzed.pattern) - used, "%s%u", i > 0 ? " " : "",
             (unsigned)pattern.durations[i]);
    s_buzz_end += pattern.durations[i];
  }
}

bool quiet_time_is_active(void) {
  return quiet_time;
}

PreferredContentSize preferred_content_size(void) {
  return text_size;
}

// Messages.

void add_text(uint32_t key, const char *text) {
  add_field(key, TUPLE_CSTRING, text, strlen(text) + 1);
}

// This computer is little-endian, like the watch.
void add_number(uint32_t key, TupleType type, int bytes, int64_t value) {
  add_field(key, type, &value, (size_t)bytes);
}

void add_field(uint32_t key, TupleType type, const void *value, size_t length) {
  if (s_message.size == 0) memset(s_message.bytes, STALE_BYTE, sizeof(s_message.bytes));
  if (s_message.size + sizeof(Tuple) + length > sizeof(s_message.bytes)) {
    stop_test("too long a message for the fake");
  }
  add_tuple(&s_message, key, type, value, length);
}

static void add_tuple(DictionaryIterator *message, uint32_t key, TupleType type, const void *value,
                      size_t length) {
  Tuple *tuple = (Tuple *)(message->bytes + message->size);
  tuple->key = key;
  tuple->type = type;
  tuple->length = (uint16_t)length;
  memcpy(tuple->value->data, value, length);
  message->size += sizeof(Tuple) + length;
}

int message_size(void) {
  return MESSAGE_HEADER_BYTES + (int)s_message.size;
}

// One that doesn't fit in the inbox is dropped. A message is gone once the app has handled it: a
// text it kept by its pointer shows as garbage.
void send_message(void) {
  if (MESSAGE_HEADER_BYTES + s_message.size <= s_inbox_size) s_on_message(&s_message, NULL);
  memset(s_message.bytes, STALE_BYTE, sizeof(s_message.bytes));
  s_message.size = 0;
  draw();
}

Tuple *dict_find(const DictionaryIterator *iter, const uint32_t key) {
  size_t at = 0;
  while (at < iter->size) {
    Tuple *tuple = (Tuple *)(iter->bytes + at);
    if (tuple->key == key) return tuple;
    at += sizeof(Tuple) + tuple->length;
  }
  return NULL;
}

AppMessageInboxReceived app_message_register_inbox_received(
    AppMessageInboxReceived received_callback) {
  AppMessageInboxReceived before = s_on_message;
  s_on_message = received_callback;
  return before;
}

AppMessageResult app_message_open(const uint32_t size_inbound, const uint32_t size_outbound) {
  s_inbox_size = size_inbound;
  s_outbox_size = size_outbound;
  return APP_MSG_OK;
}

AppMessageResult app_message_outbox_begin(DictionaryIterator **iterator) {
  if (sent.busy) return APP_MSG_BUSY;
  s_answer.size = 0;
  *iterator = &s_answer;
  return APP_MSG_OK;
}

AppMessageResult app_message_outbox_send(void) {
  sent.count++;
  sent.size = MESSAGE_HEADER_BYTES + (int)s_answer.size;
  return APP_MSG_OK;
}

DictionaryResult dict_write_int32(DictionaryIterator *iter, const uint32_t key,
                                  const int32_t value) {
  return write_field(iter, key, TUPLE_INT, &value, sizeof(value));
}

DictionaryResult dict_write_data(DictionaryIterator *iter, const uint32_t key,
                                 const uint8_t *const data, const uint16_t size) {
  return write_field(iter, key, TUPLE_BYTE_ARRAY, data, size);
}

// As in the SDK, a field that doesn't fit in the outbox is left out.
static DictionaryResult write_field(DictionaryIterator *iter, uint32_t key, TupleType type,
                                    const void *value, size_t length) {
  size_t size = MESSAGE_HEADER_BYTES + iter->size + sizeof(Tuple) + length;
  if (size > s_outbox_size) return DICT_NOT_ENOUGH_STORAGE;
  add_tuple(iter, key, type, value, length);
  return DICT_OK;
}

const Tuple *sent_field(uint32_t key) {
  return sent.count > 0 ? dict_find(&s_answer, key) : NULL;
}

// The app menu.

void app_glance_reload(AppGlanceReloadCallback callback, void *context) {
  AppGlanceReloadSession session = {.menu = &app_menu};
  app_menu.updates++;
  app_menu.count = 0;
  callback(&session, ARRAY_LENGTH(app_menu.texts), context);
}

AppGlanceResult app_glance_add_slice(AppGlanceReloadSession *session, AppGlanceSlice slice) {
  AppMenu *menu = session->menu;
  if (menu->count == (int)ARRAY_LENGTH(menu->texts)) stop_test("too many texts for the app menu");
  if (slice.expiration_time != APP_GLANCE_SLICE_NO_EXPIRATION &&
      slice.expiration_time <= fake_time(NULL)) {
    return APP_GLANCE_RESULT_EXPIRES_IN_THE_PAST;
  }
  MenuText *text = &menu->texts[menu->count++];
  snprintf(text->text, sizeof(text->text), "%s", slice.layout.subtitle_template_string);
  text->expires = slice.expiration_time;
  return APP_GLANCE_RESULT_SUCCESS;
}

static void stop_test(const char *reason) {
  printf("%s\n", reason);
  exit(1);
}
