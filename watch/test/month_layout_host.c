#include "check.h"
#include "month_layout.h"
#include "shape.h"

static const int WEEK_STARTS[] = {WEEK_FROM_MONDAY, WEEK_FROM_SATURDAY, WEEK_FROM_SUNDAY};

#define TODAY 20805 // Friday 2026-12-18
#define SCREEN_RADIUS CENTER_X
#define LETTERS_WIDTH BY_SHAPE(166, 170) // a whole week's
#define BELOW 4 // how far a text's letters reach from its baseline, at most

// use_size() changes them; main() runs most checks for each size.
static const Metrics *s_metrics = &METRICS_SMALLER;
static int s_above = 11;  // how far the lines' capitals reach
static int s_name_above = 11;
static int s_widest = 153; // "Streak 1365, best 1365"

static void use_size(const Metrics *metrics, int name_above) {
  s_metrics = metrics;
  s_above = 14;
  s_name_above = name_above;
  s_widest = s_metrics->widest_line; // a wider line gets the small font
}

// Inside the edge or the screen: the circle of that radius, or the rectangle that is so wide.
static bool in_shape(int left, int right, int top, int bottom, int radius) {
  int x = CENTER_X - left > right - CENTER_X ? CENTER_X - left : right - CENTER_X;
  if (IS_RECT) return x <= radius && top >= 0 && bottom <= SCREEN_HEIGHT;
  int y = CENTER_Y - top > bottom - CENTER_Y ? CENTER_Y - top : bottom - CENTER_Y;
  return x * x + y * y <= radius * radius;
}

static bool text_in_shape(int width, int baseline, int radius) {
  return in_shape(CENTER_X - width / 2, CENTER_X + (width + 1) / 2, baseline - s_above,
                   baseline + BELOW, radius);
}

static void check_marker(const Marker *marker, int left, int top, int size) {
  CHECK(marker->shown);
  CHECK_INT(marker->left, left);
  CHECK_INT(marker->top, top);
  CHECK_INT(marker->size, size);
}

static Month month_from(int32_t today, int32_t start, int week_start);

// Today's month of a habit with a level on every day since `start`.
static Month month_on(int32_t today, int32_t start) {
  return month_from(today, start, WEEK_FROM_MONDAY);
}

static Month month_from(int32_t today, int32_t start, int week_start) {
  Habit habit = {.max_level = 1, .anchor = start, .start = start};
  for (int32_t day = start; day <= today; day++) habit_set_level(&habit, day, 1);
  MonthView view = month_view(today);
  Month month;
  month_build(&month, &habit, &view, today, week_start, 0, NULL);
  return month;
}

static void check_places(void) {
  Marker days[MONTH_DAYS_MAX];
  Month month = month_on(TODAY, TODAY - 6);
  month_days(days, &month, 0);
  check_marker(&days[17], BY_SHAPE(148, 119), BY_SHAPE(132, 116), 14);
  check_marker(&days[11], BY_SHAPE(175, 147), BY_SHAPE(113, 98), 10);
  check_marker(&days[10], BY_SHAPE(153, 124), BY_SHAPE(116, 101), 4); // the 11th, before the start
  check_marker(&days[18], BY_SHAPE(178, 150), BY_SHAPE(137, 121), 4); // tomorrow
  check_marker(&days[19], BY_SHAPE(203, 176), BY_SHAPE(137, 121), 4);
  check_marker(&days[20], BY_SHAPE(52, 20), BY_SHAPE(158, 141), 4);
  check_marker(&days[30], BY_SHAPE(128, 98), BY_SHAPE(179, 161), 4);

  Marker moved[MONTH_DAYS_MAX];
  month_days(moved, &month, -30);
  check_marker(&moved[17], BY_SHAPE(148, 119), BY_SHAPE(102, 86), 14);
  check_marker(&moved[18], BY_SHAPE(178, 150), BY_SHAPE(107, 91), 4);
}

// The 18th from Monday, Saturday and Sunday: only its column differs.
static void check_place_of_today(void) {
  const int lefts[] = {BY_SHAPE(148, 119), BY_SHAPE(198, 171), BY_SHAPE(173, 145)};
  for (int w = 0; w < 3; w++) {
    Marker days[MONTH_DAYS_MAX];
    Month month = month_from(TODAY, TODAY - 6, WEEK_STARTS[w]);
    month_days(days, &month, 0);
    check_marker(&days[17], lefts[w], BY_SHAPE(132, 116), 14);
  }
}

