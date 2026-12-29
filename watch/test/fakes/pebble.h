// The SDK calls that the app makes without its drawing, for the host tests. storage.h fakes the
// storage, app.c the rest. Signatures, values and the tuple's layout are the SDK's (pebble.h of
// SDK 4.44); what the app doesn't use is left out.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#define ARRAY_LENGTH(array) (sizeof((array)) / sizeof((array)[0]))

// Logging
#define APP_LOG_LEVEL_ERROR 1
#define APP_LOG_LEVEL_WARNING 50
#define APP_LOG_LEVEL_INFO 100
// Prints nothing, but the compiler checks the format.
#define APP_LOG(level, ...) ((void)(level), (void)sizeof(printf(__VA_ARGS__)))

// Storage
#define E_DOES_NOT_EXIST -9

bool persist_exists(uint32_t key);
int persist_read_data(uint32_t key, void *buffer, size_t size);
int persist_write_data(uint32_t key, const void *data, size_t size);
int32_t persist_delete(uint32_t key);

// The clock. The test sets it, in local time, which is always this far ahead of UTC.
#define UTC_OFFSET_S (2 * 3600)

typedef enum { TODAY = 0 } WeekDay;
typedef enum { MINUTE_UNIT = 1 << 1 } TimeUnits;
typedef void (*TickHandler)(struct tm *tick_time, TimeUnits units_changed);

#define time(t) fake_time(t)
#define localtime(t) fake_localtime(t)

time_t fake_time(time_t *tloc);
struct tm *fake_localtime(const time_t *time);
uint16_t time_ms(time_t *tloc, uint16_t *out_ms);
time_t clock_to_timestamp(WeekDay day, int hour, int minute);
void tick_timer_service_subscribe(TimeUnits tick_units, TickHandler handler);
void tick_timer_service_unsubscribe(void);

// Timers
typedef struct AppTimer AppTimer;
typedef void (*AppTimerCallback)(void *data);

AppTimer *app_timer_register(uint32_t timeout_ms, AppTimerCallback callback, void *callback_data);
void app_timer_cancel(AppTimer *timer_handle);

// The screen
typedef struct {
  int16_t x;
  int16_t y;
} GPoint;

typedef struct {
  int16_t w;
  int16_t h;
} GSize;

typedef struct {
  GPoint origin;
  GSize size;
} GRect;

typedef struct {
  uint8_t argb;
} GColor;

typedef struct Font *GFont;

typedef struct GContext GContext;
typedef struct Layer Layer;
typedef void (*LayerUpdateProc)(struct Layer *layer, GContext *ctx);

#define GColorBlack ((GColor){0xC0})

Layer *layer_create(GRect frame);
void layer_destroy(Layer *layer);
GRect layer_get_bounds(const Layer *layer);
void layer_set_update_proc(Layer *layer, LayerUpdateProc update_proc);
void layer_add_child(Layer *parent, Layer *child);
void layer_mark_dirty(Layer *layer);

// Buttons
typedef enum {
  BUTTON_ID_BACK = 0,
  BUTTON_ID_UP,
  BUTTON_ID_SELECT,
  BUTTON_ID_DOWN,
  NUM_BUTTONS
} ButtonId;
typedef void *ClickRecognizerRef;
typedef void (*ClickHandler)(ClickRecognizerRef recognizer, void *context);
typedef void (*ClickConfigProvider)(void *context);

ButtonId click_recognizer_get_button_id(ClickRecognizerRef recognizer);
void window_single_click_subscribe(ButtonId button_id, ClickHandler handler);
void window_single_repeating_click_subscribe(ButtonId button_id, uint16_t repeat_interval_ms,
                                             ClickHandler handler);
void window_long_click_subscribe(ButtonId button_id, uint16_t delay_ms, ClickHandler down_handler,
                                 ClickHandler up_handler);
void window_raw_click_subscribe(ButtonId button_id, ClickHandler down_handler,
                                ClickHandler up_handler, void *context);

// The window
typedef struct Window Window;

Window *window_create(void);
void window_destroy(Window *window);
void window_set_background_color(Window *window, GColor background_color);
void window_set_click_config_provider(Window *window, ClickConfigProvider click_config_provider);
struct Layer *window_get_root_layer(const Window *window);
void window_stack_push(Window *window, bool animated);
Window *window_stack_pop(bool animated);
Window *window_stack_get_top_window(void);
void app_event_loop(void);

// Touch
typedef enum TouchEventType {
  TouchEvent_Touchdown,
  TouchEvent_Liftoff,
  TouchEvent_PositionUpdate,
} TouchEventType;

