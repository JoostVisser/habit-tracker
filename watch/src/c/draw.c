#include "draw.h"

#define OUTLINE 2
#define MARKER_RING 2
#define MARKER_SIZE_MAX 14
#define HEADER_LETTER_SPACING 1
#define NAME_TO_STREAK 6
#define NOTICE_Y 226
#define NAME_SIZE 17
#define NAME_BOLD_SIZE 18

// A pixel font, and the box around its text: the Pebble font engine puts the baseline
// `size` px below a box's top.
typedef struct {
  GFont font;
  int16_t size;
} PixelFont;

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

static const uint32_t NAME_FONTS[FONT_COUNT][2] = {
    {RESOURCE_ID_FONT_BARLOW_17, RESOURCE_ID_FONT_BARLOW_BOLD_18},
    {RESOURCE_ID_FONT_ROBOTO_17, RESOURCE_ID_FONT_ROBOTO_BOLD_18},
    {RESOURCE_ID_FONT_ATKINSON_17, RESOURCE_ID_FONT_ATKINSON_BOLD_18},
};

static GFont s_name;
static GFont s_name_bold;
static PixelFont s_pixel_10, s_pixel_12, s_pixel_16, s_pixel_26;

// A header line. The design spaces its letters 1 px wider, which the text API can't do, so
// they are placed one by one.
typedef struct {
  PixelFont font;
  char text[HEADER_DATE_SIZE];
  uint8_t advances[HEADER_DATE_SIZE];
  int16_t width;
} SpacedText;

static const Overview *s_overview;
static RowLook s_looks[SLOTS];
static SpacedText s_title_small, s_title_large, s_date_small, s_date_large;
static char s_letters[WEEK_DAYS][2];

// Half widths of the edge circle and of the outline's inner side, by pixel row.
static uint8_t s_edge[SCREEN_SIZE];
static uint8_t s_inner[SCREEN_SIZE];
// Empty pixels on the left of each row of a disc, by diameter.
static uint8_t s_disc_inset[MARKER_SIZE_MAX + 1][MARKER_SIZE_MAX];

static PixelFont load_pixel_font(uint32_t resource, int16_t size);
static void load_name_font(NameFont font);
static void unload_name_font(void);
static void fill_disc_insets(void);
static SpacedText space_text(const char *text, PixelFont font);
static uint8_t hue_argb(const char *hue);
static uint8_t dim(uint8_t argb);
static int text_width(const char *text, GFont font);

static void draw_row_shapes(GBitmap *fb, const RowFrame *row, int index);
static void draw_row_text(GContext *ctx, const RowFrame *row, int index);
static void draw_marker(GBitmap *fb, const Marker *marker, int level, int max_level, uint8_t ink);
static void draw_triangles(GBitmap *fb, const Frame *frame);
static void draw_header(GContext *ctx, const Frame *frame);
static void draw_spaced(GContext *ctx, const SpacedText *line, int y, uint8_t argb);
static void draw_notice(GContext *ctx, const char *notice);
static void cut_header_to_edge(GContext *ctx, int bottom);
static void draw_line(GContext *ctx, const char *text, GFont font, GRect box,
                      GTextAlignment alignment, uint8_t argb);
static void fill_edge_span(GBitmap *fb, int y, int left, int right, uint8_t argb);
static void fill_span(GBitmap *fb, int y, int left, int right, uint8_t argb);

void draw_init(NameFont font) {
  s_pixel_10 = load_pixel_font(RESOURCE_ID_FONT_PIXEL_10, 10);
  s_pixel_12 = load_pixel_font(RESOURCE_ID_FONT_PIXEL_12, 12);
  s_pixel_16 = load_pixel_font(RESOURCE_ID_FONT_PIXEL_16, 16);
  s_pixel_26 = load_pixel_font(RESOURCE_ID_FONT_PIXEL_26, 26);
  load_name_font(font);
  for (int y = 0; y < SCREEN_SIZE; y++) {
    s_edge[y] = (uint8_t)half_width(y, EDGE_RADIUS);
    s_inner[y] = (uint8_t)half_width(y, EDGE_RADIUS - OUTLINE);
  }
  fill_disc_insets();
  s_title_small = space_text("Habitz", s_pixel_16);
  s_title_large = space_text("Habitz", s_pixel_26);
}

void draw_deinit(void) {
  unload_name_font();
  fonts_unload_custom_font(s_pixel_10.font);
  fonts_unload_custom_font(s_pixel_12.font);
  fonts_unload_custom_font(s_pixel_16.font);
  fonts_unload_custom_font(s_pixel_26.font);
}

void draw_set_name_font(NameFont font) {
  unload_name_font();
  load_name_font(font);
}

static PixelFont load_pixel_font(uint32_t resource, int16_t size) {
  return (PixelFont){.font = fonts_load_custom_font(resource_get_handle(resource)), .size = size};
}

static void load_name_font(NameFont font) {
  s_name = fonts_load_custom_font(resource_get_handle(NAME_FONTS[font][0]));
  s_name_bold = fonts_load_custom_font(resource_get_handle(NAME_FONTS[font][1]));
}

static void unload_name_font(void) {
  fonts_unload_custom_font(s_name);
  fonts_unload_custom_font(s_name_bold);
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
    look->streak_width = (int16_t)text_width(look->streak, s_pixel_10.font);
  }
}

