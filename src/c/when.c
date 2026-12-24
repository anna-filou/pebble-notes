// Finds a reminder time in dictated text. See when.h.
//
// The rules (the same as in the README):
//   - A time: "8pm", "8 p.m.", "8:30", "20:00", "at 20.30", "at 8",
//     "8 o'clock", "noon", "midnight". A bare number counts only after "at" or
//     before "o'clock", so "buy 8 eggs" stays a note.
//   - The same in words, as dictation sometimes writes them: "at three",
//     "three pm", "at three thirty", "three-forty-five", "nine oh five",
//     "half past three", "a quarter to four", "ten past three", "at twenty
//     to four". "At one of", "at three options" (a plural after it) and
//     "five to ten chairs" are not times.
//   - Without a day, a time means the next time the clock shows it. "At 8"
//     (no am or pm) is the next 8 o'clock, morning or evening; "at 12" is the
//     next noon or midnight.
//   - A day: "tomorrow", "the day after tomorrow", a weekday ("Friday",
//     always 1 to 7 days ahead), a date ("December 20", "20th of December";
//     next year once it has passed), "in 3 days". With a day, a bare hour is
//     a daytime hour: in the 12 hours from day_start, set on the phone. With
//     9 (the default), 9, 10 and 11 are in the morning and 12 to 8 from noon
//     to 20:00 ("tomorrow at 9" is 09:00, "tomorrow at 2" is 14:00). Written
//     with a leading zero ("tomorrow at 02:00") it is a 24-hour time.
//   - "In 20 minutes", "in 2 hours", "in an hour", "in half an hour".
//   - "Tonight", "at night", "in the evening" and "in the afternoon" make a
//     bare hour pm; "in the morning" makes it am. "Today" changes nothing.
//   - The words that set the time are taken out of the title.

#include "when.h"

#include <string.h>

#define MAX_WORDS 100
#define WORD_BYTES 16   // longer words never take part in a time

typedef struct {
  int start;               // where the word starts in the text
  int length;
  char norm[WORD_BYTES];   // lower case, without punctuation at either end
  bool used;               // part of the time: left out of the title
} Word;

static Word s_words[MAX_WORDS];
static int s_count;

// ---------------------------------------------------------------------------
// Dates
// ---------------------------------------------------------------------------

// From Howard Hinnant's date algorithms (public domain).
int when_days(int year, int month, int day) {
  year -= month <= 2;
  const int era = (year >= 0 ? year : year - 399) / 400;
  const int yoe = year - era * 400;
  const int doy = (153 * (month + (month > 2 ? -3 : 9)) + 2) / 5 + day - 1;
  const int doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + doe - 719468;
}

void when_date(int days, int *year, int *month, int *day) {
  days += 719468;
  const int era = (days >= 0 ? days : days - 146096) / 146097;
  const int doe = days - era * 146097;
  const int yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  const int doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  const int mp = (5 * doy + 2) / 153;
  *day = doy - (153 * mp + 2) / 5 + 1;
  *month = mp + (mp < 10 ? 3 : -9);
  *year = yoe + era * 400 + (*month <= 2);
}

int when_weekday(int year, int month, int day) {
  const int days = when_days(year, month, day);
  return ((days % 7) + 11) % 7;  // 1 January 1970 was a Thursday
}

// ---------------------------------------------------------------------------
// Words
// ---------------------------------------------------------------------------

static bool prv_is_space(char c) {
  return c == ' ' || c == '\n' || c == '\t' || c == '\r';
}

static bool prv_is_edge_punctuation(char c) {
  return c == '.' || c == ',' || c == '!' || c == '?' || c == ';' || c == ':' ||
         c == '"' || c == '(' || c == ')';
}

static void prv_split(const char *text) {
  s_count = 0;
  int i = 0;
  while (text[i] && s_count < MAX_WORDS) {
    while (prv_is_space(text[i])) {
      i++;
    }
    if (!text[i]) {
      break;
    }
    Word *word = &s_words[s_count++];
    word->start = i;
    while (text[i] && !prv_is_space(text[i])) {
      i++;
    }
    word->length = i - word->start;
    word->used = false;
    int from = word->start;
    int to = i;
    while (from < to && prv_is_edge_punctuation(text[from])) {
      from++;
    }
    while (to > from && prv_is_edge_punctuation(text[to - 1])) {
      to--;
    }
    word->norm[0] = '\0';
    if (to - from < WORD_BYTES) {
      for (int k = 0; k < to - from; k++) {
        const char c = text[from + k];
        word->norm[k] = (c >= 'A' && c <= 'Z') ? c - 'A' + 'a' : c;
      }
      word->norm[to - from] = '\0';
    }
  }
}

