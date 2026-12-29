#include "settings_message.h"

static const char *read_text(DictionaryIterator *message, uint32_t key);
static bool read_max_level(DictionaryIterator *message, uint32_t key, int32_t *value);

SettingsMessage settings_read(DictionaryIterator *message) {
  SettingsMessage settings = {0};
  settings.has_format = message_int(message, MESSAGE_KEY_Format, &settings.format);
  settings.has_header = message_int(message, MESSAGE_KEY_Header, &settings.header);
  settings.has_week_start = message_int(message, MESSAGE_KEY_WeekStart, &settings.week_start);
  settings.has_list_days = message_int(message, MESSAGE_KEY_ListDays, &settings.list_days);
  settings.has_text_size = message_int(message, MESSAGE_KEY_TextSize, &settings.text_size);
  for (int i = 0; i < SLOTS; i++) {
    SlotSettings *slot = &settings.slots[i];
    slot->name = read_text(message, MESSAGE_KEY_Name + i);
    slot->color = read_text(message, MESSAGE_KEY_Color + i);
    slot->has_max_level = read_max_level(message, MESSAGE_KEY_MaxLevel + i, &slot->max_level);
  }
  return settings;
}

static const char *read_text(DictionaryIterator *message, uint32_t key) {
  const Tuple *tuple = dict_find(message, key);
  if (!tuple || tuple->type != TUPLE_CSTRING || tuple->length == 0) return NULL;
  const char *text = tuple->value->cstring;
  return text[tuple->length - 1] == '\0' ? text : NULL;
}

// A number, or a digit string.
static bool read_max_level(DictionaryIterator *message, uint32_t key, int32_t *value) {
  const char *text = read_text(message, key);
  if (!text) return message_int(message, key, value);
  *value = parse_max_level(text);
  return true;
}

bool message_int(DictionaryIterator *message, uint32_t key, int32_t *value) {
  const Tuple *tuple = dict_find(message, key);
  if (!tuple || (tuple->type != TUPLE_INT && tuple->type != TUPLE_UINT)) return false;
  bool is_signed = tuple->type == TUPLE_INT;
  if (tuple->length == 1) {
    *value = is_signed ? tuple->value->int8 : tuple->value->uint8;
  } else if (tuple->length == 2) {
    *value = is_signed ? tuple->value->int16 : tuple->value->uint16;
  } else {
    *value = tuple->value->int32;
  }
  return true;
}
