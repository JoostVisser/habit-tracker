#include "draw.h"

#define OUTLINE 2
#define MARKER_RING 2
#define MARKER_SIZE_MAX 14
#define HEADER_LETTER_SPACING 1
#define NAME_TO_STREAK 6
#define NOTICE_Y 226

// Where a font comes from: a resource of the app, or a system font when `system` is set.
typedef struct {
  uint32_t resource;
  const char *system;
  int16_t size;
} Face;

// The Pebble font engine puts the baseline `size` px below a text box's top.
typedef struct {
  GFont font;
  int16_t size;
  bool custom;
} Font;

typedef struct {
  uint8_t color;
  int16_t streak_width;
  char streak[STREAK_TEXT_SIZE];
} RowLook;

static const uint8_t HUES[PALETTE_COUNT] = {
    GColorSunsetOrangeARGB8, GColorOrangeARGB8,     GColorIcterineARGB8,
    GColorScreaminGreenARGB8, GColorTiffanyBlueARGB8, GColorPictonBlueARGB8,
    GColorLavenderIndigoARGB8, GColorBrilliantRoseARGB8};

// Every font below the title, per look.
typedef struct {
  Face name;
  Face name_selected;
  Face streak;
  Face small; // the date and the day letters
} Faces;

static const Faces FACES[FONTS_VALUES] = {
    [FONTS_GOTHIC_18] = {.name = {0, FONT_KEY_GOTHIC_18_BOLD, 18},
                         .name_selected = {0, FONT_KEY_GOTHIC_18_BOLD, 18},
                         .streak = {0, FONT_KEY_GOTHIC_18_BOLD, 18},
                         .small = {0, FONT_KEY_GOTHIC_14_BOLD, 14}},
    [FONTS_GOTHIC_14] = {.name = {0, FONT_KEY_GOTHIC_18_BOLD, 18},
                         .name_selected = {0, FONT_KEY_GOTHIC_18_BOLD, 18},
                         .streak = {0, FONT_KEY_GOTHIC_14_BOLD, 14},
                         .small = {0, FONT_KEY_GOTHIC_14_BOLD, 14}},
    [FONTS_BARLOW] = {.name = {RESOURCE_ID_FONT_BARLOW_SEMIBOLD_16, NULL, 16},
                      .name_selected = {RESOURCE_ID_FONT_BARLOW_BOLD_16, NULL, 16},
                      .streak = {RESOURCE_ID_FONT_BARLOW_BOLD_16, NULL, 16},
                      .small = {RESOURCE_ID_FONT_BARLOW_BOLD_14, NULL, 14}},
};
static const Face PIXEL_12 = {RESOURCE_ID_FONT_PIXEL_12, NULL, 12};
static const Face PIXEL_16 = {RESOURCE_ID_FONT_PIXEL_16, NULL, 16};
static const Face PIXEL_32 = {RESOURCE_ID_FONT_PIXEL_32, NULL, 32};
static const Face GOTHIC_18 = {0, FONT_KEY_GOTHIC_18_BOLD, 18};

static Font s_name, s_name_selected, s_streak, s_small; // follow the look
static Font s_pixel_12, s_title_small_font, s_title_large_font, s_tuning;

// A header line. The design spaces its letters 1 px wider, which the text API can't do, so
// they are placed one by one.
typedef struct {
  Font font;
  char text[HEADER_DATE_SIZE];
  uint8_t advances[HEADER_DATE_SIZE];
  int16_t width;
} SpacedText;

static const Overview *s_overview;
static RowLook s_looks[SLOTS];
static SpacedText s_title_small, s_title_large, s_date_line;
static char s_letters[WEEK_DAYS][2];

// Half widths of the outline's inner side, by pixel row.
static uint8_t s_inner[SCREEN_SIZE];
// Empty pixels on the left of each row of a disc, by diameter.
static uint8_t s_disc_inset[MARKER_SIZE_MAX + 1][MARKER_SIZE_MAX];

static void load_look(const uint8_t *look);
static void unload_look(void);
static Font load_font(const Face *face);
static void unload_font(Font *font);
static void fill_disc_insets(void);
static SpacedText space_text(const char *text, Font font);
static uint8_t hue_argb(const char *hue);
static int text_width(const char *text, GFont font);

static void draw_row_shapes(GBitmap *fb, const RowFrame *row, int index);
static void draw_row_text(GContext *ctx, const RowFrame *row, int index);
static void draw_marker(GBitmap *fb, const Marker *marker, int level, int max_level, uint8_t ink);
static void clear_above_rows(GContext *ctx, const Frame *frame);
static void draw_header_dots(GBitmap *fb, const Frame *frame);
static void draw_header_line(GBitmap *fb, const HeaderLine *line);
static void draw_triangles(GBitmap *fb, const Frame *frame);
static void draw_header(GContext *ctx, const Frame *frame);
static void draw_spaced(GContext *ctx, const SpacedText *line, int baseline, uint8_t argb);
static void draw_bottom_line(GContext *ctx, const Frame *frame, const char *text, const Font *font);
static void cut_header_to_edge(GContext *ctx, int bottom);
static void draw_line(GContext *ctx, const char *text, GFont font, GRect box,
                      GTextAlignment alignment, uint8_t argb);