// Only the days after today are specks here, and nothing shows after the month's last day.
static void check_days_after_today(void) {
  for (int32_t today = day_number(2026, 1, 1); today < day_number(2028, 3, 1); today++) {
    Marker days[MONTH_DAYS_MAX];
    Month month = month_on(today, month_start(today));
    month_days(days, &month, 0);
    for (int i = 0; i < MONTH_DAYS_MAX; i++) {
      CHECK_INT(days[i].shown, i < month.count);
      if (i < month.count) CHECK_INT(days[i].size == 4, i > month.today);
    }
  }
}

static void check_edit_frame(void) {
  Month month = month_on(day_number(2026, 11, 30), day_number(2026, 11, 1));
  CHECK(!month_edit_frame(&month, 0).shown);
  month.edited = 29;
  Marker frame = month_edit_frame(&month, 0);
  CHECK(frame.shown);
  CHECK_INT(frame.left, BY_SHAPE(42, 10));
  CHECK_INT(frame.left + EDIT_FRAME_WIDTH, BY_SHAPE(66, 34));
  CHECK_INT(frame.top, BY_SHAPE(191, 172)); // the sixth week is centred at 202, or 183
  CHECK_INT(frame.top + EDIT_FRAME_HEIGHT, BY_SHAPE(213, 194));
  CHECK_INT(month_edit_frame(&month, -30).top, BY_SHAPE(161, 142));
}

// Selected, a day before the first one is a circle in the middle of the frame; else a speck.
static void check_edited_before_start(void) {
  Habit habit = {.max_level = 1, .anchor = TODAY, .start = TODAY};
  MonthView view = {.first = day_number(2026, 12, 1), .edited = TODAY - 1};
  Month month;
  Marker days[MONTH_DAYS_MAX];
  month_build(&month, &habit, &view, TODAY, WEEK_FROM_MONDAY, 0, NULL);
  month_days(days, &month, 0);
  Marker frame = month_edit_frame(&month, 0);
  check_marker(&days[16], frame.left + 7, frame.top + 6, 10);

  view.edited = TODAY;
  month_build(&month, &habit, &view, TODAY, WEEK_FROM_MONDAY, 0, NULL);
  month_days(days, &month, 0);
  check_marker(&days[16], frame.left + 10, frame.top + 9, 4);
}

// 4, 5 and 6 weeks, with today, the largest, on every one of their days.
static void check_inside_edge(int week_start) {
  const int32_t firsts[] = {day_number(2027, 2, 1), day_number(2025, 2, 1), day_number(2026, 2, 1),
                            day_number(2026, 12, 1), day_number(2026, 11, 1), day_number(2026, 8, 1),
                            day_number(2027, 1, 1)};
  for (int m = 0; m < 7; m++) {
    for (int32_t today = firsts[m]; today < next_month_start(firsts[m]); today++) {
      Marker days[MONTH_DAYS_MAX];
      Month month = month_from(today, firsts[m], week_start);
      month_days(days, &month, 0);
      for (int i = 0; i < month.count; i++) {
        const Marker *day = &days[i];
        CHECK(day->shown);
        CHECK(in_shape(day->left, day->left + day->size, day->top, day->top + day->size,
                        EDGE_REACH));
        CHECK(day->top >= MONTH_DAYS_TOP && day->top + day->size <= MONTH_DAYS_BOTTOM);
        if (i > month.today) continue; // can't be edited
        month.edited = (int8_t)i;
        Marker frame = month_edit_frame(&month, 0);
        CHECK(in_shape(frame.left, frame.left + EDIT_FRAME_WIDTH, frame.top,
                        frame.top + EDIT_FRAME_HEIGHT, EDGE_REACH));
      }
    }
  }
  int half_name = s_metrics->month_name_width / 2, name = s_metrics->month_name_baseline;
  CHECK(in_shape(CENTER_X - half_name, CENTER_X + half_name, name - s_name_above, name + BELOW,
                  EDGE_REACH));
  CHECK(text_in_shape(s_widest, s_metrics->month_title_baseline, SCREEN_RADIUS));
  CHECK(text_in_shape(LETTERS_WIDTH, MONTH_LETTERS_BASELINE, SCREEN_RADIUS));
  // The month stands nearer to its days than to the name.
  int above_month = s_metrics->month_title_baseline - name;
  int below_month = MONTH_LETTERS_BASELINE - s_metrics->month_title_baseline;
  if (IS_RECT) {
    CHECK_INT(above_month, s_metrics == &METRICS_SMALLER ? 23 : s_metrics == &METRICS_REGULAR ? 22 : 20);
    CHECK_INT(below_month, s_metrics == &METRICS_SMALLER ? 20 : s_metrics == &METRICS_REGULAR ? 19 : 18);
  } else {
    CHECK_INT(above_month, s_metrics == &METRICS_SMALLER ? 26 : s_metrics == &METRICS_REGULAR ? 24 : 23);
    CHECK_INT(below_month, s_metrics == &METRICS_REGULAR ? 20 : 18);
  }
  // Only its comma, in the middle, reaches below the baseline.
  int baseline = s_metrics->month_summary_baseline;
  CHECK(in_shape(CENTER_X - s_widest / 2, CENTER_X + (s_widest + 1) / 2, baseline - s_above,
                  baseline, SCREEN_RADIUS));
}

