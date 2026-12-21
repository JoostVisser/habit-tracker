#include "look.h"

#include <string.h>

#define VALUES_MAX 10

typedef struct {
  const char *name;
  int count;
  const char *values[VALUES_MAX];
} Option;

static const Option OPTIONS[LOOK_OPTIONS] = {
    [LOOK_NAME] = {"Name: ",
                   NAME_VALUES,
                   {"Gothic 18 Bold", "PT Narrow 21", "Ubuntu 20", "Barlow Semi 16", "Saira Semi 17",
                    "Carlito 17", "PT Narrow 18", "Barlow 17", "Gothic 18", "Jersey 20"}},
    [LOOK_DOTS] = {"Dots: ", DOTS_VALUES, {"10 / 12", "10 / 14", "8 / 12", "12 / 14"}},
    [LOOK_DIMMING] = {"Days: ", DIMMING_VALUES, {"dimmed", "not dimmed"}},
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
