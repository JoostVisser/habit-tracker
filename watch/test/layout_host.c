#include <stdlib.h>

#include "check.h"
#include "gesture.h"
#include "layout.h"
#include "shape.h"

// What a text size gives, beside its metrics.
typedef struct {
  const Metrics *metrics;
  // How far the letters reach above and below their baseline.
  int name_above;
  int text_below;
  int letter_above;
  int whole_rows;   // that fit on the opening screen
  int titled_rows;  // the most that leave room for the title
  int bar_y;        // in the selected row, as the next one
  int letters_baseline;
  int rows_at_end; // that show with the last of a long list selected
  int small_rows;  // that fit below the dots when none of them is selected
  int name;        // its baseline in a closed row, from the top
  int selected_name;
} Size;

#if defined(PBL_ROUND)
static const Size SMALLER = {&METRICS_SMALLER, 11, 3, 9, 5, 3, 59, 57, 4, 6, 21, 21};
static const Size REGULAR = {&METRICS_REGULAR, 14, 4, 11, 4, 2, 63, 61, 4, 5, 24, 24};
static const Size LARGER = {&METRICS_LARGER, 18, 4, 11, 3, 2, 74, 72, 3, 4, 29, 29};
#else
static const Size SMALLER = {&METRICS_SMALLER, 11, 3, 9, 6, 5, 55, 53, 6, 7, 17, 18};
static const Size REGULAR = {&METRICS_REGULAR, 14, 4, 11, 5, 4, 60, 58, 5, 6, 20, 22};
static const Size LARGER = {&METRICS_LARGER, 18, 4, 11, 4, 3, 69, 67, 4, 5, 25, 26};
#endif
#define LETTER_HALF_WIDTH 7 // of the widest day letter
#define LIST_EDGE_TOP BY_SHAPE(8, 6) // a whole row starts here at the earliest
#define LIST_EDGE_BOTTOM BY_SHAPE(243, 222) // and ends here at the latest

#define BELOW_DOTS BY_SHAPE(46, 30) // no row shows above it below the header's dots
#define TRIANGLE_CLEAR BY_SHAPE(3, 1) // from a triangle to the nearest row, at least

// main() runs most checks for each.
static const Size *s_size = &SMALLER;
// Today's place in the strip. main() runs the checks for each.
static int s_today_column = ROW_TODAY;
// check_frame() looks at a list that a finger scrolled.
static bool s_scrolled;
// The layouts at rest that taps and drags lead to, from the one that check_taps() starts from.
static Layout s_places[1000];
static int s_place_count;

static void check_staying_frame(const Frame *f, const Frame *open);
static void check_line_place(const Frame *f, int row);
static void check_title_in_edge(const Frame *f);
static void check_line_in_edge(int half, int baseline);
static void check_last_two_regular(void);
static void check_gaps(const Frame *f, const Layout *from, const Layout *to);
static void check_still_rows(const Frame *f);
static void check_rows_above_last_two(const Frame *f);
static void check_larger_rows(void);
static void check_larger_rows_rect(void);
static void check_row_span(const Frame *f, int row, int top, int bottom);
static void check_whole_rows(const Frame *f, int from, int count);
static Frame rest_frame(int count, int selected, Header header);
static int lowest_bar(int count, Header header);
static void check_room_in_a_move(int count, int a, int b, Header header);
static void check_place(const Layout *place, Header header);
static void check_roll(const Layout *start, int top, int speed);
static void check_drag_examples(void);
static void check_drag_examples_rect(void);
static void check_under_notice(const Layout *place, const Frame *f);
static int off_middle(const RowFrame *row);
static void check_drag_frames(const Layout *place, Header header);
static void check_taps_on(const Layout *layout, Header header);
static void check_tap(const Layout *layout, int row, Header header);
static void check_touched_rows(const Layout *layout, Header header);
static void find_place(const Layout *layout);
static int height_of(int row, int selected);
static bool shows_streak(const RowFrame *row, int name_width, int streak_width);
static int dot_size(int count);
static int dots_top(int count);
static void check_wave(void);
static void check_starts(void);
static void check_one_dot(void);
static void check_celebration_frames(void);
static void check_disc_on_screen(const Marker *m);
static Frame celebration_frame(int count, int selected, int32_t elapsed, int32_t duration);
static int lift(int count, int i, int32_t ms);

static Layout at_rest(int count, int selected, Header header) {
  return layout_at_rest(count, selected, header, s_size->metrics);
}

static bool in_circle(int x, int y) {
  int dx = x - CENTER_X, dy = y - CENTER_Y;
  return dx * dx + dy * dy <= EDGE_REACH * EDGE_REACH;
}

// On the rectangle only the sides count: a row that slides off its top or bottom is cut by the screen.
static bool pixels_in_edge(int left, int right, int y) {
  if (IS_RECT) return left >= 4 && right <= 196;
  return in_circle(left, y) && in_circle(right, y) && in_circle(left, y + 1) &&
         in_circle(right, y + 1);
}

static void check_edge(void) {
  for (int y = -5; y < SCREEN_HEIGHT + 5; y++) {
    int half = half_width(y, EDGE_REACH);
    if (IS_RECT) CHECK_INT(half, 96); // above and below the screen too: a row keeps its width as it slides off
    if (half == 0) continue;
    CHECK(pixels_in_edge(CENTER_X - half, CENTER_X + half, y));
    CHECK(!pixels_in_edge(CENTER_X - half - 1, CENTER_X + half + 1, y));
  }
  // Whatever is asked for, what is left to draw lies inside the edge, and on the screen.
  for (int y = -10; y < SCREEN_HEIGHT + 10; y++) {
    int left = 0, right = SCREEN_WIDTH;
    if (clip_to_edge(y, &left, &right)) {
      CHECK(pixels_in_edge(left, right, y));
      CHECK(y >= 0 && y < SCREEN_HEIGHT);
    }
    left = CENTER_X - 5, right = CENTER_X + 5;
    bool whole = y >= BY_SHAPE(21, 0) && y < BY_SHAPE(240, 228);
    if (whole) CHECK(clip_to_edge(y, &left, &right) && right - left == 10);
    left = SCREEN_WIDTH - 3, right = SCREEN_WIDTH;
    CHECK(!clip_to_edge(y, &left, &right));
  }
  CHECK_INT(half_width(EDGE_TOP, EDGE_REACH), BY_SHAPE(0, 96));
  CHECK_INT(half_width(CENTER_Y, EDGE_REACH), BY_SHAPE(123, 96));
  // The screen itself, in its middle row and around it.
  int left = -9, right = SCREEN_WIDTH + 9;
  CHECK(clip_to_screen(CENTER_Y, &left, &right));
  CHECK_INT(right - left, BY_SHAPE(258, 200));
  CHECK(!clip_to_screen(-1, &left, &right) && !clip_to_screen(SCREEN_HEIGHT, &left, &right));
}

// draw.c cuts every shape to the edge (clip_to_edge); the rows' text it can't, so its boxes
// have to lie inside.
static void check_frame(const Frame *f, Header header) {
  for (int i = 0; i < f->count; i++) {
    const RowFrame *row = &f->rows[i];
    if (!row->shown) continue;
    if (i > 0 && f->rows[i - 1].shown) CHECK(row->top - f->rows[i - 1].bottom >= ROW_GAP);
    if (row->name_right > row->name_x) { // the streak's box ends here too
      CHECK(pixels_in_edge(row->name_x, row->name_right, row->name_baseline - s_size->name_above));
      // A selected row that slides off the round screen's bottom may lose a pixel of its letters there, at
      // the smaller size without a header and at the regular one below the dots: black on black. One that a
      // finger scrolls there loses a bit more, up to 2 px above the baseline, at the ends of its line. The
      // rectangle's sides are straight: there it loses nothing.
      bool slides_off = ((s_size == &SMALLER && header == HEADER_NONE) ||
                         (s_size == &REGULAR && header == HEADER_DOTS)) &&
                        row->bottom > EDGE_BOTTOM;
      int below = row->filled ? s_size->text_below - slides_off : 1;
      if (s_scrolled && row->filled && row->bottom > EDGE_BOTTOM) below = -2;
      CHECK(pixels_in_edge(row->name_x, row->name_right, row->name_baseline + below));
    }
    if (!row->filled) CHECK(row->name_right <= row->markers[4].left - 8);
    // The name goes from its place in a closed row to the one in a selected row.
    int name = row->name_baseline - row->top;
    CHECK(name >= s_size->name && name <= s_size->selected_name);
    for (int k = 0; IS_RECT && k < ROW_DAYS; k++) {
      const Marker *m = &row->markers[k];
      if (m->shown) CHECK(pixels_in_edge(m->left, m->left + m->size, m->top));
    }
    if (row->bar) CHECK(row->bar_y + BAR_HEIGHT < row->bottom);
    if (row->streak) CHECK(row->markers[ROW_TODAY].top >= row->name_baseline + 5);
    for (int k = 0; k < ROW_DAYS; k++) {
      const Marker *m = &row->markers[k];
      CHECK_INT(m->size % 2, 0); // so its inside splits exactly in half
      int column = s_today_column + k - ROW_TODAY;
      CHECK_INT(m->shown, row->filled ? column >= 0 && column < WEEK_DAYS : k >= 4 && k <= 6);
      if (m->letter) {
        CHECK(m->shown);
        int center = m->left + m->size / 2;
        CHECK(row->letters_baseline < row->bottom);
        CHECK(pixels_in_edge(center - LETTER_HALF_WIDTH, center + LETTER_HALF_WIDTH,
                               row->letters_baseline - s_size->letter_above));
        CHECK(pixels_in_edge(center - LETTER_HALF_WIDTH, center + LETTER_HALF_WIDTH,
                               row->letters_baseline - 1));
      }
      if (m->shown && k > 0 && row->markers[k - 1].shown && row->markers[k - 1].size > 0) {
        CHECK(row->markers[k - 1].left <= m->left);
      }
    }
  }
}

static void check_selected_at_rest(const Frame *f, int selected, Header header) {
  const RowFrame *row = &f->rows[selected];
  CHECK(row->filled && row->bar);
  CHECK_INT(row->name_baseline - row->top, s_size->selected_name);
  CHECK_INT(row->bar_y - row->top, s_size->bar_y);
  CHECK_INT(row->letters_baseline - row->top, s_size->letters_baseline);
  // Clear space between today's marker, its letter, its bar and the row's end.
  int letter_top = row->letters_baseline - s_size->letter_above;
  CHECK(letter_top - (row->markers[6].top + row->markers[6].size) >= 2);
  CHECK(row->bar_y - row->letters_baseline >= 2);
  CHECK(row->bottom - (row->bar_y + BAR_HEIGHT) >= BY_SHAPE(3, 2));
  // The name and the streak stay clear of the markers below them.
  CHECK(row->markers[6].top - (row->name_baseline + s_size->text_below) >= 3);
  CHECK_INT(row->bottom - row->top, s_size->metrics->selected_height);
  if (header == HEADER_DOTS) CHECK(row->top >= SAFE_TOP);
  CHECK(row->top >= LIST_EDGE_TOP && row->bottom <= lowest_bar(f->count, header));
  for (int column = 0; column < WEEK_DAYS; column++) {
    const Marker *m = &row->markers[ROW_TODAY + column - s_today_column];
    CHECK(m->shown && m->letter);
    CHECK_INT(m->size, column == s_today_column ? 14 : 10);
    CHECK_INT(m->left, (strip_center_x2(column) - m->size) / 2);
    CHECK(m->top - (row->name_baseline + s_size->text_below) >= 3);
    CHECK(pixels_in_edge(m->left, m->left + m->size, m->top));
    CHECK(pixels_in_edge(m->left, m->left + m->size, m->top + m->size - 1));
  }
  CHECK_INT(row->markers[ROW_TODAY].size, BAR_WIDTH); // the bar is right under today's marker
  // The strip is 176 px wide and centred: its outer slots are half a slot from its ends. The rectangle's is
  // 182 px, which splits evenly.
  CHECK_INT(strip_center_x2(0) + strip_center_x2(6), 2 * 2 * CENTER_X - BY_SHAPE(1, 0));
  int slot_x2 = 2 * STRIP_WIDTH / WEEK_DAYS;
  CHECK_INT((strip_center_x2(6) - strip_center_x2(0) + slot_x2 + BY_SHAPE(2, 0)) / 2, STRIP_WIDTH);
}

// The name fits between a collapsed row's outlines, and its dots inside the edge.
static void check_collapsed_at_rest(const Frame *f) {
  for (int i = 0; i < f->count; i++) {
    const RowFrame *row = &f->rows[i];
    if (!row->shown || row->filled) continue;
    CHECK_INT(row->name_baseline - row->top, s_size->name);
    CHECK(row->name_baseline - s_size->name_above - (row->top + 2) >= 2);
    int below_name = IS_RECT && s_size == &SMALLER ? 1 : 2;
    CHECK(row->bottom - 2 - (row->name_baseline + s_size->text_below) >= below_name);
    CHECK(row->name_right <= row->markers[4].left - 8);
    for (int k = 4; k <= ROW_TODAY; k++) {
      const Marker *m = &row->markers[k];
      CHECK_INT(m->size, k == 6 ? 14 : 10);
      CHECK(pixels_in_edge(m->left, m->left + m->size + 2, m->top));
      CHECK(pixels_in_edge(m->left, m->left + m->size + 2, m->top + m->size - 1));
      if (k > 4) CHECK_INT(m->left - (row->markers[k - 1].left + 10), 4);
    }
  }
}