static RowFrame week_row(int count, int selected, Header header, int today_column);

// The list at rest with `selected` of `count` habits, which all have a level on their last 7 days.
static RowFrame selected_row(int count, int selected, Header header) {
  return week_row(count, selected, header, ROW_TODAY);
}

// The same with today in another column of the strip.
static RowFrame week_row(int count, int selected, Header header, int today_column) {
  static Frame list;
  static Overview overview;
  Layout layout = layout_at_rest(count, selected, header, s_metrics);
  layout_frame(&list, &layout, &layout, PROGRESS_ONE, header, today_column);
  layout_specks(&list, &overview);
  return list.rows[selected];
}

// The last line starts below the frame around a day in a sixth week.
static void check_below_sixth_week(void) {
  Month month = month_on(day_number(2026, 11, 30), day_number(2026, 11, 1));
  month.edited = 29;
  int bottom = month_edit_frame(&month, 0).top + EDIT_FRAME_HEIGHT;
  CHECK_INT(s_metrics->month_summary_baseline - s_above - bottom, s_metrics == &METRICS_SMALLER ? 8 : 4);
}

static void check_opening_ends(void) {
  RowFrame row = selected_row(6, 0, HEADER_DOTS);
  Month month = month_on(TODAY, TODAY - 40);
  Marker days[MONTH_DAYS_MAX];
  month_days(days, &month, 0);

  OpeningFrame f;
  opening_frame(&f, &row, &month, 40, 0, s_metrics);
  CHECK_INT(f.top, row.top);
  CHECK_INT(f.bottom, row.bottom);
  CHECK_INT(f.name_x, row.name_x);
  CHECK_INT(f.name_baseline, row.name_baseline);
  for (int k = 0; k < WEEK_DAYS; k++) {
    const Marker *from = &row.markers[k];
    check_marker(&f.week[k], from->left, from->top, from->size);
  }
  for (int i = 0; i < MONTH_DAYS_MAX; i++) CHECK(!f.days[i].shown);
  CHECK(!f.title && !f.letters && !f.summary);

  opening_frame(&f, &row, &month, 40, PROGRESS_ONE, s_metrics);
  CHECK(f.top <= 0 && f.bottom >= SCREEN_HEIGHT && f.reach >= SCREEN_RADIUS);
  CHECK_INT(f.name_x, BY_SHAPE(110, 80)); // its width is 40
  const int baseline = s_metrics == &METRICS_SMALLER  ? BY_SHAPE(37, 25)
                       : s_metrics == &METRICS_LARGER ? BY_SHAPE(40, 30)
                                                      : BY_SHAPE(37, 27);
  CHECK_INT(f.name_baseline, baseline);
  for (int i = 0; i < month.count; i++) {
    int k = i - (month.today - 6);
    bool in_row = k >= 0 && k < WEEK_DAYS;
    check_marker(in_row ? &f.week[k] : &f.days[i], days[i].left, days[i].top, days[i].size);
    if (in_row) CHECK(!f.days[i].shown); // each day once
  }
  CHECK(f.title && f.letters && f.summary);
}

// Friday and Saturday have a place in January; the five days before them don't.
static void check_opening_in_new_month(void) {
  RowFrame row = selected_row(6, 0, HEADER_DOTS);
  int32_t today = day_number(2027, 1, 2);
  Month month = month_on(today, today - 40);
  OpeningFrame f;
  opening_frame(&f, &row, &month, 40, 511, s_metrics);
  for (int k = 0; k < 5; k++) check_marker(&f.week[k], row.markers[k].left, row.markers[k].top, 10);
  opening_frame(&f, &row, &month, 40, 512, s_metrics);
  for (int k = 0; k < 5; k++) CHECK(!f.week[k].shown);
  CHECK(f.week[5].shown);
  opening_frame(&f, &row, &month, 40, PROGRESS_ONE, s_metrics);
  check_marker(&f.week[6], BY_SHAPE(173, 145), BY_SHAPE(90, 76), 14);
}

