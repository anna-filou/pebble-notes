// A touch keypad for typing a note: the clock strip, the end of the text, and
// twelve keys laid out as on a phone keypad. Typing rules are in t9.c.
//
//   Tap a key        its first letter; tap again for the next ("2 2" = b)
//   Hold a key       its digit (hold space for 0)
//   Shift            capital for the next letter, then all capitals, then off
//   Delete           the last character; hold to delete the last word
//   SELECT button    save
//   BACK button      leave without saving (press twice if text was typed)
//
// The touches come from the TouchService (developer.repebble.com/guides/
// events-and-services/touch). The window opts out of the system's touch
// navigation, which would otherwise turn taps into button presses.

#include "keyboard.h"
#include "t9.h"

#if defined(PBL_TOUCH)

#define KEYBOARD_MAX_BYTES 1000   // matches MAX_TEXT_BYTES in main.c

#define KEY_ROWS 4
#define KEY_COLUMNS 3
#define KEY_ROW_HEIGHT 36
// Round screens: the keypad is narrower and sits a little higher, inside the
// circle. Rectangular screens: full width, at the bottom.
#define ROUND_KEY_WIDTH 62
#define ROUND_KEYPAD_BOTTOM_SPACE 44
#define ROUND_TEXT_HEIGHT 30   // the line of text above the keypad

#define TEXT_LEFT PBL_IF_ROUND_ELSE(30, 10)
#define TEXT_LINES PBL_IF_ROUND_ELSE(1, 2)

#define HOLD_MS 500          // a touch this long is a hold
#define NEXT_LETTER_MS 1000  // after this pause, the next tap starts a new letter
#define DISCARD_PROMPT_MS 2500
#define TOUCH_SLOP 8         // a finger may wander this far off its key
#define SHOWN_BYTES 120      // more text than the lines above the keys can show

static Window *s_window;
static Layer *s_strip;
static Layer *s_text_layer;
static Layer *s_keys_layer;
static GRect s_keypad;           // where the keys are, in window coordinates

static KeyboardStripMaker s_make_strip;
static KeyboardDoneHandler s_done;

static char s_buffer[KEYBOARD_MAX_BYTES + 1];
static T9 s_t9;

static int s_down_key = -1;      // the key under the finger, or -1
static AppTimer *s_hold_timer;
static AppTimer *s_next_letter_timer;
static AppTimer *s_discard_timer;  // running while "Back again" shows

// ---------------------------------------------------------------------------
// Key positions
// ---------------------------------------------------------------------------

static GRect prv_key_rect(int key) {
  const int row = key / KEY_COLUMNS;
  const int column = key % KEY_COLUMNS;
  // Column edges at a third and two thirds, so the keys share the width.
  const int left = s_keypad.origin.x + s_keypad.size.w * column / KEY_COLUMNS;
  const int right = s_keypad.origin.x + s_keypad.size.w * (column + 1) / KEY_COLUMNS;
  return GRect(left, s_keypad.origin.y + row * KEY_ROW_HEIGHT, right - left,
               KEY_ROW_HEIGHT);
}

static int prv_key_at(GPoint point) {
  for (int key = 0; key < T9_KEY_COUNT; key++) {
    const GRect rect = prv_key_rect(key);
    if (grect_contains_point(&rect, &point)) {
      return key;
    }
  }
  return -1;
}

static bool prv_near_key(int key, GPoint point) {
  const GRect rect = prv_key_rect(key);
  return point.x >= rect.origin.x - TOUCH_SLOP &&
         point.x < rect.origin.x + rect.size.w + TOUCH_SLOP &&
         point.y >= rect.origin.y - TOUCH_SLOP &&
         point.y < rect.origin.y + rect.size.h + TOUCH_SLOP;
}

// ---------------------------------------------------------------------------
// Drawing
// ---------------------------------------------------------------------------

