// Multi-tap typing rules. See t9.h.

#include "t9.h"

#include <string.h>

static const char *const KEY_LETTERS[T9_KEY_COUNT] = {
  ".,?!'-", "abc", "def",
  "ghi", "jkl", "mno",
  "pqrs", "tuv", "wxyz",
  "", " ", "",
};

static const char KEY_DIGITS[T9_KEY_COUNT] = {
  '1', '2', '3',
  '4', '5', '6',
  '7', '8', '9',
  '\0', '0', '\0',
};

const char *t9_key_letters(int key) {
  return (key >= 0 && key < T9_KEY_COUNT) ? KEY_LETTERS[key] : "";
}

char t9_key_digit(int key) {
  return (key >= 0 && key < T9_KEY_COUNT) ? KEY_DIGITS[key] : '\0';
}

static char prv_upper(char c) {
  return (c >= 'a' && c <= 'z') ? (char)(c - 'a' + 'A') : c;
}

// True at the start of the text or of a sentence: there the next letter is
// a capital unless the user says otherwise.
static bool prv_at_sentence_start(const T9 *t9) {
  int i = t9->length;
  if (i == 0) {
    return true;
  }
  if (t9->text[i - 1] != ' ' && t9->text[i - 1] != '\n') {
    return false;
  }
  while (i > 0 && (t9->text[i - 1] == ' ' || t9->text[i - 1] == '\n')) {
    i--;
  }
  if (i == 0) {
    return true;
  }
  const char c = t9->text[i - 1];
  return c == '.' || c == '?' || c == '!';
}

static void prv_update_auto_shift(T9 *t9) {
  if (t9->shift == T9_CASE_LOWER && prv_at_sentence_start(t9)) {
    t9->shift = T9_CASE_ONCE;
  }
}

static bool prv_append(T9 *t9, char c) {
  if (t9->length + 1 >= t9->capacity) {
    return false;
  }
  t9->text[t9->length++] = c;
  t9->text[t9->length] = '\0';
  return true;
}

void t9_init(T9 *t9, char *buffer, int capacity) {
  t9->text = buffer;
  t9->capacity = capacity;
  t9->length = 0;
  t9->text[0] = '\0';
  t9->pending_key = -1;
  t9->pending_index = 0;
  t9->pending_upper = false;
  t9->shift = T9_CASE_LOWER;
  prv_update_auto_shift(t9);
}

void t9_commit(T9 *t9) {
  t9->pending_key = -1;
  t9->pending_index = 0;
}

// Removes the last character, which may take several bytes (accented
// letters and emoji, from dictation or the phone).
static bool prv_delete_char(T9 *t9) {
  if (t9->length == 0) {
    return false;
  }
  int i = t9->length - 1;
  while (i > 0 && ((unsigned char)t9->text[i] & 0xC0) == 0x80) {
    i--;
  }
  t9->length = i;
  t9->text[i] = '\0';
  return true;
}

static void prv_after_delete(T9 *t9) {
  // Back at the start of a sentence: capital again. Elsewhere, a capital
  // the text no longer calls for is dropped.
  if (t9->shift == T9_CASE_ONCE && !prv_at_sentence_start(t9)) {
    t9->shift = T9_CASE_LOWER;
  }
  prv_update_auto_shift(t9);
}

bool t9_tap(T9 *t9, int key) {
  if (key < 0 || key >= T9_KEY_COUNT) {
    return false;
  }

  if (key == T9_KEY_SHIFT) {
    t9_commit(t9);
    t9->shift = (t9->shift == T9_CASE_LOWER) ? T9_CASE_ONCE
              : (t9->shift == T9_CASE_ONCE) ? T9_CASE_LOCKED
              : T9_CASE_LOWER;
    return true;
  }

  if (key == T9_KEY_DELETE) {
    // A character still being chosen is simply taken back.
    t9_commit(t9);
    const bool changed = prv_delete_char(t9);
    prv_after_delete(t9);
    return changed;
  }

  const char *letters = KEY_LETTERS[key];
  const int count = strlen(letters);

  if (key == t9->pending_key && count > 1) {
    // The same key again: the next of its characters replaces the last one.
    t9->pending_index = (t9->pending_index + 1) % count;
    const char c = letters[t9->pending_index];
    t9->text[t9->length - 1] = t9->pending_upper ? prv_upper(c) : c;
    return true;
  }

  t9_commit(t9);
  const bool upper = t9->shift != T9_CASE_LOWER;
  if (!prv_append(t9, upper ? prv_upper(letters[0]) : letters[0])) {
    return false;
  }
  if (key == T9_KEY_SPACE) {
    // A space is done at once; it may start a new sentence.
    prv_update_auto_shift(t9);
    return true;
  }
  t9->pending_key = key;
  t9->pending_index = 0;
  t9->pending_upper = upper;
  if (key != T9_KEY_1 && t9->shift == T9_CASE_ONCE) {
    t9->shift = T9_CASE_LOWER;  // used up by this letter
  }
  return true;
}

bool t9_hold(T9 *t9, int key) {
  if (key < 0 || key >= T9_KEY_COUNT) {
    return false;
  }
  t9_commit(t9);

  if (key == T9_KEY_DELETE) {
    // Delete the last word and the spaces after it.
    bool changed = false;
    while (t9->length > 0 && t9->text[t9->length - 1] == ' ') {
      changed = prv_delete_char(t9) || changed;
    }
    while (t9->length > 0 && t9->text[t9->length - 1] != ' ' &&
           t9->text[t9->length - 1] != '\n') {
      changed = prv_delete_char(t9) || changed;
    }
    prv_after_delete(t9);
    return changed;
  }

  const char digit = KEY_DIGITS[key];
  if (digit == '\0') {
    return false;
  }
  if (!prv_append(t9, digit)) {
    return false;
  }
  if (t9->shift == T9_CASE_ONCE) {
    t9->shift = T9_CASE_LOWER;  // "2nd", not "2Nd"
  }
  return true;
}
