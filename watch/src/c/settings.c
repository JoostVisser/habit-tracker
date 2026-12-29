#include "settings.h"

#include <string.h>

typedef enum { SLOT_SAME, SLOT_ADDED, SLOT_REMOVED, SLOT_CHANGED } SlotChange;

static SlotChange apply_slot(Store *store, int slot, const SlotSettings *settings, int32_t today);
static bool apply_header(Store *store, const SettingsMessage *message);
static bool apply_week_start(Store *store, const SettingsMessage *message);
static bool apply_list_days(Store *store, const SettingsMessage *message);
static bool apply_text_size(Store *store, const SettingsMessage *message);
static void clean_name(const char *in, char out[NAME_BYTES + 1]);
static bool is_space(char c);
static uint8_t clamp_max_level(int32_t level);

SettingsResult settings_apply(Store *store, const SettingsMessage *message, int32_t today) {
  SettingsResult result = {0};
  if (!message->has_format || message->format != SETTINGS_FORMAT) {
    result.ignored = true;
    return result;
  }
  for (int i = 0; i < SLOTS; i++) {
    SlotChange change = apply_slot(store, i, &message->slots[i], today);
    if (change == SLOT_SAME) continue;
    result.touched |= (uint16_t)(1u << i);
    result.added += change == SLOT_ADDED;
    result.removed += change == SLOT_REMOVED;
    result.changed += change == SLOT_CHANGED;
  }
  bool header_changed = apply_header(store, message);
  bool week_start_changed = apply_week_start(store, message);
  bool list_days_changed = apply_list_days(store, message);
  bool text_size_changed = apply_text_size(store, message);
  result.meta_changed =
      header_changed || week_start_changed || list_days_changed || text_size_changed;
  return result;
}

static SlotChange apply_slot(Store *store, int slot, const SlotSettings *settings, int32_t today) {
  if (!settings->name) return SLOT_SAME;
  Habit *habit = &store->habits[slot];
  uint16_t bit = (uint16_t)(1u << slot);
  bool unreadable = store->unreadable & bit;
  bool had = store_has(store, slot);
  char name[NAME_BYTES + 1];
  clean_name(settings->name, name);

  if (name[0] == '\0') {
    memset(habit, 0, sizeof(*habit));
    store->mask &= (uint16_t)~bit;
    store->unreadable &= (uint16_t)~bit;
    return had || unreadable ? SLOT_REMOVED : SLOT_SAME;
  }
  // Its record stays as it is until the habit is removed.
  if (unreadable) return SLOT_SAME;
  if (!had) {
    store_default_habit(habit, slot, today);
    store->mask |= bit;
  }
  uint8_t color = settings->color ? color_index(settings->color) : habit->color;
  uint8_t max_level =
      settings->has_max_level ? clamp_max_level(settings->max_level) : habit->max_level;
  bool same = strcmp(habit->name, name) == 0 && habit->color == color &&
              habit->max_level == max_level;
  strcpy(habit->name, name);
  habit->color = color;
  habit->max_level = max_level;
  if (!had) return SLOT_ADDED;
  return same ? SLOT_SAME : SLOT_CHANGED;
}

static bool apply_header(Store *store, const SettingsMessage *message) {
  if (!message->has_header || message->header < 0 || message->header >= HEADER_VALUES) return false;
  if (message->header == store->header) return false;
  store->header = (uint8_t)message->header;
  return true;
}

static bool apply_week_start(Store *store, const SettingsMessage *message) {
  if (!message->has_week_start || !is_week_start(message->week_start)) return false;
  if (message->week_start == store->week_start) return false;
  store->week_start = (uint8_t)message->week_start;
  return true;
}

static bool apply_list_days(Store *store, const SettingsMessage *message) {
  if (!message->has_list_days || message->list_days < 0 || message->list_days >= LIST_VALUES) return false;
  if (message->list_days == store->list_days) return false;
  store->list_days = (uint8_t)message->list_days;
  return true;
}

static bool apply_text_size(Store *store, const SettingsMessage *message) {
  if (!message->has_text_size || message->text_size < 0 || message->text_size >= TEXT_VALUES) return false;
  if (message->text_size == store->text_size) return false;
  store->text_size = (uint8_t)message->text_size;
  return true;
}

// Trims, then cuts to NAME_BYTES without splitting a UTF-8 character.
static void clean_name(const char *in, char out[NAME_BYTES + 1]) {
  while (is_space(*in)) in++;
  size_t length = strlen(in);
  while (length > 0 && is_space(in[length - 1])) length--;
  if (length > NAME_BYTES) {
    length = NAME_BYTES;
    while (length > 0 && ((uint8_t)in[length] & 0xC0) == 0x80) length--;
    while (length > 0 && is_space(in[length - 1])) length--;
  }
  memcpy(out, in, length);
  out[length] = '\0';
}

static bool is_space(char c) {
  return c == ' ' || (c >= '\t' && c <= '\r');
}

static uint8_t clamp_max_level(int32_t level) {
  if (level < 1) return 1;
  return level > 2 ? 2 : (uint8_t)level;
}

int32_t parse_max_level(const char *text) {
  if (text[0] < '0' || text[0] > '9') return 1;
  int32_t value = 0;
  for (; *text; text++) {
    if (*text < '0' || *text > '9') return 1;
    if (value < 100) value = value * 10 + (*text - '0');
  }
  return value;
}