static void fill_edge_span(GBitmap *fb, int y, int left, int right, uint8_t argb);
static void fill_span(GBitmap *fb, int y, int left, int right, uint8_t argb);

void draw_init(const uint8_t *look) {
  s_pixel_12 = load_font(&PIXEL_12);
  s_title_small_font = load_font(&PIXEL_16);
  s_title_large_font = load_font(&PIXEL_32);
  s_tuning = load_font(&GOTHIC_18);
  load_look(look);
  for (int y = 0; y < SCREEN_SIZE; y++) {
    s_inner[y] = (uint8_t)half_width(y, EDGE_RADIUS - OUTLINE);
  }
  fill_disc_insets();
  s_title_small = space_text("Habitz", s_title_small_font);
  s_title_large = space_text("Habitz", s_title_large_font);
}

void draw_deinit(void) {
  unload_look();
  unload_font(&s_pixel_12);
  unload_font(&s_title_small_font);
  unload_font(&s_title_large_font);
  unload_font(&s_tuning);
}

void draw_set_look(const uint8_t *look) {
  unload_look();
  load_look(look);
  if (s_overview) draw_set_overview(s_overview); // the date and the streaks are measured
}

static void load_look(const uint8_t *look) {
  const Faces *faces = &FACES[look[LOOK_FONTS]];
  s_name = load_font(&faces->name);
  s_name_selected = load_font(&faces->name_selected);
  s_streak = load_font(&faces->streak);
  s_small = load_font(&faces->small);
}

static void unload_look(void) {
  unload_font(&s_name);
  unload_font(&s_name_selected);
  unload_font(&s_streak);
  unload_font(&s_small);
}

static Font load_font(const Face *face) {
  GFont font = face->system ? fonts_get_system_font(face->system)
                            : fonts_load_custom_font(resource_get_handle(face->resource));
  return (Font){.font = font, .size = face->size, .custom = !face->system};
}

static void unload_font(Font *font) {
  if (font->custom) fonts_unload_custom_font(font->font);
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
  char date[HEADER_DATE_SIZE];
  s_overview = overview;
  int32_t today = parse_iso_date(overview->today);
  format_header_date(today, date);
  s_date_line = space_text(date, s_small);
  for (int k = 0; k < WEEK_DAYS; k++) {
    s_letters[k][0] = weekday_letter(today - (WEEK_DAYS - 1) + k);
  }
  for (int i = 0; i < overview->count; i++) {
    RowLook *look = &s_looks[i];
    look->color = hue_argb(overview->habits[i].color);
    format_streak(overview->habits[i].streak, look->streak);
    look->streak_width = (int16_t)text_width(look->streak, s_streak.font);
  }
}

static SpacedText space_text(const char *text, Font font) {
  SpacedText line = {.font = font};
  strcpy(line.text, text);
  for (int i = 0; text[i]; i++) {
    // A lone space measures 0, so measure it between two letters.
    int advance = text[i] == ' ' ? text_width("I I", font.font) - text_width("II", font.font)
                                 : text_width((char[]){text[i], '\0'}, font.font);
    line.advances[i] = (uint8_t)(advance + HEADER_LETTER_SPACING);
    line.width += line.advances[i];
  }
  return line;
}

static uint8_t hue_argb(const char *hue) {
  uint8_t index = color_index(hue);
  return index == COLOR_UNKNOWN ? GColorLightGrayARGB8 : HUES[index];
}

static int text_width(const char *text, GFont font) {
  return graphics_text_layout_get_content_size(text, font, GRect(0, 0, SCREEN_SIZE, 40),
                                               GTextOverflowModeFill, GTextAlignmentLeft).w;
}

void draw_frame(GContext *ctx, const Frame *frame, const char *tuning, const char *notice) {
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
  if (frame->count == 0) {
    draw_line(ctx, "Add habits in Settings", s_pixel_12.font,
              GRect(0, frame->hint_y, SCREEN_SIZE, 16), GTextAlignmentCenter, GColorLightGrayARGB8);
  }
  if (notice) {
    draw_bottom_line(ctx, frame, notice, &s_pixel_12);
  } else if (tuning) {
    draw_bottom_line(ctx, frame, tuning, &s_tuning);
  }
}

