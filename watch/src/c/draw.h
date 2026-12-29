// Draws a frame of the list or of a habit's month: shapes straight into the frame buffer, then the
// text.
#pragma once
#include <pebble.h>

#include "layout.h"
#include "metrics.h"
#include "month_layout.h"
#include "overview.h"

void draw_init(void);
// Before draw_set_overview, which measures its texts with these fonts. `metrics` must stay: the frames
// read it too.
void draw_set_metrics(const Metrics *metrics);
void draw_deinit(void);
// Gothic Bold, in one of the metrics' sizes.
GFont gothic_bold(int size);
// Takes over what the frames read from the overview; call it after every rebuild.
void draw_set_overview(const Overview *overview);
// Draws `frame`, with `notice` (may be NULL) over the bottom of the list.
void draw_frame(GContext *ctx, const Frame *frame, const char *notice);
// Draws the month of the habit in `row`: `to`, or the frame at `progress` while `from` slides away
// for it (`earlier`: to an earlier month). `notice` takes the place of the line below the days.
void draw_month(GContext *ctx, int row, const Month *from, const Month *to, bool earlier,
                int32_t progress, const char *notice);
// Draws the frame at `progress` from `list`, at rest with `row` selected, to that habit's month.
void draw_opening(GContext *ctx, const Frame *list, int row, const Month *month, int32_t progress,
                  const char *notice);
