// The reminder screen. See reminder_screen.h.

#include "reminder_screen.h"

#define TEXT_LEFT PBL_IF_ROUND_ELSE(16, 10)  // same left edge as the rest of the app
#define TITLE_BYTES 200

static Window *s_window;
static BitmapLayer *s_icon_layer;  // a bell, as on notifications
static GBitmap *s_icon;
static TextLayer *s_label;   // "Create reminder?"
static TextLayer *s_when;    // "Today 20:00"
static TextLayer *s_title;   // "Take pills"
static ActionBarLayer *s_action_bar;
static GBitmap *s_icon_check;
static GBitmap *s_icon_note;

static WhenTime s_at;
static char s_when_text[40];
static char s_title_text[TITLE_BYTES];
static ReminderChoiceHandler s_done;

static const char *const s_weekdays[] = { "Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat" };
static const char *const s_months[] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                        "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };

// "Today 20:00", "Tomorrow 8:00 PM", "Fri 18 Dec 15:00", "Sun 3 Jan 2027 10:00"
static void prv_format_when(void) {
  const time_t now = time(NULL);
  const struct tm *local = localtime(&now);
  const int today = when_days(local->tm_year + 1900, local->tm_mon + 1, local->tm_mday);
  const int day = when_days(s_at.year, s_at.month, s_at.day);

  char day_text[24];
  if (day == today) {
    snprintf(day_text, sizeof(day_text), "Today");
  } else if (day == today + 1) {
    snprintf(day_text, sizeof(day_text), "Tomorrow");
  } else if (s_at.year == local->tm_year + 1900) {
    snprintf(day_text, sizeof(day_text), "%s %d %s",
             s_weekdays[when_weekday(s_at.year, s_at.month, s_at.day)], s_at.day,
             s_months[s_at.month - 1]);
  } else {
    snprintf(day_text, sizeof(day_text), "%s %d %s %d",
             s_weekdays[when_weekday(s_at.year, s_at.month, s_at.day)], s_at.day,
             s_months[s_at.month - 1], s_at.year);
  }

  char time_text[12];
  if (clock_is_24h_style()) {
    snprintf(time_text, sizeof(time_text), "%02d:%02d", s_at.hour, s_at.minute);
  } else {
    const int hour = s_at.hour % 12 == 0 ? 12 : s_at.hour % 12;
    snprintf(time_text, sizeof(time_text), "%d:%02d %s", hour, s_at.minute,
             s_at.hour < 12 ? "AM" : "PM");
  }
  snprintf(s_when_text, sizeof(s_when_text), "%s %s", day_text, time_text);
}

static void prv_choose(ReminderChoice choice) {
  if (s_done) {
    s_done(choice);
  }
  // A screen opened by the choice ("Reminder set") slides in over this one,
  // which then goes without a second animation.
  window_stack_remove(s_window, window_stack_get_top_window() == s_window);
}

static void prv_select_click(ClickRecognizerRef recognizer, void *context) {
  prv_choose(REMINDER_SET);
}

static void prv_down_click(ClickRecognizerRef recognizer, void *context) {
  prv_choose(REMINDER_AS_NOTE);
}

static void prv_click_config(void *context) {
  window_single_click_subscribe(BUTTON_ID_SELECT, prv_select_click);
  window_single_click_subscribe(BUTTON_ID_DOWN, prv_down_click);
}

static TextLayer *prv_text(Layer *root, GRect frame, const char *font, const char *text) {
  TextLayer *layer = text_layer_create(frame);
  text_layer_set_font(layer, fonts_get_system_font(font));
  text_layer_set_text(layer, text);
  text_layer_set_background_color(layer, GColorClear);
  text_layer_set_overflow_mode(layer, GTextOverflowModeTrailingEllipsis);
  text_layer_set_text_alignment(layer, PBL_IF_ROUND_ELSE(GTextAlignmentCenter,
                                                         GTextAlignmentLeft));
  layer_add_child(root, text_layer_get_layer(layer));
  return layer;
}