static void draw_row_shapes(GBitmap *fb, const RowFrame *row, int index) {
  const OverviewHabit *habit = &s_overview->habits[index];
  uint8_t color = s_looks[index].color;
  int first = row->top < 0 ? 0 : row->top;
  int last = row->bottom > SCREEN_SIZE ? SCREEN_SIZE : row->bottom;
  for (int y = first; y < last; y++) {
    bool whole = row->filled || y < row->top + OUTLINE || y >= row->bottom - OUTLINE;
    if (whole) {
      fill_edge_span(fb, y, 0, SCREEN_SIZE, color);
    } else {
      fill_edge_span(fb, y, 0, CENTER - s_inner[y], color);
      fill_edge_span(fb, y, CENTER + s_inner[y], SCREEN_SIZE, color);
    }
  }

  uint8_t ink = row->filled ? GColorBlackARGB8 : color;
  for (int k = 0; k < WEEK_DAYS; k++) {
    if (row->markers[k].shown) {
      draw_marker(fb, &row->markers[k], habit->levels[k], habit->max_level, ink);
    }
  }
  if (row->bar) {
    const Marker *today = &row->markers[WEEK_DAYS - 1];
    int left = today->left + today->size / 2 - BAR_WIDTH / 2;
    for (int y = row->bar_y; y < row->bar_y + BAR_HEIGHT; y++) {
      fill_edge_span(fb, y, left, left + BAR_WIDTH, GColorBlackARGB8);
    }
  }
}

// A ring; its inside is filled for a full day, and the left half of it for a half one.
static void draw_marker(GBitmap *fb, const Marker *marker, int level, int max_level, uint8_t ink) {
  int size = marker->size;
  int left = marker->left;
  int hole_size = size - 2 * MARKER_RING;
  bool full = level >= max_level;
  bool half = level > 0 && !full;
  for (int row = 0; row < size; row++) {
    int y = marker->top + row;
    int inset = s_disc_inset[size][row];
    int hole_row = row - MARKER_RING;
    if (full || hole_row < 0 || hole_row >= hole_size) {
      fill_edge_span(fb, y, left + inset, left + size - inset, ink);
      continue;
    }
    int hole_inset = MARKER_RING + s_disc_inset[hole_size][hole_row];
    int hole_left = half ? MARKER_RING + hole_size / 2 : hole_inset;
    fill_edge_span(fb, y, left + inset, left + hole_left, ink);
    fill_edge_span(fb, y, left + size - hole_inset, left + size - inset, ink);
  }
}

// Under dots that stay, a row that scrolls off slides behind a straight edge, its text too.
static void clear_above_rows(GContext *ctx, const Frame *frame) {
  if (frame->rows_from == 0) return;
  graphics_context_set_fill_color(ctx, GColorBlack);
  graphics_fill_rect(ctx, GRect(0, 0, SCREEN_SIZE, frame->rows_from), 0, GCornerNone);
}

// Today's level of every habit, in the header that has only these.
static void draw_header_dots(GBitmap *fb, const Frame *frame) {
  for (int i = 0; i < frame->count; i++) {
    const OverviewHabit *habit = &s_overview->habits[i];
    if (!frame->header_dots[i].shown) continue;
    draw_marker(fb, &frame->header_dots[i], habit->level, habit->max_level, s_looks[i].color);
  }
}

static void draw_header_line(GBitmap *fb, const HeaderLine *line) {
  uint8_t color = line->row == NO_ROW ? GColorWhiteARGB8 : s_looks[line->row].color;
  for (int y = line->top; y < line->top + HEADER_LINE_HEIGHT; y++) {
    fill_edge_span(fb, y, line->left, line->left + HEADER_DOT, color);
  }
}

// They point at rows that are scrolled off, in the colour of the nearest one.
static void draw_triangles(GBitmap *fb, const Frame *frame) {
  for (int row = 0; row < TRIANGLE_HEIGHT; row++) {
    int half = (row + 1) * TRIANGLE_WIDTH / 2 / TRIANGLE_HEIGHT;
    if (frame->hidden_above != NO_ROW) {
      fill_span(fb, TRIANGLE_UP_Y + row, CENTER - half, CENTER + half,
                s_looks[frame->hidden_above].color);
    }
    if (frame->hidden_below != NO_ROW) {
      fill_span(fb, TRIANGLE_DOWN_Y - row, CENTER - half, CENTER + half,
                s_looks[frame->hidden_below].color);
    }
  }
}