// The selected first row of a habit with a level on every day since `start`, as the list shows it.
static RowFrame new_habit_row(int32_t today, int32_t start) {
  static Store store;
  static Overview overview;
  static Frame list;
  store.mask = 1;
  store.habits[0] = (Habit){.max_level = 1, .anchor = start, .start = start};
  for (int32_t day = start; day <= today; day++) habit_set_level(&store.habits[0], day, 1);
  overview_build(&overview, &store, today);
  Layout layout = layout_at_rest(1, 0, HEADER_DOTS, s_metrics);
  layout_frame(&list, &layout, &layout, PROGRESS_ONE, HEADER_DOTS, ROW_TODAY);
  layout_specks(&list, &overview);
  return list.rows[0];
}

// The days before the start are specks all the way, the others circles.
static void check_new_habit_opens(int32_t start) {
  RowFrame row = new_habit_row(TODAY, start);
  Month month = month_on(TODAY, start);
  Marker days[MONTH_DAYS_MAX];
  month_days(days, &month, 0);
  OpeningFrame f;
  for (int32_t progress = 0; progress <= PROGRESS_ONE; progress++) {
    opening_frame(&f, &row, &month, 40, progress, s_metrics);
    for (int k = 0; k < WEEK_DAYS; k++) {
      int32_t day = TODAY - 6 + k;
      CHECK(f.week[k].shown);
      CHECK_INT(f.week[k].size, day < start ? 4 : day == TODAY ? 14 : 10);
    }
  }
  for (int k = 0; k < WEEK_DAYS; k++) {
    const Marker *to = &days[month.today - 6 + k];
    check_marker(&f.week[k], to->left, to->top, to->size);
  }
}

static void check_opening_of_new_habit(void) {
  check_new_habit_opens(TODAY);
  check_new_habit_opens(TODAY - 3);
}

// Today is a circle in the list, where Select sets it, and a speck in the month.
static void check_opening_today_before_start(void) {
  RowFrame row = new_habit_row(TODAY, TODAY + 1);
  Month month = month_on(TODAY, TODAY + 1);
  const int32_t steps[] = {0, 512, PROGRESS_ONE};
  const int sizes[] = {14, 8, 4};
  for (int s = 0; s < 3; s++) {
    OpeningFrame f;
    opening_frame(&f, &row, &month, 40, steps[s], s_metrics);
    CHECK_INT(f.week[6].size, sizes[s]);
    for (int k = 0; k < WEEK_DAYS - 1; k++) CHECK_INT(f.week[k].size, 4);
  }
}

static bool in_color(const OpeningFrame *f, int left, int right, int top, int bottom) {
  return top >= f->top && bottom <= f->bottom && in_shape(left, right, top, bottom, f->reach);
}

static bool text_in_color(const OpeningFrame *f, int width, int baseline) {
  return in_color(f, CENTER_X - width / 2, CENTER_X + (width + 1) / 2, baseline - s_above,
                  baseline + BELOW);
}

static void check_opening_marker(const OpeningFrame *f, const Marker *marker) {
  if (!marker->shown) return;
  CHECK_INT(marker->size % 2, 0);
  CHECK(marker->size >= 4 && marker->size <= 14);
  CHECK(in_color(f, marker->left, marker->left + marker->size, marker->top,
                 marker->top + marker->size));
}

static void check_opening_frame(const OpeningFrame *f) {
  for (int k = 0; k < ROW_DAYS; k++) check_opening_marker(f, &f->week[k]);
  for (int i = 0; i < MONTH_DAYS_MAX; i++) check_opening_marker(f, &f->days[i]);
  CHECK(in_color(f, f->name_x, f->name_x + f->name_width,
                 f->name_baseline - s_name_above, f->name_baseline + BELOW));
  int name_bottom = f->name_baseline + BELOW;
  if (f->title) CHECK(name_bottom <= s_metrics->month_title_baseline - s_above);
  if (f->letters) CHECK(name_bottom <= MONTH_LETTERS_BASELINE - s_above);
  if (f->title) CHECK(text_in_color(f, s_widest, s_metrics->month_title_baseline));
  if (f->letters) CHECK(text_in_color(f, LETTERS_WIDTH, MONTH_LETTERS_BASELINE));
  if (f->summary) CHECK(text_in_color(f, s_widest, s_metrics->month_summary_baseline));
}

