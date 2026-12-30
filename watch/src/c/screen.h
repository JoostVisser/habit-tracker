// The screen's shape: its size, its centre and what lies inside its edge. Pure. What differs between a
// round and a rectangular screen is chosen when compiling (PBL_ROUND, PBL_RECT).
#pragma once
#include <stdbool.h>

#if !defined(PBL_ROUND)
#error "screen.h knows only the round screen"
#endif

#define SCREEN_WIDTH 260
#define SCREEN_HEIGHT 260
#define CENTER_X 130
#define CENTER_Y 130
// The edge: the list stays inside this circle, except the triangles and a hopping dot.
#define EDGE_REACH 124 // from the centre to its sides
#define EDGE_TOP (CENTER_Y - EDGE_REACH)
#define EDGE_BOTTOM (CENTER_Y + EDGE_REACH)

// Cuts the pixels [*left, *right) of row `y` to the edge; false when none are left.
// Every shape but the header's dots, the triangles and the month view's colour is drawn through it.
bool clip_to_edge(int y, int *left, int *right);
// The same for the screen itself. The header's dots are cut to it: with 6 to 10 habits a hop goes past
// the edge.
bool clip_to_screen(int y, int *left, int *right);
// Half the width of pixel row `y` inside the screen's shape around its centre, when that reaches `reach` px
// to the sides (a circle's radius); 0 when outside: pixels CENTER_X - half to CENTER_X + half - 1 lie wholly
// inside it.
int half_width(int y, int reach);
