#include "check.h"
#include "layout.h"

// What a text size gives, beside its metrics.
typedef struct {
  const Metrics *metrics;
  // How far the letters reach above and below their baseline.
  int name_above;
  int text_below;
  int letter_above;
  int date_half;    // of "WED 30 MAR", the widest
  int whole_rows;   // that fit on the opening screen
  int titled_rows;  // the most that leave room for the title
  int bar_y;        // in the selected row, as the next one
  int letters_baseline;
  int rows_at_end; // that show with the last of a long list selected
} Size;

static const Size SMALLER = {&METRICS_SMALLER, 11, 3, 9, 45, 5, 3, 59, 57, 4};
static const Size REGULAR = {&METRICS_REGULAR, 14, 4, 11, 48, 4, 2, 65, 63, 3};
static const Size LARGER = {&METRICS_LARGER, 18, 4, 11, 48, 3, 2, 74, 72, 3};
#define LETTER_HALF_WIDTH 7 // of the widest day letter
#define LIST_EDGE_TOP 8 // a whole row starts here at the earliest

// main() runs most checks for each.
static const Size *s_size = &SMALLER;
// Today's place in the strip. main() runs the checks for each.
static int s_today_column = ROW_TODAY;

static void check_staying_frame(const Frame *f, const Frame *open);
static void check_line_place(const Frame *f, int row);
static void check_title_in_circle(const Frame *f);
static void check_date(const Frame *f);
static void check_row_span(const Frame *f, int row, int top, int bottom);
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
  int dx = x - CENTER, dy = y - CENTER;
  return dx * dx + dy * dy <= EDGE_RADIUS * EDGE_RADIUS;
}

static bool pixels_in_circle(int left, int right, int y) {
  return in_circle(left, y) && in_circle(right, y) && in_circle(left, y + 1) &&
         in_circle(right, y + 1);
}

static void check_edge(void) {
  for (int y = -5; y < SCREEN_SIZE + 5; y++) {
    int half = half_width(y, EDGE_RADIUS);
    if (half == 0) continue;
    CHECK(pixels_in_circle(CENTER - half, CENTER + half, y));
    CHECK(!pixels_in_circle(CENTER - half - 1, CENTER + half + 1, y));
  }
  // Whatever is asked for, what is left to draw lies inside the circle.
  for (int y = -10; y < SCREEN_SIZE + 10; y++) {
    int left = 0, right = SCREEN_SIZE;
    if (clip_to_edge(y, &left, &right)) CHECK(pixels_in_circle(left, right, y));
    left = CENTER - 5, right = CENTER + 5;
    if (y > 20 && y < 240) CHECK(clip_to_edge(y, &left, &right) && right - left == 10);
    left = SCREEN_SIZE - 3, right = SCREEN_SIZE;
    CHECK(!clip_to_edge(y, &left, &right));
  }
  CHECK_INT(half_width(CENTER - EDGE_RADIUS, EDGE_RADIUS), 0);
  CHECK_INT(half_width(CENTER, EDGE_RADIUS), 123);
}

// draw.c cuts every shape to the circle (clip_to_edge); the rows' text it can't, so its boxes
// have to lie inside.
static void check_frame(const Frame *f) {
  for (int i = 0; i < f->count; i++) {
    const RowFrame *row = &f->rows[i];
    if (!row->shown) continue;
    if (i > 0 && f->rows[i - 1].shown) CHECK(row->top - f->rows[i - 1].bottom >= ROW_GAP);
    if (row->name_right > row->name_x) { // the streak's box ends here too
      CHECK(pixels_in_circle(row->name_x, row->name_right, row->name_baseline - s_size->name_above));
      CHECK(pixels_in_circle(row->name_x, row->name_right,
                             row->name_baseline + (row->filled ? s_size->text_below : 1)));
    }
    if (!row->filled) CHECK(row->name_right <= row->markers[4].left - 8);
    if (row->bar) CHECK(row->bar_y + BAR_HEIGHT < row->bottom);
    for (int k = 0; k < ROW_DAYS; k++) {
      const Marker *m = &row->markers[k];
      CHECK_INT(m->size % 2, 0); // so its inside splits exactly in half
      int column = s_today_column + k - ROW_TODAY;
      CHECK_INT(m->shown, row->filled ? column >= 0 && column < WEEK_DAYS : k >= 4 && k <= 6);
      if (m->letter) {
        CHECK(m->shown);
        int center = m->left + m->size / 2;
        CHECK(row->letters_baseline < row->bottom);
        CHECK(pixels_in_circle(center - LETTER_HALF_WIDTH, center + LETTER_HALF_WIDTH,
                               row->letters_baseline - s_size->letter_above));
        CHECK(pixels_in_circle(center - LETTER_HALF_WIDTH, center + LETTER_HALF_WIDTH,
                               row->letters_baseline - 1));
      }
      if (m->shown && k > 0 && row->markers[k - 1].shown && row->markers[k - 1].size > 0) {
        CHECK(row->markers[k - 1].left <= m->left);
      }
    }
  }
}

