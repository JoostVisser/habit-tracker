#include "check.h"
#include "layout.h"

// The size of the widest day letter and of the streak's text, by value of its option.
typedef struct {
  int half_width;
  int above; // the baseline
  int below;
} Glyphs;

static const Glyphs LETTERS[LETTERS_VALUES] = {{4, 7, 0}, {7, 9, 0}, {6, 9, 0},
                                               {7, 11, 0}, {4, 5, 0}, {8, 10, 0}};
static const Glyphs STREAKS[STREAK_VALUES] = {{0, 7, 0}, {0, 9, 4}, {0, 11, 4},
                                              {0, 11, 3}, {0, 11, 4}, {0, 10, 0}};
static const uint8_t DESIGN[LOOK_OPTIONS] = {0};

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
static void check_frame(const Frame *f, const uint8_t *look) {
  const Glyphs *letters = &LETTERS[look[LOOK_LETTERS]];
  const Glyphs *streak = &STREAKS[look[LOOK_STREAK]];
  for (int i = 0; i < f->count; i++) {
    const RowFrame *row = &f->rows[i];
    if (!row->shown) continue;
    if (i > 0 && f->rows[i - 1].shown) CHECK(row->top - f->rows[i - 1].bottom >= ROW_GAP);
    if (row->name_right > row->name_x) {
      CHECK(pixels_in_circle(row->name_x, row->name_right, row->name_baseline - 13));
      CHECK(pixels_in_circle(row->name_x, row->name_right, row->name_baseline + 1));
    }
    if (row->filled && row->name_right > row->name_x) { // the streak's box ends here too
      CHECK(pixels_in_circle(row->name_x, row->name_right, row->streak_baseline - streak->above));
      CHECK(pixels_in_circle(row->name_x, row->name_right, row->streak_baseline + streak->below - 1));
    }
    if (row->bar) CHECK(row->bar_y + BAR_HEIGHT < row->bottom);
    for (int k = 0; k < WEEK_DAYS; k++) {
      const Marker *m = &row->markers[k];
      if (m->letter) {
        int center = m->left + m->size / 2;
        CHECK(row->letters_baseline < row->bottom);
        CHECK(pixels_in_circle(center - letters->half_width, center + letters->half_width,
                               row->letters_baseline - letters->above));
        CHECK(pixels_in_circle(center - letters->half_width, center + letters->half_width,
                               row->letters_baseline - 1));
      }
      if (m->shown && k > 0 && row->markers[k - 1].shown && row->markers[k - 1].size > 0) {
        CHECK(row->markers[k - 1].left <= m->left);
      }
    }
  }
}

static void check_selected_at_rest(const Frame *f, int selected, const uint8_t *look) {
  const RowFrame *row = &f->rows[selected];
  CHECK(row->filled && row->bar);
  if (look[LOOK_LETTERS] == LETTERS_PIXEL_10) {
    CHECK_INT(row->bar_y - row->top, 59);
    CHECK_INT(row->letters_baseline - row->top, 56);
  }
  if (look[LOOK_STREAK] == STREAK_PIXEL_10) CHECK_INT(row->streak_baseline - row->top, 18);
  // Clear space between today's marker, its letter, its bar and the row's end.
  int letter_top = row->letters_baseline - LETTERS[look[LOOK_LETTERS]].above;
  CHECK(letter_top - (row->markers[6].top + row->markers[6].size) >= 2);
  CHECK(row->bar_y - row->letters_baseline >= 2);
  CHECK(row->bottom - (row->bar_y + BAR_HEIGHT) >= 3);
  // The streak stays clear of today's marker below it.
  CHECK(row->markers[6].top - (row->streak_baseline + STREAKS[look[LOOK_STREAK]].below) >= 2);
  CHECK_INT(row->bottom - row->top, SELECTED_HEIGHT);
  CHECK(row->top >= SAFE_TOP && row->bottom <= SAFE_BOTTOM);
  for (int k = 0; k < WEEK_DAYS; k++) {
    const Marker *m = &row->markers[k];
    CHECK(m->shown && m->letter);
    CHECK_INT(m->size, k == 6 ? 14 : 10);
    CHECK_INT(m->left, (strip_center_x2(k) - m->size) / 2);
    CHECK(pixels_in_circle(m->left, m->left + m->size, m->top));
    CHECK(pixels_in_circle(m->left, m->left + m->size, m->top + m->size - 1));
  }
  // The strip is 176 px wide and centred: its outer slots are half a slot from its ends.
  CHECK_INT(strip_center_x2(0) + strip_center_x2(6), 2 * 2 * CENTER - 1);
  int slot_x2 = 2 * STRIP_WIDTH / WEEK_DAYS;
  CHECK_INT((strip_center_x2(6) - strip_center_x2(0) + slot_x2 + 2) / 2, STRIP_WIDTH);
}

