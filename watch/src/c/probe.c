#include "probe.h"

#include <pebble.h>

#define KEY_FIRST 1000
#define BLOCK_BYTES PERSIST_DATA_MAX_LENGTH
#define BLOCKS_MAX 8192 // stops the probe if the storage never fills up
#define BLOCKS_PER_STEP 16
#define TOP_UP_KEYS 9 // the kept blocks smaller than BLOCK_BYTES, at most
#define STEP_MS 10

static uint8_t s_block[BLOCK_BYTES];
static AppTimer *s_timer;
static bool s_keep;
static bool s_fill_after_delete;
static int s_blocks; // stored, at KEY_FIRST and up without a gap

static void fill_step(void *data);
static void finish_fill(int code);
static void top_up(void);
static void delete_step(void *data);
static void delete_blocks(int count);
static int count_blocks(void);
static void next_step(AppTimerCallback step);

void probe_start(bool keep) {
  s_keep = keep;
  s_fill_after_delete = true;
  s_blocks = count_blocks();
  next_step(delete_step);
}

void probe_clear(void) {
  s_fill_after_delete = false;
  s_blocks = count_blocks();
  if (s_blocks == 0) return;
  delete_blocks(TOP_UP_KEYS + BLOCKS_PER_STEP);
  next_step(delete_step);
}

static void delete_step(void *data) {
  s_timer = NULL;
  delete_blocks(BLOCKS_PER_STEP);
  if (s_blocks > 0) {
    next_step(delete_step);
    return;
  }
  APP_LOG(APP_LOG_LEVEL_INFO, "probe blocks deleted");
  if (s_fill_after_delete) {
    s_fill_after_delete = false;
    memset(s_block, 0xA5, sizeof(s_block));
    next_step(fill_step);
  }
}

static void fill_step(void *data) {
  s_timer = NULL;
  for (int i = 0; i < BLOCKS_PER_STEP; i++) {
    int code = s_blocks < BLOCKS_MAX
                   ? persist_write_data(KEY_FIRST + s_blocks, s_block, BLOCK_BYTES)
                   : 0;
    if (code != BLOCK_BYTES) {
      finish_fill(code);
      return;
    }
    s_blocks++;
  }
  next_step(fill_step);
}

static void finish_fill(int code) {
  APP_LOG(APP_LOG_LEVEL_INFO, "HZ1 store probe bytes=%d keys=%d max=%d err=%d",
          s_blocks * BLOCK_BYTES, s_blocks, (int)persist_get_max_size(), code);
  if (s_keep) {
    top_up();
  } else {
    next_step(delete_step);
  }
}

// What is left is less than a block, and could still take a small record.
static void top_up(void) {
  for (int size = BLOCK_BYTES / 2; size > 0; size /= 2) {
    if (persist_write_data(KEY_FIRST + s_blocks, s_block, (size_t)size) == size) s_blocks++;
  }
}

// From the last one back, so an interrupted run leaves no gap for count_blocks to stop at.
static void delete_blocks(int count) {
  for (; count > 0 && s_blocks > 0; count--) persist_delete(KEY_FIRST + --s_blocks);
}

static int count_blocks(void) {
  int low = 0;
  int high = BLOCKS_MAX + TOP_UP_KEYS;
  while (low < high) {
    int middle = (low + high) / 2;
    if (persist_exists(KEY_FIRST + middle)) {
      low = middle + 1;
    } else {
      high = middle;
    }
  }
  return low;
}

static void next_step(AppTimerCallback step) {
  if (s_timer) app_timer_cancel(s_timer);
  s_timer = app_timer_register(STEP_MS, step, NULL);
}
