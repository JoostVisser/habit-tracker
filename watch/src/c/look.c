#include "look.h"

#include <string.h>

#define VALUES_MAX 6

typedef struct {
  const char *name;
  int count;
  const char *values[VALUES_MAX];
} Option;

// "Pixel" is Silkscreen. Gothic, and Barlow in the letters and the streak, are bold.
static const Option OPTIONS[LOOK_OPTIONS] = {
    [LOOK_NAME] = {"Name: ", NAME_VALUES, {"Barlow 17", "Barlow 16", "Barlow 18"}},
    [LOOK_LETTERS] = {"Days: ",
                      LETTERS_VALUES,
                      {"Pixel 10", "Gothic 14", "Barlow 12", "Barlow 14", "Pixel 8", "Pixel 16"}},
    [LOOK_DIMMING] = {"Days: ", DIMMING_VALUES, {"dimmed", "not dimmed"}},
    [LOOK_STREAK] = {"Streak: ",
                     STREAK_VALUES,
                     {"Pixel 10", "Gothic 14", "Gothic 18", "Barlow 14", "Barlow 16", "Pixel 16"}},
    [LOOK_HALF] = {"Half: ", HALF_VALUES, {"left", "bottom", "small dot", "inner dot"}},
    [LOOK_TITLE] = {"Title: ", TITLE_VALUES, {"Pixel 26", "Pixel 28", "Pixel 32"}},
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
