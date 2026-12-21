#include "draw.h"

#define OUTLINE 2
#define MARKER_RING 2
#define SMALL_DOT 2
#define MARKER_SIZE_MAX 14
#define HEADER_LETTER_SPACING 1
#define NAME_TO_STREAK 6
#define NOTICE_Y 226
#define TITLE_SIZE 26 // the large title's box in the layout; the other sizes share its baseline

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
  uint8_t dimmed; // the colour under 60 % black, for the day letters
  int16_t streak_width;
  char streak[STREAK_TEXT_SIZE];
} RowLook;

static const uint8_t HUES[PALETTE_COUNT] = {
    GColorSunsetOrangeARGB8, GColorOrangeARGB8,     GColorIcterineARGB8,
    GColorScreaminGreenARGB8, GColorTiffanyBlueARGB8, GColorPictonBlueARGB8,
    GColorLavenderIndigoARGB8, GColorBrilliantRoseARGB8};

// Regular for the collapsed rows, bold for the selected one.
static const Face NAME_FACES[NAME_VALUES][2] = {
    [NAME_17] = {{RESOURCE_ID_FONT_BARLOW_17, NULL, 17}, {RESOURCE_ID_FONT_BARLOW_BOLD_18, NULL, 18}},
    [NAME_16] = {{RESOURCE_ID_FONT_BARLOW_16, NULL, 16}, {RESOURCE_ID_FONT_BARLOW_BOLD_17, NULL, 17}},
    [NAME_18] = {{RESOURCE_ID_FONT_BARLOW_18, NULL, 18}, {RESOURCE_ID_FONT_BARLOW_BOLD_19, NULL, 19}},
};
static const Face LETTER_FACES[LETTERS_VALUES] = {
    [LETTERS_PIXEL_10] = {RESOURCE_ID_FONT_PIXEL_10, NULL, 10},
    [LETTERS_GOTHIC_14] = {0, FONT_KEY_GOTHIC_14_BOLD, 14},
    [LETTERS_BARLOW_12] = {RESOURCE_ID_FONT_BARLOW_BOLD_12, NULL, 12},
    [LETTERS_BARLOW_14] = {RESOURCE_ID_FONT_BARLOW_BOLD_14, NULL, 14},
    [LETTERS_PIXEL_8] = {RESOURCE_ID_FONT_PIXEL_8, NULL, 8},
    [LETTERS_PIXEL_16] = {RESOURCE_ID_FONT_PIXEL_16, NULL, 16},
};
static const Face STREAK_FACES[STREAK_VALUES] = {
    [STREAK_PIXEL_10] = {RESOURCE_ID_FONT_PIXEL_10, NULL, 10},
    [STREAK_GOTHIC_14] = {0, FONT_KEY_GOTHIC_14_BOLD, 14},
    [STREAK_GOTHIC_18] = {0, FONT_KEY_GOTHIC_18_BOLD, 18},
    [STREAK_BARLOW_14] = {RESOURCE_ID_FONT_BARLOW_BOLD_14, NULL, 14},
    [STREAK_BARLOW_16] = {RESOURCE_ID_FONT_BARLOW_BOLD_16, NULL, 16},
    [STREAK_PIXEL_16] = {RESOURCE_ID_FONT_PIXEL_16, NULL, 16},
};
static const Face TITLE_FACES[TITLE_VALUES] = {
    [TITLE_26] = {RESOURCE_ID_FONT_PIXEL_26, NULL, 26},
    [TITLE_28] = {RESOURCE_ID_FONT_PIXEL_28, NULL, 28},
    [TITLE_32] = {RESOURCE_ID_FONT_PIXEL_32, NULL, 32},
};
static const Face PIXEL_10 = {RESOURCE_ID_FONT_PIXEL_10, NULL, 10};
static const Face PIXEL_12 = {RESOURCE_ID_FONT_PIXEL_12, NULL, 12};
static const Face PIXEL_16 = {RESOURCE_ID_FONT_PIXEL_16, NULL, 16};
static const Face GOTHIC_18 = {0, FONT_KEY_GOTHIC_18_BOLD, 18};

static uint8_t s_look[LOOK_OPTIONS];
static Font s_name, s_name_bold, s_letter, s_streak, s_title; // these follow the look
static Font s_pixel_10, s_pixel_12, s_pixel_16, s_tuning;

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
static SpacedText s_title_small, s_title_large, s_date_small, s_date_large;
static char s_letters[WEEK_DAYS][2];

// Half widths of the outline's inner side, by pixel row.
static uint8_t s_inner[SCREEN_SIZE];
// Empty pixels on the left of each row of a disc, by diameter.
static uint8_t s_disc_inset[MARKER_SIZE_MAX + 1][MARKER_SIZE_MAX];