static void prv_load(Window *window) {
  Layer *root = window_get_root_layer(window);
  const GRect bounds = layer_get_bounds(root);

  // Larger type on the large screens (emery, gabbro); on the others it
  // would leave room for a word or two of the title.
  const bool large = bounds.size.h >= 200;
  const int width = bounds.size.w - ACTION_BAR_WIDTH - 2 * TEXT_LEFT;

  int y = PBL_IF_ROUND_ELSE(16, 10);
  // The bell: Pebble's own notification icon (25 x 25, as on the timeline).
  s_icon = gbitmap_create_with_resource(RESOURCE_ID_REMINDER_ICON);
  const GSize icon_size = gbitmap_get_bounds(s_icon).size;
  const int icon_x = PBL_IF_ROUND_ELSE(TEXT_LEFT + (width - icon_size.w) / 2, TEXT_LEFT);
  s_icon_layer = bitmap_layer_create(GRect(icon_x, y, icon_size.w, icon_size.h));
  bitmap_layer_set_bitmap(s_icon_layer, s_icon);
  bitmap_layer_set_compositing_mode(s_icon_layer, GCompOpSet);
  layer_add_child(root, bitmap_layer_get_layer(s_icon_layer));
  y += icon_size.h + 2;
  // "Create reminder?": secondary, so smaller and regular weight.
  const int label_height = large ? 24 : 18;
  // On rectangular screens it may run up to the action bar, or it doesn't
  // fit on the small ones.
  const int label_width = PBL_IF_ROUND_ELSE(width, bounds.size.w - ACTION_BAR_WIDTH - TEXT_LEFT);
  s_label = prv_text(root, GRect(TEXT_LEFT, y, label_width, label_height + 6),
                     large ? FONT_KEY_GOTHIC_24 : FONT_KEY_GOTHIC_18, "Create reminder?");
  y += label_height + 2;
  // When: what to check, so bold.
  prv_format_when();
  s_when = prv_text(root, GRect(TEXT_LEFT, y, width, large ? 66 : 56),
                    large ? FONT_KEY_GOTHIC_28_BOLD : FONT_KEY_GOTHIC_24_BOLD, s_when_text);
  text_layer_set_overflow_mode(s_when, GTextOverflowModeWordWrap);
  y += text_layer_get_content_size(s_when).h + 6;
  // The title, as dictated.
  s_title = prv_text(root, GRect(TEXT_LEFT, y, width, bounds.size.h - y - 4),
                     large ? FONT_KEY_GOTHIC_28 : FONT_KEY_GOTHIC_24, s_title_text);
  text_layer_set_overflow_mode(s_title, GTextOverflowModeTrailingEllipsis);
#if defined(PBL_ROUND)
  // Lines follow the round edge, so none starts outside the screen.
  text_layer_enable_screen_text_flow_and_paging(s_title, 4);
#endif

  s_icon_check = gbitmap_create_with_resource(RESOURCE_ID_ICON_CHECK);
  s_icon_note = gbitmap_create_with_resource(RESOURCE_ID_ICON_NOTE);
  s_action_bar = action_bar_layer_create();
  action_bar_layer_set_click_config_provider(s_action_bar, prv_click_config);
  action_bar_layer_set_icon(s_action_bar, BUTTON_ID_SELECT, s_icon_check);
  action_bar_layer_set_icon(s_action_bar, BUTTON_ID_DOWN, s_icon_note);
  action_bar_layer_add_to_window(s_action_bar, window);
}

static void prv_unload(Window *window) {
  action_bar_layer_destroy(s_action_bar);
  gbitmap_destroy(s_icon_check);
  gbitmap_destroy(s_icon_note);
  bitmap_layer_destroy(s_icon_layer);
  gbitmap_destroy(s_icon);
  text_layer_destroy(s_label);
  text_layer_destroy(s_when);
  text_layer_destroy(s_title);
  window_destroy(window);
  s_window = NULL;
}

void reminder_screen_open(WhenTime at, const char *title, ReminderChoiceHandler done) {
  if (s_window) {
    return;
  }
  s_at = at;
  strncpy(s_title_text, title, sizeof(s_title_text) - 1);
  s_title_text[sizeof(s_title_text) - 1] = '\0';
  s_done = done;
  s_window = window_create();
  window_set_window_handlers(s_window, (WindowHandlers) {
    .load = prv_load,
    .unload = prv_unload,
  });
  window_stack_push(s_window, true);
}
