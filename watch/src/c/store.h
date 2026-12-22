// The habits and a year of check-ins, in memory and as the bytes written to storage. Pure.
//
// Records, little-endian:
//   meta      8 B: u8 version, u8 zero, u16 anchor day, u8 slot mask, 3 B zero
//   habit i   7 + n B: u8 colour, u8 max level, u16 carry, u16 longest before, u8 n, name (UTF-8)
//   days i   92 B: 368 two-bit levels; day d sits in slot d % 368
//
// The window is the 365 days up to the anchor day. A day that falls out of it is folded into
// `carry` (the run of done days that ends just before the window) and `longest_before` (the
// longest run that ended there), so streaks stay exact without keeping the days.
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define SLOTS 8
#define NAME_BYTES 48
#define WINDOW_DAYS 365
#define RING_SLOTS 368
#define COLOR_UNKNOWN 255

#define STORE_VERSION 1
#define META_BYTES 8
#define HABIT_HEAD_BYTES 7
#define HABIT_BYTES_MAX (HABIT_HEAD_BYTES + NAME_BYTES)
#define DAYS_BYTES (RING_SLOTS / 4)

// What stands above the list: a dot per habit with today's level, or the date.
typedef enum { HEADER_DOTS, HEADER_DATE, HEADER_VALUES } Header;

typedef struct {
  char name[NAME_BYTES + 1];
  uint8_t color; // index in PALETTE, or COLOR_UNKNOWN
  uint8_t max_level;
  uint16_t carry;
  uint16_t longest_before;
  uint8_t days[DAYS_BYTES];
} Habit;

typedef struct {
  uint8_t mask; // bit i: slot i holds a habit
  int32_t anchor;
  Habit habits[SLOTS];
} Store;

#define PALETTE_COUNT 8
// The hue names of ADR 0008, in its order.
extern const char *const PALETTE[PALETTE_COUNT];
uint8_t color_index(const char *hue);

// The sample habits with their last seven days, ending on `today`.
void store_seed(Store *store, int32_t today);
// Fills a slot's name, colour and max level with its first-launch defaults, with no history.
void store_default_habit(Habit *habit, int slot);
bool store_has(const Store *store, int slot);

// Moves the window forward to end on `today`. False when it already ends there or later
// (the clock went back: the anchor stays).
bool store_advance(Store *store, int32_t today);

int capped_level(int level, int max_level);
// The stored level, 0 outside the window ending on `anchor`.
int habit_level(const Habit *habit, int32_t anchor, int32_t day);
// False, changing nothing, when the day is outside the window.
bool habit_set_level(Habit *habit, int32_t anchor, int32_t day, int level);
// Steps the day's level: 0, 1 ... max level, 0. False when the day is outside the window.
bool habit_cycle_level(Habit *habit, int32_t anchor, int32_t day);

void encode_meta(const Store *store, uint8_t out[META_BYTES]);
// Reads anchor and mask. False for another version or length. The bytes written as zero can hold
// the look an earlier build stored; they are ignored.
bool decode_meta(Store *store, const uint8_t *in, int size);
// Returns the number of bytes written.
int encode_habit(const Habit *habit, uint8_t out[HABIT_BYTES_MAX]);
bool decode_habit(Habit *habit, const uint8_t *in, int size);
