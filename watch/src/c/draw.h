// Draws a frame of the list: shapes straight into the frame buffer, then the text.
#pragma once
#include <pebble.h>

#include "layout.h"
#include "look.h"
#include "overview.h"

// `look` holds a value per LookOption; it is copied.
void draw_init(const uint8_t *look);
void draw_deinit(void);
void draw_set_look(const uint8_t *look);
// Takes over what the frames read from the overview; call it after every rebuild.
void draw_set_overview(const Overview *overview);
// Draws `frame`, with the tuning overlay's line and `notice` (each may be NULL) over the bottom
// of the list. A notice hides the line.
void draw_frame(GContext *ctx, const Frame *frame, const char *tuning, const char *notice);
