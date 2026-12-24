// Tests for src/c/when.c, the reminder time finder.
// gcc -I src/c -o /tmp/when-test test/when-test.c src/c/when.c && /tmp/when-test

#include <stdio.h>
#include <string.h>

#include "when.h"

static int s_failed;
static int s_passed;

// now: Tuesday 15 December 2026 at the given time. Default time 10:00.
// expected: "2026-12-15 20:00|Title", or NULL for a note.
static int s_day_start = 9;

static void check_at(int hour, int minute, const char *text, const char *expected) {
  WhenTime now = { 2026, 12, 15, hour, minute };
  WhenTime at;
  char title[200];
  char got[260];
  if (when_find(text, now, 10 * 60, s_day_start, &at, title, sizeof(title))) {
    snprintf(got, sizeof(got), "%04d-%02d-%02d %02d:%02d|%s", at.year, at.month, at.day,
             at.hour, at.minute, title);
  } else {
    strcpy(got, "note");
  }
  const char *want = expected ? expected : "note";
  if (strcmp(got, want) == 0) {
    s_passed++;
  } else {
    s_failed++;
    printf("FAIL at %02d:%02d: \"%s\"\n  want %s\n  got  %s\n", hour, minute, text, want, got);
  }
}

static void check(const char *text, const char *expected) {
  check_at(14, 38, text, expected);
}

