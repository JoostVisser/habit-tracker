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
  char text[LOOK_TEXT_SIZE];
  for (int option = 0; option < LOOK_OPTIONS; option++) {
    uint8_t value = 0;
    for (int i = 1; i <= look_values(option); i++) {
      look_text(option, value, text);
      CHECK(strlen(text) < LOOK_TEXT_SIZE);
      value = look_next(option, value);
      CHECK_INT(value, i % look_values(option));
    }
  }
  look_text(LOOK_NAME, NAME_GOTHIC_BOLD_18, text);
  CHECK_STR(text, "Name: Gothic 18 Bold");
  look_text(LOOK_DIMMING, DIMMING_OFF, text);
  CHECK_STR(text, "Days: not dimmed");
}

int main(void) {
  check_meta_round_trip();
  check_other_looks();
  check_reset();
  check_steps();
  return checks_done("look");
}