static uint32_t hash_marker(uint32_t hash, const Marker *m) {
  hash = hash_number(hash, m->shown);
  if (!m->shown) return hash;
  const int numbers[] = {m->left, m->top, m->size};
  for (int i = 0; i < 3; i++) hash = hash_number(hash, numbers[i]);
  return hash;
}

static uint32_t hash_opening(uint32_t hash, const OpeningFrame *f) {
  const int numbers[] = {f->top, f->bottom, f->reach, f->name_x, f->name_baseline,
                         f->title, f->letters, f->summary};
  for (int i = 0; i < 8; i++) hash = hash_number(hash, numbers[i]);
  for (int k = 0; k < WEEK_DAYS; k++) hash = hash_marker(hash, &f->week[k]);
  for (int k = WEEK_DAYS; k < ROW_DAYS; k++) CHECK(!f->week[k].shown);
  for (int i = 0; i < MONTH_DAYS_MAX; i++) hash = hash_marker(hash, &f->days[i]);
  return hash;
}

// From "Last 7 days". At the smaller size, below the dots, every frame on the round screen is as the build
// before "This week" (0a27336) gave it. The rectangle's hashes were recorded from the code that added its
// numbers: they catch later changes, not wrong numbers.
static void check_every_opening(int week_start, Header header, const uint32_t *expected) {
  uint32_t hash = HASH_START;
  const int32_t todays[] = {TODAY, day_number(2027, 1, 2), day_number(2026, 11, 30),
                            day_number(2026, 8, 31), day_number(2027, 2, 28)};
  for (int t = 0; t < 5; t++) {
    Month month = month_from(todays[t], todays[t] - 20, week_start);
    for (int count = 1; count <= SLOTS; count++) {
      for (int selected = 0; selected < count; selected++) {
        RowFrame row = selected_row(count, selected, header);
        for (int32_t progress = 0; progress <= PROGRESS_ONE; progress++) {
          OpeningFrame f;
          opening_frame(&f, &row, &month, s_metrics->month_name_width, progress, s_metrics);
          check_opening_frame(&f);
          hash = hash_opening(hash, &f);
        }
      }
    }
  }
  if (expected) CHECK_INT(hash, *expected);
}

// A wide name keeps its row's room until the colour holds all of it, and then it is whole to the end.
// Below the dots that is from the start, on the round screen: the rectangle is wider at the month's name than
// a row's room is.
static void check_opening_name(void) {
  const int full = s_metrics->month_name_width;
  Month month = month_on(TODAY, TODAY - 20);
  for (int header = 0; header < HEADER_VALUES; header++) {
    for (int count = 1; count <= SLOTS; count++) {
      RowFrame row = selected_row(count, 0, (Header)header);
      int width = 0;
      for (int32_t progress = 0; progress <= PROGRESS_ONE; progress++) {
        OpeningFrame f;
        opening_frame(&f, &row, &month, full, progress, s_metrics);
        CHECK(f.name_width == full || f.name_width == row.name_right - row.name_x);
        CHECK(f.name_width >= width);
        width = f.name_width;
        if ((!IS_RECT && header == HEADER_DOTS) || progress == PROGRESS_ONE) CHECK_INT(width, full);
        opening_frame(&f, &row, &month, 40, progress, s_metrics);
        CHECK_INT(f.name_width, 40);
      }
    }
  }
  OpeningFrame f;
  RowFrame row = selected_row(SLOTS, 0, HEADER_NONE);
  opening_frame(&f, &row, &month, full, 0, s_metrics);
  CHECK_INT(f.name_width, IS_RECT ? 170 : s_metrics == &METRICS_SMALLER ? 98 : full);
}

static void check_week_days(const OpeningFrame *f, const RowFrame *row, const Month *month,
                            const Marker *days, int32_t progress);

// From "This week", on every day of a week in the middle of a month and of one over its end.
static void check_every_week_opening(int week_start) {
  const int32_t firsts[] = {day_number(2026, 12, 14), day_number(2026, 12, 28),
                            day_number(2027, 2, 27)};
  for (int t = 0; t < 3 * WEEK_DAYS; t++) {
    int32_t today = firsts[t / WEEK_DAYS] + t % WEEK_DAYS;
    Month month = month_from(today, today - 20, week_start);
    Marker days[MONTH_DAYS_MAX];
    month_days(days, &month, 0);
    for (int count = 1; count <= SLOTS; count++) {
      for (int selected = 0; selected < count; selected++) {
        RowFrame row = week_row(count, selected, HEADER_DOTS, week_place(today, week_start));
        for (int32_t progress = 0; progress <= PROGRESS_ONE; progress++) {
          OpeningFrame f;
          opening_frame(&f, &row, &month, s_metrics->month_name_width, progress, s_metrics);
          check_opening_frame(&f);
          check_week_days(&f, &row, &month, days, progress);
        }
      }
    }
  }
}

