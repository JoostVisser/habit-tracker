// The app when the storage can't be read at the start: a fixed message instead of the list.
#pragma once
#include "metrics.h"

// Shows the message until the app is closed. Only Back does something. AppMessage stays closed, so
// the watch doesn't acknowledge a save: the phone keeps it and sends it again at the next start.
void storage_error_run(const Metrics *metrics);