static void check_selected_at_rest(const Frame *f, int selected) {
  const RowFrame *row = &f->rows[selected];
  CHECK(row->filled && row->bar);
  CHECK_INT(row->bar_y - row->top, s_size->bar_y);
  CHECK_INT(row->letters_baseline - row->top, s_size->letters_baseline);
  // Clear space between today's marker, its letter, its bar and the row's end.
  int letter_top = row->letters_baseline - s_size->letter_above;
  CHECK(letter_top - (row->markers[6].top + row->markers[6].size) >= 2);
  CHECK(row->bar_y - row->letters_baseline >= 2);
  CHECK(row->bottom - (row->bar_y + BAR_HEIGHT) >= 3);
  // The name and the streak stay clear of the markers below them.
  CHECK(row->markers[6].top - (row->name_baseline + s_size->text_below) >= 3);
  CHECK_INT(row->bottom - row->top, s_size->metrics->selected_height);
  CHECK(row->top >= SAFE_TOP && row->bottom <= s_size->metrics->safe_bottom);
  for (int column = 0; column < WEEK_DAYS; column++) {
    const Marker *m = &row->markers[ROW_TODAY + column - s_today_column];
    CHECK(m->shown && m->letter);
    CHECK_INT(m->size, column == s_today_column ? 14 : 10);
    CHECK_INT(m->left, (strip_center_x2(column) - m->size) / 2);
    CHECK(m->top - (row->name_baseline + s_size->text_below) >= 3);
    CHECK(pixels_in_circle(m->left, m->left + m->size, m->top));
    CHECK(pixels_in_circle(m->left, m->left + m->size, m->top + m->size - 1));
  }
  // The strip is 176 px wide and centred: its outer slots are half a slot from its ends.
  CHECK_INT(strip_center_x2(0) + strip_center_x2(6), 2 * 2 * CENTER - 1);
  int slot_x2 = 2 * STRIP_WIDTH / WEEK_DAYS;
  CHECK_INT((strip_center_x2(6) - strip_center_x2(0) + slot_x2 + 2) / 2, STRIP_WIDTH);
}

// The name fits between a collapsed row's outlines, and its dots in the circle.
static void check_collapsed_at_rest(const Frame *f) {
  for (int i = 0; i < f->count; i++) {
    const RowFrame *row = &f->rows[i];
    if (!row->shown || row->filled) continue;
    CHECK(row->name_baseline - s_size->name_above - (row->top + 2) >= 2);
    CHECK(row->bottom - 2 - (row->name_baseline + s_size->text_below) >= 2);
    CHECK(row->name_right <= row->markers[4].left - 8);
    for (int k = 4; k <= ROW_TODAY; k++) {
      const Marker *m = &row->markers[k];
      CHECK_INT(m->size, k == 6 ? 14 : 10);
      CHECK(pixels_in_circle(m->left, m->left + m->size + 2, m->top));
      CHECK(pixels_in_circle(m->left, m->left + m->size + 2, m->top + m->size - 1));
      if (k > 4) CHECK_INT(m->left - (row->markers[k - 1].left + 10), 4);
    }
  }
}