static SpacedText space_text(const char *text, PixelFont font) {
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

void draw_frame(GContext *ctx, const Frame *frame, const char *notice) {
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
  if (notice) draw_notice(ctx, notice);
}

static void draw_row_shapes(GBitmap *fb, const RowFrame *row, int index) {
  const OverviewHabit *habit = &s_overview->habits[index];
  uint8_t color = s_looks[index].color;
  int first = row->top < 0 ? 0 : row->top;
  int last = row->bottom > SCREEN_SIZE ? SCREEN_SIZE : row->bottom;
  for (int y = first; y < last; y++) {
    int edge = s_edge[y];
    bool whole = row->filled || y < row->top + OUTLINE || y >= row->bottom - OUTLINE;
    if (whole) {
      fill_span(fb, y, CENTER - edge, CENTER + edge, color);
    } else {
      fill_span(fb, y, CENTER - edge, CENTER - s_inner[y], color);
      fill_span(fb, y, CENTER + s_inner[y], CENTER + edge, color);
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

// A ring, with its left half or all of it filled.
static void draw_marker(GBitmap *fb, const Marker *marker, int level, int max_level, uint8_t ink) {
  int size = marker->size;
  int left = marker->left;
  int hole_size = size - 2 * MARKER_RING;
  bool full = level >= max_level;
  for (int row = 0; row < size; row++) {
    int y = marker->top + row;
    int inset = s_disc_inset[size][row];
    int hole_row = row - MARKER_RING;
    if (full || hole_row < 0 || hole_row >= hole_size) {
      fill_edge_span(fb, y, left + inset, left + size - inset, ink);
      continue;
    }
    int hole_inset = MARKER_RING + s_disc_inset[hole_size][hole_row];
    int hole_left = level > 0 ? size / 2 : hole_inset;
    fill_edge_span(fb, y, left + inset, left + hole_left, ink);
    fill_edge_span(fb, y, left + size - hole_inset, left + size - inset, ink);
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
      draw_line(ctx, look->streak, s_pixel_10.font,
                GRect(streak_left, row->streak_y, look->streak_width + 2, 14), GTextAlignmentLeft,
                GColorBlackARGB8);
    }
  }
  if (name_right > row->name_x) {
    int size = row->filled ? NAME_BOLD_SIZE : NAME_SIZE;
    draw_line(ctx, s_overview->habits[index].name, row->filled ? s_name_bold : s_name,
              GRect(row->name_x, row->name_baseline - size, name_right - row->name_x, size + 6),
              GTextAlignmentLeft, row->filled ? GColorBlackARGB8 : GColorWhiteARGB8);
  }
  for (int k = 0; k < WEEK_DAYS; k++) {
    const Marker *marker = &row->markers[k];
    if (!marker->letter) continue;
    // One pixel right: the glyphs carry their spacing on the right.
    draw_line(ctx, s_letters[k], s_pixel_10.font,
              GRect(marker->left + marker->size / 2 - 9, row->letters_y, 20, 14), GTextAlignmentCenter,
              k == WEEK_DAYS - 1 ? GColorBlackARGB8 : look->dimmed);
  }
}

static void draw_header(GContext *ctx, const Frame *frame) {
  const SpacedText *title = frame->large_header ? &s_title_large : &s_title_small;
  const SpacedText *date = frame->large_header ? &s_date_large : &s_date_small;
  int bottom = frame->date_y + date->font.size + 1;
  if (bottom <= CENTER - EDGE_RADIUS) return;
  draw_spaced(ctx, title, frame->title_y, GColorWhiteARGB8);
  draw_spaced(ctx, date, frame->date_y, GColorLightGrayARGB8);
  if (frame->title_y < HEADER_REST_Y) cut_header_to_edge(ctx, bottom);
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
    fill_span(fb, y, 0, CENTER - s_edge[y], GColorBlackARGB8);
    fill_span(fb, y, CENTER + s_edge[y], SCREEN_SIZE, GColorBlackARGB8);
  }
  graphics_release_frame_buffer(ctx, fb);
}

static void draw_notice(GContext *ctx, const char *notice) {
  int width = text_width(notice, s_pixel_12.font);
  GRect box = GRect(CENTER - width / 2 - 6, NOTICE_Y - 9, width + 12, 18);
  graphics_context_set_fill_color(ctx, GColorBlack);
  graphics_fill_rect(ctx, box, 0, GCornerNone);
  draw_line(ctx, notice, s_pixel_12.font, GRect(0, NOTICE_Y - 8, SCREEN_SIZE, 16),
            GTextAlignmentCenter, GColorWhiteARGB8);
}

static void draw_line(GContext *ctx, const char *text, GFont font, GRect box,
                      GTextAlignment alignment, uint8_t argb) {
  graphics_context_set_text_color(ctx, (GColor){.argb = argb});
  graphics_draw_text(ctx, text, font, box, GTextOverflowModeTrailingEllipsis, alignment, NULL);
}

static void fill_edge_span(GBitmap *fb, int y, int left, int right, uint8_t argb) {
  if (y < 0 || y >= SCREEN_SIZE) return;
  int edge = s_edge[y];
  if (left < CENTER - edge) left = CENTER - edge;
  if (right > CENTER + edge) right = CENTER + edge;
  fill_span(fb, y, left, right, argb);
}

static void fill_span(GBitmap *fb, int y, int left, int right, uint8_t argb) {
  GBitmapDataRowInfo row = gbitmap_get_data_row_info(fb, (uint16_t)y);
  if (left < row.min_x) left = row.min_x;
  if (right > row.max_x + 1) right = row.max_x + 1;
  if (left < right) memset(row.data + left, argb, (size_t)(right - left));
}
