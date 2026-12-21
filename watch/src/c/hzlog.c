#include "hzlog.h"

#include <pebble.h>

#include "days.h"

#define FRAMES_MAX 256
#define TWEENS_MAX 32
#define FRAME_STATS_MAX 64
#define FRAME_MS 33
#define IDLE_MS 300 // no tween for this long: print
#define LINE_MS 5   // between two lines, so a press gets in between

typedef struct {
  uint16_t t;
  uint16_t gap;
  uint16_t draw;
} FrameTime;

typedef struct {
  uint16_t number;
  uint8_t kind;
  bool demo;
  bool cut;
  uint32_t press;
  uint32_t last_start;
  uint16_t frames; // drawn, of which the last `lost` weren't kept
  uint16_t lost;
  uint32_t heap_low;
} Tween;

static const char *const KINDS[] = {"down", "up", "select"};

// Two queues, printed from their heads: a tween's frames are the next `frames - lost` ones.
static FrameTime s_frames[FRAMES_MAX];
static int s_frame_head, s_frame_count;
static Tween s_tweens[TWEENS_MAX];
static int s_tween_head, s_tween_count;

static bool s_running;
static bool s_kept; // the running tween has a place in the queue
static uint16_t s_number;
static int s_printed_frames; // of the tween at the head
static int s_lost_tween_frames;
static AppTimer *s_timer;
static void (*s_when_printed)(void);

static void print_next(void *data);
static void print_frame(const Tween *tween, int i);
static void print_tween(const Tween *tween);
static FrameTime *frame_at(int i);
static uint16_t median(uint16_t *values, int count);
static uint16_t largest(const uint16_t *values, int count);
static void schedule(uint32_t ms);

uint32_t now_ms(void) {
  time_t seconds;
  uint16_t ms;
  time_ms(&seconds, &ms);
  return (uint32_t)seconds * 1000 + ms;
}

void hz_start(void) {
  size_t free = heap_bytes_free();
  APP_LOG(APP_LOG_LEVEL_INFO, "HZ1 start arm=c heap=%d total=%d xs=na", (int)free,
          (int)(free + heap_bytes_used()));
}

void hz_day(void) {
  time_t now = time(NULL);
  struct tm *local = localtime(&now);
  char today[ISO_DATE_SIZE];
  format_iso_date(
      habit_day(local->tm_year + 1900, local->tm_mon + 1, local->tm_mday, local->tm_hour), today);
  char stamp[20];
  strftime(stamp, sizeof(stamp), "%Y-%m-%dT%H:%M", local);
  APP_LOG(APP_LOG_LEVEL_INFO, "HZ1 day today=%s local=%s", today, stamp);
}

void hz_tween_begin(TweenKind kind, bool demo, uint32_t press) {
  if (s_timer) app_timer_cancel(s_timer);
  s_timer = NULL;
  s_running = true;
  s_number++;
  s_kept = s_tween_count < TWEENS_MAX;
  if (!s_kept) return;
  s_tweens[(s_tween_head + s_tween_count++) % TWEENS_MAX] = (Tween){
      .number = s_number, .kind = kind, .demo = demo, .press = press, .last_start = press,
      .heap_low = UINT32_MAX};
}

void hz_frame(uint32_t start, uint32_t draw) {
  if (!s_running) return;
  if (!s_kept) {
    s_lost_tween_frames++;
    return;
  }
  Tween *tween = &s_tweens[(s_tween_head + s_tween_count - 1) % TWEENS_MAX];
  if (s_frame_count < FRAMES_MAX) {
    s_frames[(s_frame_head + s_frame_count++) % FRAMES_MAX] = (FrameTime){
        .t = (uint16_t)(start - tween->press),
        .gap = (uint16_t)(start - tween->last_start),
        .draw = (uint16_t)draw};
  } else {
    tween->lost++;
  }
  tween->frames++;
  tween->last_start = start;
  uint32_t free = heap_bytes_free();
  if (free < tween->heap_low) tween->heap_low = free;
}

void hz_tween_end(bool cut) {
  if (!s_running) return;
  s_running = false;
  if (s_kept) s_tweens[(s_tween_head + s_tween_count - 1) % TWEENS_MAX].cut = cut;
  schedule(IDLE_MS);
}

