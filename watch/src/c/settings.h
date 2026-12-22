// Applies a settings message to the store. Pure: main.c reads the AppMessage into a
// SettingsMessage first. The rules are in docs/architecture.md, Settings.
#pragma once
#include "store.h"

#define SETTINGS_FORMAT 1
#define PROBE_MEASURE 1
#define PROBE_KEEP 2

typedef struct {
  const char *name;  // NULL: not in the message
  const char *color; // NULL: not in the message
  bool has_max_level;
  int32_t max_level;
} SlotSettings;

typedef struct {
  bool has_format;
  int32_t format;
  int32_t reset;
  int32_t probe;
  SlotSettings slots[SLOTS];
} SettingsMessage;

typedef struct {
  bool ignored; // no Format, or another one: nothing changed
  bool reset;   // the store was reseeded: write everything
  int added;
  int removed;
  int changed;
  uint8_t touched; // bit i: slot i was added, removed or changed
} SettingsResult;

SettingsResult settings_apply(Store *store, const SettingsMessage *message, int32_t today);
// A max level sent as a digit string; anything else counts as 1, as the settings page does.
int32_t parse_max_level(const char *text);
