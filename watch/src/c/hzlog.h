// The spike's measurements: frame times per tween and the lowest free heap, as `HZ1` lines
// that tools/hz-summary.mjs reads. Lines are kept in memory while tweens run and printed when
// none has run for a while, so logging never falls inside a measured frame.
#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef enum { TWEEN_DOWN, TWEEN_UP, TWEEN_SELECT } TweenKind;

// Milliseconds since some moment; only differences mean anything.
uint32_t now_ms(void);

void hz_start(void);
void hz_day(void);
void hz_tween_begin(TweenKind kind, bool demo, uint32_t press);
// One drawn frame of the running tween: when it started and how long the drawing took.
void hz_frame(uint32_t start, uint32_t draw);
void hz_tween_end(bool cut);
// Calls `done` once everything so far is printed.
void hz_when_printed(void (*done)(void));
