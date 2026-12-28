// Reads a settings message from the phone.
#pragma once
#include <pebble.h>

#include "settings.h"

// The texts point into the message: use them before the inbox handler returns.
SettingsMessage settings_read(DictionaryIterator *message);
// An integer of any width, as the phone may send it; false, leaving `value`, when there is none.
bool message_int(DictionaryIterator *message, uint32_t key, int32_t *value);