// The word at index, or "" past either end.
static const char *prv_word(int index) {
  return (index >= 0 && index < s_count) ? s_words[index].norm : "";
}

static bool prv_is(int index, const char *word) {
  return strcmp(prv_word(index), word) == 0;
}

static bool prv_free(int index) {
  return index >= 0 && index < s_count && !s_words[index].used;
}

static void prv_use(int from, int count) {
  for (int i = from; i < from + count && i < s_count; i++) {
    s_words[i].used = true;
  }
}

// Reads digits; returns how many, or 0.
static int prv_digits(const char *s, int *value) {
  int n = 0;
  *value = 0;
  while (s[n] >= '0' && s[n] <= '9' && n < 4) {
    *value = *value * 10 + (s[n] - '0');
    n++;
  }
  return n;
}

// "am", "a.m", "a.m." -> 1; "pm" and the like -> 2; anything else -> 0.
static int prv_meridiem(const char *s) {
  char letters[4];
  int n = 0;
  for (int i = 0; s[i]; i++) {
    if (s[i] == '.') {
      continue;
    }
    if (n == 2) {
      return 0;
    }
    letters[n++] = s[i];
  }
  if (n != 2 || letters[1] != 'm') {
    return 0;
  }
  return letters[0] == 'a' ? 1 : (letters[0] == 'p' ? 2 : 0);
}

static const char *const s_number_words[] = {
  "zero", "one", "two", "three", "four", "five", "six", "seven", "eight",
  "nine", "ten", "eleven", "twelve",
};

// A count: digits, a number word up to twelve, or "a"/"an" for one.
static bool prv_count(const char *s, int *value) {
  int n = prv_digits(s, value);
  if (n > 0 && s[n] == '\0') {
    return true;
  }
  if (strcmp(s, "a") == 0 || strcmp(s, "an") == 0) {
    *value = 1;
    return true;
  }
  for (int i = 0; i <= 12; i++) {
    if (strcmp(s, s_number_words[i]) == 0) {
      *value = i;
      return true;
    }
  }
  return false;
}

static const char *const s_weekdays[] = {
  "sunday", "monday", "tuesday", "wednesday", "thursday", "friday", "saturday",
};

static const char *const s_months[] = {
  "january", "february", "march", "april", "may", "june", "july", "august",
  "september", "october", "november", "december",
};

// 1 to 12 for a month's name or its first three letters ("sept" too), or 0.
static int prv_month(const char *s) {
  for (int i = 0; i < 12; i++) {
    if (strcmp(s, s_months[i]) == 0 ||
        (strlen(s) == 3 && strncmp(s, s_months[i], 3) == 0) ||
        (i == 8 && strcmp(s, "sept") == 0)) {
      return i + 1;
    }
  }
  return 0;
}

// A day of the month: "20", "20th", "1st", "2nd", "3rd".
static bool prv_day_of_month(const char *s, int *day) {
  const int n = prv_digits(s, day);
  if (n == 0 || n > 2 || *day < 1 || *day > 31) {
    return false;
  }
  const char *rest = s + n;
  return rest[0] == '\0' || strcmp(rest, "st") == 0 || strcmp(rest, "nd") == 0 ||
         strcmp(rest, "rd") == 0 || strcmp(rest, "th") == 0;
}

// ---------------------------------------------------------------------------
// What was found
// ---------------------------------------------------------------------------

enum { DAY_NONE, DAY_OFFSET, DAY_WEEKDAY, DAY_DATE };
enum { PART_NONE, PART_AM, PART_PM, PART_NIGHT };

