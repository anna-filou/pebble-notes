// Multi-tap typing, as on old phone keypads: tap 2 once for "a", twice for
// "b", three times for "c". Holding a key types its digit.
//
// Only the rules live here, with no Pebble calls, so they can be tested on a
// computer (test/t9-test.c). The screen and the touches are in keyboard.c.

#pragma once

#include <stdbool.h>

// The twelve keys, in reading order on a 3 x 4 keypad.
enum {
  T9_KEY_1, T9_KEY_2, T9_KEY_3,
  T9_KEY_4, T9_KEY_5, T9_KEY_6,
  T9_KEY_7, T9_KEY_8, T9_KEY_9,
  T9_KEY_SHIFT, T9_KEY_SPACE, T9_KEY_DELETE,
  T9_KEY_COUNT
};

// What the next letter will be.
typedef enum {
  T9_CASE_LOWER,   // abc
  T9_CASE_ONCE,    // Abc: the next letter only (set at the start of a sentence)
  T9_CASE_LOCKED,  // ABC: until shift is tapped again
} T9Case;

typedef struct {
  char *text;          // the typed text, always ending in '\0'
  int capacity;        // bytes available in text, including the '\0'
  int length;
  int pending_key;     // the key being tapped repeatedly, or -1
  int pending_index;   // which of its characters is showing
  bool pending_upper;  // the pending letter is a capital
  T9Case shift;
} T9;

// Starts with empty text, in a buffer of capacity bytes.
void t9_init(T9 *t9, char *buffer, int capacity);

// A short tap on a key. Returns false if nothing changed (the text is full).
bool t9_tap(T9 *t9, int key);

// A key held down: types its digit (the space key types 0); delete removes
// the last word. Returns false if nothing changed.
bool t9_hold(T9 *t9, int key);

// Accepts the pending character, so the next tap on the same key starts a
// new one. Called when the user pauses.
void t9_commit(T9 *t9);

// The characters a key types, in order ("abc" for 2). Empty for shift and
// delete.
const char *t9_key_letters(int key);

// The digit a key types when held, or '\0'.
char t9_key_digit(int key);
