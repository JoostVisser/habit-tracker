#include "look.h"

#include <string.h>

#define VALUES_MAX 10

typedef struct {
  const char *name;
  int count;
  const char *values[VALUES_MAX];
} Option;

// "Pixel" is Silkscreen. Gothic in the date, and both fonts of the streak, are bold.
static const Option OPTIONS[LOOK_OPTIONS] = {
    [LOOK_NAME] = {"Name: ",
                   NAME_VALUES,
                   {"Barlow 17", "Barlow Med 18", "Gothic 18", "Gothic 24", "Plex 17", "Fira 18",
                    "Saira Med 17", "Roboto 18", "Sofia 19", "Jersey 20"}},
    [LOOK_DATE] = {"Date: ", DATE_VALUES, {"Pixel 16", "Pixel 12", "Gothic 14", "Gothic 18"}},
    [LOOK_DOTS] = {"Dots: ", DOTS_VALUES, {"10 / 14", "10 / 12", "8 / 12", "12 / 14"}},
    [LOOK_STREAK] = {"Streak: ", STREAK_VALUES, {"Barlow 16", "Gothic 14"}},
    [LOOK_DIMMING] = {"Days: ", DIMMING_VALUES, {"not dimmed", "dimmed"}},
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
