// A touch keypad for typing a note, for watches with a touchscreen (Pebble
// Time 2, Pebble Round 2). It opens when dictation fails or is cancelled.

#pragma once

#include <pebble.h>

// Called when the keypad closes: the typed text, or NULL if the user left
// without saving. The text is only valid during the call.
typedef void (*KeyboardDoneHandler)(const char *text);

// Makes the clock strip at the top of a screen (the same one as elsewhere in
// the app).
typedef Layer *(*KeyboardStripMaker)(Layer *parent);

// True if this watch has a touchscreen and touch is switched on.
bool keyboard_available(void);

// Opens the keypad. max_bytes is the most text it accepts.
void keyboard_open(int max_bytes, KeyboardStripMaker make_strip, KeyboardDoneHandler done);

// Redraws the clock once a minute, if the keypad is open.
void keyboard_minute_tick(void);