static void load_look(const uint8_t *look);
static void unload_look(void);
static Font load_font(const Face *face);
static void unload_font(Font *font);
static void measure_streaks(void);
static void fill_disc_insets(void);
static SpacedText space_text(const char *text, Font font);
static uint8_t hue_argb(const char *hue);
static uint8_t dim(uint8_t argb);
static int text_width(const char *text, GFont font);

static void draw_row_shapes(GBitmap *fb, const RowFrame *row, int index);
static void draw_row_text(GContext *ctx, const RowFrame *row, int index);
static void draw_marker(GBitmap *fb, const Marker *marker, int level, int max_level, uint8_t ink);
static int center_dot_size(int style, int hole_size);
static void draw_triangles(GBitmap *fb, const Frame *frame);
static void draw_header(GContext *ctx, const Frame *frame);
static void draw_spaced(GContext *ctx, const SpacedText *line, int y, uint8_t argb);
static void draw_bottom_line(GContext *ctx, const Frame *frame, const char *text, const Font *font);
static void cut_header_to_edge(GContext *ctx, int bottom);
static void draw_line(GContext *ctx, const char *text, GFont font, GRect box,
                      GTextAlignment alignment, uint8_t argb);
static void fill_edge_span(GBitmap *fb, int y, int left, int right, uint8_t argb);
static void fill_span(GBitmap *fb, int y, int left, int right, uint8_t argb);

void draw_init(const uint8_t *look) {
  s_pixel_10 = load_font(&PIXEL_10);
  s_pixel_12 = load_font(&PIXEL_12);
  s_pixel_16 = load_font(&PIXEL_16);
  s_tuning = load_font(&GOTHIC_18);
  load_look(look);
  for (int y = 0; y < SCREEN_SIZE; y++) {
    s_inner[y] = (uint8_t)half_width(y, EDGE_RADIUS - OUTLINE);
  }
  fill_disc_insets();
  s_title_small = space_text("Habitz", s_pixel_16);
}

void draw_deinit(void) {
  unload_look();
  unload_font(&s_pixel_10);
  unload_font(&s_pixel_12);
  unload_font(&s_pixel_16);
  unload_font(&s_tuning);
}

void draw_set_look(const uint8_t *look) {
  unload_look();
  load_look(look);
  measure_streaks();
}

static void load_look(const uint8_t *look) {
  memcpy(s_look, look, sizeof(s_look));
  s_name = load_font(&NAME_FACES[look[LOOK_NAME]][0]);
  s_name_bold = load_font(&NAME_FACES[look[LOOK_NAME]][1]);
  s_letter = load_font(&LETTER_FACES[look[LOOK_LETTERS]]);
  s_streak = load_font(&STREAK_FACES[look[LOOK_STREAK]]);
  s_title = load_font(&TITLE_FACES[look[LOOK_TITLE]]);
  s_title_large = space_text("Habitz", s_title);
}

static void unload_look(void) {
  unload_font(&s_name);
  unload_font(&s_name_bold);
  unload_font(&s_letter);
  unload_font(&s_streak);
  unload_font(&s_title);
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
  s_overview = overview;
  int32_t today = parse_iso_date(overview->today);
  char date[HEADER_DATE_SIZE];
  format_header_date(today, date);
  s_date_small = space_text(date, s_pixel_10);
  s_date_large = space_text(date, s_pixel_12);
  for (int k = 0; k < WEEK_DAYS; k++) {
    s_letters[k][0] = weekday_letter(today - (WEEK_DAYS - 1) + k);
  }
  for (int i = 0; i < overview->count; i++) {
    RowLook *look = &s_looks[i];
    look->color = hue_argb(overview->habits[i].color);
    look->dimmed = dim(look->color);
    format_streak(overview->habits[i].streak, look->streak);
  }
  measure_streaks();
}

