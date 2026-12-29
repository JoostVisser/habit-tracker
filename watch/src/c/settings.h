// Applies a settings message to the store. Pure: settings_message reads the AppMessage into a
// SettingsMessage first. The rules are in docs/architecture.md, Settings.
#pragma once
#include "store.h"

#define SETTINGS_FORMAT 1

typedef struct {
  const char *name;  // NULL: not in the message
  const char *color; // NULL: not in the message
  bool has_max_level;
  int32_t max_level;
} SlotSettings;

typedef struct {
  bool has_format;
  int32_t format;
  bool has_header;
  int32_t header; // a Header; anything else leaves the stored one
  bool has_week_start;
  int32_t week_start; // a WeekStart; anything else leaves the stored one
  bool has_list_days;
  int32_t list_days; // a ListDays; anything else leaves the stored one
  bool has_text_size;
  int32_t text_size; // a TextSize; anything else leaves the stored one
  SlotSettings slots[SLOTS];
} SettingsMessage;

typedef struct {
  bool ignored; // no Format, or another one: nothing changed
  int added;
  int removed;
  int changed;
  uint16_t touched; // bit i: slot i was added, removed or changed
  bool meta_changed; // the header, the week start, the list's days or the text size
} SettingsResult;

SettingsResult settings_apply(Store *store, const SettingsMessage *message, int32_t today);
// A max level sent as a digit string; anything else counts as 1, as the settings page does.
int32_t parse_max_level(const char *text);
