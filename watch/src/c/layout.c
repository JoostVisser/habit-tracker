#include "layout.h"

#include <string.h>

#define LIST_TOP 10
#define LIST_BOTTOM 240
#define HEADER_HEIGHT 32
#define HEADER_GROW_OPEN 32 // a list that needs scrolling opens on a header this much taller
#define HEADER_GROW_MAX 48  // the most spare height a short list gives to the header
#define HEADER_LARGE_FROM 48
#define HEADER_SMALL_TEXT 31 // title, gap and date of the small header

#define TITLE_LARGE_BASELINE 26 // from its box's top
#define TITLE_SMALL_BASELINE 16
#define DATE_LARGE_BASELINE 12
#define DATE_SMALL_BASELINE 10
#define HEADER_REST_Y 9 // the small header's title at rest; above it, it is scrolling away

#define DOTS 3
#define DOT_GAP 4
#define TODAY (WEEK_DAYS - 1)

// A selected row's day letters, from the markers' centre line: midway between today's marker and
// its bar.
#define LETTERS_HEIGHT 9
#define LETTERS_HALF_WIDTH 7 // of the widest letter
#define LETTERS_BASELINE 19
#define BAR_TOP 21

// Diameters: a collapsed row's dots, and the markers they grow into. All even, so that a ring's
// inside splits exactly in half.
typedef struct {
  int8_t dot;
  int8_t dot_today;
  int8_t marker;
  int8_t marker_today;
} DotSizes;

static const DotSizes DOT_SIZES[DOTS_VALUES] = {
    [DOTS_10_14] = {10, 14, 10, 14},
    [DOTS_10_12] = {10, 12, 10, 14},
    [DOTS_8_12] = {8, 12, 10, 14},
    [DOTS_12_14] = {12, 14, 12, 14},
};

// How far a date's baseline sits below the design's, in the large and the small header: the
// taller fonts keep clear of the title.
static const int8_t DATE_DROP[DATE_VALUES][2] = {
    [DATE_PIXEL_16] = {1, 0},
    [DATE_PIXEL_12] = {0, 0},
    [DATE_GOTHIC_14] = {0, 1},
    [DATE_GOTHIC_18] = {2, 1},
};

static int16_t row_height(const Layout *from, const Layout *to, int row, int32_t progress);
static void push_hidden_rows(Layout *layout);
static bool row_fits(int top, int height);
static void row_frame(RowFrame *row, int top, int height, int32_t expansion, bool filled,
                      const uint8_t *look);
static void marker_frame(Marker *marker, int k, int center_y, int dots_right, int32_t expansion,
                         bool filled, const DotSizes *sizes);
static int dot_center_x2(int k, int dots_right, const DotSizes *sizes);
static bool letter_fits(int center_x, int baseline);
static int half_at(int y, int margin);
static int32_t lerp(int32_t from, int32_t to, int32_t progress);
static int min(int a, int b);
static int max(int a, int b);

Layout layout_at_rest(int count, int selected) {
  Layout layout = {.count = count, .selected = selected};
  int rows_height = count == 0 ? 0 : (count - 1) * (ROW_HEIGHT + ROW_GAP) + SELECTED_HEIGHT;
  int content_height = HEADER_HEIGHT + (count == 0 ? 0 : ROW_GAP + rows_height);
  int spare = LIST_BOTTOM - LIST_TOP - content_height;

  // First the roomy layout, with a larger header; it holds while the selected row stays in the
  // safe band. A short list splits what the header leaves above and below.
  int grow = spare > 0 ? min(spare, HEADER_GROW_MAX) : HEADER_GROW_OPEN;
  int offset = spare > 0 ? LIST_TOP + (spare - grow) / 2 : LIST_TOP;
  int selected_top = HEADER_HEIGHT + ROW_GAP + selected * (ROW_HEIGHT + ROW_GAP);
  int roomy_top = selected_top + grow + offset;
  bool roomy =
      count == 0 || (roomy_top >= SAFE_TOP && roomy_top + SELECTED_HEIGHT <= SAFE_BOTTOM);
  if (!roomy) {
    // Scroll just far enough to keep the selected row in the band and the next one whole.
    grow = 0;
    int selected_bottom = selected_top + SELECTED_HEIGHT;
    int wanted = SAFE_BOTTOM - selected_bottom;
    if (selected < count - 1) {
      wanted = min(wanted, LIST_BOTTOM - (selected_bottom + ROW_GAP + ROW_HEIGHT));
    }
    offset = min(LIST_TOP, wanted);
  }

  int header_height = HEADER_HEIGHT + grow;
  layout.large_header = header_height >= HEADER_LARGE_FROM;
  layout.first_top = (int16_t)(offset + header_height + ROW_GAP);
  // The small header scrolls away once it would touch the edge.
  int header_top = offset >= -2 ? offset : min(offset, CENTER - EDGE_RADIUS - HEADER_HEIGHT);
  // Text box tops: the canvas's line boxes, moved to where the Pebble font engine puts the same
  // baseline.
  int small_top = (header_height - HEADER_SMALL_TEXT) / 2;
  layout.title_y = (int16_t)(header_top + (layout.large_header ? header_height - 53 : small_top - 1));
  layout.date_y = (int16_t)(header_top + (layout.large_header ? header_height - 20 : small_top + 19));
  push_hidden_rows(&layout);
  return layout;
}