// The text: as much of its end as fits, then an underscore where the next
// letter goes.
static void prv_text_update_proc(Layer *layer, GContext *ctx) {
  const GRect bounds = layer_get_bounds(layer);
  const GFont font = fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD);
  // Gothic 24 draws its capitals 10 pixels below the top of the box; start
  // the box a little above the layer so the first line sits close to the
  // strip.
  const GRect box = GRect(TEXT_LEFT, -4, bounds.size.w - 2 * TEXT_LEFT, bounds.size.h + 4);
  graphics_context_set_text_color(ctx, GColorBlack);

  if (s_discard_timer) {
    graphics_draw_text(ctx, "Back again to discard", font, box,
                       GTextOverflowModeWordWrap,
                       PBL_IF_ROUND_ELSE(GTextAlignmentCenter, GTextAlignmentLeft), NULL);
    return;
  }

  static char shown[KEYBOARD_MAX_BYTES + 2];
  // Two lines hold well under SHOWN_BYTES, so start measuring there rather
  // than at the beginning of a long note.
  const char *start = s_t9.text;
  if (s_t9.length > SHOWN_BYTES) {
    start = s_t9.text + s_t9.length - SHOWN_BYTES;
    while (((uint8_t)*start & 0xC0) == 0x80) {
      start++;
    }
  }
  // The height of the lines there is room for.
  const char *lines = TEXT_LINES == 1 ? "Ag" : "Ag\nAg";
  const int max_height = graphics_text_layout_get_content_size(
      lines, font, box, GTextOverflowModeWordWrap, GTextAlignmentLeft).h;

  // Drop words from the front until the rest fits.
  while (true) {
    snprintf(shown, sizeof(shown), "%s_", start);
    const int height = graphics_text_layout_get_content_size(
        shown, font, box, GTextOverflowModeWordWrap, GTextAlignmentLeft).h;
    if (height <= max_height || *start == '\0') {
      break;
    }
    const char *space = strchr(start, ' ');
    if (space && space[1] != '\0') {
      start = space + 1;
    } else {
      // One long word: drop a character at a time.
      start++;
      while (((uint8_t)*start & 0xC0) == 0x80) {
        start++;
      }
    }
  }
  graphics_draw_text(ctx, shown, font, box, GTextOverflowModeWordWrap,
                     PBL_IF_ROUND_ELSE(GTextAlignmentCenter, GTextAlignmentLeft), NULL);
}

// Shift: an upward arrow, hollow (lower case), filled (a capital next) or
// filled with a bar under it (all capitals).
static void prv_draw_shift(GContext *ctx, GPoint center, GColor color) {
  GPoint points[] = {
    { 0, -10 }, { 10, 0 }, { 5, 0 }, { 5, 7 }, { -5, 7 }, { -5, 0 }, { -10, 0 },
  };
  GPathInfo info = { .num_points = ARRAY_LENGTH(points), .points = points };
  const int lift = (s_t9.shift == T9_CASE_LOCKED) ? 3 : 0;
  GPath *path = gpath_create(&info);
  gpath_move_to(path, GPoint(center.x, center.y - lift));
  graphics_context_set_fill_color(ctx, color);
  graphics_context_set_stroke_color(ctx, color);
  graphics_context_set_stroke_width(ctx, 2);
  if (s_t9.shift == T9_CASE_LOWER) {
    gpath_draw_outline(ctx, path);
  } else {
    gpath_draw_filled(ctx, path);
    gpath_draw_outline(ctx, path);
  }
  gpath_destroy(path);
  if (s_t9.shift == T9_CASE_LOCKED) {
    graphics_fill_rect(ctx, GRect(center.x - 5, center.y + 7, 11, 3), 0, GCornerNone);
  }
}

// Space: a wide bracket open at the top.
static void prv_draw_space(GContext *ctx, GPoint center, GColor color) {
  graphics_context_set_fill_color(ctx, color);
  graphics_fill_rect(ctx, GRect(center.x - 13, center.y + 3, 27, 2), 0, GCornerNone);
  graphics_fill_rect(ctx, GRect(center.x - 13, center.y - 3, 2, 8), 0, GCornerNone);
  graphics_fill_rect(ctx, GRect(center.x + 12, center.y - 3, 2, 8), 0, GCornerNone);
}