// To the next habit, and to any other that shows: a finger can tap it.
static void check_moves(int count, Header header) {
  for (int a = 0; a < count; a++) {
    Frame start = rest_frame(count, a, header);
    for (int b = 0; b < count; b++) {
      bool next = b == a - 1 || b == a + 1;
      if (b == a || (!next && !start.rows[b].shown)) continue;
      Layout from = at_rest(count, a, header), to = at_rest(count, b, header);
      Frame frame, rest;
      for (int32_t progress = 0; progress <= PROGRESS_ONE; progress++) {
        layout_frame(&frame, &from, &to, progress, header, s_today_column);
        check_frame(&frame, header);
        check_gaps(&frame, &from, &to);
        if (progress > 0) continue;
        layout_frame(&rest, &from, &from, PROGRESS_ONE, header, s_today_column);
        CHECK(memcmp(&frame, &rest, sizeof(rest)) == 0);
      }
      check_selected_at_rest(&frame, b, header);
      check_collapsed_at_rest(&frame);
      // The end of a tween is the layout at rest, and so is the start of the next.
      layout_frame(&rest, &to, &to, 0, header, s_today_column);
      CHECK(memcmp(&frame, &rest, sizeof(rest)) == 0);
    }
  }
}

// Only a row that comes or goes is further from the next one.
static void check_gaps(const Frame *f, const Layout *from, const Layout *to) {
  for (int i = 1; i < f->count; i++) {
    bool stays = layout_shows(from, i) && layout_shows(to, i);
    bool above_stays = layout_shows(from, i - 1) && layout_shows(to, i - 1);
    if (stays && above_stays) CHECK_INT(f->rows[i].top - f->rows[i - 1].bottom, ROW_GAP);
  }
}

static Frame rest_frame(int count, int selected, Header header) {
  Layout layout = at_rest(count, selected, header);
  Frame frame;
  layout_frame(&frame, &layout, &layout, PROGRESS_ONE, header, s_today_column);
  return frame;
}

// Where the last habit's bar ends in a list that fills the screen. No selected one is lower without touch.
// On the rectangle two lists with a title end lower, to leave it room.
static int lowest_bar(int count, Header header) {
  if (IS_RECT && header == HEADER_DOTS && s_size == &SMALLER && count == 5) return 222;
  if (IS_RECT && header == HEADER_DOTS && s_size == &REGULAR && count == 4) return 218;
  if (IS_RECT && header == HEADER_NONE) return s_size == &SMALLER ? 219 : 222;
  if (IS_RECT) return s_size == &SMALLER ? 215 : s_size == &REGULAR ? 216 : 211;
  if (s_size == &SMALLER) return 214;
  return s_size == &REGULAR && header == HEADER_DOTS ? 226 : 212;
}

// A list that fits below the dots stays in place, whichever of its habits is selected. (On the round screen
// one of four at the regular size does scroll for its last habit.)
static void check_fitting_lists_stay(void) {
  for (int count = 1; count <= s_size->whole_rows; count++) {
    int top = rest_frame(count, 0, HEADER_DOTS).rows[0].top;
    for (int selected = 0; selected < count; selected++) {
      Frame f = rest_frame(count, selected, HEADER_DOTS);
      CHECK_INT(f.rows[0].top, top);
      check_whole_rows(&f, 0, count);
      CHECK_INT(f.hidden_above, NO_ROW);
      CHECK_INT(f.hidden_below, NO_ROW);
    }
  }
}

// Halfway to the next habit, 2 px lower in a selected row than in a closed one, a name is 1 px lower.
static void check_name_moves(void) {
  s_size = &REGULAR;
  Layout from = at_rest(3, 0, HEADER_DOTS), to = at_rest(3, 1, HEADER_DOTS);
  Frame f;
  layout_frame(&f, &from, &to, PROGRESS_ONE / 2, HEADER_DOTS, s_today_column);
  CHECK_INT(f.rows[0].name_baseline - f.rows[0].top, 21);
  CHECK_INT(f.rows[1].name_baseline - f.rows[1].top, 21);
}

// Two habits, and a selected row's days with the line under today in every column of the strip.
static void check_strip_rect(void) {
  s_size = &REGULAR;
  Frame f = rest_frame(2, 0, HEADER_DOTS);
  check_row_span(&f, 0, 78, 144);
  check_row_span(&f, 1, 146, 174);
  CHECK_INT(f.header_dots[0].top, 57);
  CHECK_INT(f.title_baseline, 46);
  for (int column = 0; column < WEEK_DAYS; column++) {
    int center = 22 + 26 * column;
    CHECK_INT(strip_center_x2(column), 2 * center);
    for (int y = 0; y < SCREEN_HEIGHT; y++) {
      int left = center - BAR_WIDTH / 2, right = left + BAR_WIDTH;
      CHECK(clip_to_edge(y, &left, &right));
      CHECK_INT(right - left, 14);
    }
  }
  CHECK_INT(BAR_HEIGHT, 3);
}

// The dots of a collapsed row: 10, 10 and 14 px, 4 px apart, ending 7 px from the edge.
static void check_collapsed_dots(void) {
  Frame f = rest_frame(6, 0, HEADER_DOTS);
  const Marker *m = f.rows[2].markers;
  CHECK_INT(f.rows[2].top, BY_SHAPE(148, 117));
  CHECK(!m[3].shown && m[4].shown);
  CHECK_INT(m[4].size, 10);
  CHECK_INT(m[6].size, 14);
  CHECK_INT(m[5].left - m[4].left, 14);
  CHECK_INT(m[6].left - m[5].left, 14);
  CHECK_INT(m[6].left + 14, CENTER_X + half_width(162 + 5, EDGE_REACH) - 7);
}

// Six habits below the dots at the regular size.
static void check_scrolling_regular(void) {
  static const int TOPS[] = {BY_SHAPE(46, 30), BY_SHAPE(122, 98), BY_SHAPE(158, 128), BY_SHAPE(194, 158), 188};
  const int whole = BY_SHAPE(4, 5), closed = BY_SHAPE(32, 28), open = BY_SHAPE(72, 66);
  s_size = &REGULAR;
  Frame f = rest_frame(6, 0, HEADER_DOTS);
  for (int i = 0; i < whole; i++) {
    CHECK_INT(f.rows[i].top, TOPS[i]);
    CHECK_INT(f.rows[i].bottom, TOPS[i] + (i == 0 ? open : closed));
  }
  CHECK(!f.rows[whole].shown);
  CHECK_INT(f.hidden_above, NO_ROW);
  CHECK_INT(f.hidden_below, whole);

  // The last one selected: as many rows, as low as the lowest one above.
  for (int count = whole; count <= SLOTS; count++) {
    f = rest_frame(count, count - 1, HEADER_DOTS);
    check_rows_above_last_two(&f);
    check_row_span(&f, count - 2, BY_SHAPE(118, 120), BY_SHAPE(150, 148));
    check_row_span(&f, count - 1, BY_SHAPE(154, 150), BY_SHAPE(226, 216));
    CHECK_INT(f.hidden_above, count - whole - 1); // NO_ROW is -1
    CHECK_INT(f.hidden_below, NO_ROW);
  }
  check_last_two_regular();

  // Shorter lists stay in place, and so does the last one without a header.
  static const int FIRST_TOPS[] = {0, BY_SHAPE(107, 93), BY_SHAPE(89, 78), BY_SHAPE(68, 63), 62};
  for (int count = 1; count < whole; count++) {
    for (int selected = 0; selected < count; selected++) {
      f = rest_frame(count, selected, HEADER_DOTS);
      CHECK_INT(f.rows[0].top, FIRST_TOPS[count]);
      CHECK_INT(f.rows[count - 1].bottom, FIRST_TOPS[count] + open + (count - 1) * BY_SHAPE(36, 30));
    }
  }
  for (int count = BY_SHAPE(4, 6); count <= SLOTS; count++) {
    f = rest_frame(count, count - 1, HEADER_NONE);
    check_row_span(&f, count - 1, BY_SHAPE(140, 156), BY_SHAPE(212, 222));
  }
}

// Between the last two habits only their bars grow and shrink: the rows above stay.
static void check_last_two_regular(void) {
  for (int count = BY_SHAPE(4, 5); count <= SLOTS; count++) {
    Layout before = at_rest(count, count - 2, HEADER_DOTS), last = at_rest(count, count - 1, HEADER_DOTS);
    for (int32_t progress = 0; progress <= PROGRESS_ONE; progress++) {
      Frame down, up;
      layout_frame(&down, &before, &last, progress, HEADER_DOTS, s_today_column);
      layout_frame(&up, &last, &before, progress, HEADER_DOTS, s_today_column);
      check_still_rows(&down);
      check_still_rows(&up);
    }
  }
}

static void check_still_rows(const Frame *f) {
  int last = f->count - 1;
  check_rows_above_last_two(f);
  CHECK_INT(f->rows[last - 1].top, BY_SHAPE(118, 120));
  CHECK_INT(f->rows[last].bottom, BY_SHAPE(226, 216));
}

static void check_rows_above_last_two(const Frame *f) {
  int last = f->count - 1;
  if (IS_RECT) {
    check_row_span(f, last - 4, 30, 58);
    check_row_span(f, last - 3, 60, 88);
    check_row_span(f, last - 2, 90, 118);
    return;
  }
  check_row_span(f, last - 3, 46, 78);
  check_row_span(f, last - 2, 82, 114);
}

// At the larger size three rows fill the screen exactly, and four the rectangle, whichever is selected.
static void check_scrolling_larger(void) {
  s_size = &LARGER;
  if (IS_RECT) {
    check_larger_rows_rect();
  } else {
    check_larger_rows();
  }

  // The name, and with it the streak.
  Frame f = rest_frame(3, 0, HEADER_DOTS);
  CHECK_INT(f.rows[0].name_baseline - f.rows[0].top, BY_SHAPE(29, 26));
}

static void check_larger_rows(void) {
  Frame f = rest_frame(10, 0, HEADER_DOTS);
  check_row_span(&f, 0, 46, 128);
  check_row_span(&f, 1, 132, 170);
  check_row_span(&f, 2, 174, 212);
  CHECK(!f.rows[3].shown);
  CHECK_INT(f.hidden_above, NO_ROW);
  CHECK_INT(f.hidden_below, 3);

  f = rest_frame(10, 9, HEADER_DOTS);
  CHECK(!f.rows[6].shown);
  check_row_span(&f, 7, 46, 84);
  check_row_span(&f, 8, 88, 126);
  check_row_span(&f, 9, 130, 212);
  CHECK_INT(f.hidden_above, 6);
  CHECK_INT(f.hidden_below, NO_ROW);

  // A list of three never scrolls.
  for (int selected = 0; selected < 3; selected++) {
    f = rest_frame(3, selected, HEADER_DOTS);
    CHECK_INT(f.rows[0].top, 46);
    CHECK_INT(f.rows[2].bottom, 212);
    CHECK(!f.title && f.header_dots[0].shown);
    CHECK_INT(f.hidden_above, NO_ROW);
    CHECK_INT(f.hidden_below, NO_ROW);
  }
}

static void check_larger_rows_rect(void) {
  Frame f = rest_frame(10, 0, HEADER_DOTS);
  check_whole_rows(&f, 0, 4);
  check_row_span(&f, 0, 30, 106);
  check_row_span(&f, 1, 108, 141);
  check_row_span(&f, 2, 143, 176);
  check_row_span(&f, 3, 178, 211);
  CHECK_INT(f.hidden_above, NO_ROW);
  CHECK_INT(f.hidden_below, 4);

  f = rest_frame(10, 9, HEADER_DOTS);
  check_whole_rows(&f, 6, 4);
  check_row_span(&f, 6, 30, 63);
  check_row_span(&f, 7, 65, 98);
  check_row_span(&f, 8, 100, 133);
  check_row_span(&f, 9, 135, 211);
  CHECK_INT(f.hidden_above, 5);
  CHECK_INT(f.hidden_below, NO_ROW);
}

static void check_row_span(const Frame *f, int row, int top, int bottom) {
  CHECK(f->rows[row].shown);
  CHECK_INT(f->rows[row].top, top);
  CHECK_INT(f->rows[row].bottom, bottom);
}

// The first row's top on the opening screen, per header and number of habits. Without a header a row more
// fits.
static void check_opening_rows(void) {
#if defined(PBL_ROUND)
  static const int SMALLER_TOPS[HEADER_VALUES][SLOTS] = {
      [HEADER_DOTS] = {110, 94, 78, 52, 46, 46, 46, 46, 46, 46},
      [HEADER_NONE] = {97, 81, 65, 49, 20, 17, 17, 17, 17, 17},
  };
  static const int REGULAR_TOPS[HEADER_VALUES][SLOTS] = {
      [HEADER_DOTS] = {107, 89, 68, 46, 46, 46, 46, 46, 46, 46},
      [HEADER_NONE] = {94, 76, 58, 32, 22, 22, 22, 22, 22, 22},
  };
  static const int LARGER_TOPS[HEADER_VALUES][SLOTS] = {
      [HEADER_DOTS] = {102, 81, 46, 46, 46, 46, 46, 46, 46, 46},
      [HEADER_NONE] = {89, 68, 46, 26, 26, 26, 26, 26, 26, 26},
  };
#else
  static const int SMALLER_TOPS[HEADER_VALUES][SLOTS] = {
      [HEADER_DOTS] = {96, 83, 71, 62, 62, 30, 30, 30, 30, 30},
      [HEADER_NONE] = {84, 71, 59, 46, 34, 21, 9, 9, 9, 9},
  };
  static const int REGULAR_TOPS[HEADER_VALUES][SLOTS] = {
      [HEADER_DOTS] = {93, 78, 63, 62, 30, 30, 30, 30, 30, 30},
      [HEADER_NONE] = {81, 66, 51, 36, 21, 6, 6, 6, 6, 6},
  };
  static const int LARGER_TOPS[HEADER_VALUES][SLOTS] = {
      [HEADER_DOTS] = {88, 70, 62, 30, 30, 30, 30, 30, 30, 30},
      [HEADER_NONE] = {76, 58, 41, 23, 6, 6, 6, 6, 6, 6},
  };
#endif
  const int(*tops)[SLOTS] = s_size == &SMALLER   ? SMALLER_TOPS
                            : s_size == &REGULAR ? REGULAR_TOPS
                                                 : LARGER_TOPS;
  for (int header = 0; header < HEADER_VALUES; header++) {
    const int fit = s_size->whole_rows + (header == HEADER_NONE);
    for (int count = 1; count <= SLOTS; count++) {
      Frame f = rest_frame(count, 0, (Header)header);
      CHECK_INT(f.rows[0].top, tops[header][count - 1]);
      CHECK_INT(f.hidden_above, NO_ROW);
      CHECK_INT(f.hidden_below, count > fit ? fit : NO_ROW);
      check_whole_rows(&f, 0, count < fit ? count : fit);
    }
  }
}

