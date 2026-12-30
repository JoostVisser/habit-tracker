// Where the month view's parts go, and how a row of the list grows into it. Pure: positions only,
// in screen pixels; draw.c draws them.
#pragma once
#include "layout.h"
#include "month.h"

#define EDIT_FRAME_WIDTH 24 // its outside
#define EDIT_FRAME_HEIGHT 22
// While months slide, their days show only between MONTH_DAYS_TOP and MONTH_DAYS_BOTTOM.
#if defined(PBL_ROUND)
#define MONTH_LETTERS_BASELINE 81
#define MONTH_DAYS_TOP 85
#define MONTH_DAYS_BOTTOM 217
#else
#define MONTH_LETTERS_BASELINE 68
#define MONTH_DAYS_TOP 72
#define MONTH_DAYS_BOTTOM 198
#endif

// A row on its way to the whole screen, over the list at rest.
typedef struct {
  // The habit's colour fills the pixel rows from top to bottom, `reach` px to the sides (see half_width).
  int16_t top;
  int16_t bottom;
  int16_t reach;
  int16_t name_x;
  int16_t name_width; // from a row high on the round screen, the row's until the whole name is inside the colour
  int16_t name_baseline;
  Marker week[ROW_DAYS];       // the row's days, today at ROW_TODAY
  Marker days[MONTH_DAYS_MAX]; // the month's other days
  // The texts, each from when it is clear of the name and inside the colour.
  bool title;
  bool letters;
  bool summary;
} OpeningFrame;

// The month's days, each `offset` px below its place. One without a level is a speck.
void month_days(Marker days[MONTH_DAYS_MAX], const Month *month, int offset);
// The top left corner of the frame around the edited day; not shown without one.
Marker month_edit_frame(const Month *month, int offset);
// The day nearest to a point among the days, while nothing slides: also between two days, and on a
// place of the month before or after. NO_DAY above and below them and outside the edge.
int month_day_at(const Month *month, int x, int y);
// How far below their place the days of a month are while it slides away for another one, or
// arrives. To an earlier month they move down.
int month_offset(int32_t progress, bool earlier, bool arriving);
// The frame at `progress` from the selected `row` at rest to today's month. `name_width` is the
// name's, at most the metrics' month_name_width.
void opening_frame(OpeningFrame *frame, const RowFrame *row, const Month *month, int name_width,
                   int32_t progress, const Metrics *metrics);