// The row's days with a place in the month move only up or down to it: both have the same columns.
// The others stay where they are and go halfway. The month's other days grow in: each day is there once.
static void check_week_days(const OpeningFrame *f, const RowFrame *row, const Month *month,
                            const Marker *days, int32_t progress) {
  bool in_row[MONTH_DAYS_MAX] = {false};
  for (int k = 0; k < ROW_DAYS; k++) {
    const Marker *from = &row->markers[k], *day = &f->week[k];
    int i = month->today + k - ROW_TODAY;
    bool in_month = i >= 0 && i < month->count;
    CHECK_INT(day->shown, from->shown && (in_month || progress < 512));
    if (!day->shown) continue;
    if (!in_month) {
      check_marker(day, from->left, from->top, from->size);
      continue;
    }
    in_row[i] = true;
    CHECK_INT(day->left, from->left);
    CHECK_INT(day->size, from->size);
    if (progress == PROGRESS_ONE) check_marker(day, days[i].left, days[i].top, days[i].size);
  }
  for (int i = 0; i < month->count; i++) {
    if (in_row[i]) CHECK(!f->days[i].shown);
    if (!in_row[i] && progress == PROGRESS_ONE) {
      check_marker(&f->days[i], days[i].left, days[i].top, days[i].size);
    }
  }
}

// A week over the end of the year, from Monday 28 December to Sunday 3 January. On Thursday the
// three days of January have no place in the month, and on Friday the four of December.
static void check_week_over_new_year(void) {
  const struct { int32_t today; int from, to; } cases[] = {{day_number(2026, 12, 31), 7, 9},
                                                           {day_number(2027, 1, 1), 2, 5}};
  for (int c = 0; c < 2; c++) {
    Month month = month_on(cases[c].today, cases[c].today - 40);
    RowFrame row = week_row(6, 0, HEADER_DOTS, week_place(cases[c].today, WEEK_FROM_MONDAY));
    OpeningFrame before, after;
    opening_frame(&before, &row, &month, 40, 511, s_metrics);
    opening_frame(&after, &row, &month, 40, 512, s_metrics);
    int stayed = 0, went = 0;
    for (int k = 0; k < ROW_DAYS; k++) {
      if (before.week[k].shown && before.week[k].top == row.markers[k].top) {
        CHECK(k >= cases[c].from && k <= cases[c].to);
        stayed++;
      }
      went += before.week[k].shown && !after.week[k].shown;
    }
    CHECK_INT(stayed, cases[c].to - cases[c].from + 1);
    CHECK_INT(went, stayed);
  }
}

static void check_first_day(const OpeningFrame *f, const RowFrame *row, const Marker *days,
                            int count, int32_t progress, Header header);

// Only today has a place in the month. The six days before it stay and go halfway, and the days
// after it are specks at their places from 60 % on.
static void check_opening_on_the_first(void) {
  int32_t today = day_number(2026, 1, 1);
  for (; today < day_number(2028, 1, 1); today = next_month_start(today)) {
    Month month = month_on(today, today - 20);
    CHECK_INT(month.today, 0);
    Marker days[MONTH_DAYS_MAX];
    month_days(days, &month, 0);
    for (int count = 1; count <= SLOTS; count++) {
      for (int selected = 0; selected < count; selected++) {
        for (int header = 0; header < HEADER_VALUES; header++) {
          RowFrame row = selected_row(count, selected, (Header)header);
          for (int32_t progress = 0; progress <= PROGRESS_ONE; progress++) {
            OpeningFrame f;
            opening_frame(&f, &row, &month, s_metrics->month_name_width, progress, s_metrics);
            check_opening_frame(&f);
            check_first_day(&f, &row, days, month.count, progress, (Header)header);
          }
        }
      }
    }
  }
}

// A habit added on the 1st: the six days before it are specks that stay and go halfway.
static void check_new_habit_on_the_first(void) {
  int32_t today = day_number(2027, 1, 1);
  RowFrame row = new_habit_row(today, today);
  Month month = month_on(today, today);
  Marker days[MONTH_DAYS_MAX];
  month_days(days, &month, 0);
  for (int k = 0; k < WEEK_DAYS - 1; k++) CHECK_INT(row.markers[k].size, 4);
  for (int32_t progress = 0; progress <= PROGRESS_ONE; progress++) {
    OpeningFrame f;
    opening_frame(&f, &row, &month, s_metrics->month_name_width, progress, s_metrics);
    check_opening_frame(&f);
    check_first_day(&f, &row, days, month.count, progress, HEADER_DOTS);
  }
}