typedef struct {
  bool has_time;
  int hour;
  int minute;
  bool bare;         // no am, pm or 24-hour sign: could be morning or evening
  int meridiem;      // 0, 1 (am) or 2 (pm), when written with the time

  int day_kind;
  int day_offset;    // DAY_OFFSET: days from today
  int weekday;       // DAY_WEEKDAY
  int month, mday;   // DAY_DATE

  int part;          // "in the morning", "tonight" and the like

  bool has_relative;
  int relative_minutes;
} Found;

// ---------------------------------------------------------------------------
// Patterns. Each looks at the words from index i, and on a match marks them
// used and returns true.
// ---------------------------------------------------------------------------

// "in 20 minutes", "in 2 hours", "in an hour and 30 minutes",
// "in half an hour", "in 3 days", "in a week".
static bool prv_match_relative(int i, Found *found) {
  if (!prv_is(i, "in") || !prv_free(i)) {
    return false;
  }
  if (prv_is(i + 1, "half") && (prv_is(i + 2, "an") || prv_is(i + 2, "a")) &&
      prv_is(i + 3, "hour")) {
    found->has_relative = true;
    found->relative_minutes = 30;
    prv_use(i, 4);
    return true;
  }
  int total_minutes = 0;
  int total_days = 0;
  int j = i + 1;
  int parts = 0;
  while (parts < 2) {
    int count;
    if (!prv_count(prv_word(j), &count)) {
      break;
    }
    const char *unit = prv_word(j + 1);
    if (!strcmp(unit, "minute") || !strcmp(unit, "minutes") || !strcmp(unit, "min") ||
        !strcmp(unit, "mins")) {
      total_minutes += count;
    } else if (!strcmp(unit, "hour") || !strcmp(unit, "hours") || !strcmp(unit, "hr") ||
               !strcmp(unit, "hrs")) {
      total_minutes += count * 60;
    } else if (!strcmp(unit, "day") || !strcmp(unit, "days")) {
      total_days += count;
    } else if (!strcmp(unit, "week") || !strcmp(unit, "weeks")) {
      total_days += count * 7;
    } else {
      break;
    }
    j += 2;
    parts++;
    // "and a half" after hours, or "and 30 minutes".
    if (prv_is(j, "and") && prv_is(j + 1, "a") && prv_is(j + 2, "half") &&
        (!strcmp(unit, "hour") || !strcmp(unit, "hours"))) {
      total_minutes += 30;
      j += 3;
      break;
    }
    if (prv_is(j, "and")) {
      int next;
      if (prv_count(prv_word(j + 1), &next)) {
        j++;
        continue;
      }
    }
    break;
  }
  if (parts == 0 || (total_minutes > 0 && total_days > 0) ||
      (total_minutes == 0 && total_days == 0)) {
    return false;
  }
  if (total_minutes > 0) {
    found->has_relative = true;
    found->relative_minutes = total_minutes;
  } else {
    if (found->day_kind != DAY_NONE) {
      return false;
    }
    found->day_kind = DAY_OFFSET;
    found->day_offset = total_days;
  }
  prv_use(i, j - i);
  return true;
}

// ---------------------------------------------------------------------------
// Times in words, as dictation sometimes writes them: "at three",
// "three pm", "three thirty", "at three-thirty", "half past three".
// ---------------------------------------------------------------------------

static const char *const s_teens[] = {
  "ten", "eleven", "twelve", "thirteen", "fourteen", "fifteen", "sixteen",
  "seventeen", "eighteen", "nineteen",
};

static const char *const s_tens[] = { "twenty", "thirty", "forty", "fifty" };

// "one" to "twelve" -> 1 to 12; anything else -> 0.
static int prv_hour_word(const char *s) {
  for (int i = 1; i <= 12; i++) {
    if (strcmp(s, s_number_words[i]) == 0) {
      return i;
    }
  }
  return 0;
}

// "one" to "nine" -> 1 to 9, or 0.
static int prv_unit_word(const char *s) {
  const int n = prv_hour_word(s);
  return n <= 9 ? n : 0;
}

