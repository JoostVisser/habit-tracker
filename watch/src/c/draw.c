#include "draw.h"

#define OUTLINE 2
#define MARKER_RING 2
#define MARKER_SIZE_MAX 14
#define HEADER_LETTER_SPACING 1
#define TITLE "Habity"
#define TITLE_SIZE sizeof(TITLE)

// The Pebble font engine puts the baseline `size` px below a text box's top.
typedef struct {
  GFont font;
  int16_t size;
} Font;

// What a shape is cut to: clip_to_edge or clip_to_screen.
typedef bool (*Clip)(int y, int *left, int *right);

typedef struct {
  uint8_t color;
  int16_t name_width;
  int16_t month_name_width; // in the month view, where it is cut to fit
  int16_t streak_width;
  char streak[STREAK_TEXT_SIZE];
} RowStyle;

static const uint8_t HUES[PALETTE_COUNT] = {
    GColorSunsetOrangeARGB8, GColorOrangeARGB8,     GColorIcterineARGB8,
    GColorScreaminGreenARGB8, GColorTiffanyBlueARGB8, GColorPictonBlueARGB8,
    GColorLavenderIndigoARGB8, GColorBrilliantRoseARGB8};

static Font s_name;  // names
static Font s_line;  // streaks, messages and the month's other texts
static Font s_small; // the day letters, and a line too wide for its own
static Font s_title;

// The title. The design spaces its letters 1 px wider, which the text API can't do, so they are placed
// one by one.
typedef struct {
  Font font;
  char text[TITLE_SIZE];
  uint8_t advances[TITLE_SIZE];
  int16_t width;
} SpacedText;

static const Metrics *s_metrics;
static const Overview *s_overview;
static RowStyle s_styles[SLOTS];
static SpacedText s_title_line;

// Half widths of the outline's inner side, by pixel row.
static uint8_t s_inner[SCREEN_HEIGHT];
// Empty pixels on the left of each row of a disc, by diameter.
static uint8_t s_disc_inset[MARKER_SIZE_MAX + 1][MARKER_SIZE_MAX];

static void fill_disc_insets(void);
static SpacedText space_text(const char *text, Font font);
static uint8_t hue_argb(const char *hue);
static int text_width(const char *text, GFont font);

static void draw_row_shapes(GBitmap *fb, const RowFrame *row, int index);
static void draw_row_text(GContext *ctx, const RowFrame *row, int index);
static void draw_marker(GBitmap *fb, const Marker *marker, int level, int max_level, uint8_t ink,
                        Clip clip);
static void clear_above_rows(GContext *ctx, const Frame *frame);
static void draw_header_dots(GBitmap *fb, const Frame *frame);
static void draw_header_line(GBitmap *fb, const HeaderLine *line);
static void draw_triangles(GBitmap *fb, const Frame *frame);
static void draw_triangle(GBitmap *fb, bool up, uint8_t color);
static void draw_header(GContext *ctx, const Frame *frame);
static void draw_hint(GContext *ctx, const Frame *frame);
static void draw_spaced(GContext *ctx, const SpacedText *line, int baseline, uint8_t argb);
static void draw_notice(GContext *ctx, const Frame *frame, const char *notice);
static void fill_shape(GBitmap *fb, int top, int bottom, int reach, uint8_t color);
static void draw_month_days(GBitmap *fb, const Month *month, const Marker days[MONTH_DAYS_MAX],
                            int max_level);
static void draw_edit_frame(GBitmap *fb, const Marker *frame);
static void draw_month_name(GContext *ctx, int row, int x, int width, int baseline);
static void draw_month_letters(GContext *ctx, const Month *month);
static void draw_month_line(GContext *ctx, const char *text, int baseline);
static void draw_centered(GContext *ctx, const char *text, int baseline, uint8_t argb);
static void draw_line(GContext *ctx, const char *text, GFont font, GRect box,
                      GTextAlignment alignment, uint8_t argb);