// Without a header the list's first and last whole row are equally far from the screen's edges, on the
// rectangle to the pixel that an odd height leaves.
static void check_centered_without_header(void) {
  const int fit = s_size->whole_rows + 1;
  for (int count = 1; count <= SLOTS; count++) {
    // These two start higher, so that they never move for their last habit.
    if (!IS_RECT && s_size == &SMALLER && count == 5) continue;
    if (!IS_RECT && s_size == &REGULAR && count == 4) continue;
    // Three at larger are a pixel off the middle: they would move for the last one.
    const bool off = s_size == &LARGER && count == 3;
    Frame f = rest_frame(count, 0, HEADER_NONE);
    const int above = f.rows[0].top;
    const int below = SCREEN_HEIGHT - f.rows[(count < fit ? count : fit) - 1].bottom;
    CHECK_INT(below - above, IS_RECT ? (above + below) % 2 : off ? 2 : 0);
  }
}

// The triangles are equally far from the screen's edges, and at least 3 px from the nearest row, on the
// rectangle 1 px.
static void check_triangles(void) {
  CHECK_INT(TRIANGLE_UP_Y, SCREEN_HEIGHT - 1 - TRIANGLE_DOWN_Y);
  const int up_end = TRIANGLE_UP_Y + TRIANGLE_HEIGHT, down_start = TRIANGLE_DOWN_Y - TRIANGLE_HEIGHT + 1;
  for (int header = 0; header < HEADER_VALUES; header++) {
    for (int count = 1; count <= SLOTS; count++) {
      for (int selected = 0; selected < count; selected++) {
        Frame f = rest_frame(count, selected, (Header)header);
        for (int i = 0; i < count; i++) {
          if (!f.rows[i].shown) continue;
          if (f.hidden_above != NO_ROW) CHECK(f.rows[i].top >= up_end + TRIANGLE_CLEAR);
          if (f.hidden_below != NO_ROW) CHECK(f.rows[i].bottom + TRIANGLE_CLEAR <= down_start);
        }
      }
    }
  }
}

// These rows are whole and right below each other, and no other row shows.
static void check_whole_rows(const Frame *f, int from, int count) {
  for (int i = 0; i < f->count; i++) {
    const RowFrame *row = &f->rows[i];
    bool whole = i >= from && i < from + count;
    CHECK_INT(row->shown, whole);
    if (!whole) continue;
    CHECK(row->top >= LIST_EDGE_TOP && row->bottom <= LIST_EDGE_BOTTOM);
    CHECK_INT(row->bottom - row->top,
              row->filled ? s_size->metrics->selected_height : s_size->metrics->row_height);
    if (i > from) CHECK_INT(row->top - f->rows[i - 1].bottom, ROW_GAP);
  }
}

// Without a header the first presses only move the selection. Then the list scrolls by whole rows, so the
// selected one keeps its place until the last. On the rectangle the last one has room for as many rows above
// it as the others.
static void check_scrolling_without_header(void) {
  static const int FIRST[] = {BY_SHAPE(17, 9), BY_SHAPE(22, 6), BY_SHAPE(26, 6)};
  static const int STAYS[] = {BY_SHAPE(145, 134), BY_SHAPE(130, 126), BY_SHAPE(110, 111)};
  static const int LAST[] = {BY_SHAPE(148, 159), BY_SHAPE(140, 156), BY_SHAPE(130, 146)};
  int size = s_size == &SMALLER ? 0 : s_size == &REGULAR ? 1 : 2;
  int fit = s_size->whole_rows + 1, at_end = BY_SHAPE(fit - 1, fit);
  int pitch = s_size->metrics->row_height + ROW_GAP;
  for (int count = fit + 1; count <= SLOTS; count++) {
    for (int selected = 0; selected < count; selected++) {
      Frame f = rest_frame(count, selected, HEADER_NONE);
      int top = FIRST[size] + selected * pitch;
      if (selected == count - 1) {
        CHECK_INT(f.rows[selected].top, LAST[size]);
        check_whole_rows(&f, count - at_end, at_end);
        CHECK_INT(f.hidden_above, count - at_end - 1);
        CHECK_INT(f.hidden_below, NO_ROW);
        continue;
      }
      CHECK_INT(f.rows[selected].top, top < STAYS[size] ? top : STAYS[size]);
      int scrolled = selected < fit - 1 ? 0 : selected - fit + 2;
      check_whole_rows(&f, scrolled, fit);
      CHECK_INT(f.hidden_above, scrolled - 1); // NO_ROW is -1
      CHECK_INT(f.hidden_below, scrolled + fit < count ? scrolled + fit : NO_ROW);
    }
  }
  // A shorter list doesn't move at all. One that just fits the round screen does for its last habit,
  // which takes the first row out of sight.
  for (int count = 1; count <= fit; count++) {
    int first = rest_frame(count, 0, HEADER_NONE).rows[0].top;
    for (int selected = 0; selected < count; selected++) {
      Frame f = rest_frame(count, selected, HEADER_NONE);
      bool moves = !IS_RECT && count == fit && selected == count - 1;
      CHECK_INT(f.hidden_above, moves ? 0 : NO_ROW);
      CHECK_INT(f.hidden_below, NO_ROW);
      check_whole_rows(&f, moves, count - moves);
      if (!moves) CHECK_INT(f.rows[0].top, first);
    }
  }
}

// What the first row has for its name and its streak without a header, and which of the two gives way.
// Widths as Gothic Bold measures them.
static void check_first_name_room(void) {
  const int room = IS_RECT ? 170 : s_size == &SMALLER ? 98 : s_size == &REGULAR ? 120 : 138;
  const Frame f = rest_frame(6, 0, HEADER_NONE);
  const RowFrame *row = &f.rows[0];
  CHECK_INT(row->name_room, room);
  if (IS_RECT) { // as wide as every other row
    static const int DAYS_365[] = {59, 68, 68}, MEDITATE[] = {60, 81, 83};
    const int size = s_size == &SMALLER ? 0 : s_size == &REGULAR ? 1 : 2;
    const int days_4 = s_size == &SMALLER ? 43 : 48, morning_walk_with_mother = 230;
    CHECK(shows_streak(row, MEDITATE[size], DAYS_365[size]));
    CHECK(shows_streak(row, morning_walk_with_mother, days_4)); // it is cut
    const Frame dots = rest_frame(6, 0, HEADER_DOTS);
    CHECK_INT(dots.rows[0].name_room, room);
    CHECK(shows_streak(&dots.rows[0], MEDITATE[size], DAYS_365[size]));
    CHECK(shows_streak(&dots.rows[0], morning_walk_with_mother, days_4));
  } else if (s_size == &SMALLER) {
    const int days_365 = 59, days_4 = 43, read = 33, meditate = 60;
    CHECK(!shows_streak(row, meditate, days_365));
    CHECK(shows_streak(row, read, days_365)); // they fill the line
    CHECK(!shows_streak(row, meditate, days_4));
    CHECK(shows_streak(row, read, days_4));
    const Frame second = rest_frame(6, 1, HEADER_NONE), dots = rest_frame(6, 0, HEADER_DOTS);
    CHECK(shows_streak(&second.rows[1], meditate, days_365));
    CHECK(shows_streak(&dots.rows[0], meditate, days_365));
  } else if (s_size == &REGULAR) {
    const int days_365 = 68, days_4 = 48, longest = 170;
    CHECK(!shows_streak(row, longest, days_365));
    CHECK(shows_streak(row, 46, days_365)); // whole beside it
    CHECK(!shows_streak(row, 47, days_365));
    CHECK(shows_streak(row, longest, days_4)); // it keeps 66 px
  } else {
    const int days_365 = 68, days_4 = 48, meditate = 83, morning_walk = 121, longest = 230;
    const Frame dots = rest_frame(6, 0, HEADER_DOTS);
    CHECK(!shows_streak(row, meditate, days_365));
    CHECK(shows_streak(row, meditate, days_4));
    CHECK(shows_streak(row, longest, days_365)); // it keeps exactly 64 px
    CHECK(shows_streak(&dots.rows[0], meditate, days_365));
    CHECK(!shows_streak(&dots.rows[0], morning_walk, days_365));
    CHECK(shows_streak(&dots.rows[0], longest, days_365));
  }
}

// Another row scrolled up to where the first one stands has the same room, and the same one gives way.
static void check_name_room_scrolled_up(void) {
  const Frame first = rest_frame(SLOTS, 0, HEADER_NONE);
  for (int selected = 1; selected < 4; selected++) {
    Layout rest = at_rest(SLOTS, selected, HEADER_NONE);
    Layout up = layout_scrolled(&rest, rest.opening_top - selected * (s_size->metrics->row_height + ROW_GAP));
    Frame f;
    layout_frame(&f, &up, &up, PROGRESS_ONE, HEADER_NONE, s_today_column);
    CHECK_INT(f.rows[selected].top, first.rows[0].top);
    CHECK_INT(f.rows[selected].name_room, first.rows[0].name_room);
    for (int name = 20; name <= 230; name++) {
      CHECK_INT(shows_streak(&f.rows[selected], name, 68), shows_streak(&first.rows[0], name, 68));
    }
  }
}

// At the larger size a name that fits its line only without the streak has it alone, on every row. At the
// other sizes only the round screen's first row without a header lets a streak go. What a row has is what it
// has at rest, also while it moves.
static void check_streak_gives_way(void) {
  const bool larger = s_size == &LARGER;
  const int streak = 68;
  for (int header = 0; header < HEADER_VALUES; header++) {
    for (int count = 1; count <= SLOTS; count++) {
      for (int selected = 0; selected < count; selected++) {
        Frame f = rest_frame(count, selected, (Header)header);
        const RowFrame *row = &f.rows[selected];
        const int room = row->name_right - row->name_x, beside = room - 6 - streak;
        CHECK_INT(row->name_room, room);
        if (!IS_RECT && selected == 0 && header == HEADER_NONE) continue; // see check_first_name_room
        CHECK(shows_streak(row, beside, streak));
        CHECK_INT(shows_streak(row, beside + 1, streak), !larger);
        CHECK_INT(shows_streak(row, room, streak), !larger);
        CHECK(shows_streak(row, room + 1, streak));
      }
      for (int a = 0; a + 1 < count; a++) check_room_in_a_move(count, a, a + 1, (Header)header);
      for (int a = 1; a < count; a++) check_room_in_a_move(count, a, a - 1, (Header)header);
    }
  }
}

static void check_room_in_a_move(int count, int a, int b, Header header) {
  Layout from = at_rest(count, a, header), to = at_rest(count, b, header);
  const int room_a = rest_frame(count, a, header).rows[a].name_room;
  const int room_b = rest_frame(count, b, header).rows[b].name_room;
  for (int32_t progress = 0; progress <= PROGRESS_ONE; progress += 16) {
    Frame f;
    layout_frame(&f, &from, &to, progress, header, s_today_column);
    if (f.rows[a].filled) CHECK_INT(f.rows[a].name_room, room_a);
    if (f.rows[b].filled) CHECK_INT(f.rows[b].name_room, room_b);
  }
}

static bool shows_streak(const RowFrame *row, int name_width, int streak_width) {
  return layout_shows_streak(row, name_width, streak_width, s_size->metrics);
}

// Below the dots the list scrolls by whole rows, so the selected row keeps its place from the one
// where scrolling starts to the last but one. As many rows show as at the opening, and the triangles
// point past them.
static void check_whole_row_steps(void) {
  // Of the first habits, of those from which on it stays, and of the last one.
#if defined(PBL_ROUND)
  static const int SMALLER_TOPS[] = {46, 78, 110, 142, 142, 148};
  static const int REGULAR_TOPS[] = {46, 82, 118, 118, 118, 154};
  static const int LARGER_TOPS[] = {46, 88, 88, 88, 88, 130};
#else
  static const int SMALLER_TOPS[] = {30, 55, 80, 105, 130, 155};
  static const int REGULAR_TOPS[] = {30, 60, 90, 120, 120, 150};
  static const int LARGER_TOPS[] = {30, 65, 100, 100, 100, 135};
#endif
  const int *tops = s_size == &SMALLER   ? SMALLER_TOPS
                    : s_size == &REGULAR ? REGULAR_TOPS
                                         : LARGER_TOPS;
  int pitch = s_size->metrics->row_height + ROW_GAP;
  for (int count = BY_SHAPE(5, s_size->whole_rows); count <= SLOTS; count++) {
    int first_top = BELOW_DOTS;
    for (int selected = 0; selected < count; selected++) {
      bool last = selected == count - 1;
      Frame f = rest_frame(count, selected, HEADER_DOTS);
      CHECK_INT(f.rows[selected].top, tops[last ? 5 : selected < 4 ? selected : 4]);
      int whole = 0, end = 0;
      for (int i = 0; i < count; i++) {
        whole += f.rows[i].shown;
        if (f.rows[i].shown) end = i + 1;
      }
      CHECK_INT(whole, last && count > s_size->rows_at_end ? s_size->rows_at_end : s_size->whole_rows);
      CHECK_INT(f.hidden_above, end - whole - 1); // NO_ROW is -1
      CHECK_INT(f.hidden_below, end < count ? end : NO_ROW);
      int top = at_rest(count, selected, HEADER_DOTS).first_top;
      if (!last) CHECK(top == first_top || top == first_top - pitch);
      first_top = top;
    }
  }
  if (IS_RECT || s_size == &SMALLER) return; // there four habits don't scroll
  static const int REGULAR_FOUR[] = {46, 82, 118, 154};
  static const int LARGER_FOUR[] = {46, 88, 88, 130};
  for (int selected = 0; selected < 4; selected++) {
    CHECK_INT(rest_frame(4, selected, HEADER_DOTS).rows[selected].top,
              (s_size == &REGULAR ? REGULAR_FOUR : LARGER_FOUR)[selected]);
  }
}

