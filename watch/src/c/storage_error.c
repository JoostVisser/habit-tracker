#include "storage_error.h"

#include <pebble.h>

#define DESCENT 6 // room below the last line for its g and y

// The line breaks are set by hand: each line has to fit the round screen at its height.
static const char MESSAGE[] =
    "Storage can't be read\n"
    "Close and reopen the app\n"
    "\n"
    "Does it keep happening?\n"
    "Restart your watch\n"
    "Removing the app\n"
    "deletes your days\n"
    "Make sure to\n"
    "export your data";

static TextLayer *create_message(GRect screen);

void storage_error_run(void) {
  Window *window = window_create();
  window_set_background_color(window, GColorBlack);
  Layer *root = window_get_root_layer(window);
  TextLayer *message = create_message(layer_get_bounds(root));
  layer_add_child(root, text_layer_get_layer(message));
  window_stack_push(window, true);

  app_event_loop();

  text_layer_destroy(message);
  window_destroy(window);
}

static TextLayer *create_message(GRect screen) {
  GFont font = fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD);
  int height = graphics_text_layout_get_content_size(MESSAGE, font, screen,
                                                     GTextOverflowModeWordWrap,
                                                     GTextAlignmentCenter).h;
  int top = (screen.size.h - height) / 2;
  TextLayer *message = text_layer_create(GRect(0, top, screen.size.w, height + DESCENT));
  text_layer_set_background_color(message, GColorClear);
  text_layer_set_text_color(message, GColorWhite);
  text_layer_set_font(message, font);
  text_layer_set_text_alignment(message, GTextAlignmentCenter);
  text_layer_set_text(message, MESSAGE);
  return message;
}
