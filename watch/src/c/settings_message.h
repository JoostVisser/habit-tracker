// Reads a settings message from the phone.
#pragma once
#include <pebble.h>

#include "settings.h"

// The texts point into the message: use them before the inbox handler returns.
SettingsMessage settings_read(DictionaryIterator *message);
