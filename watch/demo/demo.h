// Demo habits with months or years of days, for looking at the app with some history. Only in a
// build with HABITZ_DEMO_DAYS (wscript): these files aren't in a normal build.
#pragma once
#include <stdbool.h>
#include <stdint.h>

// Replaces everything stored with the six demo habits, whose `days` days end on `today`, unless
// this same `build` has done so before. True when storage holds them. After a cut-off or a failed
// write the next start does it again.
bool demo_seed(int32_t today, int days, int32_t build);