// Up to 3 / 2 / 2 habits, or 5 / 4 / 3 on the rectangle: the large title above the dots. Nothing moves but the
// rows' heights and the line, and the list never scrolls. What comes after the round numbers is only the
// rectangle's.
static void check_title(void) {
  static const int SMALLER_FIRST_ROW[] = {BY_SHAPE(110, 96), BY_SHAPE(94, 83), BY_SHAPE(78, 71), 62, 62};
  static const int REGULAR_FIRST_ROW[] = {BY_SHAPE(107, 93), BY_SHAPE(89, 78), 63, 62};
  static const int LARGER_FIRST_ROW[] = {BY_SHAPE(102, 88), BY_SHAPE(81, 70), 62};
  const int *first_row = s_size == &SMALLER   ? SMALLER_FIRST_ROW
                         : s_size == &REGULAR ? REGULAR_FIRST_ROW
                                              : LARGER_FIRST_ROW;
  const int most = s_size->titled_rows;
  for (int count = 1; count <= most; count++) {
    for (int selected = 0; selected < count; selected++) {
      for (int next = selected == 0 ? 0 : selected - 1; next <= selected + 1 && next < count; next++) {
        Layout from = at_rest(count, selected, HEADER_DOTS);
        Layout to = at_rest(count, next, HEADER_DOTS);
        for (int32_t progress = 0; progress <= PROGRESS_ONE; progress += PROGRESS_ONE / 32) {
          Frame f;
          layout_frame(&f, &from, &to, progress, HEADER_DOTS, s_today_column);
          int top = first_row[count - 1];
          CHECK(f.title);
          CHECK_INT(f.rows[0].top, top);
          CHECK_INT(f.header_dots[0].top, top - BY_SHAPE(22, 21));
          CHECK_INT(f.title_baseline, top - BY_SHAPE(33, 32));
          int closed = (count - 1) * (s_size->metrics->row_height + ROW_GAP);
          CHECK_INT(f.rows[count - 1].bottom, top + closed + s_size->metrics->selected_height);
          check_title_in_edge(&f);
          if (IS_RECT) CHECK(f.title_baseline - 20 >= 10);
          CHECK(f.rows[count - 1].bottom <= lowest_bar(count, HEADER_DOTS));
          CHECK_INT(f.hidden_above, NO_ROW);
          CHECK_INT(f.hidden_below, NO_ROW);
          // In the shorter lists every row ends above a notice, which else would hide the last one whole.
          if (IS_RECT && (count < most || s_size == &LARGER)) CHECK_INT(layout_notice_top(&f), NOTICE_TOP);
        }
      }
    }
  }
  if (s_size == &SMALLER) CHECK_INT(rest_frame(3, 2, HEADER_DOTS).rows[2].bottom, BY_SHAPE(208, 181));
  for (int count = most + 1; count <= SLOTS; count++) CHECK(!rest_frame(count, 0, HEADER_DOTS).title);
  for (int count = 1; count <= SLOTS; count++) CHECK(!rest_frame(count, 0, HEADER_NONE).title);
}

// "Habity": 129 px of ink, from 65 px left of the centre to 64 px right, 20 px high.
static void check_title_in_edge(const Frame *f) {
  CHECK(pixels_in_edge(CENTER_X - 65, CENTER_X + 65, f->title_baseline - 20));
  CHECK(f->title_baseline - 20 >= 0);
}

// Ten dots just fit between the edge and the first row.
static void check_ten(void) {
  for (int selected = 0; selected < 10; selected++) {
    Frame f = rest_frame(10, selected, HEADER_DOTS);
    CHECK_INT(f.header_dots[0].left, BY_SHAPE(62, 14));
    CHECK_INT(f.header_dots[9].left + 10, BY_SHAPE(198, 186));
    CHECK_INT(f.header_dots[0].top, BY_SHAPE(27, 11));
    CHECK_INT(f.header_line.top, BY_SHAPE(40, 24));
    CHECK_INT(f.header_line.width, 10);
  }
  Layout from = at_rest(10, 8, HEADER_DOTS), to = at_rest(10, 9, HEADER_DOTS);
  Frame f;
  layout_frame(&f, &from, &to, PROGRESS_ONE / 2, HEADER_DOTS, s_today_column);
  CHECK_INT(f.header_line.left, (f.header_dots[8].left + f.header_dots[9].left) / 2);
  CHECK_INT(f.header_line.row, 9);
}

// The dots that stay: one place for every selection and in every frame, and no row reaches them.
static void check_staying_dots(void) {
  const int fit = s_size->whole_rows;
  for (int count = 1; count <= SLOTS; count++) {
    const Frame open = rest_frame(count, 0, HEADER_DOTS);
    CHECK(count < fit || open.header_dots[0].top == dots_top(count));
    for (int selected = 0; selected < count; selected++) {
      Frame f = rest_frame(count, selected, HEADER_DOTS);
      check_staying_frame(&f, &open);
      int first = 0;
      while (!f.rows[first].shown) first++;
      CHECK(f.rows[first].top >= BELOW_DOTS); // whole, not cut
      CHECK(f.rows[first].top - (f.header_dots[0].top + dot_size(count)) >= 9);
      CHECK_INT(f.hidden_above, first - 1); // NO_ROW is -1
      // A hidden row goes no further than just out of sight, so a tween slides it at the list's pace.
      if (count == s_size->rows_at_end + 1 && selected == count - 1) {
        // Above the smaller size, and always on the rectangle, the next row starts right below the dots, so
        // this one is out by its own scrolling.
        bool pushed = !IS_RECT && s_size == &SMALLER;
        CHECK_INT(f.rows[0].bottom, pushed ? BELOW_DOTS : BELOW_DOTS - ROW_GAP);
      }
      if (count >= fit && selected == count - 1) {
        CHECK_INT(selected - first + 1, s_size->rows_at_end);
        CHECK_INT(f.rows[selected].bottom, lowest_bar(count, HEADER_DOTS));
      }
      if (selected < count - 1) CHECK(f.rows[selected + 1].shown);
      for (int next = selected - 1; next <= selected + 1; next += 2) {
        if (next < 0 || next >= count) continue;
        Layout from = at_rest(count, selected, HEADER_DOTS), to = at_rest(count, next, HEADER_DOTS);
        for (int32_t progress = 0; progress <= PROGRESS_ONE; progress += PROGRESS_ONE / 32) {
          layout_frame(&f, &from, &to, progress, HEADER_DOTS, s_today_column);
          check_staying_frame(&f, &open);
        }
      }
    }
  }
}

// The line under the selected habit's dot: at rest, through every tween, and when a press ends one.
static void check_header_line(void) {
  for (int count = 1; count <= SLOTS; count++) {
    for (int selected = 0; selected < count; selected++) {
      Frame rest = rest_frame(count, selected, HEADER_DOTS);
      check_line_place(&rest, selected);
      CHECK_INT(rest.header_line.left, rest.header_dots[selected].left);
      for (int next = selected - 1; next <= selected + 1; next += 2) {
        if (next < 0 || next >= count) continue;
        Layout from = at_rest(count, selected, HEADER_DOTS);
        Layout to = at_rest(count, next, HEADER_DOTS);
        int start = rest.header_dots[selected].left, end = rest.header_dots[next].left;
        Frame f;
        for (int32_t progress = 0; progress <= PROGRESS_ONE; progress += PROGRESS_ONE / 32) {
          layout_frame(&f, &from, &to, progress, HEADER_DOTS, s_today_column);
          check_line_place(&f, progress * 2 >= PROGRESS_ONE ? next : selected);
          // On the straight way between the dots, by the list's own progress, within a pixel.
          int off = (f.header_line.left - start) * PROGRESS_ONE - (end - start) * progress;
          CHECK(off < PROGRESS_ONE && off > -PROGRESS_ONE);
        }
        layout_frame(&f, &from, &to, PROGRESS_ONE / 2, HEADER_DOTS, s_today_column);
        CHECK_INT(f.header_line.left, (start + end) / 2);
        // A press during this tween ends it: the next one starts with the line under this dot.
        for (int after = next - 1; after <= next + 1; after++) {
          if (after < 0 || after >= count) continue;
          Layout then = at_rest(count, after, HEADER_DOTS);
          layout_frame(&f, &to, &then, 0, HEADER_DOTS, s_today_column);
          check_line_place(&f, next);
          CHECK_INT(f.header_line.left, end);
        }
      }
    }
  }
  CHECK(!rest_frame(5, 0, HEADER_NONE).header_line.shown);
  CHECK(!rest_frame(0, 0, HEADER_DOTS).header_line.shown);
}

static void check_line_place(const Frame *f, int row) {
  const HeaderLine *l = &f->header_line;
  CHECK(l->shown);
  CHECK_INT(l->row, row);
  CHECK_INT(l->top, f->header_dots[0].top + dot_size(f->count) + 3);
  CHECK_INT(l->width, dot_size(f->count));
  CHECK(pixels_in_edge(l->left, l->left + l->width, l->top));
  CHECK_INT(HEADER_LINE_HEIGHT, 2);
  int bottom = l->top + HEADER_LINE_HEIGHT;
  bool full = f->count >= s_size->whole_rows; // the first row starts at BELOW_DOTS
  if (full) CHECK(f->rows_from - bottom >= 4);
  for (int i = 0; i < f->count; i++) {
    if (!full) CHECK(f->rows[i].top - bottom >= 4);
  }
}

static void check_staying_frame(const Frame *f, const Frame *open) {
  bool full = f->count >= s_size->whole_rows;
  CHECK(memcmp(f->header_dots, open->header_dots, sizeof(f->header_dots)) == 0);
  CHECK_INT(f->title, f->count <= s_size->titled_rows);
  CHECK_INT(f->rows_from, BELOW_DOTS); // draw.c clears everything above it
  for (int i = 0; i < f->count; i++) {
    CHECK_INT(f->rows[i].shown, f->rows[i].bottom > BELOW_DOTS && f->rows[i].top < EDGE_BOTTOM);
    // A short list's dots are lower, but its rows never come near them.
    if (f->rows[i].shown) CHECK(f->rows[i].top >= f->header_dots[0].top + 12 || full);
  }
  if (full) CHECK(f->header_dots[0].top + dot_size(f->count) <= f->rows_from - 9);
}

#define CELEBRATION 1140 // ms

// One after another, then twice together.
static void check_wave(void) {
  const struct { int ms; int up[7]; } moments[] = {
      {0, {0}},
      {120, {8, 5, 0, 0, 0, 0, 0}},
      {350, {0, 0, 4, 8, 7, 0, 0}},
      {540, {0, 0, 0, 0, 0, 5, 8}},
      {660, {0}},
      {780, {8, 8, 8, 8, 8, 8, 8}},
      {900, {0}},
      {1020, {8, 8, 8, 8, 8, 8, 8}},
      {1140, {0}},
      {5000, {0}},
      {3767635, {0}}}; // times 1140 it wraps around to a dot's top
  for (size_t m = 0; m < sizeof(moments) / sizeof(moments[0]); m++) {
    for (int i = 0; i < 7; i++) CHECK_INT(lift(7, i, moments[m].ms), moments[m].up[i]);
  }
}

// Each dot is at its top 120 ms after its start, with the same heights on both sides of it.
static void check_starts(void) {
  static const int TEN[] = {0, 46, 93, 140, 186, 233, 280, 326, 373, 420};
  static const int TWO[] = {0, 420};
  for (int ms = 0; ms <= 240; ms++) {
    int up = lift(1, 0, ms);
    for (int i = 0; i < 10; i++) CHECK_INT(lift(10, i, TEN[i] + ms), up);
    for (int i = 0; i < 2; i++) CHECK_INT(lift(2, i, TWO[i] + ms), up);
    CHECK_INT(lift(1, 0, 240 - ms), up);
  }
}

static void check_one_dot(void) {
  CHECK_INT(lift(1, 0, 120), 8);
  for (int ms = 240; ms <= 660; ms++) CHECK_INT(lift(1, 0, ms), 0);
  CHECK_INT(lift(1, 0, 780), 8);
  CHECK_INT(lift(1, 0, 1020), 8);
}

// At every ms: only the dots move, up to 8 px, and they stay whole and clear of the title.
static void check_celebration_frames(void) {
  const int slow = CELEBRATION * 48; // a build with TWEEN_MS=12000
  for (int count = 1; count <= SLOTS; count++) {
    int selected = count - 1;
    const Frame rest = rest_frame(count, selected, HEADER_DOTS);
    for (int ms = 0; ms <= CELEBRATION; ms++) {
      Frame f = celebration_frame(count, selected, ms, CELEBRATION);
      const Frame slowed = celebration_frame(count, selected, ms * 48, slow);
      CHECK(memcmp(&f, &slowed, sizeof(f)) == 0);
      for (int i = 0; i < count; i++) {
        int up = rest.header_dots[i].top - f.header_dots[i].top;
        CHECK(up >= 0 && up <= 8);
        check_disc_on_screen(&f.header_dots[i]);
        if (f.title) CHECK(f.header_dots[i].top - f.title_baseline >= 3);
        f.header_dots[i].top = rest.header_dots[i].top;
      }
      CHECK(memcmp(&f, &rest, sizeof(f)) == 0);
    }
  }
}