static void measure_streaks(void) {
  for (int i = 0; i < s_overview->count; i++) {
    s_looks[i].streak_width = (int16_t)text_width(s_looks[i].streak, s_streak.font);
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

// 40 % of each channel, in the display's four steps of a third.
static uint8_t dim(uint8_t argb) {
  uint8_t dimmed = 0xC0;
  for (int shift = 0; shift < 6; shift += 2) {
    int step = (argb >> shift) & 3;
    dimmed |= (uint8_t)(((4 * step + 5) / 10) << shift);
  }
  return dimmed;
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
  draw_triangles(fb, frame);
  graphics_release_frame_buffer(ctx, fb);

  for (int i = 0; i < frame->count; i++) {
    if (frame->rows[i].shown) draw_row_text(ctx, &frame->rows[i], i);
  }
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

// A ring; its inside is filled for a full day, and partly, as the look says, for a half one.
static void draw_marker(GBitmap *fb, const Marker *marker, int level, int max_level, uint8_t ink) {
  int size = marker->size;
  int left = marker->left;
  int hole_size = size - 2 * MARKER_RING;
  bool full = level >= max_level;
  bool half = level > 0 && !full;
  int style = s_look[LOOK_HALF];
  int dot = half ? center_dot_size(style, hole_size) : 0;
  for (int row = 0; row < size; row++) {
    int y = marker->top + row;
    int inset = s_disc_inset[size][row];
    int hole_row = row - MARKER_RING;
    if (full || hole_row < 0 || hole_row >= hole_size ||
        (half && style == HALF_BOTTOM && hole_row >= hole_size / 2)) {
      fill_edge_span(fb, y, left + inset, left + size - inset, ink);
      continue;
    }
    int hole_inset = MARKER_RING + s_disc_inset[hole_size][hole_row];
    int hole_left = half && style == HALF_LEFT ? MARKER_RING + hole_size / 2 : hole_inset;
    fill_edge_span(fb, y, left + inset, left + hole_left, ink);
    fill_edge_span(fb, y, left + size - hole_inset, left + size - inset, ink);
    int dot_row = hole_row - (hole_size - dot) / 2;
    if (dot_row >= 0 && dot_row < dot) {
      int dot_inset = MARKER_RING + (hole_size - dot) / 2 + s_disc_inset[dot][dot_row];
      fill_edge_span(fb, y, left + dot_inset, left + size - dot_inset, ink);
    }
  }
}

// The dot in a half-full ring, or 0. It is a pixel larger where only that centres it.
static int center_dot_size(int style, int hole_size) {
  if (style != HALF_SMALL_DOT && style != HALF_INNER_DOT) return 0;
  int dot = style == HALF_SMALL_DOT ? SMALL_DOT : hole_size / 2;
  return dot + (hole_size - dot) % 2;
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
                GRect(streak_left, row->streak_baseline - s_streak.size, look->streak_width + 2,
                      s_streak.size + 6),
                GTextAlignmentLeft, GColorBlackARGB8);
    }
  }
  if (name_right > row->name_x) {
    const Font *font = row->filled ? &s_name_bold : &s_name;
    draw_line(ctx, s_overview->habits[index].name, font->font,
              GRect(row->name_x, row->name_baseline - font->size, name_right - row->name_x,
                    font->size + 6),
              GTextAlignmentLeft, row->filled ? GColorBlackARGB8 : GColorWhiteARGB8);
  }
  bool dimming = s_look[LOOK_DIMMING] == DIMMING_ON;
  // The pixel font's glyphs carry their spacing on the right.
  int nudge = s_look[LOOK_LETTERS] == LETTERS_PIXEL_10 || s_look[LOOK_LETTERS] == LETTERS_PIXEL_16;
  for (int k = 0; k < WEEK_DAYS; k++) {
    const Marker *marker = &row->markers[k];
    if (!marker->letter) continue;
    draw_line(ctx, s_letters[k], s_letter.font,
              GRect(marker->left + marker->size / 2 - 10 + nudge,
                    row->letters_baseline - s_letter.size, 20, s_letter.size + 6),
              GTextAlignmentCenter,
              dimming && k < WEEK_DAYS - 1 ? look->dimmed : GColorBlackARGB8);
  }
}

static void draw_header(GContext *ctx, const Frame *frame) {
  const SpacedText *title = frame->large_header ? &s_title_large : &s_title_small;
  const SpacedText *date = frame->large_header ? &s_date_large : &s_date_small;
  int bottom = frame->date_y + date->font.size + 1;
  if (bottom <= CENTER - EDGE_RADIUS) return;
  int title_y = frame->title_y + (frame->large_header ? TITLE_SIZE - title->font.size : 0);
  draw_spaced(ctx, title, title_y, GColorWhiteARGB8);
  draw_spaced(ctx, date, frame->date_y, GColorLightGrayARGB8);
  // A larger title reaches the edge sooner. Its letters are 5/8 of its size high.
  int letters_top = title_y + title->font.size * 3 / 8;
  if (frame->title_y < HEADER_REST_Y || 2 * half_width(letters_top, EDGE_RADIUS) < title->width) {
    cut_header_to_edge(ctx, bottom);
  }
}

static void draw_spaced(GContext *ctx, const SpacedText *line, int y, uint8_t argb) {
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
