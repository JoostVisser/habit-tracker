// The screen that a test of the layout or of the whole app is built for: tools/host-tests builds those once
// for each.
#pragma once
#include "screen.h"

#if defined(PBL_ROUND)
#define IS_RECT false
#define SHAPE_NAME "round"
#else
#define IS_RECT true
#define SHAPE_NAME "rectangle"
#endif
// What the Round 2 gives, and what the Time 2 does.
#define BY_SHAPE(round, rect) (IS_RECT ? (rect) : (round))
