// Finds a reminder time in dictated text ("Take pills at 8pm").
// Plain C with no Pebble APIs, so test/when-test.c can run it on a computer.
#pragma once

#include <stdbool.h>

// A local date and time, as on the watch's clock.
typedef struct {
  int year;
  int month;   // 1 to 12
  int day;     // 1 to 31
  int hour;    // 0 to 23
  int minute;  // 0 to 59
} WhenTime;

// Looks for a time or a day in text, as seen at now. A day without a time
// (such as "tomorrow") gets default_minutes past midnight. A day with an
// hour but no am or pm (such as "tomorrow at 2") gets that hour in the 12
// hours from day_start (0 to 12; 9 means 9:00 to 20:59).
// Returns false if there is none. Otherwise fills in at, and title with the
// text without the time words (or "Reminder" if nothing is left).
bool when_find(const char *text, WhenTime now, int default_minutes, int day_start,
               WhenTime *at, char *title, int title_size);

// Days between 1 January 1970 and the date, and back.
int when_days(int year, int month, int day);
void when_date(int days, int *year, int *month, int *day);

// 0 = Sunday to 6 = Saturday.
int when_weekday(int year, int month, int day);
