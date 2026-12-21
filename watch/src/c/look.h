// The look's options that the tuning overlay switches on the watch, and their values. Pure.
// The first value of each is the default; `look` arrays hold a value per LookOption.
#pragma once
#include <stdint.h>

// Stored with the values. Raise it when they change meaning: a look stored under another version
// is dropped for the default one. Earlier builds wrote 0 to 2 in its place.
#define LOOK_VERSION 3

typedef enum { LOOK_NAME, LOOK_DATE, LOOK_DOTS, LOOK_STREAK, LOOK_DIMMING, LOOK_OPTIONS } LookOption;

// A size is a collapsed row's; draw.c pairs it with the selected row's bold.
typedef enum {
  NAME_BARLOW_17,
  NAME_BARLOW_MEDIUM_18,
  NAME_GOTHIC_18,
  NAME_GOTHIC_24,
  NAME_PLEX_17,
  NAME_FIRA_18,
  NAME_SAIRA_17,
  NAME_ROBOTO_18,
  NAME_SOFIA_19,
  NAME_JERSEY_20,
  NAME_VALUES
} NameLook;
typedef enum { DATE_PIXEL_16, DATE_PIXEL_12, DATE_GOTHIC_14, DATE_GOTHIC_18, DATE_VALUES } DateLook;
typedef enum { DOTS_10_14, DOTS_10_12, DOTS_8_12, DOTS_12_14, DOTS_VALUES } DotsLook; // past, today
typedef enum { STREAK_BARLOW_16, STREAK_GOTHIC_14, STREAK_VALUES } StreakLook;
typedef enum { DIMMING_OFF, DIMMING_ON, DIMMING_VALUES } DimmingLook; // the letters before today

int look_values(LookOption option);
// The value after this one; the first again after the last.
uint8_t look_next(LookOption option, uint8_t value);
// The overlay's line, such as "Date: Gothic 14".
#define LOOK_TEXT_SIZE 24
void look_text(LookOption option, uint8_t value, char out[LOOK_TEXT_SIZE]);
