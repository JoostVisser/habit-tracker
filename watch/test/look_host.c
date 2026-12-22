#include "look.h"

#include "check.h"
#include "settings.h"
#include "store.h"

#define TODAY 20805

// Every value of every option is stored in meta and read back, on its own.
static void check_meta_round_trip(void) {
  Store store = {.mask = 0x3f, .anchor = TODAY}, back;
  uint8_t bytes[META_BYTES];
  for (int option = 0; option < LOOK_OPTIONS; option++) {
    for (int value = 0; value < look_values(option); value++) {
      for (int i = 0; i < LOOK_OPTIONS; i++) store.look[i] = (uint8_t)(look_values(i) - 1);
      store.look[option] = (uint8_t)value;
      encode_meta(&store, bytes);
      memset(&back, 0xFF, sizeof(back));
      CHECK(decode_meta(&back, bytes, META_BYTES));
      CHECK(memcmp(back.look, store.look, LOOK_OPTIONS) == 0);
      CHECK_INT(back.mask, 0x3f);
      CHECK_INT(back.anchor, TODAY);
    }
  }
}

// A look stored under another version is dropped; the anchor and the mask stay.
static void check_other_looks(void) {
  const uint8_t metas[][META_BYTES] = {
      {1, 0, TODAY & 0xFF, TODAY >> 8, 0x3f, 0x11, 0x41, 0x20}, // the overlay's first build
      {1, 3, TODAY & 0xFF, TODAY >> 8, 0x3f, 0x22, 0x11, 0x01}, // its second
      {1, 2, TODAY & 0xFF, TODAY >> 8, 0x3f, 0, 0, 0},          // before it: another name font
      {1, 4, TODAY & 0xFF, TODAY >> 8, 0x3f, 0x13, 0x01, 0},    // its third: ten name fonts
      {1, 5, TODAY & 0xFF, TODAY >> 8, 0x3f, 0x11, 0, 0},       // its fourth: no header option
      {1, 6, TODAY & 0xFF, TODAY >> 8, 0x3f, 0x13, 0x01, 0},    // its fifth: the large title
      {1, 7, TODAY & 0xFF, TODAY >> 8, 0x3f, 0x21, 0, 0},       // its sixth: no line option
      {1, LOOK_VERSION + 1, TODAY & 0xFF, TODAY >> 8, 0x3f, 0x11, 0x11, 0x01},
      {1, LOOK_VERSION, TODAY & 0xFF, TODAY >> 8, 0x3f, 0xFF, 0xFF, 0xFF}, // no such values
  };
  const uint8_t defaults[LOOK_OPTIONS] = {0};
  for (int i = 0; i < (int)(sizeof(metas) / sizeof(metas[0])); i++) {
    Store store;
    memset(&store, 0xFF, sizeof(store));
    CHECK(decode_meta(&store, metas[i], META_BYTES));
    CHECK(memcmp(store.look, defaults, LOOK_OPTIONS) == 0);
    CHECK_INT(store.anchor, TODAY);
    CHECK_INT(store.mask, 0x3f);
    uint8_t bytes[META_BYTES];
    encode_meta(&store, bytes);
    CHECK_INT(bytes[1], LOOK_VERSION);
  }
}

static void check_reset(void) {
  static Store store;
  store_seed(&store, TODAY);
  for (int i = 0; i < LOOK_OPTIONS; i++) store.look[i] = 1;
  SettingsMessage rename = {.has_format = true, .format = 1};
  rename.slots[0].name = "Read more";
  settings_apply(&store, &rename, TODAY);
  CHECK_INT(store.look[LOOK_FONTS], 1);
  SettingsMessage reset = {.has_format = true, .format = 1, .reset = 1};
  settings_apply(&store, &reset, TODAY);
  for (int i = 0; i < LOOK_OPTIONS; i++) CHECK_INT(store.look[i], 0);
}

static void check_steps(void) {
  for (int option = 0; option < LOOK_OPTIONS; option++) {
    uint8_t value = 0;
    for (int i = 1; i <= look_values(option); i++) {
      value = look_next(option, value);
      CHECK_INT(value, i % look_values(option));
    }
  }
}

// The overlay names each value as what it draws.
static void check_texts(void) {
  static const char *const HEADERS[HEADER_VALUES] = {
      [HEADER_DOTS_STAY] = "Header: Dots stay",
      [HEADER_DOTS_SCROLL] = "Header: Dots scroll",
      [HEADER_DATE] = "Header: Date",
      [HEADER_SMALL_TITLE] = "Header: Small title",
  };
  static const char *const LINES[LINE_VALUES] = {
      [LINE_COLOR] = "Line: Colour",
      [LINE_WHITE] = "Line: White",
      [LINE_OFF] = "Line: Off",
  };
  static const char *const FONTS[FONTS_VALUES] = {
      [FONTS_GOTHIC_18] = "Look: Gothic 18",
      [FONTS_GOTHIC_14] = "Look: Gothic 14",
      [FONTS_BARLOW] = "Look: Barlow",
  };
  static const char *const *const TEXTS[LOOK_OPTIONS] = {
      [LOOK_HEADER] = HEADERS, [LOOK_LINE] = LINES, [LOOK_FONTS] = FONTS};
  static const int VALUES[LOOK_OPTIONS] = {[LOOK_HEADER] = 4, [LOOK_LINE] = 3, [LOOK_FONTS] = 3};
  // The overlay's order; it opens on the first.
  CHECK_INT(LOOK_HEADER, 0);
  CHECK_INT(LOOK_LINE, 1);
  CHECK_INT(LOOK_FONTS, 2);
  CHECK_INT(LOOK_OPTIONS, 3);
  char text[LOOK_TEXT_SIZE];
  for (int option = 0; option < LOOK_OPTIONS; option++) {
    CHECK_INT(look_values(option), VALUES[option]);
    for (int value = 0; value < look_values(option); value++) {
      CHECK(strlen(TEXTS[option][value]) < LOOK_TEXT_SIZE);
      look_text(option, (uint8_t)value, text);
      CHECK_STR(text, TEXTS[option][value]);
    }
  }
  // The defaults.
  CHECK_INT(HEADER_DOTS_STAY, 0);
  CHECK_INT(LINE_COLOR, 0);
  CHECK_INT(FONTS_GOTHIC_18, 0);
}

int main(void) {
  check_meta_round_trip();
  check_other_looks();
  check_reset();
  check_steps();
  check_texts();
  return checks_done("look");
}
