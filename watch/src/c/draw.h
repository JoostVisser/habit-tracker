// Draws a frame of the list: shapes straight into the frame buffer, then the text.
#pragma once
#include <pebble.h>

#include "layout.h"
#include "overview.h"

void draw_init(void);
void draw_deinit(void);
// Takes over what the frames read from the overview; call it after every rebuild.
void draw_set_overview(const Overview *overview);
// Draws `frame`, with `notice` (may be NULL) over the bottom of the list.
void draw_frame(GContext *ctx, const Frame *frame, const char *notice);
