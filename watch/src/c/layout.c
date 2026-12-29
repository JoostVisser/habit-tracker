#include "layout.h"

#include <string.h>

#include "gesture.h"

#define LIST_TOP 10
#define LIST_BOTTOM 240
// Where a whole row starts at the earliest and ends at the latest.
#define ROWS_TOP (LIST_TOP - 2)
#define ROWS_BOTTOM (LIST_BOTTOM + 2)
#define HEADER_HEIGHT 32

#define HEADER_LINE_GAP 3 // from the dots to the line below them
// From the header's top, centred above the first row.
#define DOTS_Y 14
#define SMALL_DOTS_Y 17
#define TITLE_TO_DOTS 11 // from its baseline

// Centred together with an empty list's date and hint.
#define EMPTY_TITLE_BASELINE 138

#define NAME_INSET 11 // from the edge, on both sides
#define NAME_KEEPS 64 // of a cut name beside a streak, in the first row without a header
#define STREAK_CLEAR 5 // from the streak's baseline to today's marker: its letters reach 4 px below

// The celebration, in ms of its own 1140.
#define WAVE_MS 420 // from the first dot's start to the last one's
#define HOP_MS 240
#define HOP_HEIGHT 8
#define TOGETHER 2 // hops, after the wave
#define CELEBRATION_MS (WAVE_MS + HOP_MS + TOGETHER * HOP_MS)

#define DOTS 3
#define DOT_GAP 4

#define LETTERS_HALF_WIDTH 7 // of the widest day letter

typedef struct {
  int size;
  int gap;
  int y; // from the header's top
} HeaderDots;

static int top_below_dots(int count, const Metrics *metrics);
static int top_without_header(int count, const Metrics *metrics);
static int rows_height(int count, const Metrics *metrics);
static int name_half_width(int line);
static int16_t row_height(const Layout *from, const Layout *to, int row, int32_t progress);
static void push_hidden_rows(Layout *layout);
static bool row_fits(const Layout *layout, int top, int height);
static void row_frame(RowFrame *row, const Metrics *metrics, int top, int height, int32_t expansion,
                      bool filled, int today_column);
static void marker_frame(Marker *marker, int k, int column, int center_y, int dots_right,
                         int32_t expansion, bool filled);
static int dot_center_x2(int k, int dots_right);
static int dot_size(int k);
static HeaderDots header_dots(int count);
static void place_header_dots(Frame *frame, int top);
static int hop_height(int32_t ms);
static bool is_switched(int32_t progress);
static bool letter_fits(int center_x, int baseline, int above);
static int half_at(int y, int margin);
static int min(int a, int b);
static int max(int a, int b);

Layout layout_at_rest(int count, int selected, Header header, const Metrics *metrics) {
  Layout layout = {.metrics = metrics,
                   .count = count,
                   .selected = selected,
                   .hidden_above = NO_ROW,
                   .hidden_below = NO_ROW};
  if (count == 0) {
    layout.title_baseline = EMPTY_TITLE_BASELINE;
    return layout;
  }
  int opening_top;
  if (header == HEADER_DOTS) {
    // The title and the dots stay where they are at the opening, and rows slide behind the line below them.
    opening_top = top_below_dots(count, metrics);
    layout.dots_y = (int16_t)(opening_top - ROW_GAP - HEADER_HEIGHT + header_dots(count).y);
    layout.title_baseline = (int16_t)(layout.dots_y - TITLE_TO_DOTS);
    layout.rows_from = SAFE_TOP;
  } else {
    opening_top = top_without_header(count, metrics);
  }

  // Scrolled to keep the selected row in the safe band and the next one whole: by whole rows, so that
  // the selected row keeps its place from one to the next, and for the last row just far enough.
  int pitch = metrics->row_height + ROW_GAP;
  int above_bottom = selected * pitch + metrics->selected_height; // from the first row's top
  int top = min(opening_top, metrics->safe_bottom - above_bottom);
  if (selected < count - 1) {
    top = min(top, ROWS_BOTTOM - (above_bottom + pitch));
    int rows = (opening_top - top + pitch - 1) / pitch;
    top = opening_top - rows * pitch;
  }
  layout.first_top = (int16_t)top;
  int line = top + selected * pitch + metrics->row_height / 2;
  layout.name_room = (int16_t)(2 * (name_half_width(line) - NAME_INSET));
  push_hidden_rows(&layout);
  return layout;
}