static void push_hidden_rows(Layout *layout) {
  int tops[SLOTS];
  int top = layout->first_top;
  layout->hidden_above = NO_ROW;
  layout->hidden_below = NO_ROW;
  for (int i = 0; i < layout->count; i++) {
    int height = i == layout->selected ? SELECTED_HEIGHT : ROW_HEIGHT;
    tops[i] = top;
    if (!row_fits(top, height)) {
      if (top < CENTER) {
        layout->hidden_above = (int8_t)i;
      } else if (layout->hidden_below == NO_ROW) {
        layout->hidden_below = (int8_t)i;
      }
    }
    top += height + ROW_GAP;
  }
  // Every row beyond the nearest hidden one moves with it, so they never overlap.
  if (layout->hidden_above != NO_ROW) {
    int outside = CENTER - EDGE_RADIUS - ROW_HEIGHT;
    int push = min(0, outside - tops[layout->hidden_above]);
    for (int i = 0; i <= layout->hidden_above; i++) layout->push[i] = (int16_t)push;
  }
  if (layout->hidden_below != NO_ROW) {
    int push = max(0, CENTER + EDGE_RADIUS - tops[layout->hidden_below]);
    for (int i = layout->hidden_below; i < layout->count; i++) layout->push[i] = (int16_t)push;
  }
}

static bool row_fits(int top, int height) {
  return top >= LIST_TOP - 2 && top + height <= LIST_BOTTOM + 2;
}

void layout_frame(Frame *frame, const Layout *from, const Layout *to, int32_t progress,
                  const uint8_t *look) {
  bool switched = progress * 2 >= PROGRESS_ONE;
  const Layout *nearest = switched ? to : from;
  memset(frame, 0, sizeof(*frame));
  frame->count = to->count;
  frame->large_header = nearest->large_header;
  frame->hidden_above = nearest->hidden_above;
  frame->hidden_below = nearest->hidden_below;
  int title_y = lerp(from->title_y, to->title_y, progress);
  int date_y = lerp(from->date_y, to->date_y, progress);
  const int8_t *drop = DATE_DROP[look[LOOK_DATE]];
  bool large = frame->large_header;
  frame->title_baseline = (int16_t)(title_y + (large ? TITLE_LARGE_BASELINE : TITLE_SMALL_BASELINE));
  frame->date_baseline = (int16_t)(date_y + (large ? DATE_LARGE_BASELINE + drop[0]
                                                   : DATE_SMALL_BASELINE + drop[1]));
  frame->header_scrolling = title_y < HEADER_REST_Y;

  int top = lerp(from->first_top, to->first_top, progress);
  frame->hint_y = (int16_t)top;
  for (int i = 0; i < to->count; i++) {
    int height = row_height(from, to, i, progress);
    int32_t expansion = lerp(i == from->selected ? PROGRESS_ONE : 0,
                             i == to->selected ? PROGRESS_ONE : 0, progress);
    int push = lerp(from->push[i], to->push[i], progress);
    row_frame(&frame->rows[i], top + push, height, expansion, i == nearest->selected, look);
    top += height + ROW_GAP;
  }
}

// The growing row gains exactly what the shrinking one loses, so the rows below don't jitter.
static int16_t row_height(const Layout *from, const Layout *to, int row, int32_t progress) {
  int moved = lerp(0, SELECTED_HEIGHT - ROW_HEIGHT, progress);
  bool was = row == from->selected;
  bool is = row == to->selected;
  if (was && is) return SELECTED_HEIGHT;
  if (was) return (int16_t)(SELECTED_HEIGHT - moved);
  if (is) return (int16_t)(ROW_HEIGHT + moved);
  return ROW_HEIGHT;
}