static void fill_edge_span(GBitmap *fb, int y, int left, int right, uint8_t argb);
static void fill_clipped_span(GBitmap *fb, int y, int left, int right, Clip clip, uint8_t argb);
static void fill_span(GBitmap *fb, int y, int left, int right, uint8_t argb);

void draw_init(void) {
  s_title = (Font){fonts_load_custom_font(resource_get_handle(RESOURCE_ID_FONT_PIXEL_32)), 32};
  for (int y = 0; y < SCREEN_HEIGHT; y++) {
    s_inner[y] = (uint8_t)half_width(y, EDGE_REACH - OUTLINE);
  }
  fill_disc_insets();
  s_title_line = space_text(TITLE, s_title);
}

void draw_set_metrics(const Metrics *metrics) {
  s_metrics = metrics;
  s_name = (Font){gothic_bold(metrics->name_size), metrics->name_size};
  s_line = (Font){gothic_bold(metrics->line_size), metrics->line_size};
  s_small = (Font){gothic_bold(metrics->small_size), metrics->small_size};
}

void draw_deinit(void) {
  fonts_unload_custom_font(s_title.font);
}

GFont gothic_bold(int size) {
  if (size == 28) return fonts_get_system_font(FONT_KEY_GOTHIC_28_BOLD);
  if (size == 24) return fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD);
  if (size == 18) return fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD);
  if (size != 14) APP_LOG(APP_LOG_LEVEL_ERROR, "HZ1 error font size=%d", size);
  return fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD);
}

static void fill_disc_insets(void) {
  for (int size = 1; size <= MARKER_SIZE_MAX; size++) {
    for (int y = 0; y < size; y++) {
      int dy = 2 * y + 1 - size;
      int inset = 0;
      // The first pixel whose centre lies inside the disc.
      while ((2 * inset + 1 - size) * (2 * inset + 1 - size) + dy * dy > size * size) inset++;
      s_disc_inset[size][y] = (uint8_t)inset;
    }
  }
}

void draw_set_overview(const Overview *overview) {
  s_overview = overview;
  for (int i = 0; i < overview->count; i++) {
    RowStyle *style = &s_styles[i];
    style->color = hue_argb(overview->habits[i].color);
    int name_width = text_width(overview->habits[i].name, s_name.font);
    int widest = s_metrics->month_name_width;
    style->name_width = (int16_t)name_width;
    style->month_name_width = (int16_t)(name_width < widest ? name_width : widest);
    format_streak(overview->habits[i].streak, style->streak);
    style->streak_width = (int16_t)text_width(style->streak, s_line.font);
  }
}

static SpacedText space_text(const char *text, Font font) {
  SpacedText line = {.font = font};
  strcpy(line.text, text);
  for (int i = 0; text[i]; i++) {
    int advance = text_width((char[]){text[i], '\0'}, font.font);
    line.advances[i] = (uint8_t)(advance + HEADER_LETTER_SPACING);
    line.width += line.advances[i];
  }
  return line;
}

static uint8_t hue_argb(const char *hue) {
  uint8_t index = color_index(hue);
  return index == COLOR_UNKNOWN ? GColorLightGrayARGB8 : HUES[index];
}

// On one line, however long: in a narrower box a wide name would wrap and measure less.
static int text_width(const char *text, GFont font) {
  return graphics_text_layout_get_content_size(text, font, GRect(0, 0, 4 * SCREEN_WIDTH, 40),
                                               GTextOverflowModeFill, GTextAlignmentLeft).w;
}

void draw_frame(GContext *ctx, const Frame *frame, const char *notice) {
  GBitmap *fb = graphics_capture_frame_buffer(ctx);
  if (!fb) return;
  for (int i = 0; i < frame->count; i++) {
    if (frame->rows[i].shown) draw_row_shapes(fb, &frame->rows[i], i);
  }
  graphics_release_frame_buffer(ctx, fb);

  for (int i = 0; i < frame->count; i++) {
    if (frame->rows[i].shown) draw_row_text(ctx, &frame->rows[i], i);
  }
  clear_above_rows(ctx, frame);
  fb = graphics_capture_frame_buffer(ctx);
  if (!fb) return;
  draw_header_dots(fb, frame);
  if (frame->header_line.shown) draw_header_line(fb, &frame->header_line);
  draw_triangles(fb, frame);
  graphics_release_frame_buffer(ctx, fb);
  draw_header(ctx, frame);
  if (notice) draw_notice(ctx, frame, notice);
}