// Where the first row starts on the opening screen. A short list, with its dots, splits what it leaves
// above and below, but starts high enough that one that fits the screen never scrolls.
static int top_below_dots(int count, const Metrics *metrics) {
  int height = HEADER_HEIGHT + ROW_GAP + rows_height(count, metrics);
  int centered = LIST_TOP + max(0, LIST_BOTTOM - LIST_TOP - height) / 2;
  int header_top = max(LIST_TOP, min(centered, metrics->safe_bottom - height));
  return header_top + HEADER_HEIGHT + ROW_GAP;
}

// The same without dots: what shows whole on the opening screen is centred on it. A list with room to
// spare is higher when it would scroll for its last habit there. One that fills the screen at smaller
// is a pixel higher, clear of the triangle below.
static int top_without_header(int count, const Metrics *metrics) {
  int others = (LIST_BOTTOM - ROWS_TOP - metrics->selected_height) / (metrics->row_height + ROW_GAP);
  int whole = min(count, 1 + others);
  int height = rows_height(whole, metrics);
  int lowest = (count <= others ? metrics->safe_bottom : ROWS_BOTTOM) - height;
  return min((SCREEN_SIZE - height) / 2, lowest);
}

static int rows_height(int count, const Metrics *metrics) {
  return metrics->selected_height + (count - 1) * (metrics->row_height + ROW_GAP);
}