// The minutes of a time in words, from "ten" to "fifty-nine", and "oh five":
// the word s, and maybe the word at next ("forty five", "oh five"; -1 for
// none). Returns how many words, or 0.
static int prv_minute_words(const char *s, int next, int *minute) {
  const char *dash = strchr(s, '-');
  for (int t = 0; t < 4; t++) {
    const int len = strlen(s_tens[t]);
    if (strncmp(s, s_tens[t], len) != 0) {
      continue;
    }
    if (s[len] == '\0') {
      // "forty", or "forty five"
      const int unit = prv_unit_word(prv_word(next));
      *minute = (t + 2) * 10 + unit;
      return unit ? 2 : 1;
    }
    if (dash == s + len && prv_unit_word(dash + 1)) {
      *minute = (t + 2) * 10 + prv_unit_word(dash + 1);   // "forty-five"
      return 1;
    }
    return 0;
  }
  for (int t = 0; t < 10; t++) {
    if (strcmp(s, s_teens[t]) == 0) {
      *minute = 10 + t;
      return 1;
    }
  }
  if ((strcmp(s, "oh") == 0 || strcmp(s, "o") == 0) && prv_unit_word(prv_word(next))) {
    *minute = prv_unit_word(prv_word(next));
    return 2;
  }
  return 0;
}

// Words that, after "at one" or "at two", show it is not a time ("at one of
// the shops", "at one point", "look at three options": a plural).
static bool prv_not_after_time(const char *s) {
  const int len = strlen(s);
  if (len > 2 && s[len - 1] == 's') {
    return true;
  }
  static const char *const words[] = {
    "of", "point", "time", "place", "a", "an", "the", "each", "per", "once", "or",
  };
  for (unsigned k = 0; k < sizeof(words) / sizeof(words[0]); k++) {
    if (strcmp(s, words[k]) == 0) {
      return true;
    }
  }
  return false;
}

// The hour as digits ("3") or a word ("three"), 1 to 12, or 0.
static int prv_hour_digits_or_word(const char *s) {
  int hour;
  const int n = prv_digits(s, &hour);
  if (n > 0) {
    return (s[n] == '\0' && hour >= 1 && hour <= 12) ? hour : 0;
  }
  return prv_hour_word(s);
}

// Fills in a time with no 24-hour sign: am/pm if said, else bare.
static void prv_set_found_time(Found *found, int hour, int minute, int meridiem) {
  found->has_time = true;
  found->minute = minute;
  found->meridiem = meridiem;
  if (meridiem) {
    found->hour = (hour % 12) + (meridiem == 2 ? 12 : 0);
    found->bare = false;
  } else {
    found->hour = hour;
    found->bare = true;
  }
}

// "half past three", "a quarter to four", "quarter after three", "ten past
// 3", "twenty-five to four", with or without "at" before and am/pm after.
// t is the first word after any "at". Minutes as a number ("ten to four")
// need "at" with "to", and a multiple of 5 or "minutes", so "bring five to
// ten chairs" stays a note and "at 8 to 10" is 8 o'clock.
static bool prv_match_past(int i, bool at, int t, Found *found) {
  int j = prv_is(t, "a") ? t + 1 : t;
  int minute = 0;
  bool number = false;
  bool number_odd = false;
  if (prv_is(j, "half") && j == t) {
    minute = 30;
  } else if (prv_is(j, "quarter")) {
    minute = 15;
  } else if (j == t) {
    // "ten", "twenty five", "5", maybe then "minutes"
    int n = prv_digits(prv_word(j), &minute);
    if (n > 0) {
      n = prv_word(j)[n] == '\0' ? 1 : 0;
    } else if ((minute = prv_unit_word(prv_word(j))) != 0) {
      n = 1;
    } else {
      n = prv_minute_words(prv_word(j), j + 1, &minute);
    }
    if (n == 0 || minute < 1 || minute > 29) {
      return false;
    }
    j += n - 1;
    if (prv_is(j + 1, "minutes") || prv_is(j + 1, "minute")) {
      j++;
    } else if (minute % 5 != 0) {
      number_odd = true;   // "eight to ten" is more likely a range
    }
    number = true;
  } else {
    return false;
  }
  const bool to = prv_is(j + 1, "to");
  if (!to && !prv_is(j + 1, "past") && !(minute != 30 && prv_is(j + 1, "after"))) {
    return false;
  }
  if (to && (minute == 30 || (number && (!at || number_odd)))) {
    return false;
  }
  int hour = prv_hour_digits_or_word(prv_word(j + 2));
  if (!hour) {
    return false;
  }
  if (to) {
    hour = hour == 1 ? 12 : hour - 1;
    minute = 60 - minute;
  }
  int end = j + 3;
  const int meridiem = prv_meridiem(prv_word(end));
  if (meridiem) {
    end++;
  }
  prv_set_found_time(found, hour, minute, meridiem);
  prv_use(i, end - i);
  return true;
}