static void check_moves(int count, Header header) {
  for (int a = 0; a < count; a++) {
    for (int b = a - 1; b <= a + 1; b += 2) {
      if (b < 0 || b >= count) continue;
      Layout from = at_rest(count, a, header), to = at_rest(count, b, header);
      Frame frame, rest;
      for (int32_t progress = 0; progress <= PROGRESS_ONE; progress++) {
        layout_frame(&frame, &from, &to, progress, header, s_today_column);
        check_frame(&frame);
        if (progress > 0) continue;
        layout_frame(&rest, &from, &from, PROGRESS_ONE, header, s_today_column);
        CHECK(memcmp(&frame, &rest, sizeof(rest)) == 0);
      }
      check_selected_at_rest(&frame, b);
      check_collapsed_at_rest(&frame);
      // The end of a tween is the layout at rest, and so is the start of the next.
      layout_frame(&rest, &to, &to, 0, header, s_today_column);
      CHECK(memcmp(&frame, &rest, sizeof(rest)) == 0);
    }
  }
}

static Frame rest_frame(int count, int selected, Header header) {
  Layout layout = at_rest(count, selected, header);
  Frame frame;
  layout_frame(&frame, &layout, &layout, PROGRESS_ONE, header, s_today_column);
  return frame;
}

// Six habits below the date, from the first selected to the last.
static void check_scrolling(void) {
  Frame f = rest_frame(6, 0, HEADER_DATE);
  CHECK_INT(f.rows[0].top, 46);
  CHECK_INT(f.rows[1].top, 116);
  CHECK_INT(f.rows[4].bottom, 240);
  CHECK(!f.rows[5].shown);
  CHECK_INT(f.hidden_above, NO_ROW);
  CHECK_INT(f.hidden_below, 5);

  f = rest_frame(6, 3, HEADER_DATE); // not scrolled yet
  CHECK_INT(f.rows[0].top, 46);
  CHECK_INT(f.rows[3].top, 142);
  CHECK_INT(f.rows[4].bottom, 240);

  f = rest_frame(6, 4, HEADER_DATE); // scrolled: the header is gone, the next row whole
  CHECK_INT(f.rows[0].top, 14);
  CHECK_INT(f.rows[5].bottom, 240);
  CHECK_INT(f.hidden_above, NO_ROW);
  CHECK(f.date_baseline <= CENTER - EDGE_RADIUS);

  f = rest_frame(6, 5, HEADER_DATE);
  CHECK_INT(f.rows[5].top, 148);
  CHECK(!f.rows[0].shown);
  CHECK_INT(f.hidden_above, 0);
  CHECK_INT(f.hidden_below, NO_ROW);

  // The dots of a collapsed row: 10, 10 and 14 px, 4 px apart, ending 7 px from the edge.
  f = rest_frame(6, 0, HEADER_DATE);
  const Marker *m = f.rows[2].markers;
  CHECK(!m[3].shown && m[4].shown);
  CHECK_INT(m[4].size, 10);
  CHECK_INT(m[6].size, 14);
  CHECK_INT(m[5].left - m[4].left, 14);
  CHECK_INT(m[6].left - m[5].left, 14);
  CHECK_INT(m[6].left + 14, CENTER + half_width(162 + 5, EDGE_RADIUS) - 7);
}

// The same at the regular size: a row less fits, so it scrolls one habit earlier.
static void check_scrolling_regular(void) {
  static const int TOPS[] = {46, 122, 158, 194};
  s_size = &REGULAR;
  Frame f = rest_frame(6, 0, HEADER_DOTS);
  for (int i = 0; i < 4; i++) {
    CHECK_INT(f.rows[i].top, TOPS[i]);
    CHECK_INT(f.rows[i].bottom, TOPS[i] + (i == 0 ? 72 : 32));
  }
  CHECK(!f.rows[4].shown);
  CHECK_INT(f.hidden_above, NO_ROW);
  CHECK_INT(f.hidden_below, 4);

  f = rest_frame(6, 5, HEADER_DOTS);
  CHECK(!f.rows[2].shown);
  CHECK_INT(f.rows[3].top, 68);
  CHECK_INT(f.rows[3].bottom, 100);
  CHECK_INT(f.rows[4].top, 104);
  CHECK_INT(f.rows[4].bottom, 136);
  CHECK_INT(f.rows[5].top, 140);
  CHECK_INT(f.rows[5].bottom, 212);
  CHECK_INT(f.hidden_above, 2);
  CHECK_INT(f.hidden_below, NO_ROW);

  // The date stays for the first three.
  for (int selected = 0; selected < 6; selected++) {
    f = rest_frame(6, selected, HEADER_DATE);
    CHECK_INT(f.date_baseline > CENTER - EDGE_RADIUS, selected < 3);
    if (selected < 5) CHECK(f.rows[selected + 1].shown && f.rows[selected + 1].bottom <= 240);
  }
}