void hz_when_printed(void (*done)(void)) {
  s_when_printed = done;
  if (!s_running && !s_timer) schedule(LINE_MS);
}

// One line per call; the timer brings the next one.
static void print_next(void *data) {
  s_timer = NULL;
  if (s_tween_count == 0) {
    if (s_lost_tween_frames > 0) {
      APP_LOG(APP_LOG_LEVEL_INFO, "HZ1 lost frames=%d", s_lost_tween_frames);
      s_lost_tween_frames = 0;
    }
    void (*done)(void) = s_when_printed;
    s_when_printed = NULL;
    if (done) done();
    return;
  }
  const Tween *tween = &s_tweens[s_tween_head];
  int kept = tween->frames - tween->lost;
  if (s_printed_frames < kept) {
    print_frame(tween, s_printed_frames++);
  } else {
    print_tween(tween);
    s_frame_head = (s_frame_head + kept) % FRAMES_MAX;
    s_frame_count -= kept;
    s_tween_head = (s_tween_head + 1) % TWEENS_MAX;
    s_tween_count--;
    s_printed_frames = 0;
  }
  schedule(LINE_MS);
}

static void print_frame(const Tween *tween, int i) {
  const FrameTime *frame = frame_at(i);
  APP_LOG(APP_LOG_LEVEL_INFO, "HZ1 f n=%d i=%d t=%d gap=%d draw=%d", tween->number, i, frame->t,
          frame->gap, frame->draw);
}

static void print_tween(const Tween *tween) {
  static uint16_t gaps[FRAME_STATS_MAX];
  static uint16_t draws[FRAME_STATS_MAX];
  const char *kind = KINDS[tween->kind];
  const char *src = tween->demo ? "demo" : "btn";
  int kept = tween->frames - tween->lost;
  if (kept > FRAME_STATS_MAX) kept = FRAME_STATS_MAX;
  if (kept == 0) {
    // Cut before its first frame.
    APP_LOG(APP_LOG_LEVEL_INFO,
            "HZ1 tw n=%d kind=%s src=%s cut=%d frames=0 dur=0 gap=na/na draw=na/na drop=0 lat=na",
            tween->number, kind, src, tween->cut);
    return;
  }
  int dropped = 0;
  for (int i = 0; i < kept; i++) {
    const FrameTime *frame = frame_at(i);
    gaps[i] = frame->gap;
    draws[i] = frame->draw;
    int missed = (frame->gap + FRAME_MS / 2) / FRAME_MS - 1;
    if (i > 0 && missed > 0) dropped += missed;
  }
  int latency = gaps[0];
  // The first gap is the latency; it only stands in for the gaps when there is no other.
  int first = kept > 1 ? 1 : 0;
  int gap_max = largest(gaps + first, kept - first);
  int draw_max = largest(draws, kept);
  APP_LOG(APP_LOG_LEVEL_INFO,
          "HZ1 tw n=%d kind=%s src=%s cut=%d frames=%d dur=%d gap=%d/%d draw=%d/%d drop=%d lat=%d",
          tween->number, kind, src, tween->cut, tween->frames,
          (int)(tween->last_start - tween->press), median(gaps + first, kept - first), gap_max,
          median(draws, kept), draw_max, dropped, latency);
  APP_LOG(APP_LOG_LEVEL_INFO, "HZ1 heap low=%d n=%d", (int)tween->heap_low, tween->number);
  if (tween->lost > 0) APP_LOG(APP_LOG_LEVEL_INFO, "HZ1 lost frames=%d", tween->lost);
}

static FrameTime *frame_at(int i) {
  return &s_frames[(s_frame_head + i) % FRAMES_MAX];
}

// Sorts the values.
static uint16_t median(uint16_t *values, int count) {
  for (int i = 1; i < count; i++) {
    uint16_t value = values[i];
    int at = i;
    for (; at > 0 && values[at - 1] > value; at--) values[at] = values[at - 1];
    values[at] = value;
  }
  return values[(count - 1) / 2];
}

static uint16_t largest(const uint16_t *values, int count) {
  uint16_t max = 0;
  for (int i = 0; i < count; i++) {
    if (values[i] > max) max = values[i];
  }
  return max;
}

static void schedule(uint32_t ms) {
  if (s_timer) app_timer_cancel(s_timer);
  s_timer = app_timer_register(ms, print_next, NULL);
}
