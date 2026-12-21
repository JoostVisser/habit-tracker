// The look's options that the tuning overlay switches on the watch, and their values. Pure.
// The first value of each is the default; `look` arrays hold a value per LookOption.
#pragma once
#include <stdint.h>

// Stored with the values. Raise it when they change meaning: a look stored under another version
// is dropped for the default one. Earlier builds wrote 0 to 3 in its place.
#define LOOK_VERSION 4

typedef enum { LOOK_NAME, LOOK_DOTS, LOOK_DIMMING, LOOK_OPTIONS } LookOption;

// A size is a collapsed row's; draw.c pairs it with the selected row's font.
typedef enum {
  NAME_GOTHIC_BOLD_18,
  NAME_PT_NARROW_21,
  NAME_UBUNTU_20,
  NAME_BARLOW_SEMIBOLD_16,
  NAME_SAIRA_SEMIBOLD_17,
  NAME_CARLITO_BOLD_17,
  NAME_PT_NARROW_18,
  NAME_BARLOW_17,
  NAME_GOTHIC_18,
  NAME_JERSEY_20,
  NAME_VALUES
} NameLook;
typedef enum { DOTS_10_12, DOTS_10_14, DOTS_8_12, DOTS_12_14, DOTS_VALUES } DotsLook; // past, today
typedef enum { DIMMING_ON, DIMMING_OFF, DIMMING_VALUES } DimmingLook; // the letters before today

int look_values(LookOption option);
// The value after this one; the first again after the last.
uint8_t look_next(LookOption option, uint8_t value);
// The overlay's line, such as "Name: Gothic 18".
#define LOOK_TEXT_SIZE 24
void look_text(LookOption option, uint8_t value, char out[LOOK_TEXT_SIZE]);