// At the larger size three rows fill the screen exactly, whichever is selected.
static void check_scrolling_larger(void) {
  s_size = &LARGER;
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

  // Without the date a fourth row fits.
  f = rest_frame(4, 2, HEADER_DATE);
  for (int i = 0; i < 4; i++) CHECK(f.rows[i].shown);
  CHECK(f.rows[0].top >= LIST_EDGE_TOP && f.rows[3].bottom <= 240);
  CHECK(f.date_baseline <= CENTER - EDGE_RADIUS);

  // An empty list's hint is where the regular size has it.
  CHECK_INT(rest_frame(0, 0, HEADER_DOTS).hint_y, 168);

  // The name, and with it the streak.
  f = rest_frame(3, 0, HEADER_DOTS);
  CHECK_INT(f.rows[0].name_baseline - f.rows[0].top, 29);
}

static void check_row_span(const Frame *f, int row, int top, int bottom) {
  CHECK(f->rows[row].shown);
  CHECK_INT(f->rows[row].top, top);
  CHECK_INT(f->rows[row].bottom, bottom);
}

// The first row's top on the opening screen, per header and number of habits.
static void check_opening_rows(void) {
  static const int SMALLER_TOPS[HEADER_VALUES][SLOTS] = {
      [HEADER_DOTS] = {110, 94, 78, 52, 46, 46, 46, 46, 46, 46},
      [HEADER_DATE] = {110, 94, 78, 62, 46, 46, 46, 46, 46, 46},
  };
  static const int REGULAR_TOPS[HEADER_VALUES][SLOTS] = {
      [HEADER_DOTS] = {107, 89, 68, 46, 46, 46, 46, 46, 46, 46},
      [HEADER_DATE] = {107, 89, 71, 53, 46, 46, 46, 46, 46, 46},
  };
  static const int LARGER_TOPS[HEADER_VALUES][SLOTS] = {
      [HEADER_DOTS] = {102, 81, 46, 46, 46, 46, 46, 46, 46, 46},
      [HEADER_DATE] = {102, 81, 60, 46, 46, 46, 46, 46, 46, 46},
  };
  const int(*tops)[SLOTS] = s_size == &SMALLER   ? SMALLER_TOPS
                            : s_size == &REGULAR ? REGULAR_TOPS
                                                 : LARGER_TOPS;
  const int fit = s_size->whole_rows;
  for (int header = 0; header < HEADER_VALUES; header++) {
    for (int count = 1; count <= SLOTS; count++) {
      Frame f = rest_frame(count, 0, (Header)header);
      CHECK_INT(f.rows[0].top, tops[header][count - 1]);
      int whole = 0;
      for (int i = 0; i < count; i++) whole += f.rows[i].shown;
      CHECK_INT(whole, count < fit ? count : fit);
      CHECK_INT(f.hidden_below, count > fit ? fit : NO_ROW);
      CHECK(f.rows[whole - 1].bottom <= 240);
    }
  }
}

