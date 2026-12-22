// The look's options that the tuning overlay switches on the watch, and their values. Pure.
// The first value of each is the default; `look` arrays hold a value per LookOption.
#pragma once
#include <stdint.h>

// Stored with the values. Raise it when they change meaning: a look stored under another version
// is dropped for the default one. Earlier builds wrote 0 to 7 in its place.
#define LOOK_VERSION 8

typedef enum { LOOK_HEADER, LOOK_LINE, LOOK_FONTS, LOOK_OPTIONS } LookOption;

// What stands above the list. The dots are one per habit, with today's level. A title comes with
// the date; a list of four habits or fewer has room for a large one, which shrinks when the list
// scrolls. An empty list shows the large title whatever the value.
typedef enum {
  HEADER_DOTS_STAY,   // in one place, while the rows scroll away below them
  HEADER_DOTS_SCROLL, // away with the list, as the date and the title do
  HEADER_DATE,
  HEADER_SMALL_TITLE,
  HEADER_VALUES
} HeaderLook;
// A line under the selected habit's dot, only with the dots that stay.
typedef enum { LINE_COLOR, LINE_WHITE, LINE_OFF, LINE_VALUES } LineLook; // the habit's colour
// Every font below the title, together; draw.c lists them. The two Gothic looks differ in the
// size of the streak.
typedef enum { FONTS_GOTHIC_18, FONTS_GOTHIC_14, FONTS_BARLOW, FONTS_VALUES } FontsLook;

int look_values(LookOption option);
// The value after this one; the first again after the last.
uint8_t look_next(LookOption option, uint8_t value);
// The overlay's line, such as "Look: Barlow".
#define LOOK_TEXT_SIZE 24
void look_text(LookOption option, uint8_t value, char out[LOOK_TEXT_SIZE]);