static void check_first_day(const OpeningFrame *f, const RowFrame *row, const Marker *days,
                            int count, int32_t progress, Header header) {
  for (int k = 0; k < WEEK_DAYS - 1; k++) {
    const Marker *from = &row->markers[k];
    CHECK_INT(f->week[k].shown, progress < 512);
    if (progress < 512) check_marker(&f->week[k], from->left, from->top, from->size);
  }
  CHECK(f->week[6].shown);
  if (progress == PROGRESS_ONE) {
    check_marker(&f->week[6], days[0].left, days[0].top, days[0].size);
  }
  CHECK(!f->days[0].shown); // it is in the row
  for (int i = 1; i < MONTH_DAYS_MAX; i++) {
    bool speck = i < count && progress > PROGRESS_ONE * 3 / 5;
    // A sixth week can wait for the colour, on the round screen for less than a frame below the dots. By 75%
    // of the way every day shows.
    int waits_until = IS_RECT ? PROGRESS_ONE * 3 / 4 : header == HEADER_NONE ? 700 : 620;
    if (speck && progress <= waits_until && days[i].top + 4 > f->bottom) speck = false;
    CHECK_INT(f->days[i].shown, speck);
    if (speck) check_marker(&f->days[i], days[i].left, days[i].top, 4);
  }
}

static void check_months_slide(void) {
  // Halfway from November to October, and back.
  CHECK_INT(month_offset(512, true, false), 73);
  CHECK_INT(month_offset(512, true, true), -72);
  CHECK_INT(month_offset(512, false, false), -73);
  CHECK_INT(month_offset(512, false, true), 72);
  CHECK_INT(month_offset(0, true, false), 0);
  CHECK_INT(month_offset(PROGRESS_ONE, true, true), 0);
  // Whoever leaves is out of sight in the end.
  CHECK(month_offset(PROGRESS_ONE, true, false) >= MONTH_DAYS_BOTTOM - MONTH_DAYS_TOP);
}

static void check_other_size(void) {
  for (int w = 0; w < 3; w++) check_inside_edge(WEEK_STARTS[w]);
  check_opening_ends();
  for (int w = 0; w < 3; w++) {
    for (int h = 0; h < HEADER_VALUES; h++) check_every_opening(WEEK_STARTS[w], (Header)h, NULL);
    check_every_week_opening(WEEK_STARTS[w]);
  }
  check_opening_name();
  check_opening_on_the_first();
  check_new_habit_on_the_first();
  check_below_sixth_week();
}

// Only the name differs from the regular size.
static void check_larger_month(void) {
  CHECK_INT(METRICS_LARGER.month_name_baseline, BY_SHAPE(40, 30));
  CHECK_INT(METRICS_LARGER.month_name_width, BY_SHAPE(120, 184));
  CHECK_INT(METRICS_LARGER.line_size, 24);
  CHECK_INT(METRICS_LARGER.line_above, 14);
  CHECK_INT(METRICS_LARGER.month_summary_baseline, METRICS_REGULAR.month_summary_baseline);
  CHECK_INT(METRICS_LARGER.month_text_half_width, METRICS_REGULAR.month_text_half_width);
  CHECK_INT(METRICS_LARGER.widest_line, METRICS_REGULAR.widest_line);
}

// December 2026 and November, from Monday.
static void check_day_at_rect(void) {
  Month month = month_on(TODAY, TODAY - 6);
  CHECK_INT(month_day_at(&month, 74, 123), 15);
  // Between two days the nearest wins.
  CHECK_INT(month_day_at(&month, 87, 123), 15);
  CHECK_INT(month_day_at(&month, 88, 123), 16);
  CHECK_INT(month_day_at(&month, 74, 113), 8);
  CHECK_INT(month_day_at(&month, 74, 114), 15);
  // On another month's place, the nearest of this one.
  CHECK_INT(month_day_at(&month, 22, 83), 6);
  CHECK_INT(month_day_at(&month, 178, 163), 26);
  // The edges of the days, and of the screen's margins.
  CHECK_INT(month_day_at(&month, 100, 71), NO_DAY);
  CHECK_INT(month_day_at(&month, 100, 72), 2);
  CHECK_INT(month_day_at(&month, 100, 197), 30);
  CHECK_INT(month_day_at(&month, 100, 198), NO_DAY);
  CHECK_INT(month_day_at(&month, 3, 103), NO_DAY);
  CHECK_INT(month_day_at(&month, 4, 103), 6);
  CHECK_INT(month_day_at(&month, 195, 103), 12);
  CHECK_INT(month_day_at(&month, 196, 103), NO_DAY);
  CHECK_INT(month_day_at(&month, -1, -1), NO_DAY);

  Habit habit = {.max_level = 1, .anchor = TODAY, .start = TODAY};
  MonthView view = {.first = day_number(2026, 11, 1), .edited = NO_DAY};
  month_build(&month, &habit, &view, TODAY, WEEK_FROM_MONDAY, 0, NULL);
  CHECK_INT(month_day_at(&month, 22, 83), 1);
  CHECK_INT(month_day_at(&month, 178, 183), 28);
}