// Below the dots the list scrolls by whole rows, so the selected row keeps its place from the one
// where scrolling starts to the last but one. As many rows show as at the opening, and the triangles
// point past them.
static void check_whole_row_steps(void) {
  static const int SMALLER_TOPS[] = {46, 78, 110, 142, 148};
  static const int REGULAR_TOPS[] = {46, 82, 118, 118, 140};
  static const int LARGER_TOPS[] = {46, 88, 88, 88, 130};
  const int *tops = s_size == &SMALLER   ? SMALLER_TOPS
                    : s_size == &REGULAR ? REGULAR_TOPS
                                         : LARGER_TOPS;
  int pitch = s_size->metrics->row_height + ROW_GAP;
  for (int count = 5; count <= SLOTS; count++) {
    int first_top = 46;
    for (int selected = 0; selected < count; selected++) {
      bool last = selected == count - 1;
      Frame f = rest_frame(count, selected, HEADER_DOTS);
      CHECK_INT(f.rows[selected].top, tops[last ? 4 : selected < 3 ? selected : 3]);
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
  if (s_size == &SMALLER) return; // there four habits don't scroll
  static const int REGULAR_FOUR[] = {46, 82, 118, 140};
  static const int LARGER_FOUR[] = {46, 88, 88, 130};
  for (int selected = 0; selected < 4; selected++) {
    CHECK_INT(rest_frame(4, selected, HEADER_DOTS).rows[selected].top,
              (s_size == &REGULAR ? REGULAR_FOUR : LARGER_FOUR)[selected]);
  }
}

// Up to three habits, or two above the smaller size: the large title above the dots. Nothing moves but
// the rows' heights and the line, and the list never scrolls.
static void check_title(void) {
  static const int SMALLER_FIRST_ROW[] = {110, 94, 78};
  static const int REGULAR_FIRST_ROW[] = {107, 89};
  static const int LARGER_FIRST_ROW[] = {102, 81};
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
          CHECK(f.title && !f.date);
          CHECK_INT(f.rows[0].top, top);
          CHECK_INT(f.header_dots[0].top, top - 22);
          CHECK_INT(f.title_baseline, top - 33);
          int closed = (count - 1) * (s_size->metrics->row_height + ROW_GAP);
          CHECK_INT(f.rows[count - 1].bottom, top + closed + s_size->metrics->selected_height);
          check_title_in_circle(&f);
        }
      }
    }
  }
  if (s_size == &SMALLER) CHECK_INT(rest_frame(3, 2, HEADER_DOTS).rows[2].bottom, 208);
  for (int count = most + 1; count <= SLOTS; count++) CHECK(!rest_frame(count, 0, HEADER_DOTS).title);
  for (int count = 1; count <= SLOTS; count++) CHECK(!rest_frame(count, 0, HEADER_DATE).title);
}

static void check_title_in_circle(const Frame *f) { // "Habitz": 130 px wide, 20 px high
  CHECK(pixels_in_circle(CENTER - 65, CENTER + 65, f->title_baseline - 20));
}

