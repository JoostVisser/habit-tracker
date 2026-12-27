#include "progress.h"

#include <stdio.h>

static int full_habits(const Overview *overview);

Buzz buzz_for_level(int level, int max_level, bool saved) {
  if (!saved) return BUZZ_NOT_SAVED;
  if (level == 0) return BUZZ_NONE;
  return level == max_level ? BUZZ_FULL : BUZZ_HALF;
}

bool glance_texts(const Overview *overview, bool stored, GlanceTexts *texts) {
  if (!stored || overview->count == 0) return false;
  snprintf(texts->now, sizeof(texts->now), "%d of %d", full_habits(overview), overview->count);
  snprintf(texts->reset, sizeof(texts->reset), "0 of %d", overview->count);
  return true;
}

bool all_full(const Overview *overview) {
  return overview->count > 0 && full_habits(overview) == overview->count;
}

static int full_habits(const Overview *overview) {
  int full = 0;
  for (int i = 0; i < overview->count; i++) {
    full += overview->habits[i].level == overview->habits[i].max_level;
  }
  return full;
}
