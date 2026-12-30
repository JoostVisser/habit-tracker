#include "layout.h"

#include <string.h>

#include "gesture.h"

#if defined(PBL_ROUND)
#define LIST_TOP 10
#define LIST_BOTTOM 240
// Where a whole row starts at the earliest and ends at the latest.
#define ROWS_TOP (LIST_TOP - 2)
#define ROWS_BOTTOM (LIST_BOTTOM + 3)
#define HEADER_HEIGHT 32
// From the header's top, centred above the first row.
#define DOTS_Y 14
#define SMALL_DOTS_Y 17
#define EIGHT_DOTS_GAP 4 // closer together, and for more habits also smaller: more would not fit the circle
#define SMALL_DOTS_GAP 4
#define NAME_KEEPS 64 // of a cut name beside a streak, in the first row without a header
#else
#define LIST_TOP 0
#define LIST_BOTTOM 222
#define ROWS_TOP 6 // a triangle ends 1 px above it, and starts 1 px below the last row
#define ROWS_BOTTOM LIST_BOTTOM
#define HEADER_HEIGHT 28
#define DOTS_Y 9
#define SMALL_DOTS_Y 11
#define EIGHT_DOTS_GAP DOTS_GAP // ten fit as far apart as seven
#define SMALL_DOTS_GAP DOTS_GAP
#define NAME_KEEPS 0 // every row is as wide as the others
#endif

#define DOTS_GAP 8
#define HINT_GAP 2 // between an empty list's two lines, beside the font's size
#define HEADER_LINE_GAP 3 // from the dots to the line below them
#define TITLE_TO_DOTS 11 // from its baseline
// The title's baseline at the earliest: its capitals are 20 px high. Only the rectangle's fullest lists with
// a title come near it. At 31 a notice would cover the third row at the larger size.
#define TITLE_BASELINE_LEAST 30

#define NAME_INSET 11 // from the edge, on both sides
#define STREAK_CLEAR 5 // from the streak's baseline to today's marker: its letters reach 4 px below

// The celebration, in ms of its own 1140.
#define WAVE_MS 420 // from the first dot's start to the last one's
#define HOP_MS 240
#define HOP_HEIGHT 8
#define TOGETHER 2 // hops, after the wave
#define CELEBRATION_MS (WAVE_MS + HOP_MS + TOGETHER * HOP_MS)

#define DOTS 3
#define DOT_GAP 4

#define ROLL_MS 240 // at the finger's speed, this is how far a roll goes; as in the firmware
#define ROLL_LEAST_MS 100

// The furthest that layout_tapped() leaves a bar above a finger on its row. On the rectangle no row ends
// lower than a bar can, so there the bar always reaches the finger, and a tap under it does nothing.
#if defined(PBL_ROUND)
#define UNDER_BAR 29
#else
#define UNDER_BAR 0
#endif

#define LETTERS_HALF_WIDTH 7 // of the widest day letter

typedef struct {
  int size;
  int gap;
  int y; // from the header's top
} HeaderDots;

static int top_below_dots(int count, const Metrics *metrics);
static int top_without_header(int count, const Metrics *metrics);
static int lowest_bar(const Layout *layout);
static int rows_height(int count, const Metrics *metrics);
static void place_rows(Layout *layout, int first_top, Header header);
static int row_top(const Layout *layout, int row);
static int height_at_rest(const Layout *layout, int row);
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
static int last_first_row(const Layout *layout);
static int scrolled_top(const Layout *layout, int row);
static int lowest_end(const Layout *layout);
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
    layout.title_baseline = metrics->empty_title_baseline;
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
  layout.opening_top = (int16_t)opening_top;
  int top = min(opening_top, lowest_bar(&layout) - above_bottom);
  if (selected < count - 1) {
    top = min(top, ROWS_BOTTOM - (above_bottom + pitch));
    int rows = (opening_top - top + pitch - 1) / pitch;
    top = opening_top - rows * pitch;
  }
  place_rows(&layout, top, header);
  return layout;
}

