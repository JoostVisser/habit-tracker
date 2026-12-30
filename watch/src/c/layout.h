// Where everything goes: the layout at rest for a selection, and the frame between two of
// them. Pure: positions only, in screen pixels; draw.c draws them. The geometry is the design
// canvas's (docs/architecture.md, Screen design).
#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "metrics.h"
#include "overview.h"
#include "screen.h"

#if defined(PBL_ROUND)
#define SAFE_TOP 46 // below the header's dots no row shows above this line
#define STRIP_WIDTH 176
#define ROW_GAP 4
#define TRIANGLE_WIDTH 12
#define TRIANGLE_HEIGHT 7
#define TRIANGLE_UP_Y 3     // its point, near the screen's edge
#define TRIANGLE_DOWN_Y 256 // its point, as near the edge
#define NOTICE_TOP 212 // a notice covers the list from here at the latest, or from a selected row's end
#define NOTICE_TOP_NO_HEADER NOTICE_TOP // the same without the header's dots
#define NOTICE_TEXT_TOP 214
#define NOTICE_BASELINE 230
#define NOTICE_BOTTOM 241 // the triangle below it stays
#else
#define SAFE_TOP 30
#define STRIP_WIDTH 182
#define ROW_GAP 2
#define TRIANGLE_WIDTH 10
#define TRIANGLE_HEIGHT 5
#define TRIANGLE_UP_Y 0
#define TRIANGLE_DOWN_Y 227
#define NOTICE_TOP 208
#define NOTICE_TOP_NO_HEADER 202 // the last habit's bar ends lower there: its letters are covered whole
#define NOTICE_TEXT_TOP 209
#define NOTICE_BASELINE 223
#define NOTICE_BOTTOM SCREEN_HEIGHT
#endif
#define HEADER_LINE_HEIGHT 2
#define NAME_TO_STREAK 6
#define BAR_WIDTH 14 // as wide as today's marker
#define BAR_HEIGHT 3
#define PROGRESS_ONE 1024
#define NO_ROW (-1)
#define HINT_LINES 2 // below the title when there are no habits
// The days' diameters. Even, so that a ring's inside splits exactly in half.
#define DOT_PAST 10
#define DOT_TODAY 14
#define SPECK 4 // a day without a level

// The list at rest: where its selection puts it, or where a finger scrolled it to. Rows that are
// scrolled off sit wholly outside the edge, or above `rows_from`, so a tween slides them behind that
// edge instead of dropping them.
typedef struct {
  const Metrics *metrics;
  int count;
  int selected;
  int16_t title_baseline;
  int16_t dots_y;       // the header's dots
  int16_t rows_from;    // see Frame
  int16_t opening_top;  // the first row's top on the opening screen
  int16_t first_top;    // the first row's top, before `push`
  int16_t name_room;    // see RowFrame: the selected row's
  int16_t name_keeps;
  int16_t push[SLOTS];  // extra distance that takes a hidden row out of sight
  int8_t hidden_above;  // the hidden row nearest to the top edge, or NO_ROW
  int8_t hidden_below;
} Layout;

typedef struct {
  bool shown;
  bool letter; // the day letter below it is shown too
  int16_t left;
  int16_t top;
  int16_t size;
} Marker;

// The line under the selected habit's dot.
typedef struct {
  bool shown;
  int8_t row; // the row whose colour it takes
  int16_t left;
  int16_t top;
  int16_t width; // a dot's
} HeaderLine;

typedef struct {
  bool shown;
  bool filled; // the selected look: filled, with the week strip
  bool streak; // today's marker is clear of it
  bool bar;    // the bar under today's letter fits in the row
  int16_t top;
  int16_t bottom;
  int16_t name_x;
  int16_t name_right; // where the name must end; the streak, when there is one, ends here and
                      // takes its width from the name, also while it is hidden
  int16_t name_baseline; // the streak's too
  int16_t name_room;  // of the filled row: what its name and streak share once nothing moves
  int16_t name_keeps; // of the filled row: the least a cut name has beside a streak
  int16_t letters_baseline;
  int16_t bar_y;
  Marker markers[ROW_DAYS]; // by day, today at ROW_TODAY
} RowFrame;

typedef struct {
  int count;
  bool title; // above a few habits' dots, and above an empty list's hint
  Marker header_dots[SLOTS]; // by habit
  HeaderLine header_line;
  int16_t rows_from; // no row shows above this line; 0 when only the edge cuts them
  int16_t title_baseline;
  int16_t hint_baselines[HINT_LINES]; // an empty list's
  RowFrame rows[SLOTS];
  int8_t hidden_above; // the row whose colour the triangle takes, or NO_ROW
  int8_t hidden_below;
} Frame;

