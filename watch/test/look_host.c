#include "look.h"

#include "check.h"
#include "settings.h"
#include "store.h"

#define TODAY 20805

// Every value of every option is stored in meta's spare bytes and read back, on its own.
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

static void check_other_metas(void) {
  // Written before the options were there, with another name font: the design's look.
  const uint8_t old[META_BYTES] = {1, 2, TODAY & 0xFF, TODAY >> 8, 0x3f, 0, 0, 0};
  const uint8_t design[LOOK_OPTIONS] = {0};
  Store store;
  memset(&store, 0xFF, sizeof(store));
  CHECK(decode_meta(&store, old, META_BYTES));
  CHECK(memcmp(store.look, design, LOOK_OPTIONS) == 0);
  uint8_t bytes[META_BYTES];
  store.mask = 0x3f;
  encode_meta(&store, bytes);
  CHECK_INT(bytes[1], 0);

  // Values that don't exist.
  const uint8_t damaged[META_BYTES] = {1, 0, 0, 0, 0, 0xFF, 0xFF, 0xFF};
  CHECK(decode_meta(&store, damaged, META_BYTES));
  CHECK(memcmp(store.look, design, LOOK_OPTIONS) == 0);
}

static void check_reset(void) {
  static Store store;
  store_seed(&store, TODAY);
  for (int i = 0; i < LOOK_OPTIONS; i++) store.look[i] = 1;
  SettingsMessage rename = {.has_format = true, .format = 1};
  rename.slots[0].name = "Read more";
  settings_apply(&store, &rename, TODAY);
  CHECK_INT(store.look[LOOK_STREAK], 1);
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
  look_text(LOOK_STREAK, STREAK_PIXEL_16, text);
  CHECK_STR(text, "Streak: Pixel 16");
  look_text(LOOK_DIMMING, DIMMING_OFF, text);
  CHECK_STR(text, "Days: not dimmed");
}

int main(void) {
  check_meta_round_trip();
  check_other_metas();
  check_reset();
  check_steps();
  return checks_done("look");
}
