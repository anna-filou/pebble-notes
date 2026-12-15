// The screen that asks whether to set a reminder, after dictation found a
// time in the text: when, and the reminder's title, beside a stock action
// bar. SELECT sets it, DOWN saves the text as a note instead, BACK discards
// it.

#pragma once

#include <pebble.h>

#include "when.h"

typedef enum { REMINDER_SET, REMINDER_AS_NOTE } ReminderChoice;

// Called after SELECT or DOWN, once the screen has closed. Not called after
// BACK.
typedef void (*ReminderChoiceHandler)(ReminderChoice choice);

// Makes the clock strip at the top of a screen (the same one as elsewhere in
// the app).
typedef Layer *(*ReminderStripMaker)(Layer *parent);

// Opens the screen. title is copied.
void reminder_screen_open(WhenTime at, const char *title, ReminderStripMaker make_strip,
                          ReminderChoiceHandler done);

// Redraws the clock once a minute, if the screen is open.
void reminder_screen_minute_tick(void);