// Delete: a key shape pointing left, with a cross in it.
static void prv_draw_delete(GContext *ctx, GPoint center, GColor color) {
  GPoint points[] = {
    { -13, 0 }, { -6, -8 }, { 12, -8 }, { 12, 8 }, { -6, 8 },
  };
  GPathInfo info = { .num_points = ARRAY_LENGTH(points), .points = points };
  GPath *path = gpath_create(&info);
  gpath_move_to(path, center);
  graphics_context_set_stroke_color(ctx, color);
  graphics_context_set_stroke_width(ctx, 2);
  gpath_draw_outline(ctx, path);
  gpath_destroy(path);
  graphics_draw_line(ctx, GPoint(center.x - 1, center.y - 4), GPoint(center.x + 6, center.y + 3));
  graphics_draw_line(ctx, GPoint(center.x - 1, center.y + 3), GPoint(center.x + 6, center.y - 4));
}

static void prv_keys_update_proc(Layer *layer, GContext *ctx) {
  const GRect bounds = layer_get_bounds(layer);
  graphics_context_set_fill_color(ctx, GColorWhite);
  graphics_fill_rect(ctx, bounds, 0, GCornerNone);

  const GFont letter_font = fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD);
  const GFont digit_font = fonts_get_system_font(FONT_KEY_GOTHIC_14);
  const GPoint offset = layer_get_frame(layer).origin;
  const bool capitals = s_t9.shift != T9_CASE_LOWER;

  for (int key = 0; key < T9_KEY_COUNT; key++) {
    GRect rect = prv_key_rect(key);
    rect.origin.x -= offset.x;
    rect.origin.y -= offset.y;
    const bool pressed = key == s_down_key;
    const bool pending = key == s_t9.pending_key && s_down_key < 0;
    const GColor ink = pressed ? GColorWhite : GColorBlack;

    if (pressed) {
      graphics_context_set_fill_color(ctx, GColorBlack);
      graphics_fill_rect(ctx, rect, 0, GCornerNone);
    } else if (pending) {
      // Still choosing this key's letter: a heavy frame until the pause.
      graphics_context_set_stroke_color(ctx, GColorBlack);
      graphics_context_set_stroke_width(ctx, 3);
      graphics_draw_rect(ctx, grect_inset(rect, GEdgeInsets(2)));
    }

    const GPoint center = GPoint(rect.origin.x + rect.size.w / 2,
                                 rect.origin.y + rect.size.h / 2);
    if (key == T9_KEY_SHIFT) {
      prv_draw_shift(ctx, center, ink);
    } else if (key == T9_KEY_SPACE) {
      prv_draw_space(ctx, center, ink);
    } else if (key == T9_KEY_DELETE) {
      prv_draw_delete(ctx, center, ink);
    } else {
      char label[8];
      snprintf(label, sizeof(label), "%s", t9_key_letters(key));
      if (key == T9_KEY_1) {
        label[4] = '\0';  // ".,?!" (the key also types ' and -)
      } else if (capitals) {
        for (char *c = label; *c; c++) {
          *c = *c - 'a' + 'A';
        }
      }
      graphics_context_set_text_color(ctx, ink);
      // Capitals of Gothic 24 start 10 pixels below the top of the box and
      // are 14 tall, so the box starts 17 above the middle.
      graphics_draw_text(ctx, label, letter_font,
                         GRect(rect.origin.x, center.y - 17, rect.size.w, 30),
                         GTextOverflowModeFill, GTextAlignmentCenter, NULL);
    }

    // The digit a hold types, small, in the top right corner.
    const char digit = t9_key_digit(key);
    if (digit) {
      const char digit_text[2] = { digit, '\0' };
      graphics_context_set_text_color(ctx, ink);
      graphics_draw_text(ctx, digit_text, digit_font,
                         GRect(rect.origin.x + rect.size.w - 14, rect.origin.y - 2, 10, 16),
                         GTextOverflowModeFill, GTextAlignmentRight, NULL);
    }
  }

  // The grid: a line above each row and between the columns.
  graphics_context_set_stroke_color(ctx, GColorBlack);
  graphics_context_set_stroke_width(ctx, 1);
  const int left = s_keypad.origin.x - offset.x;
  const int right = left + s_keypad.size.w - 1;
  const int top = s_keypad.origin.y - offset.y;
  for (int row = 0; row <= KEY_ROWS; row++) {
    const int y = top + row * KEY_ROW_HEIGHT;
    if (row < KEY_ROWS || PBL_IF_ROUND_ELSE(true, false)) {
      graphics_draw_line(ctx, GPoint(left, y), GPoint(right, y));
    }
  }
  for (int column = PBL_IF_ROUND_ELSE(0, 1);
       column <= PBL_IF_ROUND_ELSE(KEY_COLUMNS, KEY_COLUMNS - 1); column++) {
    const int edge = left + s_keypad.size.w * column / KEY_COLUMNS;
    const int x = edge < right ? edge : right;
    graphics_draw_line(ctx, GPoint(x, top), GPoint(x, top + KEY_ROWS * KEY_ROW_HEIGHT));
  }
}