Layout layout_at_rest(int count, int selected, Header header, const Metrics *metrics);
// The frame at `progress` (0 to PROGRESS_ONE, eased) from one layout to another with the same
// count, header and metrics. What can't be interpolated switches halfway. `today_column` is today's
// place in the selected row's strip, 0 to 6; the days that fall outside the strip don't show there.
void layout_frame(Frame *frame, const Layout *from, const Layout *to, int32_t progress,
                  Header header, int today_column);
// Where a drag of the list is: between two places to rest, `progress` of the way. The places are the first
// row's tops at which some habit is where the list starts on the opening screen, up to the one where the
// last habit is whole in view, and the one where the drag began. That can be another one: the last habit's
// own layout, when it is selected, can be a bit further.
typedef struct {
  int top; // the first row's
  int from;
  int to; // the next one, further down the list; the same at its end
  int32_t progress; // 0 up to PROGRESS_ONE, not included
  int nearest;
} ListDrag;
// The list follows the finger from where the first row's top was, `top`: `distance` px from where it came
// down (below 0 is up), after the first TOUCH_SLOP px. `start` is the layout at rest that the list left.
ListDrag layout_drag(const Layout *start, int top, int distance);
// The same for a list on its way to `top`. It stops at both ends.
ListDrag layout_list_at(const Layout *start, int top);
// Where a flick of `speed` px/s (below 0 is up, never 0) takes a list from `top`: the place to rest nearest
// to where it would roll out by itself, but at least the next one that way.
int layout_roll_to(const Layout *start, int top, int speed);
// How long that takes, so that with ease_out() it starts at the finger's speed.
int32_t layout_roll_ms(int distance, int speed);
// The same list, with the same row selected, at rest at one of those places.
Layout layout_scrolled(const Layout *layout, int first_top);
// The list at rest after a tap on another row that shows: that row is selected and grows where it is, so
// that the finger is still on it. The list moves only when its bar would stand lower or higher than any
// selected one does without touch.
Layout layout_tapped(const Layout *layout, int row);
// Whether a row shows in a layout at rest; it is whole then.
bool layout_shows(const Layout *layout, int row);
// Whether they all do.
bool layout_shows_all(const Layout *layout);
// The row nearest to the middle of the screen in a layout at rest, which has habits.
int layout_middle_row(const Layout *layout);
// The row at a pixel, or NO_ROW: beside the rows, in a gap, or outside the edge.
int layout_row_at(const Frame *frame, int x, int y);
// The row that a finger there is on, in the frame of a layout at rest. On the round screen, when the selected
// row is the lowest one, the empty space right under it counts as that row: UNDER_BAR px, but not below the
// lowest y where a row can end. So a second tap on a low row still finds it after layout_tapped() has moved
// its bar up. The rectangle doesn't need that: there it is only the row itself.
int layout_touched_row(const Layout *layout, const Frame *frame, int x, int y);
// Where a notice over the bottom of the list starts: no row is half under it, except a selected one that
// stands that low: scrolled there, or the last one or a low one after a tap, on the round screen only at the
// regular size below the dots. On the rectangular one today's marker stays clear of it.
int layout_notice_top(const Frame *frame);
// Shrinks the rows' markers of days without a level to specks, around the same centre.
void layout_specks(Frame *frame, const Overview *overview);
// Lifts the header's dots for the celebration, at `elapsed` of `duration`: a wave from left to
// right, then two hops together. The line below them stays.
void layout_celebrate(Frame *frame, int32_t elapsed, int32_t duration);
// Whether the streak of the filled row shows beside its name, or gives way to it. `name_width` is the whole
// name's.
bool layout_shows_streak(const RowFrame *row, int name_width, int streak_width,
                         const Metrics *metrics);
// Ease-in-out cubic of elapsed / duration, 0 to PROGRESS_ONE.
int32_t ease_in_out(int32_t elapsed, int32_t duration);
// The same with only the slowing down: it starts three times as fast as it goes on average.
int32_t ease_out(int32_t elapsed, int32_t duration);

// Centre x of a column in the week strip, times two; also of one outside it.
int strip_center_x2(int column);
// The value `progress` (of PROGRESS_ONE) of the way between two others.
int32_t lerp(int32_t from, int32_t to, int32_t progress);