static void check_day_at(void) {
  Month month = month_on(TODAY, TODAY - 6);
  CHECK_INT(month_day_at(&month, 104, 139), 15);
  // Between two days the nearest wins.
  CHECK_INT(month_day_at(&month, 117, 139), 15);
  CHECK_INT(month_day_at(&month, 118, 139), 16);
  CHECK_INT(month_day_at(&month, 67, 118), 6); // as far from the 8th
  CHECK_INT(month_day_at(&month, 104, 128), 8);
  CHECK_INT(month_day_at(&month, 104, 129), 15);
  // On another month's place, the nearest of this one.
  CHECK_INT(month_day_at(&month, 54, 97), 6);
  CHECK_INT(month_day_at(&month, 205, 181), 26);
  // The edges of the days, and of the circle.
  CHECK_INT(month_day_at(&month, 130, 84), NO_DAY);
  CHECK_INT(month_day_at(&month, 130, 85), 2);
  CHECK_INT(month_day_at(&month, 130, 216), 30);
  CHECK_INT(month_day_at(&month, 130, 217), NO_DAY);
  CHECK_INT(month_day_at(&month, 10, 97), NO_DAY);
  CHECK_INT(month_day_at(&month, 11, 97), 6);
  CHECK_INT(month_day_at(&month, -1, -1), NO_DAY);

  Habit habit = {.max_level = 1, .anchor = TODAY, .start = TODAY};
  MonthView view = {.first = day_number(2026, 11, 1), .edited = NO_DAY};
  month_build(&month, &habit, &view, TODAY, WEEK_FROM_MONDAY, 0, NULL);
  CHECK_INT(month_day_at(&month, 54, 97), 1);
  CHECK_INT(month_day_at(&month, 205, 202), 28);
}

// In the middle of every day's mark is that day.
static void check_day_at_its_place(int week_start) {
  Marker days[MONTH_DAYS_MAX];
  for (int32_t today = TODAY; today < TODAY + 800; today = next_month_start(today)) {
    Month month = month_from(today, today, week_start);
    month_days(days, &month, 0);
    for (int i = 0; i < month.count; i++) {
      int half = days[i].size / 2;
      CHECK_INT(month_day_at(&month, days[i].left + half, days[i].top + half), i);
    }
  }
}

int main(void) {
  static const uint32_t OPENINGS[] = {BY_SHAPE(2808867821, 2164671751), BY_SHAPE(2071756341, 2801432628),
                                      BY_SHAPE(318911278, 2902930458)};
  CHECK(METRICS_SMALLER.widest_line >= SCREEN_WIDTH); // no line gets the small font
  check_week_over_new_year();
  check_places();
  check_place_of_today();
  check_days_after_today();
  check_edit_frame();
  if (IS_RECT) check_day_at_rect(); else check_day_at();
  for (int w = 0; w < 3; w++) check_day_at_its_place(WEEK_STARTS[w]);
  check_edited_before_start();
  for (int w = 0; w < 3; w++) check_inside_edge(WEEK_STARTS[w]);
  check_opening_ends();
  check_opening_in_new_month();
  check_opening_of_new_habit();
  check_opening_today_before_start();
  for (int w = 0; w < 3; w++) {
    check_every_opening(WEEK_STARTS[w], HEADER_DOTS, &OPENINGS[w]);
    check_every_opening(WEEK_STARTS[w], HEADER_NONE, NULL);
    check_every_week_opening(WEEK_STARTS[w]);
  }
  check_opening_name();
  check_opening_on_the_first();
  check_new_habit_on_the_first();
  check_below_sixth_week();
  check_months_slide();

  use_size(&METRICS_REGULAR, 14);
  check_other_size();
  use_size(&METRICS_LARGER, 18);
  check_other_size();
  check_larger_month();
  return checks_done("month_layout, " SHAPE_NAME);
}