int main(void) {
  // The owner's dictated examples, at 14:38.
  check("Send the SMS tomorrow at 12.", "2026-12-16 12:00|Send the SMS");
  check("Call back in 20 minutes.", "2026-12-15 14:58|Call back");
  check("Watch that video at 20:00.", "2026-12-15 20:00|Watch that video");
  check("Feed the cats at 16:00.", "2026-12-15 16:00|Feed the cats");
  check("Take out the trash at 16:00.", "2026-12-15 16:00|Take out the trash");
  check("Brush teeth at 2.", "2026-12-16 02:00|Brush teeth");
  check("Can eat at 9:00 pm.", "2026-12-15 21:00|Can eat");
  check("Take iron in 2 hours.", "2026-12-15 16:38|Take iron");

  // Notes
  check("Take pills", NULL);
  check("Buy 8 eggs", NULL);
  check("Read pages 8 to 10", NULL);
  check("Call mum today", NULL);
  check("Take pills tonight", NULL);
  check("Take pills this evening", NULL);
  check("Meet at the station", NULL);
  check("Book a table for 4", NULL);
  check("The 8th wonder", NULL);
  check("Score was 2:1", NULL);

  // Times without a day: the next time the clock shows it
  check("Take pills 8pm", "2026-12-15 20:00|Take pills");
  check_at(21, 0, "Take pills 8pm", "2026-12-16 20:00|Take pills");
  check("Take pills 8 p.m.", "2026-12-15 20:00|Take pills");
  check("Take pills 8 PM", "2026-12-15 20:00|Take pills");
  check("Take pills at 8:00 PM.", "2026-12-15 20:00|Take pills");
  check("Take pills at 20.30", "2026-12-15 20:30|Take pills");
  check("Take pills 8:30", "2026-12-15 20:30|Take pills");
  check("Take pills at 8", "2026-12-15 20:00|Take pills");
  check_at(21, 0, "Take pills at 8", "2026-12-16 08:00|Take pills");
  check("Take pills 8 o'clock", "2026-12-15 20:00|Take pills");
  check("Take pills 8 o’clock", "2026-12-15 20:00|Take pills");
  check("Take pills at 08:00", "2026-12-16 08:00|Take pills");
  check("Take pills at 7am", "2026-12-16 07:00|Take pills");
  check("Take pills at 2 am", "2026-12-16 02:00|Take pills");
  check("Take pills at 2 pm", "2026-12-16 14:00|Take pills");
  check("Call mum at 12", "2026-12-16 00:00|Call mum");
  check_at(9, 0, "Call mum at 12", "2026-12-15 12:00|Call mum");
  // Without a day, a bare hour is its next time, morning or evening.
  check_at(20, 0, "Call mum at 2", "2026-12-16 02:00|Call mum");
  check_at(9, 0, "Call mum at 2", "2026-12-15 14:00|Call mum");
  check("Call mum at noon", "2026-12-16 12:00|Call mum");
  check("Call mum at midnight", "2026-12-16 00:00|Call mum");
  check_at(14, 38, "Call mum at 14:38", "2026-12-16 14:38|Call mum");
  check("At 8pm, take pills.", "2026-12-15 20:00|Take pills");
  check("8pm", "2026-12-15 20:00|Reminder");

  // Times in words, as dictation sometimes writes them
  check("XYZ at three", "2026-12-15 15:00|XYZ");
  check("Call Mom at three.", "2026-12-15 15:00|Call Mom");
  check("Call Mom three pm", "2026-12-15 15:00|Call Mom");
  check("Call Mom at three p.m.", "2026-12-15 15:00|Call Mom");
  check("Call Mom at two", "2026-12-16 02:00|Call Mom");
  check_at(9, 0, "Call Mom at two", "2026-12-15 14:00|Call Mom");
  check("Call Mom at seven am", "2026-12-16 07:00|Call Mom");
  check("Call Mom at twelve", "2026-12-16 00:00|Call Mom");
  check("Call Mom three o'clock", "2026-12-15 15:00|Call Mom");
  check("Call Mom at three thirty", "2026-12-15 15:30|Call Mom");
  check("Call Mom at three-thirty", "2026-12-15 15:30|Call Mom");
  check("Call Mom at three forty five", "2026-12-15 15:45|Call Mom");
  check("Call Mom at three forty-five pm", "2026-12-15 15:45|Call Mom");
  check("Call Mom at three fifteen", "2026-12-15 15:15|Call Mom");
  check("Call Mom at nine oh five", "2026-12-15 21:05|Call Mom");
  check("Call Mom three thirty pm", "2026-12-15 15:30|Call Mom");
  check("Call Mom at half past three", "2026-12-15 15:30|Call Mom");
  check("Call Mom half past 3", "2026-12-15 15:30|Call Mom");
  check("Call Mom at a quarter to four", "2026-12-15 15:45|Call Mom");
  check("Call Mom quarter past three pm", "2026-12-15 15:15|Call Mom");
  check("Call Mom quarter to one", "2026-12-16 00:45|Call Mom");
  check("Call Mom at ten past three", "2026-12-15 15:10|Call Mom");
  check("Call Mom twenty past 3 pm", "2026-12-15 15:20|Call Mom");
  check("Call Mom at twenty-five to four", "2026-12-15 15:35|Call Mom");
  check("Call Mom at five minutes to four", "2026-12-15 15:55|Call Mom");
  check("Call Mom at 10 to 4", "2026-12-15 15:50|Call Mom");
  check("Call Mom tomorrow at three", "2026-12-16 15:00|Call Mom");
  check("Call Mom tomorrow at nine", "2026-12-16 09:00|Call Mom");
  check("Call Mom on Friday at two thirty", "2026-12-18 14:30|Call Mom");
  check_at(9, 0, "Take pills at eight in the evening", "2026-12-15 20:00|Take pills");
  check("Pick up the kids at three from school", "2026-12-15 15:00|Pick up the kids from school");
  // ... and the same words that are not times
  check("Buy three eggs", NULL);
  check("Three thirty-packs of water", NULL);
  check("Look at one of the photos", NULL);
  check("Look at three options", NULL);
  check("Arrive at one point", NULL);
  check("Check at two places", NULL);
  check("Put a quarter in the jar", NULL);
  check("Half the cake", NULL);
  check("Bring five to ten chairs", NULL);
  check("Read pages 8 to 10", NULL);
  check("Ten past winners", NULL);
  check("Party at 8 to 10", "2026-12-15 20:00|Party to 10");

  // Parts of the day
  check_at(9, 0, "Take pills tonight at 8", "2026-12-15 20:00|Take pills");
  check_at(9, 0, "Take pills at 8 in the evening", "2026-12-15 20:00|Take pills");
  check_at(9, 0, "Take pills at 10 at night", "2026-12-15 22:00|Take pills");
  check("Take pills at 8 in the morning", "2026-12-16 08:00|Take pills");
  check_at(9, 0, "Take pills at 3 this afternoon", "2026-12-15 15:00|Take pills");

  // Relative
  check("Call back in an hour", "2026-12-15 15:38|Call back");
  check("Call back in half an hour", "2026-12-15 15:08|Call back");
  check("Call back in 1 hour and 30 minutes", "2026-12-15 16:08|Call back");
  check("Call back in an hour and a half", "2026-12-15 16:08|Call back");
  check("Call back in five minutes", "2026-12-15 14:43|Call back");
  check_at(23, 50, "Call back in 20 minutes", "2026-12-16 00:10|Call back");

  // Days
  check("Call mum tomorrow", "2026-12-16 10:00|Call mum");
  // With a day, a bare hour is daytime: 9-11 am, 12-8 pm.
  check("Call mum tomorrow at 2", "2026-12-16 14:00|Call mum");
  check("Call mum tomorrow at 8", "2026-12-16 20:00|Call mum");
  check("Call mum tomorrow at 8:30", "2026-12-16 20:30|Call mum");
  check("Call mum tomorrow at 11", "2026-12-16 11:00|Call mum");
  check("Call mum tomorrow at 1", "2026-12-16 13:00|Call mum");
  check("Call mum tomorrow at 02:00", "2026-12-16 02:00|Call mum");
  check("Call mum tomorrow at 2am", "2026-12-16 02:00|Call mum");
  check("Call mum tomorrow at 8 in the morning", "2026-12-16 08:00|Call mum");
  check("Call mum tomorrow at 20", "2026-12-16 20:00|Call mum");
  check("Call mum tomorrow at 12", "2026-12-16 12:00|Call mum");
  // Daytime starting at 7: 7 to 11 in the morning, 12 to 6 after noon.
  s_day_start = 7;
  check("Call mum tomorrow at 7", "2026-12-16 07:00|Call mum");
  check("Call mum tomorrow at 6", "2026-12-16 18:00|Call mum");
  check("Call mum tomorrow at 12", "2026-12-16 12:00|Call mum");
  check_at(20, 0, "Call mum at 2", "2026-12-16 02:00|Call mum");   // no day: as before
  s_day_start = 9;
  check("Call mum tomorrow at 2pm", "2026-12-16 14:00|Call mum");
  check("Dentist tomorrow 9am", "2026-12-16 09:00|Dentist");
  check("Tomorrow at 9 call the dentist", "2026-12-16 09:00|Call the dentist");
  check("Call mum the day after tomorrow", "2026-12-17 10:00|Call mum");
  check("Dentist Friday 3pm", "2026-12-18 15:00|Dentist");
  check("Dentist on Friday at 3", "2026-12-18 15:00|Dentist");
  check("Dentist December 20 at 4", "2026-12-20 16:00|Dentist");
  check("Dentist next Friday", "2026-12-18 10:00|Dentist");
  check("Dentist on Tuesday", "2026-12-22 10:00|Dentist");   // today is Tuesday
  check("Pay rent by Monday", "2026-12-21 10:00|Pay rent");
  check("Dentist December 20 at 10am", "2026-12-20 10:00|Dentist");
  check("Dentist on the 20th of December", "2026-12-20 10:00|Dentist");
  check("Dentist 20 Dec", "2026-12-20 10:00|Dentist");
  check("Dentist January 3rd", "2027-01-03 10:00|Dentist");
  check("Dentist December 1", "2027-12-01 10:00|Dentist");   // passed: next year
  check("Water plants in 3 days", "2026-12-18 10:00|Water plants");
  check("Water plants in a week at 6pm", "2026-12-22 18:00|Water plants");
  check_at(23, 30, "Call mum tomorrow", "2026-12-16 10:00|Call mum");

  // Repeating: a one-off, with the repeat words kept in the title
  check("Take pills every day at 8pm", "2026-12-15 20:00|Take pills every day");

  // Across a month and a year
  {
    WhenTime now = { 2026, 12, 31, 23, 0 };
    WhenTime at;
    char title[64];
    when_find("Party tomorrow", now, 600, 9, &at, title, sizeof(title));
    if (at.year == 2027 && at.month == 1 && at.day == 1 && at.hour == 10) {
      s_passed++;
    } else {
      s_failed++;
      printf("FAIL: year change gave %d-%d-%d %d\n", at.year, at.month, at.day, at.hour);
    }
  }
  if (when_weekday(2026, 12, 15) == 2) {
    s_passed++;
  } else {
    s_failed++;
    printf("FAIL: 15 December 2026 is a Tuesday\n");
  }

  printf("%d passed, %d failed\n", s_passed, s_failed);
  return s_failed ? 1 : 0;
}
