// The screen's shape: its size, its centre and what lies inside its edge. Pure. What differs between a
// round and a rectangular screen is chosen when compiling (PBL_ROUND, PBL_RECT): here, in the numbers of
// layout, month_layout and metrics, and in the font of storage_error.
#pragma once
#include <stdbool.h>

// The edge: the list stays inside it, except the triangles and a hopping dot. On the round screen it is a
// circle, on the rectangular one it runs along the sides only: there rows slide off at the screen's own top
// and bottom.
#if defined(PBL_ROUND) // the Round 2
#define SCREEN_WIDTH 260
#define SCREEN_HEIGHT 260
#define CENTER_X 130
#define CENTER_Y 130
#define EDGE_REACH 124 // from the centre to its sides
#define EDGE_TOP (CENTER_Y - EDGE_REACH)
#define EDGE_BOTTOM (CENTER_Y + EDGE_REACH)
#elif defined(PBL_RECT) // the Time 2
#define SCREEN_WIDTH 200
#define SCREEN_HEIGHT 228
#define CENTER_X 100
#define CENTER_Y 114
#define EDGE_REACH 96
#define EDGE_TOP 0
#define EDGE_BOTTOM SCREEN_HEIGHT
#else
#error "screen.h needs the screen's shape: PBL_ROUND or PBL_RECT"
#endif

// Cuts the pixels [*left, *right) of row `y` to the edge; false when none are left, as above and below the
// screen. Every shape but the header's dots, the triangles and the month view's colour is drawn through it.
bool clip_to_edge(int y, int *left, int *right);
// The same for the screen itself. The header's dots are cut to it: with 6 to 10 habits a hop goes past
// the round screen's edge.
bool clip_to_screen(int y, int *left, int *right);
// Half the width of pixel row `y` inside the screen's shape around its centre, when that reaches `reach` px
// to the sides: pixels CENTER_X - half to CENTER_X + half - 1 lie wholly inside it. The round screen's is a
// circle with that radius, and 0 above and below it; the rectangular one's is as wide in every row, also
// outside the screen, so that a row of the list keeps its width while it slides off.
int half_width(int y, int reach);