// Where the first row starts on the opening screen. A short list, with its dots, splits what it leaves
// above and below, but starts high enough that one that fits the screen never scrolls. A title's room comes
// first: that list may end lower, see lowest_bar().
static int top_below_dots(int count, const Metrics *metrics) {
  int height = HEADER_HEIGHT + ROW_GAP + rows_height(count, metrics);
  int centered = LIST_TOP + max(0, LIST_BOTTOM - LIST_TOP - height) / 2;
  // Both: on the Round 2 safe_bottom is never the larger one, but on the Time 2 it always is.
  int lowest = min(metrics->safe_bottom, metrics->dots_safe_bottom);
  int highest = LIST_TOP;
  if (count <= metrics->title_count_max) highest = TITLE_BASELINE_LEAST + TITLE_TO_DOTS - header_dots(count).y;
  int header_top = max(highest, min(centered, lowest - height));
  return header_top + HEADER_HEIGHT + ROW_GAP;
}

// The same without dots: what shows whole on the opening screen is centred on it. A list with room to
// spare is higher when it would scroll for its last habit there.
static int top_without_header(int count, const Metrics *metrics) {
  int others = (LIST_BOTTOM - ROWS_TOP - metrics->selected_height) / (metrics->row_height + ROW_GAP);
  int height = rows_height(min(count, 1 + others), metrics);
  int centered = (SCREEN_HEIGHT - height) / 2;
  return count <= others ? min(centered, metrics->safe_bottom - height) : centered;
}

// Where a selected row ends at the latest, unless a finger scrolls it. A list whose title leaves it less room
// ends lower, so that it doesn't scroll either: there a notice may cover more of the last row.
static int lowest_bar(const Layout *layout) {
  const Metrics *metrics = layout->metrics;
  if (layout->rows_from == 0) return metrics->safe_bottom;
  if (layout->count > metrics->title_count_max) return metrics->dots_safe_bottom;
  return max(metrics->dots_safe_bottom, layout->opening_top + rows_height(layout->count, metrics));
}

static int rows_height(int count, const Metrics *metrics) {
  return metrics->selected_height + (count - 1) * (metrics->row_height + ROW_GAP);
}

static void place_rows(Layout *layout, int first_top, Header header) {
  layout->first_top = (int16_t)first_top;
  int top = row_top(layout, layout->selected);
  int line = top + layout->metrics->row_height / 2;
  layout->name_room = (int16_t)(2 * (name_half_width(line) - NAME_INSET));
  // Also for another row that is scrolled up to there.
  bool is_high = layout->selected == 0 || top < SAFE_TOP;
  layout->name_keeps = header == HEADER_NONE && is_high ? NAME_KEEPS : 0;
  push_hidden_rows(layout);
}

// Before `push`.
static int row_top(const Layout *layout, int row) {
  int grown = row > layout->selected ? layout->metrics->selected_height - layout->metrics->row_height : 0;
  return layout->first_top + row * (layout->metrics->row_height + ROW_GAP) + grown;
}

static int height_at_rest(const Layout *layout, int row) {
  return row == layout->selected ? layout->metrics->selected_height : layout->metrics->row_height;
}