static void draw_row_shapes(GBitmap *fb, const RowFrame *row, int index) {
  const OverviewHabit *habit = &s_overview->habits[index];
  uint8_t color = s_styles[index].color;
  int first = row->top < 0 ? 0 : row->top;
  int last = row->bottom > SCREEN_HEIGHT ? SCREEN_HEIGHT : row->bottom;
  for (int y = first; y < last; y++) {
    bool whole = row->filled || y < row->top + OUTLINE || y >= row->bottom - OUTLINE;
    if (whole) {
      fill_edge_span(fb, y, 0, SCREEN_WIDTH, color);
    } else {
      fill_edge_span(fb, y, 0, CENTER_X - s_inner[y], color);
      fill_edge_span(fb, y, CENTER_X + s_inner[y], SCREEN_WIDTH, color);
    }
  }

  uint8_t ink = row->filled ? GColorBlackARGB8 : color;
  for (int k = 0; k < ROW_DAYS; k++) {
    if (row->markers[k].shown) {
      draw_marker(fb, &row->markers[k], overview_level(habit, k), habit->max_level, ink,
                  clip_to_edge);
    }
  }
  if (row->bar) {
    const Marker *today = &row->markers[ROW_TODAY];
    int left = today->left + today->size / 2 - BAR_WIDTH / 2;
    for (int y = row->bar_y; y < row->bar_y + BAR_HEIGHT; y++) {
      fill_edge_span(fb, y, left, left + BAR_WIDTH, GColorBlackARGB8);
    }
  }
}

// A ring; its inside is filled for a full day, and the left half of it for a half one. A day without
// a level is solid.
static void draw_marker(GBitmap *fb, const Marker *marker, int level, int max_level, uint8_t ink,
                        Clip clip) {
  int size = marker->size;
  int left = marker->left;
  int hole_size = size - 2 * MARKER_RING;
  bool full = level < 0 || level >= max_level;
  bool half = level > 0 && !full;
  for (int row = 0; row < size; row++) {
    int y = marker->top + row;
    int inset = s_disc_inset[size][row];
    int hole_row = row - MARKER_RING;
    if (full || hole_row < 0 || hole_row >= hole_size) {
      fill_clipped_span(fb, y, left + inset, left + size - inset, clip, ink);
      continue;
    }
    int hole_inset = MARKER_RING + s_disc_inset[hole_size][hole_row];
    int hole_left = half ? MARKER_RING + hole_size / 2 : hole_inset;
    fill_clipped_span(fb, y, left + inset, left + hole_left, clip, ink);
    fill_clipped_span(fb, y, left + size - hole_inset, left + size - inset, clip, ink);
  }
}

// Under dots that stay, a row that scrolls off slides behind a straight edge, its text too.
static void clear_above_rows(GContext *ctx, const Frame *frame) {
  if (frame->rows_from == 0) return;
  graphics_context_set_fill_color(ctx, GColorBlack);
  graphics_fill_rect(ctx, GRect(0, 0, SCREEN_WIDTH, frame->rows_from), 0, GCornerNone);
}

// Today's level of every habit.
static void draw_header_dots(GBitmap *fb, const Frame *frame) {
  for (int i = 0; i < frame->count; i++) {
    const OverviewHabit *habit = &s_overview->habits[i];
    if (!frame->header_dots[i].shown) continue;
    draw_marker(fb, &frame->header_dots[i], habit->level, habit->max_level, s_styles[i].color,
                clip_to_screen);
  }
}

static void draw_header_line(GBitmap *fb, const HeaderLine *line) {
  uint8_t color = s_styles[line->row].color;
  for (int y = line->top; y < line->top + HEADER_LINE_HEIGHT; y++) {
    fill_edge_span(fb, y, line->left, line->left + line->width, color);
  }
}

