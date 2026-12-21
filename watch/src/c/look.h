// The look's options that the tuning overlay switches on the watch, and their values. Pure.
// The first value of each is the default; `look` arrays hold a value per LookOption.
#pragma once
#include <stdint.h>

// Stored with the values. Raise it when they change meaning: a look stored under another version
// is dropped for the default one. Earlier builds wrote 0 to 5 in its place.
#define LOOK_VERSION 6

typedef enum { LOOK_HEADER, LOOK_FONTS, LOOK_DOTS, LOOK_OPTIONS } LookOption;

// What stands above the list. A title comes with the date. The small one's place is taken from the
// start by a list of five habits or more, a shorter one keeps the large title; the large title
// shrinks once the list scrolls. An empty list shows the large title whatever the value.
typedef enum {
  HEADER_DATE,
  HEADER_DOTS, // a dot per habit, with today's level
  HEADER_SMALL_TITLE,
  HEADER_LARGE_TITLE,
  HEADER_VALUES
} HeaderLook;
// Every font below the title, together; draw.c lists them.
typedef enum { FONTS_GOTHIC, FONTS_BARLOW, FONTS_VALUES } FontsLook;
typedef enum { DOTS_10_12, DOTS_10_14, DOTS_VALUES } DotsLook; // past, today

int look_values(LookOption option);
// The value after this one; the first again after the last.
uint8_t look_next(LookOption option, uint8_t value);
// The overlay's line, such as "Look: Gothic".
#define LOOK_TEXT_SIZE 24
void look_text(LookOption option, uint8_t value, char out[LOOK_TEXT_SIZE]);
