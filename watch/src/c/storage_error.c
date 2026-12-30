#include "storage_error.h"

#include <pebble.h>

#include "draw.h"

#define DESCENT 6 // room below a block's last line for its g and y
// On the Time 2 always the small one: at 24 px "1. Close and reopen the app" is wider than its screen.
#define FONT_SIZE(metrics) PBL_IF_RECT_ELSE(18, (metrics)->line_size)

// The line breaks are set by hand: each line has to fit the round screen at its height, and the Time 2's
// width in FONT_SIZE.
static const char TITLE[] = "Storage can't be read";
static const char STEPS[] =
    "1. Close and reopen the app\n"
    "2. Restart your watch\n"
    "3. Reinstall the app";
// Belongs to step 3: right below it, under its words.
static const char STEP_3_NOTE[] =
    "This deletes your data,\n"
    "so first copy a backup\n"
    "on your phone";

static GFont s_font;

static void create_message(TextLayer *blocks[3], GRect screen);
static TextLayer *create_block(const char *text, GRect frame, GTextAlignment alignment);
static GSize text_size(const char *text);

void storage_error_run(const Metrics *metrics) {
  s_font = gothic_bold(FONT_SIZE(metrics));
  Window *window = window_create();
  window_set_background_color(window, GColorBlack);
  Layer *root = window_get_root_layer(window);
  TextLayer *blocks[3];
  create_message(blocks, layer_get_bounds(root));
  for (int i = 0; i < 3; i++) layer_add_child(root, text_layer_get_layer(blocks[i]));
  window_stack_push(window, true);

  app_event_loop();

  for (int i = 0; i < 3; i++) text_layer_destroy(blocks[i]);
  window_destroy(window);
}

// The title centred; the steps as one centred block, so that their numbers line up.
static void create_message(TextLayer *blocks[3], GRect screen) {
  GSize title = text_size(TITLE);
  GSize steps = text_size(STEPS);
  GSize note = text_size(STEP_3_NOTE);
  int gap = title.h; // an empty line
  int indent = text_size("3. Reinstall").w - text_size("Reinstall").w;

  int left = (screen.size.w - steps.w) / 2;
  int title_top = (screen.size.h - (title.h + gap + steps.h + note.h)) / 2;
  int steps_top = title_top + title.h + gap;
  int note_top = steps_top + steps.h;

  blocks[0] = create_block(TITLE, GRect(0, title_top, screen.size.w, title.h),
                           GTextAlignmentCenter);
  blocks[1] = create_block(STEPS, GRect(left, steps_top, steps.w, steps.h), GTextAlignmentLeft);
  blocks[2] = create_block(STEP_3_NOTE, GRect(left + indent, note_top, note.w, note.h),
                           GTextAlignmentLeft);
}

static TextLayer *create_block(const char *text, GRect frame, GTextAlignment alignment) {
  frame.size.h += DESCENT;
  TextLayer *block = text_layer_create(frame);
  text_layer_set_background_color(block, GColorClear);
  text_layer_set_text_color(block, GColorWhite);
  text_layer_set_font(block, s_font);
  text_layer_set_text_alignment(block, alignment);
  text_layer_set_text(block, text);
  return block;
}

static GSize text_size(const char *text) {
  return graphics_text_layout_get_content_size(text, s_font, GRect(0, 0, 1000, 1000),
                                               GTextOverflowModeWordWrap, GTextAlignmentLeft);
}