static void push_hidden_rows(Layout *layout) {
  const Metrics *metrics = layout->metrics;
  int tops[SLOTS];
  int top = layout->first_top;
  for (int i = 0; i < layout->count; i++) {
    int height = i == layout->selected ? metrics->selected_height : metrics->row_height;
    tops[i] = top;
    if (!row_fits(layout, top, height)) {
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
    int outside = max(layout->rows_from, CENTER - EDGE_RADIUS) - metrics->row_height;
    int push = min(0, outside - tops[layout->hidden_above]);
    for (int i = 0; i <= layout->hidden_above; i++) layout->push[i] = (int16_t)push;
  }
  if (layout->hidden_below != NO_ROW) {
    int push = max(0, CENTER + EDGE_RADIUS - tops[layout->hidden_below]);
    for (int i = layout->hidden_below; i < layout->count; i++) layout->push[i] = (int16_t)push;
  }
}

static bool row_fits(const Layout *layout, int top, int height) {
  return top >= max(layout->rows_from, ROWS_TOP) && top + height <= ROWS_BOTTOM;
}

void layout_frame(Frame *frame, const Layout *from, const Layout *to, int32_t progress,
                  Header header, int today_column) {
  bool switched = is_switched(progress);
  const Layout *nearest = switched ? to : from;
  const Metrics *metrics = to->metrics;
  memset(frame, 0, sizeof(*frame));
  frame->count = to->count;
  frame->hidden_above = nearest->hidden_above;
  frame->hidden_below = nearest->hidden_below;
  frame->title =
      to->count == 0 || (header == HEADER_DOTS && to->count <= metrics->title_count_max);
  frame->title_baseline = to->title_baseline;
  frame->hint_y = metrics->empty_hint_y;
  frame->date_baseline = metrics->empty_date_baseline;
  if (to->count > 0 && header == HEADER_DOTS) {
    place_header_dots(frame, to->dots_y);
    // From one dot to the next with the list; its colour switches when the rows do.
    const Marker *dots = frame->header_dots;
    frame->header_line = (HeaderLine){
        .shown = true,
        .row = (int8_t)nearest->selected,
        .left = (int16_t)lerp(dots[from->selected].left, dots[to->selected].left, progress),
        .top = (int16_t)(dots[0].top + dots[0].size + HEADER_LINE_GAP),
        .width = dots[0].size};
  }
  frame->rows_from = to->rows_from;

  int top = lerp(from->first_top, to->first_top, progress);
  for (int i = 0; i < to->count; i++) {
    int height = row_height(from, to, i, progress);
    int32_t expansion = lerp(i == from->selected ? PROGRESS_ONE : 0,
                             i == to->selected ? PROGRESS_ONE : 0, progress);
    int push = lerp(from->push[i], to->push[i], progress);
    row_frame(&frame->rows[i], metrics, top + push, height, expansion, i == nearest->selected,
              today_column);
    if (i == nearest->selected) {
      frame->rows[i].name_room = nearest->name_room;
      frame->rows[i].name_keeps = i == 0 && header == HEADER_NONE ? NAME_KEEPS : 0;
    }
    if (frame->rows[i].bottom <= frame->rows_from) frame->rows[i].shown = false;
    top += height + ROW_GAP;
  }
}

// What can't be interpolated is the second layout's from halfway.
static bool is_switched(int32_t progress) {
  return progress * 2 >= PROGRESS_ONE;
}

// The growing row gains exactly what the shrinking one loses, so the rows below don't jitter.
static int16_t row_height(const Layout *from, const Layout *to, int row, int32_t progress) {
  int closed = to->metrics->row_height;
  int open = to->metrics->selected_height;
  int moved = lerp(0, open - closed, progress);
  bool was = row == from->selected;
  bool is = row == to->selected;
  if (was && is) return (int16_t)open;
  if (was) return (int16_t)(open - moved);
  if (is) return (int16_t)(closed + moved);
  return (int16_t)closed;
}

// expansion: 0 = collapsed, PROGRESS_ONE = selected.
static void row_frame(RowFrame *row, const Metrics *metrics, int top, int height, int32_t expansion,
                      bool filled, int today_column) {
  row->top = (int16_t)top;
  row->bottom = (int16_t)(top + height);
  row->shown = row->bottom > CENTER - EDGE_RADIUS && top < CENTER + EDGE_RADIUS;
  if (!row->shown) return;
  row->filled = filled;

  // The name follows the circle at its own height, and so do the dots, which move down as the
  // row grows. The letter and the bar keep their distance below the marker.
  int line = top + metrics->row_height / 2;
  int marker_y = lerp(line, top + metrics->markers_y, expansion);
  int half_name = lerp(half_at(line, 10), name_half_width(line), expansion);
  int dots_right = CENTER + half_at(marker_y, 6) - 7;
  row->name_x = (int16_t)(CENTER - half_name + NAME_INSET);
  row->name_baseline = (int16_t)(top + metrics->name_baseline);
  row->letters_baseline = (int16_t)(marker_y + metrics->letters_baseline);
  row->bar_y = (int16_t)(marker_y + metrics->bar_top);
  row->bar = filled && row->bar_y + BAR_HEIGHT < row->bottom;
  for (int k = 0; k < ROW_DAYS; k++) {
    Marker *marker = &row->markers[k];
    marker_frame(marker, k, today_column + k - ROW_TODAY, marker_y, dots_right, expansion, filled);
    marker->letter = filled && marker->shown && row->letters_baseline < row->bottom &&
                     letter_fits(marker->left + marker->size / 2, row->letters_baseline,
                                 metrics->letters_above);
  }
  row->streak = filled && row->markers[ROW_TODAY].top >= row->name_baseline + STREAK_CLEAR;
  row->name_right = (int16_t)(filled ? CENTER + half_name - NAME_INSET
                                     : row->markers[ROW_TODAY - DOTS + 1].left - 8);
}

// What the circle leaves on each side of the centre for a selected row's first line.
static int name_half_width(int line) {
  return half_at(line, 9);
}

// The last three days slide between the dots and their columns in the week strip. Once the row has
// switched to the selected look, the days before them fan out from the oldest dot and those after
// today from today's, and a day without a column is gone.
static void marker_frame(Marker *marker, int k, int column, int center_y, int dots_right,
                         int32_t expansion, bool filled) {
  int center_x2 = lerp(dot_center_x2(k, dots_right), strip_center_x2(column), expansion);
  bool is_dot = k > ROW_TODAY - DOTS && k <= ROW_TODAY;
  marker->shown = filled ? column >= 0 && column < WEEK_DAYS : is_dot;
  marker->size = (int16_t)dot_size(k);
  marker->left = (int16_t)((center_x2 - marker->size) / 2);
  marker->top = (int16_t)(center_y - marker->size / 2);
}

static int dot_center_x2(int k, int dots_right) {
  if (k >= ROW_TODAY) return 2 * dots_right - DOT_TODAY;
  int from_today = min(ROW_TODAY - k, DOTS - 1);
  return 2 * (dots_right - DOT_TODAY - DOT_GAP) - DOT_PAST -
         2 * (from_today - 1) * (DOT_PAST + DOT_GAP);
}

static int dot_size(int k) {
  return k == ROW_TODAY ? DOT_TODAY : DOT_PAST;
}

// All one size: closer together, then also smaller, only when more would not fit the circle. Small
// ones are lower, where the circle is wide enough for ten.
static HeaderDots header_dots(int count) {
  if (count <= 7) return (HeaderDots){.size = 12, .gap = 8, .y = DOTS_Y};
  if (count == 8) return (HeaderDots){.size = 12, .gap = 4, .y = DOTS_Y};
  return (HeaderDots){.size = 10, .gap = 4, .y = SMALL_DOTS_Y};
}

static void place_header_dots(Frame *frame, int top) {
  HeaderDots dots = header_dots(frame->count);
  int pitch = dots.size + dots.gap;
  int left = CENTER - ((frame->count - 1) * pitch + dots.size) / 2;
  for (int i = 0; i < frame->count; i++) {
    frame->header_dots[i] = (Marker){.shown = true,
                                     .left = (int16_t)(left + i * pitch),
                                     .top = (int16_t)top,
                                     .size = (int16_t)dots.size};
  }
}

void layout_specks(Frame *frame, const Overview *overview) {
  for (int i = 0; i < frame->count; i++) {
    for (int k = 0; k < ROW_DAYS; k++) {
      Marker *marker = &frame->rows[i].markers[k];
      if (!marker->shown || overview_level(&overview->habits[i], k) >= 0) continue;
      int inset = (marker->size - SPECK) / 2;
      marker->left = (int16_t)(marker->left + inset);
      marker->top = (int16_t)(marker->top + inset);
      marker->size = SPECK;
    }
  }
}

bool layout_shows_streak(const RowFrame *row, int name_width, int streak_width,
                         const Metrics *metrics) {
  int beside = row->name_room - NAME_TO_STREAK - streak_width;
  if (name_width <= beside) return true;
  if (metrics->names_go_first && name_width <= row->name_room) return false;
  return beside >= row->name_keeps;
}

void layout_celebrate(Frame *frame, int32_t elapsed, int32_t duration) {
  if (elapsed >= duration) return;
  int32_t ms = elapsed * CELEBRATION_MS / duration;
  int32_t together = ms - WAVE_MS - HOP_MS;
  for (int i = 0; i < frame->count; i++) {
    int32_t start = i * WAVE_MS / max(1, frame->count - 1);
    int up = hop_height(ms - start) + hop_height(together) + hop_height(together - HOP_MS);
    frame->header_dots[i].top = (int16_t)(frame->header_dots[i].top - up);
  }
}

// A thrown ball's curve, to the nearest pixel.
static int hop_height(int32_t ms) {
  if (ms <= 0 || ms >= HOP_MS) return 0;
  return (4 * HOP_HEIGHT * ms * (HOP_MS - ms) + HOP_MS * HOP_MS / 2) / (HOP_MS * HOP_MS);
}

int strip_center_x2(int column) {
  return 2 * CENTER - STRIP_WIDTH + (2 * column + 1) * STRIP_WIDTH / WEEK_DAYS;
}

static bool letter_fits(int center_x, int baseline, int above) {
  int reach = center_x - CENTER;
  if (reach < 0) reach = -reach;
  return reach + LETTERS_HALF_WIDTH <= min(half_width(baseline - above, EDGE_RADIUS),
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

ListDrag layout_drag(const Layout *start, int distance) {
  int pitch = start->metrics->row_height + ROW_GAP;
  int moved = distance < 0 ? min(0, distance + TOUCH_SLOP) : max(0, distance - TOUCH_SLOP);
  int last = max(0, start->count - 1);
  int at = max(0, min(start->selected * pitch - moved, last * pitch));
  ListDrag drag = {.from = at / pitch, .progress = at % pitch * PROGRESS_ONE / pitch};
  drag.to = min(drag.from + 1, last);
  drag.nearest = is_switched(drag.progress) ? drag.to : drag.from;
  return drag;
}

int layout_row_at(const Frame *frame, int x, int y) {
  int left = x, right = x + 1;
  if (y < frame->rows_from || !clip_to_edge(y, &left, &right)) return NO_ROW;
  for (int i = 0; i < frame->count; i++) {
    const RowFrame *row = &frame->rows[i];
    if (row->shown && y >= row->top && y < row->bottom) return i;
  }
  return NO_ROW;
}

bool clip_to_edge(int y, int *left, int *right) {
  return clip_to_circle(y, EDGE_RADIUS, left, right);
}

bool clip_to_circle(int y, int radius, int *left, int *right) {
  int half = half_width(y, radius);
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

int32_t lerp(int32_t from, int32_t to, int32_t progress) {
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