// They point at rows that are scrolled off, in the colour of the nearest one.
static void draw_triangles(GBitmap *fb, const Frame *frame) {
  if (frame->hidden_above != NO_ROW) draw_triangle(fb, true, s_styles[frame->hidden_above].color);
  if (frame->hidden_below != NO_ROW) draw_triangle(fb, false, s_styles[frame->hidden_below].color);
}

static void draw_triangle(GBitmap *fb, bool up, uint8_t color) {
  for (int row = 0; row < TRIANGLE_HEIGHT; row++) {
    int y = up ? TRIANGLE_UP_Y + row : TRIANGLE_DOWN_Y - row;
    int half = (row + 1) * TRIANGLE_WIDTH / 2 / TRIANGLE_HEIGHT;
    fill_span(fb, y, CENTER_X - half, CENTER_X + half, color);
  }
}

static void draw_row_text(GContext *ctx, const RowFrame *row, int index) {
  const RowStyle *style = &s_styles[index];
  int name_right = row->name_right;
  if (row->filled && style->streak_width > 0 &&
      layout_shows_streak(row, style->name_width, style->streak_width, s_metrics)) {
    int streak_left = row->name_right - style->streak_width;
    name_right = streak_left - NAME_TO_STREAK;
    if (row->streak && streak_left > row->name_x) {
      draw_line(ctx, style->streak, s_line.font,
                GRect(streak_left, row->name_baseline - s_line.size, style->streak_width + 2,
                      s_line.size + 6),
                GTextAlignmentLeft, GColorBlackARGB8);
    }
  }
  if (name_right > row->name_x) {
    draw_line(ctx, s_overview->habits[index].name, s_name.font,
              GRect(row->name_x, row->name_baseline - s_name.size, name_right - row->name_x,
                    s_name.size + 6),
              GTextAlignmentLeft, row->filled ? GColorBlackARGB8 : GColorWhiteARGB8);
  }
  for (int k = 0; k < ROW_DAYS; k++) {
    const Marker *marker = &row->markers[k];
    if (!marker->letter) continue;
    draw_line(ctx, s_overview->letters[k], s_small.font,
              GRect(marker->left + marker->size / 2 - 10, row->letters_baseline - s_small.size, 20,
                    s_small.size + 6),
              GTextAlignmentCenter, GColorBlackARGB8);
  }
}

static void draw_header(GContext *ctx, const Frame *frame) {
  if (frame->title) draw_spaced(ctx, &s_title_line, frame->title_baseline, GColorWhiteARGB8);
  if (frame->count == 0) draw_hint(ctx, frame);
}

// What to do on a screen without habits. One with only habits that can't be read may not look new. Both
// lines fit in their own font at every size (check_empty_list in test/layout_host.c).
static void draw_hint(GContext *ctx, const Frame *frame) {
  static const char *const ADD[HINT_LINES] = {"Add habits in the", "Pebble app on your phone"};
  static const char *const RESTORE[HINT_LINES] = {"Habits can't be read", "Restore a backup"};
  const char *const *lines = s_overview->unreadable ? RESTORE : ADD;
  for (int i = 0; i < HINT_LINES; i++) {
    draw_line(ctx, lines[i], s_line.font,
              GRect(0, frame->hint_baselines[i] - s_line.size, SCREEN_WIDTH, s_line.size + 6),
              GTextAlignmentCenter, GColorLightGrayARGB8);
  }
}

static void draw_spaced(GContext *ctx, const SpacedText *line, int baseline, uint8_t argb) {
  int y = baseline - line->font.size;
  int x = CENTER_X - line->width / 2;
  for (int i = 0; line->text[i]; i++) {
    char glyph[] = {line->text[i], '\0'};
    draw_line(ctx, glyph, line->font.font, GRect(x, y, line->advances[i] + 4, line->font.size + 4),
              GTextAlignmentLeft, argb);
    x += line->advances[i];
  }
}