static void push_hidden_rows(Layout *layout) {
  for (int i = 0; i < layout->count; i++) {
    int top = row_top(layout, i);
    if (!row_fits(layout, top, height_at_rest(layout, i))) {
      if (top < CENTER_Y) {
        layout->hidden_above = (int8_t)i;
      } else if (layout->hidden_below == NO_ROW) {
        layout->hidden_below = (int8_t)i;
      }
    }
  }
  // Every row beyond the nearest hidden one moves with it, so they never overlap.
  if (layout->hidden_above != NO_ROW) {
    int outside = max(layout->rows_from, EDGE_TOP) -
                  height_at_rest(layout, layout->hidden_above);
    int push = min(0, outside - row_top(layout, layout->hidden_above));
    for (int i = 0; i <= layout->hidden_above; i++) layout->push[i] = (int16_t)push;
  }
  if (layout->hidden_below != NO_ROW) {
    int push = max(0, EDGE_BOTTOM - row_top(layout, layout->hidden_below));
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
  for (int i = 0; i < HINT_LINES; i++) {
    frame->hint_baselines[i] = (int16_t)(metrics->empty_hint_baseline + i * (metrics->line_size + HINT_GAP));
  }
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
      // One that a finger scrolls out of view keeps what it had.
      const Layout *other = switched ? from : to;
      const Layout *seen =
          other->selected == i && !layout_shows(nearest, i) ? other : nearest;
      frame->rows[i].name_room = seen->name_room;
      frame->rows[i].name_keeps = seen->name_keeps;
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
  row->shown = row->bottom > EDGE_TOP && top < EDGE_BOTTOM;
  if (!row->shown) return;
  row->filled = filled;

  // The name follows the edge at its own height, and so do the dots, which move down as the
  // row grows. The letter and the bar keep their distance below the marker.
  int line = top + metrics->row_height / 2;
  int marker_y = lerp(line, top + metrics->markers_y, expansion);
  int half_name = lerp(half_at(line, 10), name_half_width(line), expansion);
  int dots_right = CENTER_X + half_at(marker_y, 6) - 7;
  row->name_x = (int16_t)(CENTER_X - half_name + NAME_INSET);
  row->name_baseline =
      (int16_t)(top + lerp(metrics->name_baseline, metrics->selected_name_baseline, expansion));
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
  row->name_right = (int16_t)(filled ? CENTER_X + half_name - NAME_INSET
                                     : row->markers[ROW_TODAY - DOTS + 1].left - 8);
}

// What the edge leaves on each side of the centre for a selected row's first line.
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

// All one size: closer together or smaller only when more would not fit the screen. Small ones are lower:
// nearer to the first row, and where the round screen is wide enough for ten.
static HeaderDots header_dots(int count) {
  if (count <= 7) return (HeaderDots){.size = 12, .gap = DOTS_GAP, .y = DOTS_Y};
  if (count == 8) return (HeaderDots){.size = 12, .gap = EIGHT_DOTS_GAP, .y = DOTS_Y};
  return (HeaderDots){.size = 10, .gap = SMALL_DOTS_GAP, .y = SMALL_DOTS_Y};
}

static void place_header_dots(Frame *frame, int top) {
  HeaderDots dots = header_dots(frame->count);
  int pitch = dots.size + dots.gap;
  int left = CENTER_X - ((frame->count - 1) * pitch + dots.size) / 2;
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
  return 2 * CENTER_X - STRIP_WIDTH + (2 * column + 1) * STRIP_WIDTH / WEEK_DAYS;
}

static bool letter_fits(int center_x, int baseline, int above) {
  int reach = center_x - CENTER_X;
  if (reach < 0) reach = -reach;
  return reach + LETTERS_HALF_WIDTH <= min(half_width(baseline - above, EDGE_REACH),
                                           half_width(baseline - 1, EDGE_REACH));
}

int32_t ease_in_out(int32_t elapsed, int32_t duration) {
  if (elapsed <= 0) return 0;
  if (elapsed >= duration) return PROGRESS_ONE;
  int32_t p = elapsed * PROGRESS_ONE / duration;
  if (2 * p < PROGRESS_ONE) return (4 * p * p * p) >> 20;
  int32_t rest = PROGRESS_ONE - p;
  return PROGRESS_ONE - ((4 * rest * rest * rest) >> 20);
}

int32_t ease_out(int32_t elapsed, int32_t duration) {
  if (elapsed <= 0) return 0;
  if (elapsed >= duration) return PROGRESS_ONE;
  int32_t rest = PROGRESS_ONE - elapsed * PROGRESS_ONE / duration;
  return PROGRESS_ONE - ((rest * rest * rest) >> 20);
}

ListDrag layout_drag(const Layout *start, int top, int distance) {
  int moved = distance < 0 ? min(0, distance + TOUCH_SLOP) : max(0, distance - TOUCH_SLOP);
  return layout_list_at(start, top + moved);
}

ListDrag layout_list_at(const Layout *start, int top) {
  int end = last_first_row(start);
  int lowest = min(scrolled_top(start, end), start->first_top);
  top = max(lowest, min(top, start->opening_top));
  if (top == lowest) return (ListDrag){.top = top, .from = top, .to = top, .nearest = top};
  int from = start->opening_top, to = lowest;
  for (int row = 0; row <= end + 1; row++) {
    int place = row <= end ? scrolled_top(start, row) : start->first_top;
    if (place >= top) from = min(from, place);
    if (place < top) to = max(to, place);
  }
  int32_t progress = (from - top) * PROGRESS_ONE / (from - to);
  return (ListDrag){.top = top,
                    .from = from,
                    .to = to,
                    .progress = progress,
                    .nearest = is_switched(progress) ? to : from};
}

int layout_roll_to(const Layout *start, int top, int speed) {
  ListDrag at = layout_list_at(start, top);
  int next = speed < 0 ? at.to : layout_list_at(start, at.top + 1).from;
  int nearest = layout_list_at(start, top + speed * ROLL_MS / 1000).nearest;
  return speed < 0 ? min(next, nearest) : max(next, nearest);
}

int32_t layout_roll_ms(int distance, int speed) {
  return max(ROLL_LEAST_MS, 3000 * distance / speed);
}

// The row that is the first one in view at the end of the list: as soon as the last one is whole.
static int last_first_row(const Layout *layout) {
  int height = rows_height(layout->count, layout->metrics);
  int row = 0;
  while (scrolled_top(layout, row) + height > ROWS_BOTTOM) row++;
  return row;
}

// The first row's top when `row` is the first one in view.
static int scrolled_top(const Layout *layout, int row) {
  return layout->opening_top - (row_top(layout, row) - layout->first_top);
}

Layout layout_scrolled(const Layout *layout, int first_top) {
  Layout scrolled = *layout;
  scrolled.hidden_above = NO_ROW;
  scrolled.hidden_below = NO_ROW;
  memset(scrolled.push, 0, sizeof(scrolled.push));
  place_rows(&scrolled, first_top, layout->rows_from > 0 ? HEADER_DOTS : HEADER_NONE);
  return scrolled;
}

Layout layout_tapped(const Layout *layout, int row) {
  const Metrics *metrics = layout->metrics;
  int pitch = metrics->row_height + ROW_GAP;
  int lowest = lowest_bar(layout);
  // The row that was selected makes the room: from below it the tapped one grows down, from above it up.
  int top = layout->first_top + row * pitch;
  if (layout->selected <= layout->hidden_above) {
    // Out of view it makes none: down too, or by a whole row up, so that the rows above stay whole.
    top = row_top(layout, row);
    if (top + metrics->selected_height > lowest) top -= pitch;
  }
  top = max(layout->opening_top, min(top, lowest - metrics->selected_height));
  // Nor does the last row end higher than when it is selected itself.
  int least = min(layout->opening_top, lowest - rows_height(layout->count, metrics));
  Layout tapped = *layout;
  tapped.selected = row;
  return layout_scrolled(&tapped, max(least, top - row * pitch));
}

bool layout_shows(const Layout *layout, int row) {
  return row > layout->hidden_above && (layout->hidden_below == NO_ROW || row < layout->hidden_below);
}

bool layout_shows_all(const Layout *layout) {
  return layout->hidden_above == NO_ROW && layout->hidden_below == NO_ROW;
}

int layout_middle_row(const Layout *layout) {
  int nearest = NO_ROW, least = SCREEN_HEIGHT;
  for (int i = 0; i < layout->count; i++) {
    int off = row_top(layout, i) + height_at_rest(layout, i) / 2 - CENTER_Y;
    if (off < 0) off = -off;
    if (!layout_shows(layout, i) || off >= least) continue;
    nearest = i;
    least = off;
  }
  return nearest;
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

int layout_touched_row(const Layout *layout, const Frame *frame, int x, int y) {
  int row = layout_row_at(frame, x, y);
  int selected = layout->selected;
  bool lowest = layout_shows(layout, selected) &&
                (selected == layout->count - 1 || !layout_shows(layout, selected + 1));
  int bottom = frame->rows[selected].bottom;
  if (row != NO_ROW || !lowest || y < bottom) return row;
  if (y >= min(bottom + UNDER_BAR, lowest_end(layout))) return NO_ROW;
  int left = x, right = x + 1;
  return clip_to_edge(y, &left, &right) ? selected : NO_ROW;
}

// Of any row at this size and header: the lowest one on the opening screen of the longest list.
static int lowest_end(const Layout *layout) {
  const Metrics *metrics = layout->metrics;
  int top = layout->rows_from > 0 ? top_below_dots(SLOTS, metrics) : top_without_header(SLOTS, metrics);
  int end = top + metrics->selected_height, pitch = metrics->row_height + ROW_GAP;
  return end + (ROWS_BOTTOM - end) / pitch * pitch;
}

int layout_notice_top(const Frame *frame) {
  int top = frame->rows_from > 0 ? NOTICE_TOP : NOTICE_TOP_NO_HEADER;
  for (int i = 0; i < frame->count; i++) {
    const RowFrame *row = &frame->rows[i];
    if (!row->shown || row->top >= top || row->bottom <= top) continue;
    if (!row->filled) {
      top = row->top;
    } else if (row->bottom <= NOTICE_TEXT_TOP) {
      top = row->bottom;
    }
  }
  return top;
}

// Half the width inside the edge over the lines y - margin to y + margin.
static int half_at(int y, int margin) {
  return min(half_width(y - margin, EDGE_REACH), half_width(y + margin - 1, EDGE_REACH));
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