static void prv_redraw(void) {
  layer_mark_dirty(s_text_layer);
  layer_mark_dirty(s_keys_layer);
}

// ---------------------------------------------------------------------------
// Touches
// ---------------------------------------------------------------------------

// Typing again means the user doesn't want to leave after all.
static void prv_cancel_discard_prompt(void) {
  if (s_discard_timer) {
    app_timer_cancel(s_discard_timer);
    s_discard_timer = NULL;
  }
}

static void prv_next_letter(void *data) {
  s_next_letter_timer = NULL;
  t9_commit(&s_t9);
  prv_redraw();
}

static void prv_restart_next_letter_timer(void) {
  if (s_next_letter_timer) {
    app_timer_cancel(s_next_letter_timer);
    s_next_letter_timer = NULL;
  }
  if (s_t9.pending_key >= 0) {
    s_next_letter_timer = app_timer_register(NEXT_LETTER_MS, prv_next_letter, NULL);
  }
}

static void prv_cancel_hold(void) {
  if (s_hold_timer) {
    app_timer_cancel(s_hold_timer);
    s_hold_timer = NULL;
  }
}

static void prv_hold(void *data) {
  s_hold_timer = NULL;
  const int key = s_down_key;
  s_down_key = -1;  // the hold is the whole touch; lifting adds nothing
  if (t9_hold(&s_t9, key)) {
    // A tick, so the finger can lift: the hold has done its work.
    static const uint32_t tick[] = { 40 };
    vibes_enqueue_custom_pattern((VibePattern) { .durations = tick, .num_segments = 1 });
  }
  prv_restart_next_letter_timer();
  prv_cancel_discard_prompt();
  prv_redraw();
}

static void prv_touch_handler(const TouchEvent *event, void *context) {
  const GPoint point = GPoint(event->x, event->y);
  switch (event->type) {
    case TouchEvent_Touchdown:
      prv_cancel_hold();
      s_down_key = prv_key_at(point);
      if (s_down_key >= 0) {
        s_hold_timer = app_timer_register(HOLD_MS, prv_hold, NULL);
      }
      prv_redraw();
      break;
    case TouchEvent_PositionUpdate:
      if (s_down_key >= 0 && !prv_near_key(s_down_key, point)) {
        // Slid off the key: no tap.
        prv_cancel_hold();
        s_down_key = -1;
        prv_redraw();
      }
      break;
    case TouchEvent_Liftoff:
      if (s_down_key >= 0 && s_hold_timer) {
        prv_cancel_hold();
        t9_tap(&s_t9, s_down_key);
        prv_restart_next_letter_timer();
        prv_cancel_discard_prompt();
      }
      s_down_key = -1;
      prv_redraw();
      break;
  }
}

// ---------------------------------------------------------------------------
// Buttons
// ---------------------------------------------------------------------------

static void prv_close(bool save) {
  t9_commit(&s_t9);
  KeyboardDoneHandler done = s_done;
  s_done = NULL;
  window_stack_remove(s_window, true);
  if (done) {
    done(save && s_t9.length > 0 ? s_t9.text : NULL);
  }
}

static void prv_select_click(ClickRecognizerRef recognizer, void *context) {
  prv_close(true);
}

static void prv_discard_prompt_over(void *data) {
  s_discard_timer = NULL;
  layer_mark_dirty(s_text_layer);
}

static void prv_back_click(ClickRecognizerRef recognizer, void *context) {
  if (s_t9.length == 0 || s_discard_timer) {
    prv_close(false);
    return;
  }
  // Text was typed: ask once more, so it isn't lost by accident.
  s_discard_timer = app_timer_register(DISCARD_PROMPT_MS, prv_discard_prompt_over, NULL);
  layer_mark_dirty(s_text_layer);
}

