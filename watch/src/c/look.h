// The look's options that the tuning overlay switches on the watch, and their values. Pure.
// The first value of each is the design's; `look` arrays hold a value per LookOption.
#pragma once
#include <stdint.h>

typedef enum {
  LOOK_NAME,
  LOOK_LETTERS,
  LOOK_DIMMING,
  LOOK_STREAK,
  LOOK_HALF,
  LOOK_TITLE,
  LOOK_OPTIONS
} LookOption;

typedef enum { NAME_17, NAME_16, NAME_18, NAME_VALUES } NameLook; // Barlow; bold is 1 px larger
typedef enum {
  LETTERS_PIXEL_10,
  LETTERS_GOTHIC_14,
  LETTERS_BARLOW_12,
  LETTERS_BARLOW_14,
  LETTERS_PIXEL_8,
  LETTERS_PIXEL_16,
  LETTERS_VALUES
} LettersLook;
typedef enum { DIMMING_ON, DIMMING_OFF, DIMMING_VALUES } DimmingLook; // the letters before today
typedef enum {
  STREAK_PIXEL_10,
  STREAK_GOTHIC_14,
  STREAK_GOTHIC_18,
  STREAK_BARLOW_14,
  STREAK_BARLOW_16,
  STREAK_PIXEL_16,
  STREAK_VALUES
} StreakLook;
typedef enum { HALF_LEFT, HALF_BOTTOM, HALF_SMALL_DOT, HALF_INNER_DOT, HALF_VALUES } HalfLook;
typedef enum { TITLE_26, TITLE_28, TITLE_32, TITLE_VALUES } TitleLook;

int look_values(LookOption option);
// The value after this one; the first again after the last.
uint8_t look_next(LookOption option, uint8_t value);
// The overlay's line, such as "Days: Gothic 14".
#define LOOK_TEXT_SIZE 24
void look_text(LookOption option, uint8_t value, char out[LOOK_TEXT_SIZE]);
