#include "month_layout.h"

#include <string.h>

#if defined(PBL_ROUND)
#define FIRST_WEEK_Y 97 // its centre line
#define WEEK_PITCH 21
// The opened month's colour, from the centre: it covers the whole screen.
#define FULL_REACH 133
#define FULL_HALF_HEIGHT 133
#define LETTERS_HALF_WIDTH 83 // a whole week's
#else
#define FIRST_WEEK_Y 83
#define WEEK_PITCH 20
#define FULL_REACH CENTER_X
#define FULL_HALF_HEIGHT CENTER_Y
#define LETTERS_HALF_WIDTH 85
#endif

#define MONTHS_APART 145 // more than the height their days show in, so they never meet
#define GROW_FROM (PROGRESS_ONE * 3 / 5) // from here the month's other days grow in

#define TEXT_BELOW 4 // how far the texts reach below their baseline, at most

static Marker day_marker(const Month *month, int i, int offset, int size);
static int week_center_y(int place);
static int day_size(const Month *month, int i);
static Marker moving_day(const Marker *from, const Month *month, int i, int32_t progress);
static void grow_days(OpeningFrame *frame, const Month *month, int32_t growth);
static bool text_shows(const OpeningFrame *frame, int baseline, int above, int reach);
static bool holds_name(const OpeningFrame *frame, int width, int above);

void month_days(Marker days[MONTH_DAYS_MAX], const Month *month, int offset) {
  memset(days, 0, MONTH_DAYS_MAX * sizeof(*days));
  for (int i = 0; i < month->count; i++) {
    days[i] = day_marker(month, i, offset, day_size(month, i));
  }
}

Marker month_edit_frame(const Month *month, int offset) {
  if (month->edited == NO_DAY) return (Marker){.shown = false};
  Marker frame = day_marker(month, month->edited, offset, EDIT_FRAME_WIDTH);
  frame.top += (EDIT_FRAME_WIDTH - EDIT_FRAME_HEIGHT) / 2;
  return frame;
}

int month_day_at(const Month *month, int x, int y) {
  int left = x, right = x + 1;
  if (y < MONTH_DAYS_TOP || y >= MONTH_DAYS_BOTTOM || !clip_to_edge(y, &left, &right)) return NO_DAY;
  int nearest = NO_DAY, shortest = 0;
  for (int i = 0; i < month->count; i++) {
    int place = month->lead + i;
    // Both times two, as the columns are.
    int across = 2 * x - strip_center_x2(place % WEEK_DAYS);
    int down = 2 * (y - week_center_y(place));
    int distance = across * across + down * down;
    if (nearest != NO_DAY && distance >= shortest) continue;
    nearest = i;
    shortest = distance;
  }
  return nearest;
}

int month_offset(int32_t progress, bool earlier, bool arriving) {
  int moved = lerp(0, MONTHS_APART, progress);
  int offset = arriving ? moved - MONTHS_APART : moved;
  return earlier ? offset : -offset;
}

void opening_frame(OpeningFrame *frame, const RowFrame *row, const Month *month, int name_width,
                   int32_t progress, const Metrics *metrics) {
  memset(frame, 0, sizeof(*frame));
  frame->top = (int16_t)lerp(row->top, CENTER_Y - FULL_HALF_HEIGHT, progress);
  frame->bottom = (int16_t)lerp(row->bottom, CENTER_Y + FULL_HALF_HEIGHT, progress);
  frame->reach = (int16_t)lerp(EDGE_REACH, FULL_REACH, progress);
  frame->name_x = (int16_t)lerp(row->name_x, CENTER_X - name_width / 2, progress);
  frame->name_baseline =
      (int16_t)lerp(row->name_baseline, metrics->month_name_baseline, progress);
  int room = row->name_right - row->name_x;
  bool whole = name_width <= room || holds_name(frame, name_width, metrics->name_above);
  frame->name_width = (int16_t)(whole ? name_width : room);
  for (int k = 0; k < ROW_DAYS; k++) {
    int i = month->today - ROW_TODAY + k;
    frame->week[k] = moving_day(&row->markers[k], month, i, progress);
  }
  if (progress <= GROW_FROM) return;
  grow_days(frame, month, (progress - GROW_FROM) * PROGRESS_ONE / (PROGRESS_ONE - GROW_FROM));
  int above = metrics->line_above, reach = metrics->month_text_half_width;
  frame->title = text_shows(frame, metrics->month_title_baseline, above, reach);
  frame->letters = text_shows(frame, MONTH_LETTERS_BASELINE, above, LETTERS_HALF_WIDTH);
  frame->summary = text_shows(frame, metrics->month_summary_baseline, above, reach);
}

// From the row to its place in the month. A day of the month before or after has none: it stays where
// it is and goes halfway.
static Marker moving_day(const Marker *from, const Month *month, int i, int32_t progress) {
  Marker day = *from;
  if (!day.shown) return day;
  if (i < 0 || i >= month->count) {
    day.shown = progress * 2 < PROGRESS_ONE;
    return day;
  }
  // Today before the habit's first day shrinks, and so does a day that can't be read: a circle in
  // the row, a speck in the month.
  Marker to = day_marker(month, i, 0, day_size(month, i));
  day.size = (int16_t)(2 * lerp(from->size / 2, to.size / 2, progress));
  day.left = (int16_t)lerp(from->left, to.left, progress);
  day.top = (int16_t)lerp(from->top, to.top, progress);
  return day;
}

// The days that aren't in the row, from a speck's size to their own. The colour is under all of
// them by then, except for a sixth week when a row high on the screen opens: that one comes a moment
// later.
static void grow_days(OpeningFrame *frame, const Month *month, int32_t growth) {
  for (int i = 0; i < month->count; i++) {
    int k = i - month->today + ROW_TODAY;
    if (k >= 0 && k < ROW_DAYS && frame->week[k].shown) continue; // in the row
    int size = 2 * lerp(SPECK / 2, day_size(month, i) / 2, growth);
    Marker day = day_marker(month, i, 0, size);
    day.shown = day.top + day.size <= frame->bottom;
    frame->days[i] = day;
  }
}

static Marker day_marker(const Month *month, int i, int offset, int size) {
  int place = month->lead + i;
  int center_y = week_center_y(place) + offset;
  return (Marker){.shown = true,
                  .left = (int16_t)((strip_center_x2(place % WEEK_DAYS) - size) / 2),
                  .top = (int16_t)(center_y - size / 2),
                  .size = (int16_t)size};
}

static int week_center_y(int place) {
  return FIRST_WEEK_Y + place / WEEK_DAYS * WEEK_PITCH;
}

static int day_size(const Month *month, int i) {
  if (month->levels[i] < 0) return SPECK;
  return i == month->today ? DOT_TODAY : DOT_PAST;
}

// Clear of the name above it, and wholly inside the colour.
static bool text_shows(const OpeningFrame *frame, int baseline, int above, int reach) {
  int top = baseline - above;
  int bottom = baseline + TEXT_BELOW;
  if (frame->name_baseline + TEXT_BELOW > top) return false;
  if (top < frame->top || bottom > frame->bottom) return false;
  return reach <= half_width(top, frame->reach) && reach <= half_width(bottom - 1, frame->reach);
}

static bool holds_name(const OpeningFrame *frame, int width, int above) {
  int left = CENTER_X - frame->name_x;
  int right = width - left;
  int reach = left > right ? left : right;
  return reach <= half_width(frame->name_baseline - above, frame->reach) &&
         reach <= half_width(frame->name_baseline + TEXT_BELOW - 1, frame->reach);
}