static void draw_row_text(GContext *ctx, const RowFrame *row, int index) {
  const RowLook *look = &s_looks[index];
  int name_right = row->name_right;
  if (row->filled && look->streak_width > 0) {
    int streak_left = row->name_right - look->streak_width;
    name_right = streak_left - NAME_TO_STREAK;
    if (streak_left > row->name_x) {
      draw_line(ctx, look->streak, s_streak.font,
                GRect(streak_left, row->name_baseline - s_streak.size, look->streak_width + 2,
                      s_streak.size + 6),
                GTextAlignmentLeft, GColorBlackARGB8);
    }
  }
  if (name_right > row->name_x) {
    const Font *font = row->filled ? &s_name_selected : &s_name;
    draw_line(ctx, s_overview->habits[index].name, font->font,
              GRect(row->name_x, row->name_baseline - font->size, name_right - row->name_x,
                    font->size + 6),
              GTextAlignmentLeft, row->filled ? GColorBlackARGB8 : GColorWhiteARGB8);
  }
  for (int k = 0; k < WEEK_DAYS; k++) {
    const Marker *marker = &row->markers[k];
    if (!marker->letter) continue;
    draw_line(ctx, s_letters[k], s_small.font,
              GRect(marker->left + marker->size / 2 - 10, row->letters_baseline - s_small.size, 20,
                    s_small.size + 6),
              GTextAlignmentCenter, GColorBlackARGB8);
  }
}

static void draw_header(GContext *ctx, const Frame *frame) {
  const SpacedText *title = frame->large_header ? &s_title_large : &s_title_small;
  int bottom = frame->date_baseline + 1;
  if (!frame->date || bottom <= CENTER - EDGE_RADIUS) return; // a title comes with the date
  if (frame->title) draw_spaced(ctx, title, frame->title_baseline, GColorWhiteARGB8);
  draw_spaced(ctx, &s_date_line, frame->date_baseline, GColorLightGrayARGB8);
  // The large title can reach the edge before that. Its letters are 5/8 of its size high.
  int letters_top = frame->title_baseline - title->font.size * 5 / 8;
  bool title_wide = frame->title && 2 * half_width(letters_top, EDGE_RADIUS) < title->width;
  if (frame->header_scrolling || title_wide) {
    cut_header_to_edge(ctx, bottom);
  }
}

static void draw_spaced(GContext *ctx, const SpacedText *line, int baseline, uint8_t argb) {
  int y = baseline - line->font.size;
  int x = CENTER - line->width / 2;
  for (int i = 0; line->text[i]; i++) {
    char glyph[] = {line->text[i], '\0'};
    draw_line(ctx, glyph, line->font.font, GRect(x, y, line->advances[i] + 4, line->font.size + 4),
              GTextAlignmentLeft, argb);
    x += line->advances[i];
  }
}

// Scrolling away, the header slides behind the edge circle like the rows do.
static void cut_header_to_edge(GContext *ctx, int bottom) {
  GBitmap *fb = graphics_capture_frame_buffer(ctx);
  if (!fb) return;
  for (int y = 0; y < bottom; y++) {
    int edge = half_width(y, EDGE_RADIUS);
    fill_span(fb, y, 0, CENTER - edge, GColorBlackARGB8);
    fill_span(fb, y, CENTER + edge, SCREEN_SIZE, GColorBlackARGB8);
  }
  graphics_release_frame_buffer(ctx, fb);
}

// In place of the list's last row, which it covers whole, wherever that starts. The selected row
// stays clear of it.
static void draw_bottom_line(GContext *ctx, const Frame *frame, const char *text, const Font *font) {
  int top = NOTICE_Y - 14;
  for (int i = 0; i < frame->count; i++) {
    const RowFrame *row = &frame->rows[i];
    if (!row->shown || row->top >= top || row->bottom <= top) continue;
    top = row->filled ? row->bottom : row->top;
  }
  graphics_context_set_fill_color(ctx, GColorBlack);
  graphics_fill_rect(ctx, GRect(0, top, SCREEN_SIZE, NOTICE_Y + 15 - top), 0, GCornerNone);
  draw_line(ctx, text, font->font, GRect(0, NOTICE_Y + 4 - font->size, SCREEN_SIZE, font->size + 6),
            GTextAlignmentCenter, GColorWhiteARGB8);
}

static void draw_line(GContext *ctx, const char *text, GFont font, GRect box,
                      GTextAlignment alignment, uint8_t argb) {
  graphics_context_set_text_color(ctx, (GColor){.argb = argb});
  graphics_draw_text(ctx, text, font, box, GTextOverflowModeTrailingEllipsis, alignment, NULL);
}

static void fill_edge_span(GBitmap *fb, int y, int left, int right, uint8_t argb) {
  if (clip_to_edge(y, &left, &right)) fill_span(fb, y, left, right, argb);
}

static void fill_span(GBitmap *fb, int y, int left, int right, uint8_t argb) {
  GBitmapDataRowInfo row = gbitmap_get_data_row_info(fb, (uint16_t)y);
  if (left < row.min_x) left = row.min_x;
  if (right > row.max_x + 1) right = row.max_x + 1;
  if (left < right) memset(row.data + left, argb, (size_t)(right - left));
}
