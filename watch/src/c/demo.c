#include "demo.h"

#include "hzlog.h"

#define GROUP_PAUSE_MS 1500
#define LAST_TWEEN_MS 300

typedef struct {
  ButtonId button;
  uint8_t count;
  uint16_t period_ms;
} PressGroup;

// Slow enough for each tween to finish, then fast enough that every press cuts one short.
static const PressGroup S1[] = {
    {BUTTON_ID_DOWN, 5, 600}, {BUTTON_ID_SELECT, 6, 600}, {BUTTON_ID_UP, 5, 600},
    {BUTTON_ID_DOWN, 5, 150}, {BUTTON_ID_UP, 5, 150},
};

static AppTimer *s_timer;
static bool s_running;
static DemoPress s_press;
static int s_group;
static int s_in_group;
static int s_presses;
static uint32_t s_due;

static void press_next(void *data);
static void wait_for(uint32_t ms);
static void wait_for_log(void *data);
static void log_end(void);

void demo_start(DemoPress press) {
  APP_LOG(APP_LOG_LEVEL_INFO, "HZ1 demo start");
  s_press = press;
  s_running = true;
  s_group = 0;
  s_in_group = 0;
  s_presses = 0;
  s_due = now_ms();
  wait_for(GROUP_PAUSE_MS);
}

bool demo_running(void) {
  return s_running;
}

void demo_cancel(void) {
  if (!s_running) return;
  s_running = false;
  if (s_timer) app_timer_cancel(s_timer);
  s_timer = NULL;
  APP_LOG(APP_LOG_LEVEL_INFO, "HZ1 demo cancel");
}

static void press_next(void *data) {
  s_timer = NULL;
  const PressGroup *group = &S1[s_group];
  s_presses++;
  s_press(group->button);
  if (++s_in_group < group->count) {
    wait_for(group->period_ms);
    return;
  }
  s_in_group = 0;
  if (++s_group < (int)ARRAY_LENGTH(S1)) {
    wait_for(GROUP_PAUSE_MS);
  } else {
    s_timer = app_timer_register(LAST_TWEEN_MS, wait_for_log, NULL);
  }
}

// Counted from when the previous press was due, so late timers don't add up.
static void wait_for(uint32_t ms) {
  s_due += ms;
  int32_t left = (int32_t)(s_due - now_ms());
  s_timer = app_timer_register(left > 1 ? (uint32_t)left : 1, press_next, NULL);
}

static void wait_for_log(void *data) {
  s_timer = NULL;
  hz_when_printed(log_end);
}

static void log_end(void) {
  if (!s_running) return;
  s_running = false;
  APP_LOG(APP_LOG_LEVEL_INFO, "HZ1 demo end tweens=%d", s_presses);
}