// "three", "three pm", "three thirty", "three-thirty", "three o'clock". As
// with digits, the hour counts only after "at", or with am/pm or o'clock.
static bool prv_match_time_words(int i, bool at, int t, Found *found) {
  const char *word = prv_word(t);
  char hour_part[WORD_BYTES];
  strncpy(hour_part, word, sizeof(hour_part) - 1);
  hour_part[sizeof(hour_part) - 1] = '\0';
  char *dash = strchr(hour_part, '-');
  if (dash) {
    *dash = '\0';
  }
  const int hour = prv_hour_word(hour_part);
  if (!hour) {
    return false;
  }
  int minute = 0;
  int end = t + 1;
  bool has_minutes = false;
  if (dash) {
    // "three-thirty", "three-forty-five"
    if (prv_minute_words(dash + 1, -1, &minute) != 1) {
      return false;
    }
    has_minutes = true;
  } else {
    const int n = prv_minute_words(prv_word(t + 1), t + 2, &minute);
    if (n > 0) {
      has_minutes = true;
      end += n;
    }
  }
  const int meridiem = prv_meridiem(prv_word(end));
  bool oclock = false;
  if (meridiem) {
    end++;
  } else if (!has_minutes && (prv_is(end, "o'clock") || prv_is(end, "o’clock") ||
                              prv_is(end, "oclock"))) {
    oclock = true;
    end++;
  }
  if (!meridiem && !oclock) {
    if (!at || (!has_minutes && prv_not_after_time(prv_word(end)))) {
      return false;
    }
  }
  prv_set_found_time(found, hour, minute, meridiem);
  prv_use(i, end - i);
  return true;
}

// A clock time, with or without "at" before it.
static bool prv_match_time(int i, Found *found) {
  if (!prv_free(i)) {
    return false;
  }
  const bool at = prv_is(i, "at") && prv_free(i + 1);
  const int t = at ? i + 1 : i;
  const char *word = prv_word(t);

  if (!strcmp(word, "noon") || !strcmp(word, "midday") || !strcmp(word, "midnight")) {
    found->has_time = true;
    found->hour = strcmp(word, "midnight") == 0 ? 0 : 12;
    found->minute = 0;
    found->bare = false;
    prv_use(i, t - i + 1);
    return true;
  }

  if (prv_match_past(i, at, t, found)) {
    return true;
  }

  int hour;
  int n = prv_digits(word, &hour);
  if (n == 0) {
    return prv_match_time_words(i, at, t, found);
  }
  if (n > 2) {
    return false;
  }
  const bool leading_zero = n == 2 && word[0] == '0';
  const char *rest = word + n;
  int minute = 0;
  bool has_minutes = false;
  if ((rest[0] == ':' || (rest[0] == '.' && at)) && rest[1]) {
    int m;
    if (prv_digits(rest + 1, &m) != 2 || m > 59) {
      return false;
    }
    minute = m;
    has_minutes = true;
    rest += 3;
  }
  int meridiem = 0;
  int used = 1;
  if (rest[0]) {
    meridiem = prv_meridiem(rest);
    if (!meridiem) {
      return false;  // "8th", "20kg" and the like
    }
  } else if (prv_meridiem(prv_word(t + 1))) {
    meridiem = prv_meridiem(prv_word(t + 1));
    used = 2;
  }
  bool oclock = false;
  if (!meridiem && !has_minutes &&
      (prv_is(t + 1, "o'clock") || prv_is(t + 1, "o’clock") ||
       prv_is(t + 1, "oclock"))) {
    oclock = true;
    used = 2;
  }
  // A bare number is a time only after "at" or before "o'clock".
  if (!meridiem && !has_minutes && !at && !oclock) {
    return false;
  }
  if (meridiem ? (hour < 1 || hour > 12) : hour > 23) {
    return false;
  }
  found->has_time = true;
  found->minute = minute;
  found->meridiem = meridiem;
  if (meridiem) {
    found->hour = (hour % 12) + (meridiem == 2 ? 12 : 0);
    found->bare = false;
  } else {
    found->hour = hour;
    found->bare = hour >= 1 && hour <= 12 && !leading_zero;
  }
  prv_use(i, t - i + used);
  return true;
}

