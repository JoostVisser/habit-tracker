// A stopwatch on the watch's own clock.
#pragma once
#include "stopwatch.h"

Stopwatch moment_now(void);
// Milliseconds since then.
uint32_t moment_since(Stopwatch *moment);