// expansion: 0 = collapsed, PROGRESS_ONE = selected.
static void row_frame(RowFrame *row, int top, int height, int32_t expansion, bool filled,
                      const uint8_t *look) {
  row->top = (int16_t)top;
  row->bottom = (int16_t)(top + height);
  row->shown = row->bottom > CENTER - EDGE_RADIUS && top < CENTER + EDGE_RADIUS;
  if (!row->shown) return;
  row->filled = filled;

  // The name follows the circle at its own height, and so do the dots, which move down as the
  // row grows. The letter and the bar keep their distance below the marker.
  int line = top + ROW_HEIGHT / 2;
  int marker_y = lerp(line, top + 38, expansion);
  int half_name = lerp(half_at(line, 10), half_at(line, 9), expansion);
  int dots_right = CENTER + half_at(marker_y, 6) - 7;
  row->name_x = (int16_t)(CENTER - half_name + 11);
  // The tallest name needs the room below its baseline.
  row->name_baseline = (int16_t)(top + (look[LOOK_NAME] == NAME_GOTHIC_24 ? 20 : 21));
  row->letters_baseline = (int16_t)(marker_y + LETTERS_BASELINE);
  row->bar_y = (int16_t)(marker_y + BAR_TOP);
  row->bar = filled && row->bar_y + BAR_HEIGHT < row->bottom;
  for (int k = 0; k < WEEK_DAYS; k++) {
    Marker *marker = &row->markers[k];
    marker_frame(marker, k, marker_y, dots_right, expansion, filled,
                 &DOT_SIZES[look[LOOK_DOTS]]);
    marker->letter = filled && row->letters_baseline < row->bottom &&
                     letter_fits(marker->left + marker->size / 2, row->letters_baseline);
  }
  row->name_right = (int16_t)(filled ? CENTER + half_name - 11
                                     : row->markers[WEEK_DAYS - DOTS].left - 8);
}

// The last three days slide between the dots and the week strip. The four before them fan out
// from the oldest dot once the row has switched to the selected look.
static void marker_frame(Marker *marker, int k, int center_y, int dots_right, int32_t expansion,
                         bool filled, const DotSizes *sizes) {
  int dot = k == TODAY ? sizes->dot_today : sizes->dot;
  int full = k == TODAY ? sizes->marker_today : sizes->marker;
  int center_x2 = lerp(dot_center_x2(k, dots_right, sizes), strip_center_x2(k), expansion);
  marker->shown = filled || k >= WEEK_DAYS - DOTS;
  marker->size = (int16_t)(dot + 2 * lerp(0, (full - dot) / 2, expansion)); // stays even
  marker->left = (int16_t)((center_x2 - marker->size) / 2);
  marker->top = (int16_t)(center_y - marker->size / 2);
}

static int dot_center_x2(int k, int dots_right, const DotSizes *sizes) {
  if (k == TODAY) return 2 * dots_right - sizes->dot_today;
  int from_today = min(TODAY - k, DOTS - 1);
  return 2 * (dots_right - sizes->dot_today - DOT_GAP) - sizes->dot -
         2 * (from_today - 1) * (sizes->dot + DOT_GAP);
}

int strip_center_x2(int k) {
  return 2 * CENTER - STRIP_WIDTH + (2 * k + 1) * STRIP_WIDTH / WEEK_DAYS;
}

static bool letter_fits(int center_x, int baseline) {
  int reach = center_x - CENTER;
  if (reach < 0) reach = -reach;
  return reach + LETTERS_HALF_WIDTH <= min(half_width(baseline - LETTERS_HEIGHT, EDGE_RADIUS),
                                           half_width(baseline - 1, EDGE_RADIUS));
}

int32_t ease_in_out(int32_t elapsed, int32_t duration) {
  if (elapsed <= 0) return 0;
  if (elapsed >= duration) return PROGRESS_ONE;
  int32_t p = elapsed * PROGRESS_ONE / duration;
  if (2 * p < PROGRESS_ONE) return (4 * p * p * p) >> 20;
  int32_t rest = PROGRESS_ONE - p;
  return PROGRESS_ONE - ((4 * rest * rest * rest) >> 20);
}

bool clip_to_edge(int y, int *left, int *right) {
  int half = half_width(y, EDGE_RADIUS);
  *left = max(*left, CENTER - half);
  *right = min(*right, CENTER + half);
  return *left < *right;
}

int half_width(int y, int radius) {
  // The far side of the pixel row, so its corners are inside too.
  int far = y < CENTER ? CENTER - y : y + 1 - CENTER;
  int square = radius * radius - far * far;
  if (square <= 0) return 0;
  int root = 0;
  for (int bit = 128; bit > 0; bit >>= 1) {
    if ((root + bit) * (root + bit) <= square) root += bit;
  }
  return root;
}

// Half the width of the edge circle over the lines y - margin to y + margin.
static int half_at(int y, int margin) {
  return min(half_width(y - margin, EDGE_RADIUS), half_width(y + margin - 1, EDGE_RADIUS));
}

static int32_t lerp(int32_t from, int32_t to, int32_t progress) {
  int32_t scaled = (to - from) * progress;
  int32_t half = PROGRESS_ONE / 2;
  return from + (scaled >= 0 ? scaled + half : scaled - half) / PROGRESS_ONE;
}

static int min(int a, int b) {
  return a < b ? a : b;
}

static int max(int a, int b) {
  return a > b ? a : b;
}
