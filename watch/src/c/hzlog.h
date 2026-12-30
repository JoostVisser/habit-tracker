// The frame timer, a developer tool: only a build with HABITY_TIMING in its environment has it.
// It logs frame times per tween and the lowest free heap, as `HZ1` lines that
// tools/hz-summary.mjs reads. Lines are kept in memory while tweens run and printed when none has
// run for a while, so logging never falls inside a measured frame.
#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef enum {
  TWEEN_DOWN,
  TWEEN_UP,
  TWEEN_SELECT,
  TWEEN_OPEN,
  TWEEN_CLOSE,
  TWEEN_MONTH,
  TWEEN_HOP
} TweenKind;

#if HABITY_TIMING
void hz_start(void);
void hz_day(void);
void hz_store(int bytes);
void hz_tween_begin(TweenKind kind);
// One drawn frame of the running tween: when it started, in ms since the press, and how long
// the drawing took.
void hz_frame(uint32_t start, uint32_t draw);
void hz_tween_end(bool cut);
#else
static inline void hz_start(void) {}
static inline void hz_day(void) {}
static inline void hz_store(int bytes) { (void)bytes; }
static inline void hz_tween_begin(TweenKind kind) { (void)kind; }
static inline void hz_frame(uint32_t start, uint32_t draw) { (void)start, (void)draw; }
static inline void hz_tween_end(bool cut) { (void)cut; }
#endif
