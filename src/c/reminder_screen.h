// The screen that asks whether to set a reminder, after dictation found a
// time in the text: "Create reminder?", when, and the reminder's title,
// beside a stock action bar. No clock, so the only time shown is the
// reminder's. SELECT sets it, DOWN saves the text as a note instead, BACK discards
// it.

#pragma once

#include <pebble.h>

#include "when.h"

typedef enum { REMINDER_SET, REMINDER_AS_NOTE } ReminderChoice;

// Called after SELECT or DOWN, once the screen has closed. Not called after
// BACK.
typedef void (*ReminderChoiceHandler)(ReminderChoice choice);

// Opens the screen. title is copied.
void reminder_screen_open(WhenTime at, const char *title, ReminderChoiceHandler done);
