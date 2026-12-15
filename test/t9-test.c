// Tests for the multi-tap rules in src/c/t9.c. Run on a computer:
//   gcc -Wall -I src/c -o /tmp/t9-test test/t9-test.c src/c/t9.c && /tmp/t9-test

#include <stdio.h>
#include <string.h>

#include "t9.h"

static int s_failures;
static int s_tests;

static void prv_expect(const char *name, const char *got, const char *want) {
  s_tests++;
  if (strcmp(got, want) != 0) {
    s_failures++;
    printf("FAIL %s: got \"%s\", want \"%s\"\n", name, got, want);
  }
}

// Types a script: a digit taps that key, '_' taps space, '<' taps delete,
// '^' taps shift, '|' is a pause, 'H' followed by a digit holds that key,
// 'W' holds delete.
static void prv_type(T9 *t9, const char *script) {
  static const int keys[] = {
    T9_KEY_SPACE, T9_KEY_1, T9_KEY_2, T9_KEY_3, T9_KEY_4,
    T9_KEY_5, T9_KEY_6, T9_KEY_7, T9_KEY_8, T9_KEY_9,
  };
  for (const char *c = script; *c; c++) {
    if (*c >= '0' && *c <= '9') {
      t9_tap(t9, keys[*c - '0']);
    } else if (*c == '_') {
      t9_tap(t9, T9_KEY_SPACE);
    } else if (*c == '<') {
      t9_tap(t9, T9_KEY_DELETE);
    } else if (*c == '^') {
      t9_tap(t9, T9_KEY_SHIFT);
    } else if (*c == '|') {
      t9_commit(t9);
    } else if (*c == 'H') {
      c++;
      t9_hold(t9, keys[*c - '0']);
    } else if (*c == 'W') {
      t9_hold(t9, T9_KEY_DELETE);
    }
  }
}

static const char *prv_run(const char *script, int capacity) {
  static char buffer[200];
  T9 t9;
  t9_init(&t9, buffer, capacity);
  prv_type(&t9, script);
  return buffer;
}

int main(void) {
  prv_expect("first letter is a capital", prv_run("44|444", 200), "Hi");
  prv_expect("cycles through a key's letters", prv_run("2222", 200), "A");
  prv_expect("another key accepts the letter", prv_run("2223", 200), "Cd");
  prv_expect("a pause accepts the letter", prv_run("2|2", 200), "Aa");
  prv_expect("capital after a full stop", prv_run("44|444|1_2", 200), "Hi. A");
  prv_expect("capital after a question mark", prv_run("2|111_2", 200), "A? A");
  prv_expect("no capital after a comma", prv_run("2|11_2", 200), "A, a");
  prv_expect("shift once", prv_run("2|^2|2", 200), "AAa");
  prv_expect("shift twice locks", prv_run("2|^^2|2|^2", 200), "AAAa");
  prv_expect("shift goes round: capital, locked, lower case", prv_run("^^^2|2", 200), "Aa");
  prv_expect("shift turns off the sentence capital", prv_run("^^2", 200), "a");
  prv_expect("delete takes back a pending letter", prv_run("22<", 200), "");
  prv_expect("delete removes a character", prv_run("2|3|<", 200), "A");
  prv_expect("deleting to the start brings the capital back", prv_run("2<2", 200), "A");
  prv_expect("holding types the digit", prv_run("H2H0H9", 200), "209");
  prv_expect("a digit uses up the sentence capital", prv_run("H2_2", 200), "2 a");
  prv_expect("holding delete removes a word", prv_run("2|_3|_4|W", 200), "A d ");
  prv_expect("holding delete removes the space too", prv_run("2|_3|_W", 200), "A ");
  prv_expect("holding delete twice", prv_run("2|_3|_WW", 200), "");
  prv_expect("the text stops at its capacity", prv_run("2|2|2|2|2", 4), "Aaa");
  prv_expect("cycling still works when full", prv_run("2|2|22", 4), "Aab");
  prv_expect("space after space", prv_run("2__2", 200), "A  a");

  // Deleting removes a whole character of several bytes.
  {
    char buffer[20];
    T9 t9;
    t9_init(&t9, buffer, sizeof(buffer));
    strcpy(buffer, "caf\xC3\xA9");  // café
    t9.length = strlen(buffer);
    t9_tap(&t9, T9_KEY_DELETE);
    prv_expect("deletes an accented letter whole", buffer, "caf");
  }

  printf("%d of %d tests passed\n", s_tests - s_failures, s_tests);
  return s_failures ? 1 : 0;
}
