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
      {1, LOOK_VERSION + 1, TODAY & 0xFF, TODAY >> 8, 0x3f, 0x11, 0x11, 0x01},
      {1, LOOK_VERSION, TODAY & 0xFF, TODAY >> 8, 0x3f, 0xFF, 0xFF, 0xFF}, // no such values
  };
  const uint8_t defaults[LOOK_OPTIONS] = {0};
  for (int i = 0; i < 5; i++) {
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
  CHECK_INT(store.look[LOOK_DOTS], 1);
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
  static const char *const NAMES[NAME_VALUES] = {
      [NAME_GOTHIC_BOLD_18] = "Name: Gothic 18 Bold",
      [NAME_PT_NARROW_21] = "Name: PT Narrow 21",
      [NAME_UBUNTU_20] = "Name: Ubuntu 20",
      [NAME_BARLOW_SEMIBOLD_16] = "Name: Barlow Semi 16",
      [NAME_SAIRA_SEMIBOLD_17] = "Name: Saira Semi 17",
      [NAME_CARLITO_BOLD_17] = "Name: Carlito 17",
      [NAME_PT_NARROW_18] = "Name: PT Narrow 18",
      [NAME_BARLOW_17] = "Name: Barlow 17",
      [NAME_GOTHIC_18] = "Name: Gothic 18",
      [NAME_JERSEY_20] = "Name: Jersey 20",
  };
  static const char *const DOTS[DOTS_VALUES] = {
      [DOTS_10_12] = "Dots: 10 / 12",
      [DOTS_10_14] = "Dots: 10 / 14",
      [DOTS_8_12] = "Dots: 8 / 12",
      [DOTS_12_14] = "Dots: 12 / 14",
  };
  static const char *const DAYS[DIMMING_VALUES] = {
      [DIMMING_ON] = "Days: dimmed",
      [DIMMING_OFF] = "Days: not dimmed",
  };
  static const char *const *const TEXTS[LOOK_OPTIONS] = {
      [LOOK_NAME] = NAMES, [LOOK_DOTS] = DOTS, [LOOK_DIMMING] = DAYS};
  char text[LOOK_TEXT_SIZE];
  for (int option = 0; option < LOOK_OPTIONS; option++) {
    for (int value = 0; value < look_values(option); value++) {
      CHECK(strlen(TEXTS[option][value]) < LOOK_TEXT_SIZE);
      look_text(option, (uint8_t)value, text);
      CHECK_STR(text, TEXTS[option][value]);
    }
  }
  // The defaults.
  CHECK_INT(NAME_GOTHIC_BOLD_18, 0);
  CHECK_INT(DOTS_10_12, 0);
  CHECK_INT(DIMMING_ON, 0);
}

int main(void) {
  check_meta_round_trip();
  check_other_looks();
  check_reset();
  check_steps();
  check_texts();
  return checks_done("look");
}
