#include "look.h"

#include <string.h>

#define VALUES_MAX 4

typedef struct {
  const char *name;
  int count;
  const char *values[VALUES_MAX];
} Option;

static const Option OPTIONS[LOOK_OPTIONS] = {
    [LOOK_HEADER] = {"Header: ", HEADER_VALUES, {"Dots stay", "Dots scroll", "Date", "Small title"}},
    [LOOK_LINE] = {"Line: ", LINE_VALUES, {"Colour", "White", "Off"}},
    [LOOK_FONTS] = {"Look: ", FONTS_VALUES, {"Gothic 18", "Gothic 14", "Barlow"}},
};

int look_values(LookOption option) {
  return OPTIONS[option].count;
}

uint8_t look_next(LookOption option, uint8_t value) {
  return (uint8_t)((value + 1) % OPTIONS[option].count);
}

void look_text(LookOption option, uint8_t value, char out[LOOK_TEXT_SIZE]) {
  strcpy(out, OPTIONS[option].name);
  strcat(out, OPTIONS[option].values[value]);
}