// Ten dots just fit between the edge and the first row.
static void check_ten(void) {
  for (int selected = 0; selected < 10; selected++) {
    Frame f = rest_frame(10, selected, HEADER_DOTS);
    CHECK_INT(f.header_dots[0].left, 62);
    CHECK_INT(f.header_dots[9].left + 10, 198);
    CHECK_INT(f.header_dots[0].top, 27);
    CHECK_INT(f.header_line.top, 40);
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
      CHECK(f.rows[first].top >= 46); // whole, not cut
      CHECK(f.rows[first].top - (f.header_dots[0].top + dot_size(count)) >= 9);
      CHECK_INT(f.hidden_above, first - 1); // NO_ROW is -1
      // A hidden row goes no further than just out of sight, so a tween slides it at the list's pace.
      if (count == s_size->rows_at_end + 1 && selected == count - 1) {
        // At the larger size the next row starts at 46, so this one is out by its own scrolling.
        CHECK_INT(f.rows[0].bottom, s_size == &LARGER ? 42 : 46);
      }
      if (count >= fit && selected == count - 1) {
        CHECK_INT(selected - first + 1, s_size->rows_at_end);
        CHECK_INT(f.rows[selected].bottom, s_size->metrics->safe_bottom);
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
  CHECK(!rest_frame(5, 0, HEADER_DATE).header_line.shown);
  CHECK(!rest_frame(0, 0, HEADER_DOTS).header_line.shown);
}

static void check_line_place(const Frame *f, int row) {
  const HeaderLine *l = &f->header_line;
  CHECK(l->shown);
  CHECK_INT(l->row, row);
  CHECK_INT(l->top, f->header_dots[0].top + dot_size(f->count) + 3);
  CHECK_INT(l->width, dot_size(f->count));
  CHECK(pixels_in_circle(l->left, l->left + l->width, l->top));
  CHECK_INT(HEADER_LINE_HEIGHT, 2);
  int bottom = l->top + HEADER_LINE_HEIGHT;
  bool full = f->count >= s_size->whole_rows; // the first row starts at 46
  if (full) CHECK(f->rows_from - bottom >= 4);
  for (int i = 0; i < f->count; i++) {
    if (!full) CHECK(f->rows[i].top - bottom >= 4);
  }
}

static void check_staying_frame(const Frame *f, const Frame *open) {
  bool full = f->count >= s_size->whole_rows;
  CHECK(memcmp(f->header_dots, open->header_dots, sizeof(f->header_dots)) == 0);
  CHECK(f->title == (f->count <= s_size->titled_rows) && !f->date);
  CHECK_INT(f->rows_from, 46); // draw.c clears everything above it
  for (int i = 0; i < f->count; i++) {
    CHECK_INT(f->rows[i].shown, f->rows[i].bottom > 46 && f->rows[i].top < CENTER + EDGE_RADIUS);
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

// draw.c cuts the header's dots to the screen's own circle: none of the disc's pixels may go.
static void check_disc_on_screen(const Marker *m) {
  for (int row = 0; row < m->size; row++) {
    int dy = 2 * row + 1 - m->size;
    int inset = 0; // as in draw.c: the first pixel whose centre lies inside the disc
    while ((2 * inset + 1 - m->size) * (2 * inset + 1 - m->size) + dy * dy > m->size * m->size) inset++;
    int left = m->left + inset, right = m->left + m->size - inset;
    int width = right - left;
    CHECK(clip_to_circle(m->top + row, CENTER, &left, &right) && right - left == width);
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

// With the first row at 46.
static int dots_top(int count) {
  return count > 8 ? 27 : 24;
}

static void check_header_dots(const Frame *f) {
  int gap = f->count >= 8 ? 4 : 8;
  int size = dot_size(f->count);
  for (int i = 0; i < SLOTS; i++) {
    const Marker *m = &f->header_dots[i];
    CHECK_INT(m->shown, i < f->count);
    if (!m->shown) continue;
    CHECK_INT(m->size, size);
    CHECK_INT(m->top, f->header_dots[0].top);
    if (i > 0) CHECK_INT(m->left - (f->header_dots[i - 1].left + size), gap);
    if (f->rows[0].shown) CHECK(f->rows[0].top - (m->top + m->size) >= 9);
    // The whole disc, not its box: the corners are empty.
    int dx = 2 * m->left + size - 2 * CENTER, dy = 2 * m->top + size - 2 * CENTER;
    int reach = 2 * EDGE_RADIUS - size;
    CHECK(dx * dx + dy * dy <= reach * reach);
  }
  CHECK_INT(f->header_dots[0].left + f->header_dots[f->count - 1].left + size, 2 * CENTER);
}

// The date and the dots fit the circle at rest, clear of the first row.
static void check_headers(Header header) {
  for (int count = 1; count <= SLOTS; count++) {
    for (int selected = 0; selected < count; selected++) {
      Frame f = rest_frame(count, selected, header);
      CHECK_INT(f.title, header == HEADER_DOTS && count <= s_size->titled_rows);
      CHECK_INT(f.date, header == HEADER_DATE);
      CHECK_INT(f.header_dots[0].shown, header == HEADER_DOTS);
      CHECK_INT(f.rows_from, header == HEADER_DOTS ? 46 : 0);
      if (header == HEADER_DOTS) {
        check_header_dots(&f);
        if (count >= s_size->whole_rows) CHECK_INT(f.header_dots[0].top, dots_top(count));
      } else if (f.date_scrolling) {
        CHECK(f.date_baseline <= CENTER - EDGE_RADIUS); // gone
      } else {
        check_date(&f);
        CHECK_INT(f.rows[0].top - f.date_baseline, 10);
      }
    }
  }
}

// Without habits: the title, the date and the hint, clear of each other, whatever the header.
static void check_empty_list(void) {
  for (int header = 0; header < HEADER_VALUES; header++) {
    Frame f = rest_frame(0, 0, (Header)header);
    CHECK(f.title && f.date && !f.date_scrolling && !f.header_dots[0].shown);
    CHECK_INT(f.rows_from, 0);
    CHECK_INT(f.hidden_above, NO_ROW);
    CHECK_INT(f.hidden_below, NO_ROW);
    check_date(&f);
    check_title_in_circle(&f);
    CHECK(f.date_baseline - s_size->letter_above - f.title_baseline >= 10);
    CHECK(f.hint_y - f.date_baseline >= 9);
  }
}

static void check_date(const Frame *f) {
  const int half = s_size->date_half;
  CHECK(pixels_in_circle(CENTER - half, CENTER + half, f->date_baseline - s_size->letter_above));
}

// Through a tween the date moves one way and stays above the first row.
static void check_date_moves(void) {
  Frame f;
  for (int count = 2; count <= SLOTS; count++) {
    for (int selected = 1; selected < count; selected++) {
      Layout from = at_rest(count, selected - 1, HEADER_DATE);
      Layout to = at_rest(count, selected, HEADER_DATE);
      int date = from.date_baseline;
      for (int32_t progress = 0; progress <= PROGRESS_ONE; progress += PROGRESS_ONE / 16) {
        layout_frame(&f, &from, &to, progress, HEADER_DATE, s_today_column);
        CHECK(f.date && !f.title && !f.header_dots[0].shown);
        if (f.rows[0].shown && f.date_baseline > CENTER - EDGE_RADIUS) {
          CHECK(f.rows[0].top > f.date_baseline);
        }
        CHECK(f.date_baseline <= date);
        date = f.date_baseline;
      }
    }
  }
  // Six habits, to the first one that scrolls: halfway, the date is half out.
  int scrolls = s_size->whole_rows - 1;
  Layout from = at_rest(6, scrolls - 1, HEADER_DATE), to = at_rest(6, scrolls, HEADER_DATE);
  layout_frame(&f, &from, &to, PROGRESS_ONE / 2, HEADER_DATE, s_today_column);
  CHECK(f.date_scrolling);
  CHECK_INT(f.date_baseline, 18);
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
  const bool larger = s_size == &LARGER; // there today's marker is clear of it for longer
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
    check_frame(&f);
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

// Below the dots: the rows of every frame of every move, as the build before "This week" (0a27336)
// placed them.
static void check_last_7_days(void) {
  uint32_t hash = HASH_START;
  for (int header = HEADER_DOTS; header <= HEADER_DOTS; header++) {
    for (int count = 1; count <= SLOTS; count++) {
      Overview overview = new_habits(count);
      for (int a = 0; a < count; a++) {
        for (int b = a - 1; b <= a + 1; b++) {
          if (b < 0 || b >= count) continue;
          Layout from = at_rest(count, a, header), to = at_rest(count, b, header);
          for (int32_t progress = 0; progress <= PROGRESS_ONE; progress++) {
            Frame frame;
            layout_frame(&frame, &from, &to, progress, header, s_today_column);
            layout_specks(&frame, &overview);
            for (int i = 0; i < count; i++) hash = hash_row(hash, &frame.rows[i]);
          }
        }
      }
    }
  }
  CHECK_INT(hash, 366146531);
}

static void check_size(const Size *size) {
  s_size = size;
  for (int header = 0; header < HEADER_VALUES; header++) check_headers((Header)header);
  check_opening_rows();
  check_whole_row_steps();
  check_title();
  check_staying_dots();
  check_header_line();
  check_celebration_frames();
  check_empty_list();
  check_date_moves();
  check_specks();
  check_week();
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
  check_scrolling();
  check_ten();
  check_wave();
  check_starts();
  check_one_dot();
  check_size(&SMALLER);
  check_size(&REGULAR);
  check_size(&LARGER);
  check_scrolling_regular();
  check_scrolling_larger();
  CHECK_INT(ease_in_out(0, 250), 0);
  CHECK_INT(ease_in_out(125, 250), PROGRESS_ONE / 2);
  CHECK_INT(ease_in_out(250, 250), PROGRESS_ONE);
  CHECK_INT(ease_in_out(400, 250), PROGRESS_ONE);
  return checks_done("layout");
}