// draw.c cuts the header's dots to the screen itself: none of the disc's pixels may go.
static void check_disc_on_screen(const Marker *m) {
  for (int row = 0; row < m->size; row++) {
    int dy = 2 * row + 1 - m->size;
    int inset = 0; // as in draw.c: the first pixel whose centre lies inside the disc
    while ((2 * inset + 1 - m->size) * (2 * inset + 1 - m->size) + dy * dy > m->size * m->size) inset++;
    int left = m->left + inset, right = m->left + m->size - inset;
    int width = right - left;
    CHECK(clip_to_screen(m->top + row, &left, &right) && right - left == width);
  }
}

static int lift(int count, int i, int32_t ms) {
  Frame f = celebration_frame(count, 0, ms, CELEBRATION);
  return rest_frame(count, 0, HEADER_DOTS).header_dots[i].top - f.header_dots[i].top;
}

static Frame celebration_frame(int count, int selected, int32_t elapsed, int32_t duration) {
  Frame f = rest_frame(count, selected, HEADER_DOTS);
  layout_celebrate(&f, elapsed, duration);
  return f;
}

static int dot_size(int count) {
  return count > 8 ? 10 : 12;
}

// With the first row at BELOW_DOTS.
static int dots_top(int count) {
  return count > 8 ? BY_SHAPE(27, 11) : BY_SHAPE(24, 9);
}

static void check_header_dots(const Frame *f) {
  int gap = !IS_RECT && f->count >= 8 ? 4 : 8;
  int size = dot_size(f->count);
  for (int i = 0; i < SLOTS; i++) {
    const Marker *m = &f->header_dots[i];
    CHECK_INT(m->shown, i < f->count);
    if (!m->shown) continue;
    CHECK_INT(m->size, size);
    CHECK_INT(m->top, f->header_dots[0].top);
    if (i > 0) CHECK_INT(m->left - (f->header_dots[i - 1].left + size), gap);
    if (f->rows[0].shown) CHECK(f->rows[0].top - (m->top + m->size) >= 9);
    if (IS_RECT) {
      CHECK(m->left >= 14 && m->left + size <= 186 && m->top >= 0);
      continue;
    }
    // The whole disc, not its box: the corners are empty.
    int dx = 2 * m->left + size - 2 * CENTER_X, dy = 2 * m->top + size - 2 * CENTER_Y;
    int reach = 2 * EDGE_REACH - size;
    CHECK(dx * dx + dy * dy <= reach * reach);
  }
  CHECK_INT(f->header_dots[0].left + f->header_dots[f->count - 1].left + size, 2 * CENTER_X);
}

// The dots fit inside the edge at rest, clear of the first row. Without a header nothing stands above the list.
static void check_headers(Header header) {
  for (int count = 1; count <= SLOTS; count++) {
    for (int selected = 0; selected < count; selected++) {
      Frame f = rest_frame(count, selected, header);
      CHECK_INT(f.title, header == HEADER_DOTS && count <= s_size->titled_rows);
      CHECK_INT(f.header_dots[0].shown, header == HEADER_DOTS);
      CHECK_INT(f.header_line.shown, header == HEADER_DOTS);
      CHECK_INT(f.rows_from, header == HEADER_DOTS ? BELOW_DOTS : 0);
      if (header == HEADER_NONE) continue;
      check_header_dots(&f);
      if (count >= s_size->whole_rows) CHECK_INT(f.header_dots[0].top, dots_top(count));
    }
  }
}

// Without habits: the title and the two lines of the hint, whatever the header. Their ink stands in the
// middle of the screen, and the widest lines stay inside the edge.
static void check_empty_list(void) {
  const bool small = s_size == &SMALLER;
  const int first_half = small ? 67 : 74; // of "Habits can't be read"
  const int second_half = small ? 86 : 94; // of "Pebble app on your phone"
  for (int header = 0; header < HEADER_VALUES; header++) {
    Frame f = rest_frame(0, 0, (Header)header);
    CHECK(f.title && !f.header_dots[0].shown && !f.header_line.shown);
    CHECK_INT(f.rows_from, 0);
    CHECK_INT(f.hidden_above, NO_ROW);
    CHECK_INT(f.hidden_below, NO_ROW);
    CHECK_INT(f.title_baseline, small ? BY_SHAPE(117, 101) : BY_SHAPE(111, 95));
    CHECK_INT(f.hint_baselines[0], small ? BY_SHAPE(140, 124) : BY_SHAPE(139, 123));
    CHECK_INT(f.hint_baselines[1], small ? BY_SHAPE(160, 144) : BY_SHAPE(165, 149));
    const int top = f.title_baseline - 20, bottom = f.hint_baselines[1] + s_size->text_below;
    CHECK_INT(top + bottom, 2 * CENTER_Y);
    check_title_in_edge(&f);
    check_line_in_edge(first_half, f.hint_baselines[0]);
    check_line_in_edge(second_half, f.hint_baselines[1]);
  }
}

// From its capitals to its descenders.
static void check_line_in_edge(int half, int baseline) {
  const int above = s_size->metrics->line_above;
  CHECK(pixels_in_edge(CENTER_X - half, CENTER_X + half, baseline - above));
  CHECK(pixels_in_edge(CENTER_X - half, CENTER_X + half, baseline + s_size->text_below - 1));
}

// The streak stands above today's marker, which comes up from the row's first line in a tween: it
// shows only while the two are apart.
static void check_streak(void) {
  for (int count = 1; count <= SLOTS; count++) {
    for (int a = 0; a < count; a++) {
      CHECK(rest_frame(count, a, HEADER_DOTS).rows[a].streak);
      for (int b = a - 1; b <= a + 1; b += 2) {
        if (b < 0 || b >= count) continue;
        Layout from = at_rest(count, a, HEADER_DOTS);
        Layout to = at_rest(count, b, HEADER_DOTS);
        for (int32_t progress = 0; progress <= PROGRESS_ONE; progress++) {
          Frame f;
          layout_frame(&f, &from, &to, progress, HEADER_DOTS, s_today_column);
          for (int i = 0; i < count; i++) {
            const RowFrame *row = &f.rows[i];
            if (!row->shown || !row->streak) continue;
            CHECK(row->filled);
            CHECK(row->markers[ROW_TODAY].top > row->name_baseline + s_size->text_below);
          }
        }
      }
    }
  }
  // Down from the first habit to the second.
  Layout from = at_rest(5, 0, HEADER_DOTS), to = at_rest(5, 1, HEADER_DOTS);
  const bool larger = !IS_RECT && s_size == &LARGER; // there today's marker is clear of it for longer
  const struct { int percent; bool first; bool second; } steps[] = {
      {0, true, false},    {10, true, false},  {30, larger, false}, {50, false, false},
      {70, false, larger}, {85, false, true},  {100, false, true}};
  for (int s = 0; s < 7; s++) {
    Frame f;
    layout_frame(&f, &from, &to, PROGRESS_ONE * steps[s].percent / 100, HEADER_DOTS, s_today_column);
    CHECK_INT(f.rows[0].streak, steps[s].first);
    CHECK_INT(f.rows[1].streak, steps[s].second);
  }
}

// Habits added today, 1 day ago, 2 days ago...
static Overview new_habits(int count) {
  Overview overview = {.days = WEEK_DAYS, .count = (uint8_t)count};
  for (int i = 0; i < count; i++) {
    for (int k = 0; k < WEEK_DAYS; k++) {
      overview.habits[i].levels[k] = WEEK_DAYS - 1 - k > i ? DAY_BEFORE : 0;
    }
  }
  return overview;
}

// Only the markers of days without a level change: 4 px around the same centre.
static void check_specks_only(const Frame *before, const Overview *overview) {
  Frame after = *before;
  layout_specks(&after, overview);
  for (int i = 0; i < before->count; i++) {
    for (int k = 0; k < ROW_DAYS; k++) {
      const Marker *ring = &before->rows[i].markers[k];
      Marker *speck = &after.rows[i].markers[k];
      if (!ring->shown || (k <= ROW_TODAY && overview->habits[i].levels[k] >= 0)) continue;
      CHECK_INT(speck->size, 4);
      CHECK_INT(speck->left, ring->left + 3);
      CHECK_INT(speck->top, ring->top + 3);
      speck->size = ring->size;
      speck->left = ring->left;
      speck->top = ring->top;
    }
  }
  CHECK(memcmp(&after, before, sizeof(after)) == 0);
}

static void check_specks_in_moves(int count, Header header) {
  Overview overview = new_habits(count);
  for (int a = 0; a < count; a++) {
    for (int b = a - 1; b <= a + 1; b++) {
      if (b < 0 || b >= count) continue;
      Layout from = at_rest(count, a, header), to = at_rest(count, b, header);
      for (int32_t progress = 0; progress <= PROGRESS_ONE; progress++) {
        Frame frame;
        layout_frame(&frame, &from, &to, progress, header, s_today_column);
        check_specks_only(&frame, &overview);
      }
    }
  }
}

static void check_sizes(const RowFrame *row, const int sizes[ROW_DAYS]) {
  for (int k = 0; k < ROW_DAYS; k++) {
    CHECK_INT(row->markers[k].shown ? row->markers[k].size : 0, sizes[k]);
  }
}

static void check_specks(void) {
  // The first was added today, the fourth 3 days ago.
  Overview overview = new_habits(4);
  Frame f = rest_frame(4, 0, HEADER_DOTS);
  layout_specks(&f, &overview);
  check_sizes(&f.rows[0], (int[ROW_DAYS]){4, 4, 4, 4, 4, 4, 14});
  if (s_size->whole_rows >= 4) check_sizes(&f.rows[3], (int[ROW_DAYS]){0, 0, 0, 0, 10, 10, 14});
  f = rest_frame(4, 3, HEADER_DOTS);
  layout_specks(&f, &overview);
  check_sizes(&f.rows[0], (int[ROW_DAYS]){0, 0, 0, 0, 4, 4, 14});
  check_sizes(&f.rows[3], (int[ROW_DAYS]){4, 4, 4, 10, 10, 10, 14});

  // The four oldest days come in halfway, as specks.
  Layout from = at_rest(4, 1, HEADER_DOTS), to = at_rest(4, 0, HEADER_DOTS);
  layout_frame(&f, &from, &to, 511, HEADER_DOTS, s_today_column);
  layout_specks(&f, &overview);
  check_sizes(&f.rows[0], (int[ROW_DAYS]){0, 0, 0, 0, 4, 4, 14});
  layout_frame(&f, &from, &to, 512, HEADER_DOTS, s_today_column);
  layout_specks(&f, &overview);
  check_sizes(&f.rows[0], (int[ROW_DAYS]){4, 4, 4, 4, 4, 4, 14});
}

static uint32_t hash_marker(uint32_t hash, const Marker *m) {
  hash = hash_number(hash, m->shown);
  if (!m->shown) return hash;
  const int numbers[] = {m->letter, m->left, m->top, m->size};
  for (int i = 0; i < 4; i++) hash = hash_number(hash, numbers[i]);
  return hash;
}

static uint32_t hash_row(uint32_t hash, const RowFrame *row) {
  hash = hash_number(hash, row->shown);
  if (!row->shown) return hash;
  const int numbers[] = {row->filled, row->streak, row->bar, row->top, row->bottom, row->name_x,
                         row->name_right, row->name_baseline, row->letters_baseline, row->bar_y};
  for (int i = 0; i < 10; i++) hash = hash_number(hash, numbers[i]);
  for (int k = 0; k < WEEK_DAYS; k++) hash = hash_marker(hash, &row->markers[k]);
  for (int k = WEEK_DAYS; k < ROW_DAYS; k++) CHECK(!row->markers[k].shown);
  return hash;
}

// "This week" for the first habit of new_habits: today a circle, all the rest specks. The habit added
// two days ago has circles from then on. Today is the only large one, with the bar under it.
static void check_week(void) {
  static const int FRIDAY = 4; // when weeks start on Monday
  Overview overview = new_habits(4);
  for (s_today_column = 0; s_today_column < WEEK_DAYS; s_today_column++) {
    for (int habit = 0; habit < 4; habit++) {
      Frame f = rest_frame(4, habit, HEADER_DOTS);
      const RowFrame *row = &f.rows[habit];
      layout_specks(&f, &overview);
      CHECK(row->bar);
      for (int k = 0; k < ROW_DAYS; k++) {
        int column = s_today_column + k - ROW_TODAY;
        const Marker *m = &row->markers[k];
        CHECK_INT(m->shown, column >= 0 && column < WEEK_DAYS);
        if (!m->shown) continue;
        bool has_level = k <= ROW_TODAY && k >= ROW_TODAY - habit;
        CHECK_INT(m->size, k == ROW_TODAY ? 14 : has_level ? 10 : 4);
        CHECK_INT(2 * m->left + m->size, strip_center_x2(column) / 2 * 2);
      }
    }
  }
  s_today_column = FRIDAY; // added on Wednesday
  Frame f = rest_frame(4, 2, HEADER_DOTS);
  layout_specks(&f, &overview);
  check_sizes(&f.rows[2], (int[ROW_DAYS]){0, 0, 4, 4, 10, 10, 14, 4, 4, 0, 0, 0, 0});
  s_today_column = 0; // added today, on the week's first day
  f = rest_frame(4, 0, HEADER_DOTS);
  layout_specks(&f, &overview);
  check_sizes(&f.rows[0], (int[ROW_DAYS]){0, 0, 0, 0, 0, 0, 14, 4, 4, 4, 4, 4, 4});
  s_today_column = ROW_TODAY;
}

// Row to row: a day keeps its side of the others in every frame, and one goes straight from its dot
// (or, for a day without one, from the nearest dot) to its column, by the row's own progress.
static void check_day_moves(void) {
  Layout from = at_rest(5, 1, HEADER_DOTS), to = at_rest(5, 2, HEADER_DOTS);
  Frame closed = rest_frame(5, 1, HEADER_DOTS), f;
  for (int32_t progress = 0; progress <= PROGRESS_ONE; progress++) {
    layout_frame(&f, &from, &to, progress, HEADER_DOTS, s_today_column);
    check_frame(&f, HEADER_DOTS);
    for (int k = 0; k < ROW_DAYS; k++) {
      const Marker *m = &f.rows[2].markers[k];
      if (!m->shown) continue;
      const Marker *dot = &closed.rows[2].markers[k < 4 ? 4 : k > 6 ? 6 : k];
      int start = 2 * dot->left + dot->size;
      int end = strip_center_x2(s_today_column + k - ROW_TODAY);
      // The dots follow the circle's edge while the row grows, so give the line that leeway.
      int off = 2 * m->left + m->size - lerp(start, end, progress);
      CHECK(off <= 16 && off >= -16);
      if (progress == 0) CHECK_INT(off, 0);
    }
  }
}

