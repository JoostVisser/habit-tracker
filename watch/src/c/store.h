// The habits and their last year of check-ins, in memory and as the bytes written to storage. Pure.
//
// Records, little-endian:
//   meta     10 B: u8 version, u8 header, u8 side in use, u32 id of what is stored there, u8 week start,
//             u8 list days, u8 text size
//   habit   103 + n B: u8 version, u8 colour, u8 max level, u16 anchor day, u16 start day,
//             u16 carry, u16 longest before, 92 B days, name (UTF-8, n bytes)
//   days     368 two-bit levels; day d sits in place d % 368
//
// A full day is stored as 2, also when the max level is 1, so a change of the max level never has to
// touch a day. A 1 is a half day; it shows as full while the max level is 1.
//
// A habit's window is the 365 days up to its anchor: the last day a level was set, or the day the
// habit was added. A day that falls out of the window is folded into `carry` (the run of done days
// that ends just before the window) and `longest_before` (the longest run that ended there), so
// streaks stay exact without the days. The days themselves go to the archive (archive.h).
//
// A habit's start is the day it was added, or an earlier done day that has left the window. Its first
// day (`habit_since`) can be earlier still: a day before the start that was filled in. That tells
// "not done" from "didn't have this habit yet" when looking back at a month.
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define SLOTS 10
#define NAME_BYTES 48
#define WINDOW_DAYS 365
#define RING_SLOTS 368
#define COLOR_UNKNOWN 255

#define DAYS_BYTES (RING_SLOTS / 4)
#define STORE_VERSION 3
#define META_BYTES 10
#define HABIT_FIXED_BYTES (11 + DAYS_BYTES)
#define HABIT_BYTES_MAX (HABIT_FIXED_BYTES + NAME_BYTES)

// What stands above the list: a dot per habit with today's level, or nothing. HEADER_NONE has the number
// that was the date's until 2026-12-29.
typedef enum { HEADER_DOTS, HEADER_NONE, HEADER_VALUES } Header;

// The weekday that weeks start on, in the month and in the list's "This week", as weekday() numbers
// them. Any other is none.
typedef enum { WEEK_FROM_MONDAY = 0, WEEK_FROM_SATURDAY = 5, WEEK_FROM_SUNDAY = 6 } WeekStart;

// The days of the list's selected habit: the last seven, or the week that today is in.
typedef enum { LIST_LAST_DAYS, LIST_THIS_WEEK, LIST_VALUES } ListDays;

// The app's text size: the watch's own, or always the same one (metrics.h).
typedef enum { TEXT_AUTO, TEXT_SMALLER, TEXT_REGULAR, TEXT_LARGER, TEXT_VALUES } TextSize;

// What storage keeps besides the habits.
typedef struct {
  uint8_t header; // a Header
  uint8_t side;   // the place in storage that is in use, 0 or 1
  uint32_t id;    // tells one set of stored habits from another; 0 for one from before there were ids
  uint8_t week_start; // a WeekStart
  uint8_t list_days;  // a ListDays
  uint8_t text_size;  // a TextSize
} Meta;

typedef struct {
  char name[NAME_BYTES + 1];
  uint8_t color; // index in PALETTE, or COLOR_UNKNOWN
  uint8_t max_level;
  int32_t anchor; // the window's last day
  // The day it was added, or an earlier done day that has left the window; never after the anchor.
  int32_t start;
  uint16_t carry;
  uint16_t longest_before;
  uint8_t days[DAYS_BYTES];
} Habit;

typedef struct {
  uint16_t mask;       // bit i: slot i holds a habit
  uint16_t unreadable; // bit i: slot i holds a record that can't be read; not in mask
  uint8_t header;      // a Header
  uint8_t week_start;  // a WeekStart
  uint8_t list_days;   // a ListDays
  uint8_t text_size;   // a TextSize
  Habit habits[SLOTS];
} Store;

#define PALETTE_COUNT 8
// The hue names of ADR 0008, in its order.
extern const char *const PALETTE[PALETTE_COUNT];
uint8_t color_index(const char *hue);

// A new habit in this slot: its colour, one step a day, added on `today`, without days. The name is
// still empty.
void store_default_habit(Habit *habit, int slot, int32_t today);
bool store_has(const Store *store, int slot);

// The stored level of a full day, whatever the habit's max level.
#define LEVEL_FULL 2
// In place of a level, for a day that has none: a speck.
#define DAY_AHEAD (-1)  // after today
#define DAY_BEFORE (-2) // before the habit's first day, or it can't be read

int capped_level(int level, int max_level);
// A day's level in 368 two-bit places, whether the window has that day or not.
int ring_level(const uint8_t days[DAYS_BYTES], int32_t day);
void ring_set_level(uint8_t days[DAYS_BYTES], int32_t day, int level);
// The window's first day: the oldest one that is stored and can be changed.
int32_t window_first_day(const Habit *habit);
// The habit's first day: the earliest done day in the window when that is before the start, or else
// the start. Clearing that day moves it on again.
int32_t habit_since(const Habit *habit);
// The stored level, 0 outside the window.
int habit_level(const Habit *habit, int32_t day);
// A day after the anchor moves the window there. False, changing nothing, when the day is before
// the window.
bool habit_set_level(Habit *habit, int32_t day, int level);
// Steps a day: empty, half (only when the max level is 2), full (LEVEL_FULL), empty. False when the
// day is before the window.
bool habit_cycle_level(Habit *habit, int32_t day);

bool is_week_start(int32_t day);
void encode_meta(const Meta *meta, uint8_t out[META_BYTES]);
// False for another version, size or side. An earlier build's two bytes, version and header, are side
// 0 with id 0. What a shorter one lacks, and an unknown value, gives that choice's default: HEADER_DOTS,
// WEEK_FROM_MONDAY, LIST_LAST_DAYS, TEXT_AUTO. Bytes after the last one are a later build's.
bool decode_meta(Meta *meta, const uint8_t *in, int size);
// Returns the number of bytes written.
int encode_habit(const Habit *habit, uint8_t out[HABIT_BYTES_MAX]);
// False for another version, a size that can't be right, or no name. An unknown colour becomes
// COLOR_UNKNOWN, the max level is clamped to 1..2, and a start after the anchor becomes the anchor.
bool decode_habit(Habit *habit, const uint8_t *in, int size);