// "in the morning", "tonight" and the like.
static bool prv_match_part(int i, Found *found) {
  if (!prv_free(i)) {
    return false;
  }
  if (prv_is(i, "tonight")) {
    found->part = PART_NIGHT;
    prv_use(i, 1);
    return true;
  }
  if (prv_is(i, "at") && prv_is(i + 1, "night")) {
    found->part = PART_NIGHT;
    prv_use(i, 2);
    return true;
  }
  if ((prv_is(i, "in") && prv_is(i + 1, "the")) ||
      (prv_is(i, "this") && (i + 1 < s_count))) {
    const int w = prv_is(i, "in") ? i + 2 : i + 1;
    int part = PART_NONE;
    if (prv_is(w, "morning")) {
      part = PART_AM;
    } else if (prv_is(w, "afternoon") || prv_is(w, "evening")) {
      part = PART_PM;
    }
    if (part != PART_NONE) {
      found->part = part;
      prv_use(i, w - i + 1);
      return true;
    }
  }
  return false;
}

// "today", "tomorrow", "the day after tomorrow", "on Friday", "next Friday",
// "on December 20", "on the 20th of December".
static bool prv_match_day(int i, Found *found) {
  if (!prv_free(i)) {
    return false;
  }
  int j = i;
  if (prv_is(j, "on") || prv_is(j, "by")) {
    j++;
  }
  if (prv_is(j, "today")) {
    prv_use(i, j - i + 1);
    return true;  // changes nothing
  }
  if (prv_is(j, "tomorrow")) {
    found->day_kind = DAY_OFFSET;
    found->day_offset = 1;
    prv_use(i, j - i + 1);
    return true;
  }
  int k = prv_is(j, "the") ? j + 1 : j;
  if (prv_is(k, "day") && prv_is(k + 1, "after") && prv_is(k + 2, "tomorrow")) {
    found->day_kind = DAY_OFFSET;
    found->day_offset = 2;
    prv_use(i, k - i + 3);
    return true;
  }
  int w = (prv_is(j, "next") || prv_is(j, "this")) ? j + 1 : j;
  for (int d = 0; d < 7; d++) {
    if (prv_is(w, s_weekdays[d])) {
      found->day_kind = DAY_WEEKDAY;
      found->weekday = d;
      prv_use(i, w - i + 1);
      return true;
    }
  }
  // "December 20", "December 20th", "December the 20th"
  int month = prv_month(prv_word(j));
  if (month) {
    int d = prv_is(j + 1, "the") ? j + 2 : j + 1;
    int mday;
    if (prv_day_of_month(prv_word(d), &mday)) {
      found->day_kind = DAY_DATE;
      found->month = month;
      found->mday = mday;
      prv_use(i, d - i + 1);
      return true;
    }
    return false;
  }
  // "20 December", "the 20th of December"
  int mday;
  if (prv_day_of_month(prv_word(k), &mday)) {
    int m = prv_is(k + 1, "of") ? k + 2 : k + 1;
    month = prv_month(prv_word(m));
    if (month) {
      found->day_kind = DAY_DATE;
      found->month = month;
      found->mday = mday;
      prv_use(i, m - i + 1);
      return true;
    }
  }
  return false;
}

// ---------------------------------------------------------------------------
// Putting it together
// ---------------------------------------------------------------------------

static int prv_minutes(int days, int hour, int minute) {
  return days * 24 * 60 + hour * 60 + minute;
}

static void prv_set(WhenTime *at, int total_minutes) {
  int days = total_minutes / (24 * 60);
  int rest = total_minutes % (24 * 60);
  when_date(days, &at->year, &at->month, &at->day);
  at->hour = rest / 60;
  at->minute = rest % 60;
}