// Below the dots: the rows of every frame of every move. On the round screen they are as the build before
// "This week" (0a27336) placed them. The rectangle's hash was recorded from the code that added its numbers:
// it catches later changes, not wrong numbers.
static void check_last_7_days(void) {
  uint32_t hash = HASH_START;
  for (int count = 1; count <= SLOTS; count++) {
    Overview overview = new_habits(count);
    for (int a = 0; a < count; a++) {
      for (int b = a - 1; b <= a + 1; b++) {
        if (b < 0 || b >= count) continue;
        Layout from = at_rest(count, a, HEADER_DOTS), to = at_rest(count, b, HEADER_DOTS);
        for (int32_t progress = 0; progress <= PROGRESS_ONE; progress++) {
          Frame frame;
          layout_frame(&frame, &from, &to, progress, HEADER_DOTS, s_today_column);
          layout_specks(&frame, &overview);
          for (int i = 0; i < count; i++) hash = hash_row(hash, &frame.rows[i]);
        }
      }
    }
  }
  CHECK_INT(hash, BY_SHAPE(366146531, 1114261789));
}

static int row_at(int count, int selected, Header header, int x, int y) {
  Frame frame = rest_frame(count, selected, header);
  return layout_row_at(&frame, x, y);
}

static void check_row_at_rect(void) {
  s_size = &REGULAR;
  static const int FIRST[][2] = {{-1, NO_ROW}, {29, NO_ROW}, {30, 0}, {95, 0}, {96, NO_ROW}, {97, NO_ROW},
                                 {98, 1}, {125, 1}, {126, NO_ROW}, {128, 2}, {158, 3}, {188, 4}, {215, 4},
                                 {216, NO_ROW}, {227, NO_ROW}, {228, NO_ROW}};
  for (size_t i = 0; i < sizeof(FIRST) / sizeof(FIRST[0]); i++) {
    CHECK_INT(row_at(6, 0, HEADER_DOTS, CENTER_X, FIRST[i][0]), FIRST[i][1]);
  }
  static const int LAST[][2] = {{29, NO_ROW}, {30, 1}, {57, 1}, {58, NO_ROW}, {149, NO_ROW},
                                {150, 5}, {215, 5}, {216, NO_ROW}};
  for (size_t i = 0; i < sizeof(LAST) / sizeof(LAST[0]); i++) {
    CHECK_INT(row_at(6, 5, HEADER_DOTS, CENTER_X, LAST[i][0]), LAST[i][1]);
  }
  // The whole width of every row counts, up to the margins.
  static const int YS[] = {30, 60, 110, 215};
  for (int i = 0; i < 4; i++) {
    int row = row_at(6, 0, HEADER_DOTS, CENTER_X, YS[i]);
    CHECK(row != NO_ROW);
    CHECK_INT(row_at(6, 0, HEADER_DOTS, 2, YS[i]), NO_ROW);
    CHECK_INT(row_at(6, 0, HEADER_DOTS, 3, YS[i]), NO_ROW);
    CHECK_INT(row_at(6, 0, HEADER_DOTS, 4, YS[i]), row);
    CHECK_INT(row_at(6, 0, HEADER_DOTS, 195, YS[i]), row);
    CHECK_INT(row_at(6, 0, HEADER_DOTS, 196, YS[i]), NO_ROW);
  }
  // Without a header the rows go on to the top.
  CHECK_INT(row_at(7, 0, HEADER_NONE, CENTER_X, 5), NO_ROW);
  CHECK_INT(row_at(7, 0, HEADER_NONE, CENTER_X, 6), 0);
  CHECK_INT(row_at(7, 0, HEADER_NONE, CENTER_X, 221), 5);
  CHECK_INT(row_at(7, 0, HEADER_NONE, CENTER_X, 222), NO_ROW);
  CHECK_INT(row_at(0, 0, HEADER_DOTS, CENTER_X, CENTER_Y), NO_ROW);
}

static void check_row_at(void) {
  s_size = &REGULAR;
  static const int ROWS[][2] = {{45, NO_ROW}, {46, 0}, {117, 0}, {118, NO_ROW}, {120, NO_ROW},
                                {30, NO_ROW}, {138, 1}, {170, 2}, {225, 3}, {226, NO_ROW},
                                {235, NO_ROW}, {-1, NO_ROW}, {260, NO_ROW}};
  for (size_t i = 0; i < sizeof(ROWS) / sizeof(ROWS[0]); i++) {
    CHECK_INT(row_at(6, 0, HEADER_DOTS, CENTER_X, ROWS[i][0]), ROWS[i][1]);
  }
  // The edge circle at y = 60.
  CHECK_INT(row_at(6, 0, HEADER_DOTS, 20, 60), NO_ROW);
  CHECK_INT(row_at(6, 0, HEADER_DOTS, 27, 60), NO_ROW);
  CHECK_INT(row_at(6, 0, HEADER_DOTS, 28, 60), 0);
  CHECK_INT(row_at(6, 0, HEADER_DOTS, 231, 60), 0);
  CHECK_INT(row_at(6, 0, HEADER_DOTS, 232, 60), NO_ROW);

  // Other rows lie at y = 130 with other sizes and headers.
  CHECK_INT(row_at(6, 0, HEADER_NONE, CENTER_X, 129), 1);
  CHECK_INT(row_at(6, 0, HEADER_NONE, CENTER_X, 130), NO_ROW); // the gap below it
  s_size = &SMALLER;
  CHECK_INT(row_at(6, 0, HEADER_DOTS, CENTER_X, 130), 1);
  CHECK_INT(row_at(6, 0, HEADER_NONE, CENTER_X, 130), 2);
  s_size = &LARGER;
  CHECK_INT(row_at(6, 0, HEADER_NONE, CENTER_X, 130), 1);
  CHECK_INT(row_at(6, 0, HEADER_DOTS, CENTER_X, 130), NO_ROW);
  CHECK_INT(row_at(6, 0, HEADER_DOTS, CENTER_X, 127), 0);
  CHECK_INT(row_at(6, 0, HEADER_DOTS, CENTER_X, 132), 1);

  // The last one selected: the first rows are scrolled off.
  s_size = &REGULAR;
  CHECK_INT(row_at(6, 5, HEADER_DOTS, CENTER_X, 45), NO_ROW);
  CHECK_INT(row_at(6, 5, HEADER_DOTS, CENTER_X, 46), 2);
  CHECK_INT(row_at(6, 5, HEADER_DOTS, CENTER_X, 77), 2);
  CHECK_INT(row_at(6, 5, HEADER_DOTS, CENTER_X, 154), 5);
  CHECK_INT(row_at(6, 5, HEADER_DOTS, CENTER_X, 225), 5);
  CHECK_INT(row_at(6, 5, HEADER_DOTS, CENTER_X, 226), NO_ROW);

  CHECK_INT(row_at(0, 0, HEADER_DOTS, CENTER_X, CENTER_Y), NO_ROW);
}

// The selected habit is above a notice, whose text is below 214, or 209 on the rectangle. There every last one
// can be partly under it, see check_under_notice(). On the round screen only the last one at the regular
// size can, below the dots: main_host.c taps there.
static void check_selected_above_notice(void) {
  for (int header = 0; header < HEADER_VALUES; header++) {
    int text = BY_SHAPE(214, 209);
    for (int count = 1; count <= SLOTS; count++) {
      int lowest = lowest_bar(count, (Header)header);
      int from = lowest > text ? lowest : text;
      for (int selected = 0; selected < count; selected++) {
        for (int y = from; y < SCREEN_HEIGHT; y++) {
          CHECK(row_at(count, selected, (Header)header, CENTER_X, y) != selected);
        }
      }
    }
  }
}

// The next place to rest further down the list, or the same at its end.
static ListDrag drag(const Layout *start, int distance) {
  return layout_drag(start, start->first_top, distance);
}

static int next_place(const Layout *layout) {
  return drag(layout, -TOUCH_SLOP - 1).to;
}

static int first_place(const Layout *layout) {
  return drag(layout, 2000).from;
}

static void check_drag(const Layout *start, int distance, int from, int to, int px) {
  ListDrag at = drag(start, distance);
  CHECK_INT(at.top, from - px);
  CHECK_INT(at.from, from);
  CHECK_INT(at.to, to);
  CHECK_INT(at.progress, from == to ? 0 : px * PROGRESS_ONE / (from - to));
  CHECK_INT(at.nearest, 2 * px >= from - to ? to : from);
}

// Six habits below the dots, the first one selected: 76 px on, the other five are whole in view, and that
// is the end.
static void check_drags(void) {
  s_size = &REGULAR;
  if (IS_RECT) {
    check_drag_examples_rect();
  } else {
    check_drag_examples();
  }

  // A list in view as a whole has one place, and an empty one too.
  for (int count = 0; count <= 3; count++) {
    Layout whole = at_rest(count, 0, HEADER_DOTS);
    CHECK(layout_shows_all(&whole));
    CHECK_INT(drag(&whole, -400).progress, 0);
    CHECK_INT(drag(&whole, -400).nearest, drag(&whole, 400).nearest);
  }
  CHECK_INT(layout_middle_row(&(Layout){.metrics = &METRICS_REGULAR}), NO_ROW);
}

static void check_drag_examples(void) {
  Layout start = at_rest(6, 0, HEADER_DOTS);
  for (int distance = -10; distance <= 400; distance++) check_drag(&start, distance, 46, -30, 0);
  check_drag(&start, -11, 46, -30, 1);
  check_drag(&start, -47, 46, -30, 37);
  check_drag(&start, -48, 46, -30, 38);
  check_drag(&start, -85, 46, -30, 75);
  check_drag(&start, -86, -30, -30, 0);
  check_drag(&start, -400, -30, -30, 0);
  Layout end = layout_scrolled(&start, -30);
  Frame f;
  layout_frame(&f, &end, &end, PROGRESS_ONE, HEADER_DOTS, s_today_column);
  check_whole_rows(&f, 1, 5);
  check_row_span(&f, 5, 190, 222);
  check_drag(&end, -400, -30, -30, 0);
  check_drag(&end, 15, 46, -30, 71);
  check_drag(&end, 400, 46, -30, 0);

  // With the last one selected it stands right there.
  end = at_rest(6, 5, HEADER_DOTS);
  CHECK_INT(end.first_top, -26);
  check_drag(&end, -400, -26, -26, 0);
  check_drag(&end, 12, 10, -26, 34);
  check_drag(&end, 400, 46, 10, 0);

  // Without a header it stands a bit further than that, and a drag doesn't go back to there.
  end = at_rest(6, 5, HEADER_NONE);
  CHECK_INT(end.first_top, -40);
  check_drag(&end, 12, -14, -40, 24);
  check_drag(&end, 36, -14, -40, 0);
  end = layout_scrolled(&end, -14);
  check_drag(&end, -400, -14, -14, 0);
}

// The same on the rectangle: 68 px to the end.
static void check_drag_examples_rect(void) {
  Layout start = at_rest(6, 0, HEADER_DOTS);
  for (int distance = -10; distance <= 400; distance++) check_drag(&start, distance, 30, -38, 0);
  check_drag(&start, -11, 30, -38, 1);
  check_drag(&start, -43, 30, -38, 33);
  check_drag(&start, -44, 30, -38, 34);
  check_drag(&start, -77, 30, -38, 67);
  check_drag(&start, -78, -38, -38, 0);
  check_drag(&start, -400, -38, -38, 0);
  Layout end = layout_scrolled(&start, -38);
  Frame f;
  layout_frame(&f, &end, &end, PROGRESS_ONE, HEADER_DOTS, s_today_column);
  check_whole_rows(&f, 1, 5);
  check_row_span(&f, 5, 150, 178);
  check_drag(&end, 15, 30, -38, 63);

  // With the last one selected it stands at the end, with a header and without.
  end = at_rest(6, 5, HEADER_DOTS);
  CHECK_INT(end.first_top, 0);
  check_drag(&end, -400, 0, 0, 0);
  check_drag(&end, 12, 30, 0, 28);
  check_drag(&end, 400, 30, 0, 0);
  end = at_rest(7, 6, HEADER_NONE);
  CHECK_INT(end.first_top, -24);
  check_drag(&end, -400, -24, -24, 0);
  check_drag(&end, 12, 6, -24, 28);
}

// Every place to rest, with every row selected: whole rows, right below each other, one more than now
// where the selected one is out of view.
static void check_places(int count, int selected, Header header) {
  Layout rest = at_rest(count, selected, header);
  Layout place = layout_scrolled(&rest, first_place(&rest));
  CHECK_INT(place.first_top, at_rest(count, 0, header).first_top);
  bool found = false;
  for (int steps = 0; steps <= count; steps++) {
    if (place.first_top == rest.first_top) {
      found = true;
      CHECK(memcmp(&place, &rest, sizeof(rest)) == 0);
    }
    check_place(&place, header);
    int next = next_place(&place);
    if (next == place.first_top) break;
    CHECK(next < place.first_top);
    if (!layout_shows_all(&place)) check_drag_frames(&place, header);
    place = layout_scrolled(&place, next);
  }
  // The selection's own layout is one of them, except that the last one's can be past the end.
  if (!found) {
    CHECK_INT(selected, count - 1);
    CHECK(rest.first_top < place.first_top);
    check_drag_frames(&rest, header);
  }
  // The end: the last row is in view, as low as a row stands on the opening screen at most, and one
  // place earlier it wasn't.
  CHECK_INT(next_place(&place), place.first_top);
  CHECK(layout_shows(&place, count - 1));
  Frame opening = rest_frame(SLOTS, 0, header), f;
  layout_frame(&f, &place, &place, PROGRESS_ONE, header, s_today_column);
  int fit = s_size->whole_rows + (header == HEADER_NONE);
  int end = opening.rows[fit - 1].bottom;
  if (IS_RECT && header == HEADER_DOTS && count == s_size->titled_rows) end = lowest_bar(count, header);
  CHECK(f.rows[count - 1].bottom <= end);
  if (layout_shows_all(&place)) return;
  Layout earlier = layout_scrolled(&place, drag(&place, TOUCH_SLOP + 1).from);
  CHECK(!layout_shows(&earlier, count - 1));
}