static void check_moves(int count, const uint8_t *look) {
  const int32_t steps[] = {0, PROGRESS_ONE / 4, PROGRESS_ONE / 2, 3 * PROGRESS_ONE / 4, PROGRESS_ONE};
  for (int a = 0; a < count; a++) {
    for (int b = a - 1; b <= a + 1; b += 2) {
      if (b < 0 || b >= count) continue;
      Layout from = layout_at_rest(count, a), to = layout_at_rest(count, b);
      Frame frame;
      for (int s = 0; s < 5; s++) {
        layout_frame(&frame, &from, &to, steps[s], look);
        check_frame(&frame, look);
      }
      check_selected_at_rest(&frame, b, look);
      // The end of a tween is the layout at rest, and so is the start of the next.
      Frame rest;
      layout_frame(&rest, &to, &to, 0, look);
      CHECK(memcmp(&frame, &rest, sizeof(rest)) == 0);
    }
  }
}

static Frame rest_frame(int count, int selected) {
  Layout layout = layout_at_rest(count, selected);
  Frame frame;
  layout_frame(&frame, &layout, &layout, PROGRESS_ONE, DESIGN);
  return frame;
}

// The canvas's numbers for its six sample habits.
static void check_canvas_positions(void) {
  Frame f = rest_frame(6, 0);
  CHECK(f.large_header);
  CHECK_INT(f.rows[0].top, 78);
  CHECK_INT(f.rows[1].top, 148);
  CHECK_INT(f.rows[3].bottom, 240);
  CHECK(!f.rows[4].shown);
  CHECK_INT(f.hidden_above, NO_ROW);
  CHECK_INT(f.hidden_below, 4);

  f = rest_frame(6, 2);
  CHECK(f.large_header);
  CHECK_INT(f.rows[2].top, 142);

  f = rest_frame(6, 3); // the small header, not scrolled yet
  CHECK(!f.large_header);
  CHECK_INT(f.rows[0].top, 46);
  CHECK_INT(f.rows[3].top, 142);
  CHECK_INT(f.rows[4].bottom, 240);

  f = rest_frame(6, 4); // scrolled: the header is gone, the next row whole
  CHECK_INT(f.rows[0].top, 14);
  CHECK_INT(f.rows[5].bottom, 240);
  CHECK_INT(f.hidden_above, NO_ROW);
  CHECK(f.date_y + 12 <= CENTER - EDGE_RADIUS + 1);

  f = rest_frame(6, 5);
  CHECK_INT(f.rows[5].top, 148);
  CHECK(!f.rows[0].shown);
  CHECK_INT(f.hidden_above, 0);
  CHECK_INT(f.hidden_below, NO_ROW);

  // The dots of a collapsed row: 8, 8 and 12 px, 4 px apart, ending 7 px from the edge.
  f = rest_frame(6, 0);
  const Marker *m = f.rows[1].markers;
  CHECK(!m[3].shown && m[4].shown);
  CHECK_INT(m[4].size, 8);
  CHECK_INT(m[6].size, 12);
  CHECK_INT(m[5].left - m[4].left, 12);
  CHECK_INT(m[6].left - m[5].left, 12);
  CHECK_INT(m[6].left + 12, CENTER + half_width(162 + 5, EDGE_RADIUS) - 7);
}

// Every title size fits the circle at rest; its baseline is 26 px below title_y in all of them.
static void check_large_titles(void) {
  const int widths[TITLE_VALUES] = {108, 116, 130}; // "Habitz" in Silkscreen, spaced
  const int heights[TITLE_VALUES] = {16, 18, 20};
  for (int count = 0; count <= SLOTS; count++) {
    Layout layout = layout_at_rest(count, 0);
    CHECK(layout.large_header);
    for (int i = 0; i < TITLE_VALUES; i++) {
      int top = layout.title_y + 26 - heights[i];
      CHECK(pixels_in_circle(CENTER - widths[i] / 2, CENTER + widths[i] / 2, top));
    }
  }
}

int main(void) {
  check_edge();
  for (int count = 1; count <= SLOTS; count++) {
    uint8_t look[LOOK_OPTIONS] = {0};
    for (int i = 0; i < LETTERS_VALUES; i++) {
      look[LOOK_LETTERS] = (uint8_t)i;
      check_moves(count, look);
    }
    look[LOOK_LETTERS] = 0;
    for (int i = 1; i < STREAK_VALUES; i++) {
      look[LOOK_STREAK] = (uint8_t)i;
      check_moves(count, look);
    }
  }
  check_canvas_positions();
  check_large_titles();
  CHECK(layout_at_rest(0, 0).large_header);
  CHECK_INT(ease_in_out(0, 250), 0);
  CHECK_INT(ease_in_out(125, 250), PROGRESS_ONE / 2);
  CHECK_INT(ease_in_out(250, 250), PROGRESS_ONE);
  CHECK_INT(ease_in_out(400, 250), PROGRESS_ONE);
  return checks_done("layout");
}