// In place of the list's last row, which it covers whole, wherever that starts. The selected row
// stays clear of it, unless it stands that low (see layout_notice_top).
static void draw_notice(GContext *ctx, const Frame *frame, const char *notice) {
  int top = layout_notice_top(frame);
  graphics_context_set_fill_color(ctx, GColorBlack);
  graphics_fill_rect(ctx, GRect(0, top, SCREEN_WIDTH, NOTICE_BOTTOM - top), 0, GCornerNone);
  draw_centered(ctx, notice, NOTICE_BASELINE, GColorWhiteARGB8);
}

void draw_month(GContext *ctx, int row, const Month *from, const Month *to, bool earlier,
                int32_t progress, const char *notice) {
  static Marker days[MONTH_DAYS_MAX];
  int max_level = s_overview->habits[row].max_level;
  uint8_t color = s_styles[row].color;
  bool sliding = progress < PROGRESS_ONE;
  GBitmap *fb = graphics_capture_frame_buffer(ctx);
  if (!fb) return;
  fill_shape(fb, 0, SCREEN_HEIGHT, SCREEN_WIDTH, color);
  int offset = sliding ? month_offset(progress, earlier, true) : 0;
  month_days(days, to, offset);
  draw_month_days(fb, to, days, max_level);
  Marker edited = month_edit_frame(to, offset);
  if (edited.shown) draw_edit_frame(fb, &edited);
  if (sliding) {
    month_days(days, from, month_offset(progress, earlier, false));
    draw_month_days(fb, from, days, max_level);
    fill_shape(fb, 0, MONTH_DAYS_TOP, SCREEN_WIDTH, color);
    fill_shape(fb, MONTH_DAYS_BOTTOM, SCREEN_HEIGHT, SCREEN_WIDTH, color);
  }
  if (to->earlier) draw_triangle(fb, true, GColorBlackARGB8);
  if (to->later) draw_triangle(fb, false, GColorBlackARGB8);
  graphics_release_frame_buffer(ctx, fb);

  const Month *named = progress * 2 < PROGRESS_ONE ? from : to;
  int name_width = s_styles[row].month_name_width;
  draw_month_name(ctx, row, CENTER_X - name_width / 2, name_width, s_metrics->month_name_baseline);
  draw_month_line(ctx, named->title, s_metrics->month_title_baseline);
  draw_month_letters(ctx, to);
  draw_month_line(ctx, notice ? notice : named->summary, s_metrics->month_summary_baseline);
}

void draw_opening(GContext *ctx, const Frame *list, int row, const Month *month, int32_t progress,
                  const char *notice) {
  static OpeningFrame frame;
  const OverviewHabit *habit = &s_overview->habits[row];
  draw_frame(ctx, list, NULL);
  opening_frame(&frame, &list->rows[row], month, s_styles[row].month_name_width, progress,
                s_metrics);
  GBitmap *fb = graphics_capture_frame_buffer(ctx);
  if (!fb) return;
  fill_shape(fb, frame.top, frame.bottom, frame.reach, s_styles[row].color);
  draw_month_days(fb, month, frame.days, habit->max_level);
  for (int k = 0; k < ROW_DAYS; k++) {
    if (!frame.week[k].shown) continue;
    draw_marker(fb, &frame.week[k], overview_level(habit, k), habit->max_level, GColorBlackARGB8,
                clip_to_edge);
  }
  graphics_release_frame_buffer(ctx, fb);

  draw_month_name(ctx, row, frame.name_x, frame.name_width, frame.name_baseline);
  if (frame.title) draw_month_line(ctx, month->title, s_metrics->month_title_baseline);
  if (frame.letters) draw_month_letters(ctx, month);
  if (frame.summary) {
    draw_month_line(ctx, notice ? notice : month->summary, s_metrics->month_summary_baseline);
  }
}

