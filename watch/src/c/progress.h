// How far the day is, away from the screen: the buzz after Select and the texts under the app's
// name in the app menu. Pure.
#pragma once
#include <stdbool.h>

#include "overview.h"

#define GLANCE_TEXT_SIZE 9 // "10 of 10" and its terminator

// BUZZ_HELD: what a held finger did without a level to tell: a month that opened, or a day cleared.
typedef enum { BUZZ_NONE, BUZZ_HALF, BUZZ_FULL, BUZZ_NOT_SAVED, BUZZ_HELD } Buzz;

typedef struct {
  char now[GLANCE_TEXT_SIZE];   // "3 of 6": the full habits
  char reset[GLANCE_TEXT_SIZE]; // "0 of 6": from the next 04:00
} GlanceTexts;

// The buzz for a level just set. One of its own when it isn't saved, also for clearing; else none
// when it was cleared.
Buzz buzz_for_level(int level, int max_level, bool saved);
// Every habit is full today; false without habits.
bool all_full(const Overview *overview);
// False, leaving `texts` alone, without habits or when storage doesn't hold the overview.
bool glance_texts(const Overview *overview, bool stored, GlanceTexts *texts);