static void check_place(const Layout *place, Header header) {
  Frame f;
  layout_frame(&f, place, place, PROGRESS_ONE, header, s_today_column);
  check_frame(&f, header);
  check_collapsed_at_rest(&f);
  int first = NO_ROW, whole = 0;
  for (int i = 0; i < f.count; i++) {
    CHECK_INT(f.rows[i].shown, layout_shows(place, i));
    if (!f.rows[i].shown) continue;
    if (first == NO_ROW) first = i;
    whole++;
  }
  check_whole_rows(&f, first, whole);
  if (header == HEADER_DOTS) {
    CHECK(f.rows[first].top >= BELOW_DOTS);
    check_line_place(&f, place->selected);
  }
  CHECK_INT(f.hidden_above, first - 1); // NO_ROW is -1
  CHECK_INT(f.hidden_below, first + whole < f.count ? first + whole : NO_ROW);
  CHECK_INT(layout_shows_all(place), whole == f.count);
  if (f.hidden_above != NO_ROW) CHECK(f.rows[first].top >= TRIANGLE_UP_Y + TRIANGLE_HEIGHT + TRIANGLE_CLEAR);
  if (f.hidden_below != NO_ROW) {
    CHECK(f.rows[first + whole - 1].bottom + TRIANGLE_CLEAR <= TRIANGLE_DOWN_Y - TRIANGLE_HEIGHT + 1);
  }
  // Further on in a long list, past the selected row.
  if (place->selected < first && f.hidden_below != NO_ROW) {
    CHECK_INT(whole, s_size->small_rows + (header == HEADER_NONE));
  }

  check_under_notice(place, &f);

  int middle = layout_middle_row(place);
  CHECK(f.rows[middle].shown);
  for (int i = 0; i < f.count; i++) {
    if (f.rows[i].shown) CHECK(off_middle(&f.rows[middle]) <= off_middle(&f.rows[i]));
  }
}

// A notice covers no closed row in part. On the rectangle, of a selected one that stands under it today's
// circle stays visible, and the day letters are whole or gone, but for the two lists with a title that end
// below dots_safe_bottom to leave it room: there it may cut the letters.
static void check_under_notice(const Layout *place, const Frame *f) {
  int top = layout_notice_top(f);
  bool title_needs_room = place->rows_from > 0 && f->count == s_size->titled_rows && s_size != &LARGER;
  CHECK(top <= NOTICE_TEXT_TOP);
  for (int i = 0; i < f->count; i++) {
    const RowFrame *row = &f->rows[i];
    if (!row->shown) continue;
    if (i != place->selected) {
      CHECK(row->bottom <= top || row->top >= top);
      continue;
    }
    if (!IS_RECT) continue;
    CHECK(row->markers[ROW_TODAY].top + 14 <= top);
    if (title_needs_room) continue;
    CHECK(row->letters_baseline <= top || row->letters_baseline - s_size->letter_above >= top);
  }
}

static int off_middle(const RowFrame *row) {
  return abs((row->top + row->bottom) / 2 - CENTER_Y);
}

// From one place to the next every pixel of the finger is one of the list; only a row that comes from or
// goes to where it doesn't show moves differently. The selected one stays tall and filled.
static void check_drag_frames(const Layout *place, Header header) {
  ListDrag back = drag(place, TOUCH_SLOP + 1); // past the end there is only a way back
  bool past = next_place(place) == place->first_top;
  int next_top = past ? back.from : next_place(place), way = past ? -1 : 1;
  Layout next = layout_scrolled(place, next_top);
  Frame start, f;
  layout_frame(&start, place, place, PROGRESS_ONE, header, s_today_column);
  for (int px = 0; px <= way * (place->first_top - next_top); px++) {
    ListDrag at = drag(place, -way * (TOUCH_SLOP + px));
    Layout from = layout_scrolled(place, at.from), to = layout_scrolled(place, at.to);
    layout_frame(&f, &from, &to, at.progress, header, s_today_column);
    check_frame(&f, header);
    for (int i = 0; i < f.count; i++) {
      const RowFrame *row = &f.rows[i];
      if (layout_shows(place, i) && layout_shows(&next, i)) {
        CHECK(row->shown);
        CHECK_INT(row->top, start.rows[i].top - way * px);
      }
      if (row->shown) CHECK_INT(row->filled, i == place->selected);
      if (row->shown) CHECK_INT(row->bottom - row->top, height_of(i, place->selected));
    }
    if (header == HEADER_DOTS) check_line_place(&f, place->selected);
    if (f.rows[place->selected].shown) CHECK(f.rows[place->selected].name_room > 0);
  }
}

static int height_of(int row, int selected) {
  return row == selected ? s_size->metrics->selected_height : s_size->metrics->row_height;
}

// From every place to every selection's own layout: a tap, Up, Down, and Select out of view.
static void check_moves_from_places(int count, int selected, Header header) {
  Layout rest = at_rest(count, selected, header);
  Layout place = layout_scrolled(&rest, first_place(&rest));
  for (int steps = 0; steps <= count; steps++) {
    for (int b = 0; b < count; b++) {
      if (b != selected && !layout_shows(&place, b)) continue;
      Layout to = at_rest(count, b, header);
      for (int32_t progress = 0; progress <= PROGRESS_ONE; progress += 16) {
        Frame f;
        layout_frame(&f, &place, &to, progress, header, s_today_column);
        check_frame(&f, header);
      }
    }
    place = layout_scrolled(&place, next_place(&place));
  }
}

// Where a roll ends: at the place to rest nearest to where the speed takes it in 240 ms, but always a
// place on.
static void check_rolls(void) {
  for (int header = 0; header < HEADER_VALUES; header++) {
    for (int count = 1; count <= SLOTS; count++) {
      for (int selected = 0; selected < count; selected++) {
        Layout rest = at_rest(count, selected, (Header)header);
        for (int top = rest.opening_top; top >= layout_list_at(&rest, -1000).top; top--) {
          static const int SPEEDS[] = {250, 600, 1500, 3600};
          for (int i = 0; i < 4; i++) {
            check_roll(&rest, top, SPEEDS[i]);
            check_roll(&rest, top, -SPEEDS[i]);
          }
        }
      }
    }
  }
}

static void check_roll(const Layout *start, int top, int speed) {
  int way = speed < 0 ? -1 : 1;
  int end = layout_list_at(start, way * 1000).top;
  int to = layout_roll_to(start, top, speed);
  ListDrag at = layout_list_at(start, to);
  CHECK_INT(at.nearest, to);
  CHECK_INT(at.progress, 0);
  if (top == end) {
    CHECK_INT(to, end);
    return;
  }
  CHECK(way * (to - top) > 0);
  // No other place that way is nearer.
  int aim = top + speed * 240 / 1000;
  for (int place = top + way; way * (end - place) >= 0; place += way) {
    ListDrag other = layout_list_at(start, place);
    if (other.nearest == place && other.progress == 0) CHECK(abs(to - aim) <= abs(place - aim));
  }
}

static void check_roll_times(void) {
  CHECK_INT(layout_roll_ms(-72, -300), 720);
  CHECK_INT(layout_roll_ms(240, 1000), 720);
  CHECK_INT(layout_roll_ms(-100, -1000), 300);
  CHECK_INT(layout_roll_ms(3, 3600), 100);
  CHECK_INT(ease_out(-1, 720), 0);
  CHECK_INT(ease_out(0, 720), 0);
  CHECK_INT(ease_out(360, 720), PROGRESS_ONE * 7 / 8);
  CHECK_INT(ease_out(720, 720), PROGRESS_ONE);
  CHECK_INT(ease_out(5000, 720), PROGRESS_ONE);
  int before = 0, step = PROGRESS_ONE;
  for (int ms = 10; ms <= 720; ms += 10) {
    int eased = ease_out(ms, 720);
    CHECK(eased >= before && eased - before <= step + 2);
    step = eased - before;
    before = eased;
  }
  CHECK(ease_out(7, 720) >= 3 * 7 * PROGRESS_ONE / 720 - 2); // three times as fast as it goes on average
}

static void check_scrolled(void) {
  s_scrolled = true;
  for (int header = 0; header < HEADER_VALUES; header++) {
    for (int count = 1; count <= SLOTS; count++) {
      for (int selected = 0; selected < count; selected++) {
        check_places(count, selected, (Header)header);
        check_moves_from_places(count, selected, (Header)header);
      }
    }
  }
  s_scrolled = false;
}

// Six habits with the first one selected: No social media, at 188 to 216, and Stretch are tapped.
static void check_tap_example_rect(void) {
  s_size = &REGULAR;
  Layout start = at_rest(6, 0, HEADER_DOTS);
  Layout tapped = layout_tapped(&start, 4);
  Frame f;
  layout_frame(&f, &tapped, &tapped, PROGRESS_ONE, HEADER_DOTS, s_today_column);
  check_row_span(&f, 3, 120, 148);
  check_row_span(&f, 4, 150, 216);
  tapped = layout_tapped(&start, 2);
  layout_frame(&f, &tapped, &tapped, PROGRESS_ONE, HEADER_DOTS, s_today_column);
  check_row_span(&f, 2, 90, 156);
  check_row_span(&f, 3, 158, 186);
  // With the first one out of view the other five have room for a bar: none has to go.
  Layout end = layout_scrolled(&start, -38);
  for (int row = 1; row <= 5; row++) {
    tapped = layout_tapped(&end, row);
    layout_frame(&f, &tapped, &tapped, PROGRESS_ONE, HEADER_DOTS, s_today_column);
    check_whole_rows(&f, 1, 5);
    check_row_span(&f, row, 30 * row, 30 * row + 66);
  }
}

// Six habits with the first one selected: Journal, at 194 to 226, is tapped at 210.
static void check_tap_example(void) {
  s_size = &REGULAR;
  Layout start = at_rest(6, 0, HEADER_DOTS);
  Layout tapped = layout_tapped(&start, 3);
  Frame f;
  layout_frame(&f, &tapped, &tapped, PROGRESS_ONE, HEADER_DOTS, s_today_column);
  check_row_span(&f, 2, 118, 150);
  check_row_span(&f, 3, 154, 226);
  CHECK_INT(layout_row_at(&f, CENTER_X, 210), 3);
  // Stretch keeps its bottom, and the rows below it stay.
  tapped = layout_tapped(&start, 2);
  layout_frame(&f, &tapped, &tapped, PROGRESS_ONE, HEADER_DOTS, s_today_column);
  check_row_span(&f, 2, 118, 190);
  check_row_span(&f, 3, 194, 226);
  // With the first one out of view a row has to go: the lowest one, or the highest one for a low row.
  Layout end = layout_scrolled(&start, -30);
  tapped = layout_tapped(&end, 2);
  layout_frame(&f, &tapped, &tapped, PROGRESS_ONE, HEADER_DOTS, s_today_column);
  check_row_span(&f, 1, 46, 78);
  check_row_span(&f, 2, 82, 154);
  check_row_span(&f, 4, 194, 226);
  CHECK(!layout_shows(&tapped, 5));
  tapped = layout_tapped(&end, 4);
  layout_frame(&f, &tapped, &tapped, PROGRESS_ONE, HEADER_DOTS, s_today_column);
  check_row_span(&f, 1, 46, 78);
  check_row_span(&f, 4, 154, 226);
  CHECK(!layout_shows(&tapped, 5));
  tapped = layout_tapped(&end, 5);
  layout_frame(&f, &tapped, &tapped, PROGRESS_ONE, HEADER_DOTS, s_today_column);
  check_row_span(&f, 2, 46, 78);
  check_row_span(&f, 5, 154, 226);
  CHECK(!layout_shows(&tapped, 1));
}

// With one and with two habits, the last one selected: the lowest y that still counts as it. On the
// rectangle that is the bar's last pixel row: below it nothing is touched.
static void check_space_under_short_lists(void) {
  static const Size *const SIZES[] = {&SMALLER, &REGULAR, &LARGER};
#if defined(PBL_ROUND)
  static const int ENDS[][HEADER_VALUES][2] = {
      {[HEADER_DOTS] = {204, 220}, [HEADER_NONE] = {191, 207}},
      {[HEADER_DOTS] = {207, 225}, [HEADER_NONE] = {194, 212}},
      {[HEADER_DOTS] = {211, 211}, [HEADER_NONE] = {199, 220}},
  };
#else
  static const int ENDS[][HEADER_VALUES][2] = {
      {[HEADER_DOTS] = {155, 167}, [HEADER_NONE] = {143, 155}},
      {[HEADER_DOTS] = {158, 173}, [HEADER_NONE] = {146, 161}},
      {[HEADER_DOTS] = {163, 180}, [HEADER_NONE] = {151, 168}},
  };
#endif
  for (int size = 0; size < 3; size++) {
    s_size = SIZES[size];
    for (int header = 0; header < HEADER_VALUES; header++) {
      for (int count = 1; count <= 2; count++) {
        Layout layout = at_rest(count, count - 1, (Header)header);
        Frame frame = rest_frame(count, count - 1, (Header)header);
        int end = ENDS[size][header][count - 1];
        if (IS_RECT) CHECK_INT(end, frame.rows[count - 1].bottom - 1);
        CHECK_INT(layout_touched_row(&layout, &frame, CENTER_X, end), count - 1);
        CHECK_INT(layout_touched_row(&layout, &frame, CENTER_X, end + 1), NO_ROW);
      }
    }
  }
}