// The pixel rows from top to bottom, `reach` px to the sides (see half_width); with SCREEN_WIDTH, whole.
static void fill_shape(GBitmap *fb, int top, int bottom, int reach, uint8_t color) {
  if (top < 0) top = 0;
  if (bottom > SCREEN_HEIGHT) bottom = SCREEN_HEIGHT;
  for (int y = top; y < bottom; y++) {
    int half = half_width(y, reach);
    fill_span(fb, y, CENTER_X - half, CENTER_X + half, color);
  }
}

static void draw_month_days(GBitmap *fb, const Month *month, const Marker days[MONTH_DAYS_MAX],
                            int max_level) {
  for (int i = 0; i < month->count; i++) {
    if (!days[i].shown) continue;
    draw_marker(fb, &days[i], month->levels[i], max_level, GColorBlackARGB8, clip_to_edge);
  }
}

static void draw_edit_frame(GBitmap *fb, const Marker *frame) {
  int right = frame->left + EDIT_FRAME_WIDTH;
  for (int row = 0; row < EDIT_FRAME_HEIGHT; row++) {
    int y = frame->top + row;
    if (row < OUTLINE || row >= EDIT_FRAME_HEIGHT - OUTLINE) {
      fill_edge_span(fb, y, frame->left, right, GColorBlackARGB8);
    } else {
      fill_edge_span(fb, y, frame->left, frame->left + OUTLINE, GColorBlackARGB8);
      fill_edge_span(fb, y, right - OUTLINE, right, GColorBlackARGB8);
    }
  }
}

static void draw_month_name(GContext *ctx, int row, int x, int width, int baseline) {
  // Cut to its row's room it starts where it did there.
  bool cut = width < s_styles[row].month_name_width;
  draw_line(ctx, s_overview->habits[row].name, s_name.font,
            GRect(x, baseline - s_name.size, width, s_name.size + 6),
            cut ? GTextAlignmentLeft : GTextAlignmentCenter, GColorBlackARGB8);
}

static void draw_month_letters(GContext *ctx, const Month *month) {
  for (int k = 0; k < WEEK_DAYS; k++) {
    draw_line(ctx, month->letters[k], s_small.font,
              GRect(strip_center_x2(k) / 2 - 10, MONTH_LETTERS_BASELINE - s_small.size, 20,
                    s_small.size + 6),
              GTextAlignmentCenter, GColorBlackARGB8);
  }
}

static void draw_month_line(GContext *ctx, const char *text, int baseline) {
  draw_centered(ctx, text, baseline, GColorBlackARGB8);
}

// In the small font when the screen has no room for the line in its own.
static void draw_centered(GContext *ctx, const char *text, int baseline, uint8_t argb) {
  bool fits = text_width(text, s_line.font) <= s_metrics->widest_line;
  Font font = fits ? s_line : s_small;
  draw_line(ctx, text, font.font, GRect(0, baseline - font.size, SCREEN_WIDTH, font.size + 6),
            GTextAlignmentCenter, argb);
}

static void draw_line(GContext *ctx, const char *text, GFont font, GRect box,
                      GTextAlignment alignment, uint8_t argb) {
  graphics_context_set_text_color(ctx, (GColor){.argb = argb});
  graphics_draw_text(ctx, text, font, box, GTextOverflowModeTrailingEllipsis, alignment, NULL);
}

static void fill_edge_span(GBitmap *fb, int y, int left, int right, uint8_t argb) {
  fill_clipped_span(fb, y, left, right, clip_to_edge, argb);
}

static void fill_clipped_span(GBitmap *fb, int y, int left, int right, Clip clip, uint8_t argb) {
  if (clip(y, &left, &right)) fill_span(fb, y, left, right, argb);
}

static void fill_span(GBitmap *fb, int y, int left, int right, uint8_t argb) {
  GBitmapDataRowInfo row = gbitmap_get_data_row_info(fb, (uint16_t)y);
  if (left < row.min_x) left = row.min_x;
  if (right > row.max_x + 1) right = row.max_x + 1;
  if (right > SCREEN_WIDTH) right = SCREEN_WIDTH; // a rectangle's row can go on past the screen
  if (left < right) memset(row.data + left, argb, (size_t)(right - left));
}
