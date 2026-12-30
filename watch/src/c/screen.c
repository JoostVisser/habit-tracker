#include "screen.h"

static bool clip(int y, int reach, int *left, int *right);

bool clip_to_edge(int y, int *left, int *right) {
  return clip(y, EDGE_REACH, left, right);
}

bool clip_to_screen(int y, int *left, int *right) {
  return clip(y, CENTER_X, left, right);
}

static bool clip(int y, int reach, int *left, int *right) {
  if (y < 0 || y >= SCREEN_HEIGHT) return false;
  int half = half_width(y, reach);
  if (*left < CENTER_X - half) *left = CENTER_X - half;
  if (*right > CENTER_X + half) *right = CENTER_X + half;
  return *left < *right;
}

#if defined(PBL_ROUND)
int half_width(int y, int reach) {
  // The far side of the pixel row, so its corners are inside too.
  int far = y < CENTER_Y ? CENTER_Y - y : y + 1 - CENTER_Y;
  int square = reach * reach - far * far;
  if (square <= 0) return 0;
  int root = 0;
  for (int bit = 128; bit > 0; bit >>= 1) {
    if ((root + bit) * (root + bit) <= square) root += bit;
  }
  return root;
}
#else
int half_width(int y, int reach) {
  (void)y;
  return reach;
}
#endif