typedef struct TouchEvent {
  TouchEventType type : 8;
  bool non_navigational;
  int16_t x;
  int16_t y;
} TouchEvent;
typedef void (*TouchServiceHandler)(const TouchEvent *event, void *context);
typedef void (*AppFocusHandler)(bool in_focus);
typedef struct {
  AppFocusHandler will_focus;
  AppFocusHandler did_focus;
} AppFocusHandlers;

void touch_service_subscribe(TouchServiceHandler handler, void *context);
void touch_service_unsubscribe(void);
void app_focus_service_subscribe_handlers(AppFocusHandlers handlers);
void app_focus_service_unsubscribe(void);

// Buzzes
typedef struct {
  const uint32_t *durations;
  uint32_t num_segments;
} VibePattern;

void vibes_cancel(void);
void vibes_enqueue_custom_pattern(VibePattern pattern);
bool quiet_time_is_active(void);

// The watch's text size
typedef enum {
  PreferredContentSizeSmall,
  PreferredContentSizeMedium,
  PreferredContentSizeLarge,
  PreferredContentSizeExtraLarge,
} PreferredContentSize;

PreferredContentSize preferred_content_size(void);

// Messages from and to the phone. The numbers are package.json's.
enum {
  MESSAGE_KEY_Name = 10100,
  MESSAGE_KEY_Color = 10116,
  MESSAGE_KEY_MaxLevel = 10132,
  MESSAGE_KEY_Format = 10148,
  MESSAGE_KEY_Header = 10149,
  MESSAGE_KEY_BackupStep = 10151,
  MESSAGE_KEY_BackupRun = 10152,
  MESSAGE_KEY_BackupAt = 10153,
  MESSAGE_KEY_BackupNext = 10154,
  MESSAGE_KEY_BackupState = 10155,
  MESSAGE_KEY_BackupResult = 10156,
  MESSAGE_KEY_BackupData = 10157,
  MESSAGE_KEY_WeekStart = 10158,
  MESSAGE_KEY_ListDays = 10159,
  MESSAGE_KEY_TextSize = 10160
};

typedef enum {
  TUPLE_BYTE_ARRAY = 0,
  TUPLE_CSTRING = 1,
  TUPLE_UINT = 2,
  TUPLE_INT = 3,
} TupleType;

typedef struct __attribute__((__packed__)) {
  uint32_t key;
  TupleType type : 8;
  uint16_t length; // of the value, in bytes
  union {
    uint8_t data[0];
    char cstring[0];
    uint8_t uint8;
    uint16_t uint16;
    uint32_t uint32;
    int8_t int8;
    int16_t int16;
    int32_t int32;
  } value[];
} Tuple;

typedef struct DictionaryIterator DictionaryIterator;
typedef enum { APP_MSG_OK = 0, APP_MSG_BUSY = 1 << 6 } AppMessageResult;
typedef enum { DICT_OK = 0, DICT_NOT_ENOUGH_STORAGE = 1 << 1 } DictionaryResult;
typedef void (*AppMessageInboxReceived)(DictionaryIterator *iterator, void *context);

Tuple *dict_find(const DictionaryIterator *iter, const uint32_t key);
DictionaryResult dict_write_int32(DictionaryIterator *iter, const uint32_t key,
                                  const int32_t value);
DictionaryResult dict_write_data(DictionaryIterator *iter, const uint32_t key,
                                 const uint8_t *const data, const uint16_t size);
AppMessageResult app_message_outbox_begin(DictionaryIterator **iterator);
AppMessageResult app_message_outbox_send(void);
AppMessageResult app_message_open(const uint32_t size_inbound, const uint32_t size_outbound);
AppMessageInboxReceived app_message_register_inbox_received(
    AppMessageInboxReceived received_callback);

// The app menu
typedef uint32_t PublishedId;

#define APP_GLANCE_SLICE_NO_EXPIRATION ((time_t)0)
#define APP_GLANCE_SLICE_DEFAULT_ICON ((PublishedId)0)

typedef struct AppGlanceSliceLayout {
  PublishedId icon;
  const char *subtitle_template_string;
} AppGlanceSliceLayout;

typedef struct AppGlanceSlice {
  AppGlanceSliceLayout layout;
  time_t expiration_time;
} AppGlanceSlice;

typedef enum AppGlanceResult {
  APP_GLANCE_RESULT_SUCCESS = 0,
  APP_GLANCE_RESULT_EXPIRES_IN_THE_PAST = 1 << 4,
} AppGlanceResult;

typedef struct AppGlanceReloadSession AppGlanceReloadSession;
typedef void (*AppGlanceReloadCallback)(AppGlanceReloadSession *session, size_t limit,
                                        void *context);

AppGlanceResult app_glance_add_slice(AppGlanceReloadSession *session, AppGlanceSlice slice);
void app_glance_reload(AppGlanceReloadCallback callback, void *context);
