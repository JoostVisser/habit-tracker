// Plays press sequence S1 by itself, so the real watch can be measured without scripted
// button presses. It starts on the opening screen; main.c puts the app there.
#pragma once
#include <pebble.h>

typedef void (*DemoPress)(ButtonId button);

void demo_start(DemoPress press);
bool demo_running(void);
void demo_cancel(void);