// Every row, from every layout at rest that drags and taps can lead to.
static void check_taps(void) {
  s_scrolled = true;
  for (int header = 0; header < HEADER_VALUES; header++) {
    for (int count = 1; count <= SLOTS; count++) {
      s_place_count = 0;
      for (int selected = 0; selected < count; selected++) {
        Layout rest = at_rest(count, selected, (Header)header);
        find_place(&rest);
      }
      for (int i = 0; i < s_place_count; i++) {
        Layout layout = s_places[i];
        check_place(&layout, (Header)header);
        if (!layout_shows_all(&layout)) check_drag_frames(&layout, (Header)header);
        check_taps_on(&layout, (Header)header);
        check_touched_rows(&layout, (Header)header);
        for (int top = layout.opening_top; !layout_shows_all(&layout) && top > -500; top--) {
          ListDrag at = layout_list_at(&layout, top);
          Layout scrolled = layout_scrolled(&layout, at.nearest);
          find_place(&scrolled);
        }
      }
    }
  }
  s_scrolled = false;
}

static void check_taps_on(const Layout *layout, Header header) {
  for (int row = 0; row < layout->count; row++) {
    if (row != layout->selected && layout_shows(layout, row)) check_tap(layout, row, header);
  }
}

static void check_tap(const Layout *layout, int row, Header header) {
  Layout to = layout_tapped(layout, row);
  CHECK_INT(to.selected, row);
  Frame before, after;
  layout_frame(&before, layout, layout, PROGRESS_ONE, header, s_today_column);
  layout_frame(&after, &to, &to, PROGRESS_ONE, header, s_today_column);
  const RowFrame *was = &before.rows[row], *bar = &after.rows[row];

  // Where a selected bar stands without touch: from the first one's top to the last one's bottom.
  int highest = layout->opening_top, lowest = lowest_bar(layout->count, header);
  CHECK(bar->top >= highest && bar->bottom <= lowest);
  CHECK(to.first_top <= to.opening_top);
  CHECK(to.first_top >= at_rest(to.count, to.count - 1, header).first_top);
  // The finger is still on it, or on the empty space right under it when it came down lower than that.
  for (int y = was->top; y < was->bottom; y++) {
    CHECK_INT(layout_touched_row(&to, &after, CENTER_X, y), row);
    if (y >= highest && y < lowest) CHECK(y >= bar->top && y < bar->bottom);
  }
  // With the other one in view it has room by itself: only the rows between them move.
  if (layout_shows(layout, layout->selected)) {
    bool below = row > layout->selected;
    if (below && was->bottom <= lowest) CHECK_INT(bar->bottom, was->bottom);
    if (!below && was->top >= highest) CHECK_INT(bar->top, was->top);
  }
  // Between the two layouts everything stays inside the edge.
  for (int32_t progress = 0; progress <= PROGRESS_ONE; progress += 64) {
    layout_frame(&after, layout, &to, progress, header, s_today_column);
    check_frame(&after, header);
  }
  find_place(&to);
}

// Each pixel belongs to the row drawn there, and the space under the selected one to it when that is the
// lowest row: on the round screen 29 px at most, and to where the lowest row on the opening screen of a long
// list ends; on the rectangle none, and no row ends lower than the lowest bar.
static void check_touched_rows(const Layout *layout, Header header) {
  static const int ROUND_LOWEST[][HEADER_VALUES] = {
      [TEXT_SMALLER] = {[HEADER_DOTS] = 240, [HEADER_NONE] = 243},
      [TEXT_REGULAR] = {[HEADER_DOTS] = 226, [HEADER_NONE] = 238},
      [TEXT_LARGER] = {[HEADER_DOTS] = 212, [HEADER_NONE] = 234},
  };
  int size = s_size == &SMALLER ? TEXT_SMALLER : s_size == &REGULAR ? TEXT_REGULAR : TEXT_LARGER;
  int lowest = IS_RECT ? lowest_bar(layout->count, header) : ROUND_LOWEST[size][header];
  Frame frame;
  layout_frame(&frame, layout, layout, PROGRESS_ONE, header, s_today_column);
  int selected = layout->selected, last = NO_ROW;
  for (int row = 0; row < layout->count; row++) {
    if (!layout_shows(layout, row)) continue;
    last = row;
    if (row != selected) CHECK(frame.rows[row].bottom <= lowest); // no row ends lower
  }
  for (int y = 0; y < SCREEN_HEIGHT; y++) {
    for (int x = 10; x < SCREEN_WIDTH; x += 40) {
      int left = x, right = x + 1;
      int row = layout_row_at(&frame, x, y);
      int bottom = frame.rows[selected].bottom;
      bool under = last == selected && y >= bottom && y < bottom + BY_SHAPE(29, 0) && y < lowest;
      if (row == NO_ROW && under && clip_to_edge(y, &left, &right)) row = selected;
      CHECK_INT(layout_touched_row(layout, &frame, x, y), row);
    }
  }
}

static void find_place(const Layout *layout) {
  for (int i = 0; i < s_place_count; i++) {
    if (s_places[i].selected == layout->selected && s_places[i].first_top == layout->first_top) return;
  }
  CHECK(s_place_count < 1000);
  if (s_place_count < 1000) s_places[s_place_count++] = *layout;
}

// Ten habits without a header, the first one selected and then scrolled out of view.
static void check_one_more_row(void) {
  s_size = &LARGER;
  Layout layout = at_rest(10, 0, HEADER_NONE);
  layout = layout_scrolled(&layout, next_place(&layout));
  Frame f;
  layout_frame(&f, &layout, &layout, PROGRESS_ONE, HEADER_NONE, s_today_column);
  const int whole = BY_SHAPE(5, 6);
  check_whole_rows(&f, 1, whole);
  check_row_span(&f, 1, BY_SHAPE(26, 6), BY_SHAPE(64, 39));
  check_row_span(&f, whole, BY_SHAPE(194, 181), BY_SHAPE(232, 214));
  CHECK_INT(layout_middle_row(&layout), BY_SHAPE(3, 4));
  CHECK_INT(f.hidden_above, 0);
  CHECK_INT(f.hidden_below, whole + 1);
}

// Under the letter of today in a row that stands as low as any: whole, with the row's colour beside it.
static void check_lowest_bar(void) {
  s_size = &REGULAR;
  for (s_today_column = 0; s_today_column < WEEK_DAYS; s_today_column++) {
    Frame f = rest_frame(6, 5, HEADER_DOTS);
    const RowFrame *row = &f.rows[5];
    check_row_span(&f, 5, BY_SHAPE(154, 150), BY_SHAPE(226, 216));
    CHECK(row->bar);
    CHECK_INT(row->bar_y, BY_SHAPE(217, 210));
    const Marker *today = &row->markers[ROW_TODAY];
    int left = today->left + today->size / 2 - BAR_WIDTH / 2; // as draw.c places it
    for (int y = row->bar_y; y < row->bar_y + BAR_HEIGHT; y++) {
      int row_left = 0, row_right = SCREEN_WIDTH;
      CHECK(clip_to_edge(y, &row_left, &row_right));
      CHECK(left - row_left >= 2);
      CHECK(row_right - (left + BAR_WIDTH) >= 3);
    }
  }
  s_today_column = ROW_TODAY;
}

// It covers a whole row, or the end of a last one that is selected: from the end of its letters below the
// dots, and from above them without a header.
static void check_notice_top_rect(void) {
  static const Size *const SIZES[] = {&SMALLER, &REGULAR, &LARGER};
  // With the first of ten habits selected: it covers the last whole row. With the last one: only its end.
  static const int FIRST[][HEADER_VALUES] = {{[HEADER_DOTS] = 192, [HEADER_NONE] = 196},
                                             {[HEADER_DOTS] = 188, [HEADER_NONE] = 194},
                                             {[HEADER_DOTS] = 178, [HEADER_NONE] = 189}};
  static const int LETTERS[] = {208, 208, 202}, BAR_ENDS[] = {213, 213, 207}; // of the last one, with dots
  for (int size = 0; size < 3; size++) {
    s_size = SIZES[size];
    for (int header = 0; header < HEADER_VALUES; header++) {
      Frame f = rest_frame(10, 0, (Header)header);
      CHECK_INT(layout_notice_top(&f), FIRST[size][header]);
      f = rest_frame(10, 9, (Header)header);
      CHECK_INT(layout_notice_top(&f), header == HEADER_DOTS ? 208 : 202);
      const RowFrame *last = &f.rows[9];
      CHECK(last->markers[ROW_TODAY].top + 14 <= 202);
      if (header == HEADER_DOTS) {
        CHECK_INT(last->letters_baseline, LETTERS[size]);
        CHECK_INT(last->bar_y + BAR_HEIGHT, BAR_ENDS[size]);
      } else {
        CHECK(last->letters_baseline - s_size->letter_above >= 202);
      }
    }
  }
  // The two lists with a title that end below dots_safe_bottom to leave it room: it covers a closed last habit
  // whole, and of a selected one part of its letters, and the line. Today's circle stays visible.
  static const struct { const Size *size; int count, closed_top, circle_bottom, letters_baseline; } TITLED[] = {
      {&SMALLER, 5, 199, 203, 215}, {&REGULAR, 4, 190, 196, 210}};
  for (int i = 0; i < 2; i++) {
    s_size = TITLED[i].size;
    int last = TITLED[i].count - 1;
    for (int selected = 0; selected < last; selected++) {
      Frame f = rest_frame(last + 1, selected, HEADER_DOTS);
      CHECK_INT(f.rows[last].top, TITLED[i].closed_top);
      CHECK_INT(layout_notice_top(&f), TITLED[i].closed_top);
    }
    Frame f = rest_frame(last + 1, last, HEADER_DOTS);
    CHECK_INT(layout_notice_top(&f), 208);
    CHECK_INT(f.rows[last].markers[ROW_TODAY].top + 14, TITLED[i].circle_bottom);
    CHECK_INT(f.rows[last].letters_baseline, TITLED[i].letters_baseline);
  }
  // Its text is whole: capitals from its top, and what reaches below the baseline.
  CHECK_INT(NOTICE_BASELINE - METRICS_REGULAR.line_above, NOTICE_TEXT_TOP);
  CHECK(NOTICE_BASELINE + 4 <= NOTICE_BOTTOM);
  CHECK_INT(NOTICE_BOTTOM, SCREEN_HEIGHT);
}

// It covers the end of a selected row that stands that low, and starts at the end of any other.
static void check_notice_top(void) {
  s_size = &REGULAR;
  Frame f = rest_frame(6, 0, HEADER_DOTS); // Journal: 194 to 226
  CHECK_INT(layout_notice_top(&f), 194);
  f = rest_frame(6, 5, HEADER_DOTS); // Water: 154 to 226, today's marker to 201
  CHECK_INT(f.rows[5].markers[ROW_TODAY].top + 14, 201);
  CHECK_INT(layout_notice_top(&f), 212);
  f = rest_frame(6, 5, HEADER_NONE); // 140 to 212
  CHECK_INT(layout_notice_top(&f), 212);
  s_size = &SMALLER;
  f = rest_frame(6, 5, HEADER_DOTS); // 148 to 214
  CHECK_INT(layout_notice_top(&f), 214);

  s_size = &REGULAR;
  Layout layout = at_rest(10, 4, HEADER_NONE);
  layout = layout_scrolled(&layout, first_place(&layout));
  layout_frame(&f, &layout, &layout, PROGRESS_ONE, HEADER_NONE, s_today_column);
  check_row_span(&f, 4, 166, 238);
  CHECK_INT(layout_notice_top(&f), 212);
}

static void check_size(const Size *size) {
  s_size = size;
  check_selected_above_notice();
  for (int header = 0; header < HEADER_VALUES; header++) check_headers((Header)header);
  check_opening_rows();
  if (IS_RECT) check_fitting_lists_stay();
  check_centered_without_header();
  check_triangles();
  check_whole_row_steps();
  check_scrolling_without_header();
  check_first_name_room();
  check_name_room_scrolled_up();
  check_streak_gives_way();
  check_title();
  check_staying_dots();
  check_header_line();
  check_celebration_frames();
  check_empty_list();
  check_specks();
  check_week();
  check_taps();
  check_scrolled();
  check_rolls();
  for (s_today_column = 0; s_today_column < WEEK_DAYS; s_today_column++) {
    for (int header = 0; header < HEADER_VALUES; header++) {
      for (int count = 1; count <= SLOTS; count++) {
        check_moves(count, (Header)header);
        check_specks_in_moves(count, (Header)header);
      }
    }
    check_streak();
    check_day_moves();
  }
  s_today_column = ROW_TODAY;
}

int main(void) {
  check_last_7_days();
  check_edge();
  check_collapsed_dots();
  if (IS_RECT) check_strip_rect();
  if (IS_RECT) check_name_moves();
  check_ten();
  check_wave();
  check_starts();
  check_one_dot();
  check_size(&SMALLER);
  check_size(&REGULAR);
  check_size(&LARGER);
  check_scrolling_regular();
  check_scrolling_larger();
  if (IS_RECT) check_row_at_rect(); else check_row_at();
  check_drags();
  check_roll_times();
  check_one_more_row();
  if (IS_RECT) check_tap_example_rect(); else check_tap_example();
  check_space_under_short_lists();
  check_lowest_bar();
  if (IS_RECT) check_notice_top_rect(); else check_notice_top();
  CHECK_INT(ease_in_out(0, 250), 0);
  CHECK_INT(ease_in_out(125, 250), PROGRESS_ONE / 2);
  CHECK_INT(ease_in_out(250, 250), PROGRESS_ONE);
  CHECK_INT(ease_in_out(400, 250), PROGRESS_ONE);
  return checks_done("layout, " SHAPE_NAME);
}
