// Plays press sequence S1 by itself, so the real watch can be measured without scripted
// button presses. It starts on the opening screen; main.c puts the app there.
#pragma once
#include <pebble.h>

// Acts like a real press; true when it started a tween.
typedef bool (*DemoPress)(ButtonId button);

void demo_start(DemoPress press);
bool demo_running(void);
void demo_cancel(void);