static void prv_click_config(void *context) {
  window_single_click_subscribe(BUTTON_ID_SELECT, prv_select_click);
  window_single_click_subscribe(BUTTON_ID_BACK, prv_back_click);
}

// ---------------------------------------------------------------------------
// The window
// ---------------------------------------------------------------------------

static void prv_load(Window *window) {
  Layer *root = window_get_root_layer(window);
  const GRect bounds = layer_get_bounds(root);

  s_strip = s_make_strip(root);

#if defined(PBL_ROUND)
  const int width = ROUND_KEY_WIDTH * KEY_COLUMNS;
  const int height = KEY_ROWS * KEY_ROW_HEIGHT;
  s_keypad = GRect((bounds.size.w - width) / 2,
                   bounds.size.h - ROUND_KEYPAD_BOTTOM_SPACE - height, width, height);
#else
  const int height = KEY_ROWS * KEY_ROW_HEIGHT;
  s_keypad = GRect(0, bounds.size.h - height, bounds.size.w, height);
#endif

  // On round screens the line of text sits just above the keypad, where the
  // screen is wide enough for it, whatever the height of the strip; on the
  // others, right under the strip.
#if defined(PBL_ROUND)
  const int text_top = s_keypad.origin.y - ROUND_TEXT_HEIGHT;
#else
  const int text_top = layer_get_frame(s_strip).size.h;
#endif
  s_text_layer = layer_create(GRect(0, text_top, bounds.size.w,
                                    s_keypad.origin.y - text_top));
  layer_set_update_proc(s_text_layer, prv_text_update_proc);
  layer_add_child(root, s_text_layer);

  s_keys_layer = layer_create(GRect(0, s_keypad.origin.y, bounds.size.w,
                                    bounds.size.h - s_keypad.origin.y));
  layer_set_update_proc(s_keys_layer, prv_keys_update_proc);
  layer_add_child(root, s_keys_layer);
}

static void prv_appear(Window *window) {
  // The touch sensor uses power: on only while the keypad is showing.
  touch_service_subscribe(prv_touch_handler, NULL);
}

static void prv_disappear(Window *window) {
  touch_service_unsubscribe();
  prv_cancel_hold();
  s_down_key = -1;
}

static void prv_unload(Window *window) {
  if (s_next_letter_timer) {
    app_timer_cancel(s_next_letter_timer);
    s_next_letter_timer = NULL;
  }
  if (s_discard_timer) {
    app_timer_cancel(s_discard_timer);
    s_discard_timer = NULL;
  }
  layer_destroy(s_keys_layer);
  layer_destroy(s_text_layer);
  layer_destroy(s_strip);
  s_strip = NULL;
  window_destroy(window);
  s_window = NULL;
  if (s_done) {
    // Closed some other way (the app is leaving): nothing saved.
    KeyboardDoneHandler done = s_done;
    s_done = NULL;
    done(NULL);
  }
}

bool keyboard_available(void) {
  return touch_service_is_enabled();
}

void keyboard_open(int max_bytes, KeyboardStripMaker make_strip, KeyboardDoneHandler done) {
  if (s_window) {
    return;
  }
  s_make_strip = make_strip;
  s_done = done;
  const int capacity = (max_bytes < KEYBOARD_MAX_BYTES ? max_bytes : KEYBOARD_MAX_BYTES) + 1;
  t9_init(&s_t9, s_buffer, capacity);
  s_down_key = -1;

  s_window = window_create();
  window_set_background_color(s_window, GColorWhite);
  window_set_touch_bridge_disabled(s_window, true);
  window_set_click_config_provider(s_window, prv_click_config);
  window_set_window_handlers(s_window, (WindowHandlers) {
    .load = prv_load,
    .appear = prv_appear,
    .disappear = prv_disappear,
    .unload = prv_unload,
  });
  window_stack_push(s_window, true);
}

void keyboard_minute_tick(void) {
  if (s_strip) {
    layer_mark_dirty(s_strip);
  }
}

#else

// Watches without a touchscreen: no keypad.
bool keyboard_available(void) {
  return false;
}

void keyboard_open(int max_bytes, KeyboardStripMaker make_strip, KeyboardDoneHandler done) {
}

void keyboard_minute_tick(void) {
}

#endif