// Applies "tonight", "in the morning" and the like to a bare hour.
static void prv_apply_part(Found *found) {
  if (!found->has_time || !found->bare || found->part == PART_NONE) {
    return;
  }
  const int h = found->hour % 12;
  if (found->part == PART_AM) {
    found->hour = h;
  } else if (found->part == PART_NIGHT && found->hour == 12) {
    found->hour = 0;  // "midnight": the next one
  } else {
    found->hour = h + 12;
  }
  found->bare = false;
}

static void prv_make_title(const char *text, char *title, int title_size) {
  int out = 0;
  for (int i = 0; i < s_count; i++) {
    if (s_words[i].used) {
      continue;
    }
    if (out > 0 && out < title_size - 1) {
      title[out++] = ' ';
    }
    for (int k = 0; k < s_words[i].length && out < title_size - 1; k++) {
      title[out++] = text[s_words[i].start + k];
    }
  }
  // Punctuation left at the end (from "Call mum, tomorrow at 3.") goes.
  while (out > 0 && (prv_is_edge_punctuation(title[out - 1]) || title[out - 1] == '-')) {
    out--;
  }
  title[out] = '\0';
  if (out == 0) {
    strncpy(title, "Reminder", title_size - 1);
    title[title_size - 1] = '\0';
  } else if (title[0] >= 'a' && title[0] <= 'z') {
    title[0] = title[0] - 'a' + 'A';
  }
}

bool when_find(const char *text, WhenTime now, int default_minutes, int day_start,
               WhenTime *at, char *title, int title_size) {
  prv_split(text);
  Found found;
  memset(&found, 0, sizeof(found));

  // Relative times first, so "in 2 hours" isn't read as anything else; then
  // days, then times, then parts of the day. The first of each kind counts.
  for (int i = 0; i < s_count && !found.has_relative; i++) {
    prv_match_relative(i, &found);
  }
  for (int i = 0; i < s_count && found.day_kind == DAY_NONE; i++) {
    prv_match_day(i, &found);
  }
  for (int i = 0; i < s_count && !found.has_time && !found.has_relative; i++) {
    prv_match_time(i, &found);
  }
  for (int i = 0; i < s_count && found.part == PART_NONE && !found.has_relative; i++) {
    prv_match_part(i, &found);
  }

  const int today = when_days(now.year, now.month, now.day);
  const int now_minutes = prv_minutes(today, now.hour, now.minute);

  int result;
  if (found.has_relative) {
    result = now_minutes + found.relative_minutes;
  } else if (found.day_kind != DAY_NONE) {
    int day;
    if (found.day_kind == DAY_OFFSET) {
      day = today + found.day_offset;
    } else if (found.day_kind == DAY_WEEKDAY) {
      const int ahead = (found.weekday - when_weekday(now.year, now.month, now.day) + 7) % 7;
      day = today + (ahead == 0 ? 7 : ahead);
    } else {
      day = when_days(now.year, found.month, found.mday);
    }
    prv_apply_part(&found);
    if (found.has_time && found.bare) {
      // A daytime hour: the one in the 12 hours from day_start.
      found.hour %= 12;
      if (found.hour < day_start) {
        found.hour += 12;
      }
    }
    const int minutes = found.has_time ? found.hour * 60 + found.minute : default_minutes;
    result = day * 24 * 60 + minutes;
    if (found.day_kind == DAY_DATE && result <= now_minutes) {
      // That date has passed this year: next year's.
      day = when_days(now.year + 1, found.month, found.mday);
      result = day * 24 * 60 + minutes;
    }
  } else if (found.has_time) {
    prv_apply_part(&found);
    // The next time the clock shows it: today or tomorrow, morning or evening.
    result = -1;
    for (int d = 0; d <= 1 && result < 0; d++) {
      for (int pm = 0; pm <= (found.bare ? 1 : 0); pm++) {
        const int hour = found.bare ? (found.hour % 12) + pm * 12 : found.hour;
        const int candidate = prv_minutes(today + d, hour, found.minute);
        if (candidate > now_minutes && (result < 0 || candidate < result)) {
          result = candidate;
        }
      }
    }
  } else {
    return false;
  }

  prv_set(at, result);
  prv_make_title(text, title, title_size);
  return true;
}
