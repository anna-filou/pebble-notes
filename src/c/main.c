// Notes++ - voice notes on the watch, kept in step with the phone.
//
// The main screen lists the notes, in their order, under a strip that shows the
// time and the date. "+ New" starts dictation. Opening a note shows it in
// full; SELECT on it offers "Append (dictate)", "Push to top" and "Delete".
// Notes are listed in their own order (rank), not by date: new notes and
// pushed notes go to the top, and the phone can reorder them.
// On a touch screen, a keypad (keyboard.c) takes over if dictation fails or
// is cancelled.
// If a new note has a time in it ("Take pills at 8pm", when.c), the app offers
// to make it a timeline reminder instead (reminder_screen.c). The phone makes
// the pin; without the phone, the text is saved as a note.
//
// Notes can also be written, edited and deleted on the phone, in the app's
// settings page. The watch keeps its own copy of every note, so it works with
// the phone out of range; the two sides catch up whenever the app is open
// and the phone is connected. How that works is described at "Syncing with
// the phone" below and at the top of src/pkjs/index.js.
//
// Based on Notes+ by Derek Pomery.

#include <pebble.h>

#include "keyboard.h"
#include "reminder_screen.h"
#include "when.h"

// ---------------------------------------------------------------------------
// Limits (MAX_TEXT_BYTES must match the phone code in src/pkjs/index.js)
// ---------------------------------------------------------------------------

#define MAX_NOTES 100          // most notes the watch can hold
#define MAX_TEXT_BYTES 1000    // longest note, in bytes (1000 plain letters)

// How much note text the watch keeps, in bytes. Pebble Time 2, Pebble 2 Duo
// and Pebble Round 2 give each app 1 MB of storage; older watches give 4 KB,
// so there the limits are the ones Notes+ used. The large limit is set by the
// watch's working memory, not its storage: every note is held in memory while
// the app runs.
#define LARGE_STORAGE_TEXT_BUDGET 20000
#define SMALL_STORAGE_TEXT_BUDGET 3000
#define SMALL_STORAGE_MAX_NOTES 30

// ---------------------------------------------------------------------------
// Storage layout
// ---------------------------------------------------------------------------
//
// Each stored value holds at most 256 bytes, so a note is split across up to
// four values ("chunks"). A note lives in a numbered slot; slot N uses keys
// 100 + 4N to 100 + 4N + 3. The chunks hold, in order: the note's id (4
// bytes), the time it was last changed (4 bytes), its place in the list (4
// bytes), then its text. Versions before 1.4 had no place; their notes are
// converted the first time 1.4 runs (KEY_FORMAT).

#define CHUNK_SIZE PERSIST_DATA_MAX_LENGTH
#define CHUNKS_PER_NOTE 4      // 4 x 256 bytes is enough for 8 + 1000
#define NOTE_HEADER_BYTES 12
#define OLD_NOTE_HEADER_BYTES 8   // before 1.4: no place in the list
#define KEY_DELETED 2          // notes deleted here that the phone hasn't seen yet
#define KEY_INSTALL_ID 3       // a random number, made the first time the app runs
#define KEY_SHOW_DATE 4        // settings from the phone: show dates in the list
#define KEY_PREVIEW_LINES 5    // and how many lines of each note the list shows
#define KEY_FORMAT 6           // 2 once notes are stored with their place
#define KEY_REMINDERS 7        // settings from the phone: when to look for reminders
#define KEY_REMIND_DEFAULT 8   // and the time for a day without one (minutes)
#define KEY_DAY_START 9        // and the hour daytime starts, for "tomorrow at 2"
#define KEY_SYNCED 10          // the phone has every note changed up to this time
#define KEY_AFTER_NOTE 11      // settings from the phone: after Quick Launch makes a note
#define KEY_AFTER_REMINDER 12  // and after it sets a reminder
#define STORAGE_FORMAT 2
#define KEY_NOTE_BASE 100

#define MAX_DELETED 30         // deletions remembered until the phone has them

#define DICTATION_BUFFER 512
#define APPEND_SEPARATOR "\n"  // appended text starts on a new line

// ---------------------------------------------------------------------------
// Layout
// ---------------------------------------------------------------------------

// The strip at the top of every screen, with the time and the date, in black
// on white. The time uses the 24-point bold system font and the date the
// 24-point regular one, as in 3 Tasks. In both, digits and capitals are 14 pixels tall and start 10
// pixels below the top of their text box.
// That is on Pebble Time 2 only. On the smaller screens it would be as large
// as the notes, so they use the 18-point fonts: digits are 11 pixels tall and
// start 7 pixels down. Round screens use those too, and show the time alone.
#define STRIP_LARGE PBL_IF_ROUND_ELSE(false, PBL_DISPLAY_WIDTH >= 200)
#define STRIP_HEIGHT PBL_IF_ROUND_ELSE(26, STRIP_LARGE ? 28 : 22)
#define STRIP_TIME_FONT (STRIP_LARGE ? FONT_KEY_GOTHIC_24_BOLD : FONT_KEY_GOTHIC_18_BOLD)
#define STRIP_DATE_FONT (STRIP_LARGE ? FONT_KEY_GOTHIC_24 : FONT_KEY_GOTHIC_18)
#define STRIP_TEXT_BOX_HEIGHT 30
#define STRIP_DIGIT_HEIGHT (STRIP_LARGE ? 14 : 11)
#define STRIP_DIGIT_TOP (STRIP_LARGE ? 10 : 7)
#define TIME_DATE_GAP 6        // space between the time and the date's slash

// The list. The "+ New" row is short; a note's row fits its preview (1 to 3
// lines of the 24-point bold font, as set on the phone) and, if chosen, the
// date in the 18-point regular font.
// The black band of the highlighted row is its height plus the 1-pixel
// separator (40) on rectangular screens and its height (44) on round ones,
// starting a pixel higher there. Even bands let "+ New" sit exactly in the
// middle (measured on screenshots: 13 pixels above and below, 15 on round).
#define PLUS_ROW_HEIGHT PBL_IF_ROUND_ELSE(44, 39)
#define PLUS_BAND_EXTRA PBL_IF_ROUND_ELSE(2, 1)
// In GOTHIC_24_BOLD, "+ New" is 14 pixels tall and starts 11 pixels below
// the top of its text box (measured on screenshots).
#define NEW_TEXT_HEIGHT 14
#define NEW_TEXT_TOP 11
#define PREVIEW_LINE_HEIGHT 24   // one line of the 24-point font
#define ROW_TEXT_TOP (-2)        // the text box starts a little above the row
#define ROW_BOTTOM_SPACE 10      // space under the last line
#define DATE_LINE_HEIGHT 20      // the date's line, under the preview
#define PREVIEW_BYTES 160        // enough text for three lines

// Left edge of text. The stock menu starts its text 11 pixels in; the clock
// and the note screen use the same edge. Round screens centre their text.
#define TEXT_LEFT PBL_IF_ROUND_ELSE(22, 10)

// The note screen's hint that SELECT opens a menu: a black half circle on the
// right edge, level with the button, as on the system's timeline pins.
#define MENU_HINT_RADIUS 9

// ---------------------------------------------------------------------------
// Messages between the watch and the phone (must match src/pkjs/index.js)
// ---------------------------------------------------------------------------

enum {
  CMD_HELLO = 1,    // phone -> watch: the phone is ready; send your notes
  CMD_BEGIN = 2,    // watch -> phone: the watch's notes follow
  CMD_NOTE = 3,     // watch -> phone: one note
  CMD_DELETED = 4,  // watch -> phone: a note deleted on the watch
  CMD_END = 5,      // watch -> phone: that was all
  CMD_PUT = 6,      // phone -> watch: add this note, or replace it
  CMD_REMOVE = 7,   // phone -> watch: delete this note, or take it off the watch
  CMD_DONE = 8,     // phone -> watch: no more changes; we are in step
  CMD_REMIND = 9,   // watch -> phone: make this reminder
  CMD_REMINDED = 10,  // phone -> watch: COUNT says how it went (REMINDED_...)
};

// How a reminder went (COUNT in CMD_REMINDED)
enum { REMINDED_FAILED = 0, REMINDED_OK = 1, REMINDED_NOT_ALLOWED = 2 };

// When dictation looks for a reminder (a setting on the phone)
enum { REMINDERS_OFF = 0, REMINDERS_QUICK_LAUNCH = 1, REMINDERS_EVERYWHERE = 2 };
// What Quick Launch does once the note is saved or the reminder set.
enum { AFTER_SHOW_LIST = 0, AFTER_OPEN_NOTE = 1, AFTER_CLOSE = 2 };
#define REMIND_WAIT_MS 8000    // how long to wait for the phone to make one
#define EXIT_WAIT_MS 3000      // how long a closing app waits for the sync

#define INBOX_SIZE 1200        // fits one full note and its details
#define OUTBOX_SIZE 1200
#define SEND_RETRIES 5
#define REPLY_TIMEOUT_MS 10000 // give up waiting for the phone after this

// ---------------------------------------------------------------------------
// State
// ---------------------------------------------------------------------------

typedef struct {
  uint32_t id;       // when the note was created (its date); also its name on the phone
  uint32_t changed;  // when it was last changed, on either side
  uint32_t rank;     // its place in the list: the highest is at the top
  int slot;          // where it is stored
  char *text;
} Note;

// A note deleted on the watch, or moved to the phone only (when = 0): taken
// off the watch to make room, but kept on the phone.
typedef struct {
  uint32_t id;
  uint32_t when;
} Deleted;
#define MOVED_TO_PHONE 0

static Note s_notes[MAX_NOTES];   // in list order: highest rank first
static int s_count;
static int s_max_notes;
static int s_text_budget;

static Deleted s_deleted[MAX_DELETED];  // oldest first
static int s_deleted_count;
static uint32_t s_synced;         // the phone has every note changed up to this

// Tells the phone whether this is the same copy of the app it synced with
// before. If the app is removed and installed again its notes are gone; a new
// number stops the phone from taking that as "every note was deleted".
static uint32_t s_install_id;

// Settings from the phone.
static bool s_show_date = false;
static int s_preview_lines = 2;
static int s_reminders = REMINDERS_EVERYWHERE;
static int s_remind_default = 10 * 60;  // 10:00
static int s_day_start = 9;             // "tomorrow at 2" is 14:00
static int s_after_note = AFTER_SHOW_LIST;
static int s_after_reminder = AFTER_SHOW_LIST;

static Window *s_main_window;
static Layer *s_main_strip;
static MenuLayer *s_menu;

static Window *s_note_window;
static Layer *s_note_strip;
static ScrollLayer *s_scroll;
static TextLayer *s_note_header;
static TextLayer *s_note_body;
static Layer *s_menu_hint;         // the half circle by the SELECT button
static uint32_t s_note_id;        // the note on screen
static char s_header_text[40];

static DictationSession *s_dictation;
static bool s_dictation_active;
static bool s_dictating_new;      // true: a new note; false: append to s_note_id
static bool s_quick_launch;       // this dictation was started by Quick Launch
static bool s_from_quick_launch;  // the text being saved came from Quick Launch

static ActionMenuLevel *s_action_root;
static int s_chosen_action;
enum { ACTION_NONE, ACTION_APPEND, ACTION_TOP, ACTION_DELETE };

static void prv_request_sync(void);
static void prv_show_message(const char *text);
static void prv_notes_changed(void);
static void prv_send_reminder(void);
static bool prv_reminder_sent(void);
static bool prv_reminder_failed(void);

// ---------------------------------------------------------------------------
// Text helpers
// ---------------------------------------------------------------------------

// The longest start of text, at most max_bytes long, that doesn't cut a
// character in half. Accented letters and emoji take several bytes.
static int prv_fit_utf8(const char *text, int max_bytes) {
  int len = strlen(text);
  if (len <= max_bytes) {
    return len;
  }
  len = max_bytes;
  // Bytes 10xxxxxx continue a character; step back to the start of one.
  while (len > 0 && ((uint8_t)text[len] & 0xC0) == 0x80) {
    len--;
  }
  return len;
}

static void prv_format_time(uint32_t when, char *buffer, size_t size) {
  const time_t t = (time_t)when;
  strftime(buffer, size,
           clock_is_24h_style() ? "%d %b %Y  %H:%M" : "%d %b %Y  %I:%M %p",
           localtime(&t));
}

static int prv_find_note(uint32_t id) {
  for (int i = 0; i < s_count; i++) {
    if (s_notes[i].id == id) {
      return i;
    }
  }
  return -1;
}

static int prv_text_used(void) {
  int used = 0;
  for (int i = 0; i < s_count; i++) {
    used += NOTE_HEADER_BYTES + strlen(s_notes[i].text);
  }
  return used;
}

// ---------------------------------------------------------------------------
// Storage
// ---------------------------------------------------------------------------

static uint32_t prv_chunk_key(int slot, int chunk) {
  return KEY_NOTE_BASE + slot * CHUNKS_PER_NOTE + chunk;
}

static void prv_erase_slot(int slot, int from_chunk) {
  for (int c = from_chunk; c < CHUNKS_PER_NOTE; c++) {
    if (persist_exists(prv_chunk_key(slot, c))) {
      persist_delete(prv_chunk_key(slot, c));
    }
  }
}

static int prv_free_slot(void) {
  for (int slot = 0; slot < MAX_NOTES; slot++) {
    bool used = false;
    for (int i = 0; i < s_count && !used; i++) {
      used = s_notes[i].slot == slot;
    }
    if (!used) {
      return slot;
    }
  }
  return -1;
}

static bool prv_write_note(const Note *note) {
  const int text_len = strlen(note->text);
  const int total = NOTE_HEADER_BYTES + text_len;
  uint8_t *buffer = malloc(total);
  if (!buffer) {
    return false;
  }
  memcpy(buffer, &note->id, 4);
  memcpy(buffer + 4, &note->changed, 4);
  memcpy(buffer + 8, &note->rank, 4);
  memcpy(buffer + NOTE_HEADER_BYTES, note->text, text_len);

  bool ok = true;
  int offset = 0;
  int chunk = 0;
  while (offset < total && chunk < CHUNKS_PER_NOTE) {
    int len = total - offset;
    if (len > CHUNK_SIZE) {
      len = CHUNK_SIZE;
    }
    if (persist_write_data(prv_chunk_key(note->slot, chunk), buffer + offset,
                           len) < 0) {
      ok = false;
      break;
    }
    offset += len;
    chunk++;
  }
  free(buffer);
  prv_erase_slot(note->slot, chunk);  // leftovers from a longer version
  return ok;
}

static void prv_save_deleted(void) {
  if (s_deleted_count > 0) {
    persist_write_data(KEY_DELETED, s_deleted,
                       s_deleted_count * sizeof(Deleted));
  } else if (persist_exists(KEY_DELETED)) {
    persist_delete(KEY_DELETED);
  }
}

// Reads one slot into a new note. Returns false if the slot is empty.
// header_bytes is NOTE_HEADER_BYTES, or OLD_NOTE_HEADER_BYTES for notes
// stored before 1.4, which take their place from their date.
static bool prv_read_slot(int slot, Note *note, int header_bytes) {
  int total = 0;
  for (int c = 0; c < CHUNKS_PER_NOTE && persist_exists(prv_chunk_key(slot, c));
       c++) {
    total += persist_get_size(prv_chunk_key(slot, c));
  }
  if (total < header_bytes) {
    return false;
  }
  uint8_t *buffer = malloc(total);
  if (!buffer) {
    return false;
  }
  int offset = 0;
  for (int c = 0; c < CHUNKS_PER_NOTE && offset < total; c++) {
    const int n = persist_read_data(prv_chunk_key(slot, c), buffer + offset,
                                    total - offset);
    if (n <= 0) {
      break;
    }
    offset += n;
  }
  const int text_len = offset - header_bytes;
  char *text = text_len >= 0 ? malloc(text_len + 1) : NULL;
  if (!text) {
    free(buffer);
    return false;
  }
  memcpy(&note->id, buffer, 4);
  memcpy(&note->changed, buffer + 4, 4);
  if (header_bytes == NOTE_HEADER_BYTES) {
    memcpy(&note->rank, buffer + 8, 4);
  } else {
    note->rank = note->id;
  }
  memcpy(text, buffer + header_bytes, text_len);
  text[text_len] = '\0';
  note->text = text;
  note->slot = slot;
  free(buffer);
  return true;
}

// Puts a note in the list, in its place: highest rank first (the newest
// first, at equal ranks).
static void prv_insert_sorted(Note note) {
  int at = 0;
  while (at < s_count && (s_notes[at].rank > note.rank ||
                          (s_notes[at].rank == note.rank && s_notes[at].id > note.id))) {
    at++;
  }
  for (int i = s_count; i > at; i--) {
    s_notes[i] = s_notes[i - 1];
  }
  s_notes[at] = note;
  s_count++;
}

// Takes a note out of the list without deleting it (to move it).
static Note prv_take_out(int index) {
  const Note note = s_notes[index];
  for (int i = index; i < s_count - 1; i++) {
    s_notes[i] = s_notes[i + 1];
  }
  s_count--;
  return note;
}

// The rank that puts a note above all the others.
static uint32_t prv_top_rank(void) {
  const uint32_t now = (uint32_t)time(NULL);
  return (s_count > 0 && s_notes[0].rank >= now) ? s_notes[0].rank + 1 : now;
}

static void prv_load(void) {
  const bool old_format = persist_read_int(KEY_FORMAT) != STORAGE_FORMAT;
  s_count = 0;
  for (int slot = 0; slot < MAX_NOTES && s_count < MAX_NOTES; slot++) {
    Note note;
    if (prv_read_slot(slot, &note, old_format ? OLD_NOTE_HEADER_BYTES : NOTE_HEADER_BYTES)) {
      prv_insert_sorted(note);
    }
  }
  if (old_format) {
    // Stored by an earlier version: write every note again with its place.
    for (int i = 0; i < s_count; i++) {
      prv_write_note(&s_notes[i]);
    }
    persist_write_int(KEY_FORMAT, STORAGE_FORMAT);
  }
  if (persist_exists(KEY_INSTALL_ID)) {
    s_install_id = (uint32_t)persist_read_int(KEY_INSTALL_ID);
  } else {
    srand(time(NULL));
    s_install_id = ((uint32_t)rand() << 16) ^ (uint32_t)rand() ^ (uint32_t)time(NULL);
    persist_write_int(KEY_INSTALL_ID, (int32_t)s_install_id);
  }
  if (persist_exists(KEY_SHOW_DATE)) {
    s_show_date = persist_read_bool(KEY_SHOW_DATE);
  }
  if (persist_exists(KEY_PREVIEW_LINES)) {
    s_preview_lines = persist_read_int(KEY_PREVIEW_LINES);
  }
  if (persist_exists(KEY_REMINDERS)) {
    s_reminders = persist_read_int(KEY_REMINDERS);
  }
  if (persist_exists(KEY_REMIND_DEFAULT)) {
    s_remind_default = persist_read_int(KEY_REMIND_DEFAULT);
  }
  if (persist_exists(KEY_DAY_START)) {
    s_day_start = persist_read_int(KEY_DAY_START);
  }
  if (persist_exists(KEY_AFTER_NOTE)) {
    s_after_note = persist_read_int(KEY_AFTER_NOTE);
  }
  if (persist_exists(KEY_AFTER_REMINDER)) {
    s_after_reminder = persist_read_int(KEY_AFTER_REMINDER);
  }
  if (persist_exists(KEY_DELETED)) {
    const int size = persist_read_data(KEY_DELETED, s_deleted, sizeof(s_deleted));
    s_deleted_count = size > 0 ? size / (int)sizeof(Deleted) : 0;
  }
  if (persist_exists(KEY_SYNCED)) {
    s_synced = (uint32_t)persist_read_int(KEY_SYNCED);
  }
}

// Returns false only when the list is full of notes moved to the phone.
static bool prv_remember_deleted(uint32_t id, uint32_t when) {
  if (s_deleted_count == MAX_DELETED) {
    // Full: forget the oldest deletion. The phone still notices the note is
    // gone. A note moved to the phone is never forgotten: the phone would
    // take it as deleted.
    int oldest = 0;
    while (oldest < s_deleted_count && s_deleted[oldest].when == MOVED_TO_PHONE) {
      oldest++;
    }
    if (oldest == s_deleted_count) {
      return false;
    }
    memmove(&s_deleted[oldest], &s_deleted[oldest + 1],
            (s_deleted_count - oldest - 1) * sizeof(Deleted));
    s_deleted_count--;
  }
  s_deleted[s_deleted_count++] = (Deleted) { .id = id, .when = when };
  prv_save_deleted();
  return true;
}

static uint32_t prv_deleted_time(uint32_t id) {
  for (int i = 0; i < s_deleted_count; i++) {
    if (s_deleted[i].id == id) {
      return s_deleted[i].when;
    }
  }
  return 0;
}

// ---------------------------------------------------------------------------
// Changing notes
// ---------------------------------------------------------------------------
//
// Each returns NULL on success, or a message to show.

static void prv_remove_note(int index);

// Whether storing a note of len bytes (replacing the note at index, if any)
// stays within the watch's limits.
static bool prv_fits(int index, int len) {
  if (index < 0 && s_count >= s_max_notes) {
    return false;
  }
  int used_after = prv_text_used() + NOTE_HEADER_BYTES + len;
  if (index >= 0) {
    used_after -= NOTE_HEADER_BYTES + strlen(s_notes[index].text);
  }
  return used_after <= s_text_budget;
}

// Makes room for a note made or changed on the watch by moving the notes at
// the bottom of the list to the phone only: they leave the watch, the phone
// keeps them, and they come back when there is room. Only notes the phone
// already has (changed up to s_synced) can go, and never the note being
// stored or the one on screen.
// Returns false if there is still no room.
static bool prv_make_room(uint32_t id, int len) {
  while (!prv_fits(prv_find_note(id), len)) {
    int victim = -1;
    for (int i = s_count - 1; i >= 0 && victim < 0; i--) {
      const Note *note = &s_notes[i];
      if (note->id != id && !(s_note_window && note->id == s_note_id) &&
          note->changed <= s_synced) {
        victim = i;
      }
    }
    if (victim < 0 || !prv_remember_deleted(s_notes[victim].id, MOVED_TO_PHONE)) {
      return false;
    }
    prv_remove_note(victim);
  }
  return true;
}

// Adds or replaces a note. Used for new notes on the watch (make_room: true)
// and for notes sent from the phone, which sends only what fits.
static const char *prv_store_note(uint32_t id, uint32_t changed, uint32_t rank,
                                  const char *text, bool make_room) {
  const int len = prv_fit_utf8(text, MAX_TEXT_BYTES);
  if (make_room ? !prv_make_room(id, len) : !prv_fits(prv_find_note(id), len)) {
    return "Watch storage full.\nConnect your phone\nto make room.";
  }
  const int index = prv_find_note(id);
  char *copy = malloc(len + 1);
  if (!copy) {
    return "Out of memory.";
  }
  memcpy(copy, text, len);
  copy[len] = '\0';

  Note updated;
  if (index >= 0) {
    updated = prv_take_out(index);  // put back below, in its (new) place
    free(updated.text);
  } else {
    updated = (Note) { .id = id, .slot = prv_free_slot() };
  }
  updated.text = copy;
  updated.changed = changed;
  updated.rank = rank;
  prv_insert_sorted(updated);
  Note *note = &s_notes[prv_find_note(id)];
  if (!prv_write_note(note)) {
    return "Couldn’t save fully.\nStorage may be full.";
  }
  return NULL;
}

static void prv_remove_note(int index) {
  free(s_notes[index].text);
  prv_erase_slot(s_notes[index].slot, 0);
  for (int i = index; i < s_count - 1; i++) {
    s_notes[i] = s_notes[i + 1];
  }
  s_count--;
}

static const char *prv_add_note(const char *text) {
  // A new note is named after the time it was made. Two notes made in the
  // same second get the next free number instead.
  uint32_t id = (uint32_t)time(NULL);
  while (prv_find_note(id) >= 0 || prv_deleted_time(id) != 0) {
    id++;
  }
  const char *error = prv_store_note(id, (uint32_t)time(NULL), prv_top_rank(), text, true);
  if (!error) {
    prv_request_sync();
  }
  return error;
}

static const char *prv_append_note(uint32_t id, const char *text) {
  const int index = prv_find_note(id);
  if (index < 0) {
    return "Note not found.";
  }
  const char *old_text = s_notes[index].text;
  const int old_len = strlen(old_text);
  const int new_len = old_len + strlen(APPEND_SEPARATOR) + strlen(text);
  if (new_len > MAX_TEXT_BYTES) {
    return "Note is too long\nto append to.";
  }
  char *joined = malloc(new_len + 1);
  if (!joined) {
    return "Out of memory.";
  }
  snprintf(joined, new_len + 1, "%s%s%s", old_text, APPEND_SEPARATOR, text);
  const char *error = prv_store_note(id, (uint32_t)time(NULL), s_notes[index].rank, joined, true);
  free(joined);
  if (!error) {
    prv_request_sync();
  }
  return error;
}

static void prv_delete_note(uint32_t id) {
  const int index = prv_find_note(id);
  if (index < 0) {
    return;
  }
  prv_remove_note(index);
  prv_remember_deleted(id, (uint32_t)time(NULL));
  prv_request_sync();
}

// Moves a note to the top of the list. Its date stays as it is.
static bool prv_push_to_top(uint32_t id) {
  const int index = prv_find_note(id);
  if (index < 0) {
    return false;
  }
  Note note = prv_take_out(index);
  note.rank = prv_top_rank();
  note.changed = (uint32_t)time(NULL);
  prv_insert_sorted(note);
  if (!prv_write_note(&s_notes[0])) {
    return false;
  }
  prv_request_sync();
  return true;
}

// ---------------------------------------------------------------------------
// Syncing with the phone
// ---------------------------------------------------------------------------
//
// When the app opens, the phone says hello. The watch then sends every note
// it has, and the notes it has deleted since the last sync. The phone merges
// them with its own copy (where both sides changed a note, the later change
// wins), sends back what the watch is missing or should delete, and finishes
// with "done". Every change on the watch starts the same exchange again.
//
// The phone keeps every note; the watch holds the top of the list, as much as
// fits (s_max_notes notes, s_text_budget bytes). The phone sends only those,
// and takes the rest off the watch without deleting them. When a new note
// doesn't fit, the watch moves the bottom notes to the phone only itself
// (prv_make_room) and tells the phone in its list of deletions, with time 0.
// Notes come back to the watch when there is room again.
//
// The watch sends one message at a time and waits for each to arrive before
// sending the next.

typedef enum { SYNC_IDLE, SYNC_SENDING, SYNC_WAITING } SyncState;

static bool s_phone_ready;
static SyncState s_sync_state = SYNC_IDLE;
static bool s_sync_again;         // something changed mid-sync; sync once more
static int s_send_position;       // which message of the list goes next
static int s_send_count;          // notes in the list being sent
static int s_send_deleted;        // deletions in the list being sent
static int s_send_retries;
static uint32_t s_send_started;   // when BEGIN went: see s_synced
static AppTimer *s_retry_timer;
static AppTimer *s_reply_timer;

// ---------------------------------------------------------------------------
// Closing after Quick Launch
// ---------------------------------------------------------------------------
//
// When the settings say so, Quick Launch closes the app once the note is
// saved or the reminder set. It waits for a sync that is under way (so a new
// note reaches the phone now, not the next time the app opens), but no more
// than EXIT_WAIT_MS: the note is kept on the watch either way.

static bool s_exit_pending;
static AppTimer *s_exit_timer;

static void prv_exit(void *data) {
  s_exit_timer = NULL;
  window_stack_pop_all(true);
}

static void prv_exit_if_synced(void) {
  if (s_exit_pending && s_sync_state == SYNC_IDLE && s_exit_timer) {
    app_timer_reschedule(s_exit_timer, 0);
  }
}

static void prv_exit_after_sync(void) {
  if (s_exit_pending) {
    return;
  }
  s_exit_pending = true;
  s_exit_timer = app_timer_register(s_sync_state == SYNC_IDLE ? 0 : EXIT_WAIT_MS,
                                    prv_exit, NULL);
}

static void prv_sync_finished(void) {
  s_sync_state = SYNC_IDLE;
  if (s_reply_timer) {
    app_timer_cancel(s_reply_timer);
    s_reply_timer = NULL;
  }
  if (s_sync_again) {
    s_sync_again = false;
    prv_request_sync();
  }
  prv_send_reminder();
  prv_exit_if_synced();
}

static void prv_reply_timeout(void *data) {
  s_reply_timer = NULL;
  APP_LOG(APP_LOG_LEVEL_WARNING, "The phone did not answer");
  prv_sync_finished();
}

static void prv_send_next(void);

static void prv_retry(void *data) {
  s_retry_timer = NULL;
  prv_send_next();
}

static void prv_schedule_retry(void) {
  if (++s_send_retries > SEND_RETRIES) {
    APP_LOG(APP_LOG_LEVEL_WARNING, "Could not send notes to the phone");
    s_sync_again = false;
    prv_sync_finished();
    return;
  }
  if (!s_retry_timer) {
    s_retry_timer = app_timer_register(1000, prv_retry, NULL);
  }
}

// Message order: BEGIN (with the watch's room), one NOTE per note, one
// DELETED per deletion or note moved to the phone (time 0), END.
static void prv_send_next(void) {
  if (s_sync_state != SYNC_SENDING) {
    return;
  }
  DictionaryIterator *out;
  if (app_message_outbox_begin(&out) != APP_MSG_OK) {
    prv_schedule_retry();
    return;
  }
  const int pos = s_send_position;
  if (pos == 0) {
    s_send_count = s_count;
    s_send_deleted = s_deleted_count;
    s_send_started = (uint32_t)time(NULL);
    dict_write_int32(out, MESSAGE_KEY_CMD, CMD_BEGIN);
    dict_write_int32(out, MESSAGE_KEY_COUNT, s_send_count);
    dict_write_uint32(out, MESSAGE_KEY_INSTALL_ID, s_install_id);
    // How much the watch can hold, so the phone sends only what fits.
    dict_write_int32(out, MESSAGE_KEY_ROOM_NOTES, s_max_notes);
    dict_write_int32(out, MESSAGE_KEY_ROOM_BYTES, s_text_budget);
  } else if (pos <= s_send_count) {
    const Note *note = &s_notes[pos - 1];
    dict_write_int32(out, MESSAGE_KEY_CMD, CMD_NOTE);
    dict_write_uint32(out, MESSAGE_KEY_NOTE_ID, note->id);
    dict_write_uint32(out, MESSAGE_KEY_NOTE_TIME, note->changed);
    dict_write_uint32(out, MESSAGE_KEY_NOTE_RANK, note->rank);
    dict_write_cstring(out, MESSAGE_KEY_NOTE_TEXT, note->text);
  } else if (pos <= s_send_count + s_send_deleted) {
    const Deleted *gone = &s_deleted[pos - 1 - s_send_count];
    dict_write_int32(out, MESSAGE_KEY_CMD, CMD_DELETED);
    dict_write_uint32(out, MESSAGE_KEY_NOTE_ID, gone->id);
    dict_write_uint32(out, MESSAGE_KEY_NOTE_TIME, gone->when);
  } else {
    dict_write_int32(out, MESSAGE_KEY_CMD, CMD_END);
  }
  app_message_outbox_send();
}

static void prv_request_sync(void) {
  if (!s_phone_ready) {
    return;  // the phone will say hello when it is ready
  }
  if (s_sync_state != SYNC_IDLE) {
    s_sync_again = true;
    return;
  }
  s_sync_state = SYNC_SENDING;
  s_send_position = 0;
  s_send_retries = 0;
  prv_send_next();
}

static void prv_outbox_sent(DictionaryIterator *it, void *context) {
  if (prv_reminder_sent()) {
    return;  // that was the reminder, not part of the sync
  }
  if (s_sync_state != SYNC_SENDING) {
    return;
  }
  s_send_retries = 0;
  if (s_sync_again) {
    // The notes changed while they were being sent: start the list again.
    s_sync_again = false;
    s_send_position = 0;
  } else if (++s_send_position > s_send_count + s_send_deleted + 1) {
    // END has arrived. Wait for the phone's changes and its "done".
    s_sync_state = SYNC_WAITING;
    s_reply_timer = app_timer_register(REPLY_TIMEOUT_MS, prv_reply_timeout, NULL);
    prv_send_reminder();
    return;
  }
  prv_send_next();
}

static void prv_outbox_failed(DictionaryIterator *it, AppMessageResult reason,
                              void *context) {
  if (prv_reminder_failed()) {
    return;  // the reminder: it is tried again until REMIND_WAIT_MS is up
  }
  if (s_sync_state == SYNC_SENDING) {
    prv_schedule_retry();
  }
}

// A note from the phone. The later change wins, so it is ignored if the watch
// changed or deleted the note more recently.
static void prv_receive_put(uint32_t id, uint32_t changed, uint32_t rank,
                            const char *text) {
  const int index = prv_find_note(id);
  if (index >= 0 && s_notes[index].changed > changed) {
    return;
  }
  if (index < 0 && prv_deleted_time(id) > changed) {
    return;
  }
  if (index >= 0 && s_notes[index].changed == changed && s_notes[index].rank == rank &&
      strcmp(s_notes[index].text, text) == 0) {
    return;  // already the same
  }
  const char *error = prv_store_note(id, changed, rank, text, false);
  if (error) {
    // The phone sends only what fits, but notes made here during the sync
    // can take the room. The phone keeps the note; the next sync sorts it out.
    APP_LOG(APP_LOG_LEVEL_WARNING, "Note from phone not stored: no room");
    return;
  }
  prv_notes_changed();
}

static void prv_receive_remove(uint32_t id, uint32_t when) {
  const int index = prv_find_note(id);
  if (index < 0 || s_notes[index].changed > when) {
    return;
  }
  prv_remove_note(index);
  prv_notes_changed();
}

// The phone sends its settings with every hello.
static void prv_receive_settings(DictionaryIterator *it) {
  const Tuple *show_date = dict_find(it, MESSAGE_KEY_SHOW_DATE);
  const Tuple *lines = dict_find(it, MESSAGE_KEY_PREVIEW_LINES);
  bool changed = false;
  if (show_date && (show_date->value->int32 != 0) != s_show_date) {
    s_show_date = show_date->value->int32 != 0;
    persist_write_bool(KEY_SHOW_DATE, s_show_date);
    changed = true;
  }
  if (lines && lines->value->int32 >= 1 && lines->value->int32 <= 3 &&
      lines->value->int32 != s_preview_lines) {
    s_preview_lines = lines->value->int32;
    persist_write_int(KEY_PREVIEW_LINES, s_preview_lines);
    changed = true;
  }
  const Tuple *reminders = dict_find(it, MESSAGE_KEY_REMINDERS);
  if (reminders && reminders->value->int32 >= REMINDERS_OFF &&
      reminders->value->int32 <= REMINDERS_EVERYWHERE) {
    s_reminders = reminders->value->int32;
    persist_write_int(KEY_REMINDERS, s_reminders);
  }
  const Tuple *remind_default = dict_find(it, MESSAGE_KEY_REMIND_DEFAULT);
  if (remind_default && remind_default->value->int32 >= 0 &&
      remind_default->value->int32 < 24 * 60) {
    s_remind_default = remind_default->value->int32;
    persist_write_int(KEY_REMIND_DEFAULT, s_remind_default);
  }
  const Tuple *day_start = dict_find(it, MESSAGE_KEY_DAY_START);
  if (day_start && day_start->value->int32 >= 0 && day_start->value->int32 <= 12) {
    s_day_start = day_start->value->int32;
    persist_write_int(KEY_DAY_START, s_day_start);
  }
  const Tuple *after_note = dict_find(it, MESSAGE_KEY_AFTER_NOTE);
  if (after_note && after_note->value->int32 >= AFTER_SHOW_LIST &&
      after_note->value->int32 <= AFTER_CLOSE) {
    s_after_note = after_note->value->int32;
    persist_write_int(KEY_AFTER_NOTE, s_after_note);
  }
  const Tuple *after_reminder = dict_find(it, MESSAGE_KEY_AFTER_REMINDER);
  if (after_reminder && (after_reminder->value->int32 == AFTER_SHOW_LIST ||
                         after_reminder->value->int32 == AFTER_CLOSE)) {
    s_after_reminder = after_reminder->value->int32;
    persist_write_int(KEY_AFTER_REMINDER, s_after_reminder);
  }
  if (changed) {
    prv_notes_changed();
  }
}

static void prv_reminder_answered(uint32_t id, int result);

static void prv_inbox_received(DictionaryIterator *it, void *context) {
  const Tuple *cmd = dict_find(it, MESSAGE_KEY_CMD);
  if (!cmd) {
    return;
  }
  const Tuple *id = dict_find(it, MESSAGE_KEY_NOTE_ID);
  const Tuple *when = dict_find(it, MESSAGE_KEY_NOTE_TIME);
  const Tuple *text = dict_find(it, MESSAGE_KEY_NOTE_TEXT);
  const Tuple *rank = dict_find(it, MESSAGE_KEY_NOTE_RANK);

  switch (cmd->value->int32) {
    case CMD_HELLO:
      prv_receive_settings(it);
      s_phone_ready = true;
      prv_request_sync();
      prv_send_reminder();
      break;
    case CMD_REMINDED: {
      const Tuple *ok = dict_find(it, MESSAGE_KEY_COUNT);
      prv_reminder_answered(id ? id->value->uint32 : 0,
                            ok ? ok->value->int32 : REMINDED_FAILED);
      break;
    }
    case CMD_PUT:
      if (id && when && text) {
        if (s_sync_state == SYNC_SENDING) {
          s_sync_again = true;
        }
        prv_receive_put(id->value->uint32, when->value->uint32,
                        rank ? rank->value->uint32 : id->value->uint32,
                        text->value->cstring);
      }
      break;
    case CMD_REMOVE:
      if (id && when) {
        if (s_sync_state == SYNC_SENDING) {
          s_sync_again = true;
        }
        prv_receive_remove(id->value->uint32, when->value->uint32);
      }
      break;
    case CMD_DONE:
      if (s_sync_state == SYNC_WAITING) {
        // The phone now knows about the deletions it was sent.
        const int known = s_send_deleted < s_deleted_count ? s_send_deleted
                                                           : s_deleted_count;
        memmove(&s_deleted[0], &s_deleted[known],
                (s_deleted_count - known) * sizeof(Deleted));
        s_deleted_count -= known;
        prv_save_deleted();
        // ...and has every note changed up to when the list was sent: those
        // were in it, or came from the phone. If a note changed here during
        // the sync (another sync follows), only those changed before.
        s_synced = s_sync_again ? s_send_started - 1 : s_send_started;
        persist_write_int(KEY_SYNCED, (int32_t)s_synced);
        prv_sync_finished();
      }
      break;
  }
}

// ---------------------------------------------------------------------------
// The clock strip
// ---------------------------------------------------------------------------

// Draws the time in bold and the date ("/ TUE 15") in the regular weight,
// in black on white, above a 1-pixel black line. Both stand on the same
// baseline. Round screens show only the time, centred: near the top of a
// round screen there is no room for both, and lower down the strip would
// take too much of the screen.
static void prv_strip_update_proc(Layer *layer, GContext *ctx) {
  const GRect bounds = layer_get_bounds(layer);
  graphics_context_set_fill_color(ctx, GColorWhite);
  graphics_fill_rect(ctx, bounds, 0, GCornerNone);

  char time_text[12];
  clock_copy_time_string(time_text, sizeof(time_text));

  const time_t now = time(NULL);
  const struct tm *today = localtime(&now);
  char weekday[12];
  strftime(weekday, sizeof(weekday), "%a", today);
  for (char *c = weekday; *c != '\0'; c++) {
    if (*c >= 'a' && *c <= 'z') {
      *c = *c - 'a' + 'A';
    }
  }
  char date_text[20];
  snprintf(date_text, sizeof(date_text), "/ %s %d", weekday, today->tm_mday);

  const GFont time_font = fonts_get_system_font(STRIP_TIME_FONT);
  const GFont date_font = fonts_get_system_font(STRIP_DATE_FONT);
  const GRect measure = GRect(0, 0, bounds.size.w, STRIP_TEXT_BOX_HEIGHT);
  const int time_width = graphics_text_layout_get_content_size(
      time_text, time_font, measure, GTextOverflowModeTrailingEllipsis,
      GTextAlignmentLeft).w;
  const int date_width = graphics_text_layout_get_content_size(
      date_text, date_font, measure, GTextOverflowModeTrailingEllipsis,
      GTextAlignmentLeft).w;

#if defined(PBL_ROUND)
  const int x = (bounds.size.w - time_width) / 2;
#else
  const int x = TEXT_LEFT;
#endif
  // Digits vertically centred in the strip (on round screens, in its lower
  // part, where the screen is wide enough for them).
  const int digits_top = PBL_IF_ROUND_ELSE(bounds.size.h - 7 - STRIP_DIGIT_HEIGHT,
                                           (bounds.size.h - STRIP_DIGIT_HEIGHT) / 2);
  const int y = digits_top - STRIP_DIGIT_TOP;

  graphics_context_set_text_color(ctx, GColorBlack);
  graphics_draw_text(ctx, time_text, time_font,
                     GRect(x, y, time_width + 4, STRIP_TEXT_BOX_HEIGHT),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);
  // The date only where it fits (beside an action bar on the smaller
  // screens, it doesn't), and not on round screens.
  if (!PBL_IF_ROUND_ELSE(true, false) && x + time_width + TIME_DATE_GAP + date_width <= bounds.size.w) {
    graphics_draw_text(ctx, date_text, date_font,
                       GRect(x + time_width + TIME_DATE_GAP, y, date_width + 4,
                             STRIP_TEXT_BOX_HEIGHT),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);
  }

  // A thin line along the bottom, so the strip stands apart from what is
  // under it.
  graphics_context_set_fill_color(ctx, GColorBlack);
  graphics_fill_rect(ctx, GRect(0, bounds.size.h - 1, bounds.size.w, 1), 0, GCornerNone);
}

static Layer *prv_strip_create(Layer *parent) {
  const GRect bounds = layer_get_bounds(parent);
  Layer *strip = layer_create(GRect(0, 0, bounds.size.w, STRIP_HEIGHT));
  layer_set_update_proc(strip, prv_strip_update_proc);
  layer_add_child(parent, strip);
  return strip;
}

static void prv_tick_handler(struct tm *tick_time, TimeUnits units_changed) {
  if (s_main_strip) {
    layer_mark_dirty(s_main_strip);
  }
  if (s_note_strip) {
    layer_mark_dirty(s_note_strip);
  }
  keyboard_minute_tick();
}

// ---------------------------------------------------------------------------
// Short messages ("Watch storage full" and the like)
// ---------------------------------------------------------------------------

static Window *s_message_window;
static TextLayer *s_message_layer;
static AppTimer *s_message_timer;
static char s_message_text[80];

// Three kinds of message:
// - success ("Reminder set"): like the watch's own confirmations, a green
//   screen (lighter than the system's, for contrast) and Pebble's
//   confirmation animation, a smiling star (confirm_sequence.pdc, from
//   Pebble's pdc-sequence example; the same file as in PebbleOS);
// - saved as a note (the reminder couldn't be set): the same layout on grey,
//   with a note and a tick;
// - problems ("Watch storage full"): the same on grey, with the watch's own
//   warning sign (PebbleOS GENERIC_WARNING_LARGE, Pebble_80x80_Generic_warning.svg).
// As on the watch's own dialogs, the picture flies in from the left while
// the window slides in, and the screen closes when the animation ends
// (about 1.5 s); the others stay MESSAGE_MS.
typedef enum { MESSAGE_ERROR, MESSAGE_SUCCESS, MESSAGE_AS_NOTE } MessageKind;
#define MESSAGE_MS 2500
#define FLY_IN_MS 300  // the watch's own dialogs: kino_reel_transform_set_transform_duration
#define PICTURE_SIZE 80
static MessageKind s_message_kind;
static bool s_close_after_message;  // Quick Launch closes the app after this one
static GDrawCommandSequence *s_message_sequence;  // the star (success)
static GBitmap *s_message_icon;                   // the note or the warning sign
static Layer *s_message_picture;
static Animation *s_message_player;  // plays the star and the fly-in in their own time
static uint32_t s_message_elapsed;   // ms since the picture started
static GPoint s_message_origin;      // where the picture's 80 x 80 box ends up

static void prv_message_picture_update(Layer *layer, GContext *ctx) {
  // The fly-in: from just off the left edge to its place, easing out.
  GPoint origin = s_message_origin;
  if (s_message_elapsed < FLY_IN_MS) {
    const int32_t left = 1000 - (int32_t)s_message_elapsed * 1000 / FLY_IN_MS;  // 1000 .. 0
    const int32_t distance = origin.x + PICTURE_SIZE;
    origin.x -= distance * left * left / 1000000;
  }
  if (s_message_sequence) {
    GDrawCommandFrame *frame =
        gdraw_command_sequence_get_frame_by_elapsed(s_message_sequence, s_message_elapsed);
    if (frame) {
      gdraw_command_frame_draw(ctx, s_message_sequence, frame, origin);
    }
  } else if (s_message_icon) {
    graphics_context_set_compositing_mode(ctx, GCompOpSet);
    graphics_draw_bitmap_in_rect(ctx, s_message_icon,
                                 GRect(origin.x, origin.y, PICTURE_SIZE, PICTURE_SIZE));
  }
}

static void prv_message_timeout(void *data) {
  s_message_timer = NULL;
  if (s_close_after_message) {
    // Quick Launch is done: close from this screen, not from the list.
    s_close_after_message = false;
    prv_exit_after_sync();
    return;
  }
  if (s_message_window) {
    window_stack_remove(s_message_window, true);
  }
}

static uint32_t prv_message_picture_duration(void) {
  return s_message_sequence ? gdraw_command_sequence_get_total_duration(s_message_sequence)
                            : FLY_IN_MS;
}

// The animation's progress, from the system's Animation timing.
static void prv_message_player_update(Animation *animation, const AnimationProgress progress) {
  const uint32_t total = prv_message_picture_duration();
  s_message_elapsed = (uint32_t)((uint64_t)progress * (total - 1) / ANIMATION_NORMALIZED_MAX);
  layer_mark_dirty(s_message_picture);
}

static const AnimationImplementation s_message_player_implementation = {
  .update = prv_message_player_update,
};

// The star has played: close, as the watch's own confirmations do.
// (Animations destroy themselves once stopped.)
static void prv_message_player_stopped(Animation *animation, bool finished, void *context) {
  s_message_player = NULL;
  if (finished && s_message_kind == MESSAGE_SUCCESS) {
    prv_message_timeout(NULL);
  }
}

static void prv_message_load(Window *window) {
  Layer *root = window_get_root_layer(window);
  const GRect bounds = layer_get_bounds(root);
  // As on the watch's own dialogs: GOTHIC_28 on the large screens (emery,
  // gabbro), GOTHIC_24_BOLD on the others.
  const bool large = bounds.size.h >= 200;
  const char *font = large ? FONT_KEY_GOTHIC_28 : FONT_KEY_GOTHIC_24_BOLD;
  // Centred text can use more of the width on the small square screens.
  const int margin = large ? TEXT_LEFT : PBL_IF_ROUND_ELSE(TEXT_LEFT, 4);

  s_message_layer = text_layer_create(
      GRect(margin, 0, bounds.size.w - 2 * margin, bounds.size.h));
  text_layer_set_text(s_message_layer, s_message_text);
  text_layer_set_font(s_message_layer, fonts_get_system_font(font));
  text_layer_set_text_alignment(s_message_layer, GTextAlignmentCenter);
  text_layer_set_background_color(s_message_layer, GColorClear);
  text_layer_set_text_color(s_message_layer, GColorBlack);
  int text_height = text_layer_get_content_size(s_message_layer).h + 6;
  // Longer messages ("Watch storage full...") don't fit under the picture on
  // the smaller screens in GOTHIC_24_BOLD: there, they take GOTHIC_18_BOLD.
  if (!large && text_height > bounds.size.h - PICTURE_SIZE - 8) {
    text_layer_set_font(s_message_layer, fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD));
    text_height = text_layer_get_content_size(s_message_layer).h + 6;
  }

  // The watch's own dialogs put the picture 42 px from the top on large
  // screens; on the others, picture and text are centred together.
  const int gap = large ? 12 : 0;
  const int top = large ? PBL_IF_ROUND_ELSE(48, 42)
                        : (bounds.size.h - PICTURE_SIZE - gap - text_height) / 2;
  s_message_origin = GPoint((bounds.size.w - PICTURE_SIZE) / 2, top);
  if (s_message_kind == MESSAGE_SUCCESS) {
    s_message_sequence =
        gdraw_command_sequence_create_with_resource(RESOURCE_ID_CONFIRM_SEQUENCE);
  } else {
    s_message_icon = gbitmap_create_with_resource(s_message_kind == MESSAGE_AS_NOTE
                                                  ? RESOURCE_ID_SAVED_AS_NOTE
                                                  : RESOURCE_ID_STORAGE_WARNING);
  }
  // The star's sparkles fly up to 15 px above and 26 px right of its
  // 80 x 80 box, and the fly-in starts off screen, so the layer covers the
  // whole window.
  s_message_picture = layer_create(bounds);
  layer_set_update_proc(s_message_picture, prv_message_picture_update);
  layer_add_child(root, s_message_picture);
  s_message_elapsed = 0;
  s_message_player = animation_create();
  animation_set_duration(s_message_player, prv_message_picture_duration());
  animation_set_curve(s_message_player, AnimationCurveLinear);
  animation_set_implementation(s_message_player, &s_message_player_implementation);
  animation_set_handlers(s_message_player, (AnimationHandlers) {
    .stopped = prv_message_player_stopped,
  }, NULL);
  animation_schedule(s_message_player);
  layer_set_frame(text_layer_get_layer(s_message_layer),
                  GRect(margin, top + PICTURE_SIZE + gap,
                        bounds.size.w - 2 * margin, text_height));
  layer_add_child(root, text_layer_get_layer(s_message_layer));
  if (s_message_kind != MESSAGE_SUCCESS) {
    s_message_timer = app_timer_register(MESSAGE_MS, prv_message_timeout, NULL);
  }
}

static void prv_message_unload(Window *window) {
  if (s_close_after_message) {
    // BACK before the message timed out.
    s_close_after_message = false;
    prv_exit_after_sync();
  }
  if (s_message_timer) {
    app_timer_cancel(s_message_timer);
    s_message_timer = NULL;
  }
  if (s_message_player) {
    animation_unschedule(s_message_player);
    s_message_player = NULL;
  }
  if (s_message_picture) {
    layer_destroy(s_message_picture);
    s_message_picture = NULL;
  }
  if (s_message_sequence) {
    gdraw_command_sequence_destroy(s_message_sequence);
    s_message_sequence = NULL;
  }
  if (s_message_icon) {
    gbitmap_destroy(s_message_icon);
    s_message_icon = NULL;
  }
  text_layer_destroy(s_message_layer);
  window_destroy(window);
  s_message_window = NULL;
}

static void prv_open_message(const char *text, MessageKind kind) {
  if (s_message_window) {
    window_stack_remove(s_message_window, false);
  }
  s_message_kind = kind;
  strncpy(s_message_text, text, sizeof(s_message_text) - 1);
  s_message_text[sizeof(s_message_text) - 1] = '\0';
  s_message_window = window_create();
  // Green, as on the watch's own confirmations; grey for the rest; white on
  // black-and-white watches.
  window_set_background_color(s_message_window,
      kind == MESSAGE_SUCCESS ? PBL_IF_COLOR_ELSE(GColorScreaminGreen, GColorWhite)
                              : PBL_IF_COLOR_ELSE(GColorLightGray, GColorWhite));
  window_set_window_handlers(s_message_window, (WindowHandlers) {
    .load = prv_message_load,
    .unload = prv_message_unload,
  });
  window_stack_push(s_message_window, true);
  vibes_double_pulse();
}

static void prv_show_message(const char *text) {
  prv_open_message(text, MESSAGE_ERROR);
}

static void prv_show_success(const char *text) {
  prv_open_message(text, MESSAGE_SUCCESS);
}

// ---------------------------------------------------------------------------
// Dictation
// ---------------------------------------------------------------------------

// Saves dictated or typed text: a new note, or the end of the open one.
// Shows the error if there is one, and returns false.
static bool prv_save_text(const char *text) {
  const char *error = s_dictating_new ? prv_add_note(text)
                                      : prv_append_note(s_note_id, text);
  if (error) {
    prv_show_message(error);
    return false;
  }
  prv_notes_changed();
  if (s_dictating_new) {
    // Select the new note, just below "+ New".
    menu_layer_set_selected_index(s_menu, (MenuIndex) { .section = 0, .row = 1 },
                                  MenuRowAlignCenter, false);
  }
  return true;
}

static void prv_open_note(uint32_t id);

// A new note from Quick Launch is saved: stay on the list (as without
// Quick Launch), open the note (to append to it), or close the app. With
// message_follows, a message is about to show ("Saved as note"): the note
// opens under it, or the app closes once it has been read.
static void prv_after_note(bool message_follows) {
  if (!s_from_quick_launch) {
    return;
  }
  s_from_quick_launch = false;
  if (s_after_note == AFTER_OPEN_NOTE && !s_note_window && s_count > 0) {
    prv_open_note(s_notes[0].id);  // the new note is at the top
  } else if (s_after_note == AFTER_CLOSE) {
    if (message_follows) {
      s_close_after_message = true;
    } else {
      prv_exit_after_sync();
    }
  }
}

// ---------------------------------------------------------------------------
// Reminders
// ---------------------------------------------------------------------------
//
// After SELECT on the reminder screen, the watch asks the phone to make the
// pin (CMD_REMIND) and waits up to REMIND_WAIT_MS for its answer
// (CMD_REMINDED). It sends once the sync is not sending, as the two share
// the outbox. If the phone is not connected, says it failed, or doesn't
// answer in time, the text is saved as a note.

typedef enum { REMIND_IDLE, REMIND_WAITING, REMIND_IN_FLIGHT, REMIND_SENT } RemindState;

static RemindState s_remind_state = REMIND_IDLE;
static uint32_t s_remind_id;                    // names the pin on the phone
static WhenTime s_remind_at;
static char s_remind_title[DICTATION_BUFFER];
static char s_remind_text[MAX_TEXT_BYTES + 1];  // all of it, for a note instead
static AppTimer *s_remind_timer;                // gives up after REMIND_WAIT_MS
static AppTimer *s_remind_retry;

static void prv_remind_retry(void *data) {
  s_remind_retry = NULL;
  prv_send_reminder();
}

static void prv_send_reminder(void) {
  if (s_remind_state != REMIND_WAITING || !s_phone_ready ||
      s_sync_state == SYNC_SENDING || s_remind_retry) {
    return;
  }
  DictionaryIterator *out;
  if (app_message_outbox_begin(&out) != APP_MSG_OK) {
    s_remind_retry = app_timer_register(500, prv_remind_retry, NULL);
    return;
  }
  char at[20];
  snprintf(at, sizeof(at), "%04d-%02d-%02d %02d:%02d", s_remind_at.year, s_remind_at.month,
           s_remind_at.day, s_remind_at.hour, s_remind_at.minute);
  dict_write_int32(out, MESSAGE_KEY_CMD, CMD_REMIND);
  dict_write_uint32(out, MESSAGE_KEY_NOTE_ID, s_remind_id);
  dict_write_cstring(out, MESSAGE_KEY_REMIND_AT, at);
  dict_write_cstring(out, MESSAGE_KEY_NOTE_TEXT, s_remind_title);
  app_message_outbox_send();
  s_remind_state = REMIND_IN_FLIGHT;
}

// Called when a message has gone: true if it was the reminder.
static bool prv_reminder_sent(void) {
  if (s_remind_state != REMIND_IN_FLIGHT) {
    return false;
  }
  s_remind_state = REMIND_SENT;
  return true;
}

// Called when a message could not be sent: true if it was the reminder,
// which is then tried again shortly.
static bool prv_reminder_failed(void) {
  if (s_remind_state != REMIND_IN_FLIGHT) {
    return false;
  }
  s_remind_state = REMIND_WAITING;
  if (!s_remind_retry) {
    s_remind_retry = app_timer_register(500, prv_remind_retry, NULL);
  }
  return true;
}

// "Creating reminder…": shown while the phone makes the pin, then covered
// by "Reminder set" or "Couldn’t set reminder", which slide in over it; it
// then goes without a second animation, so the list never shows in between.
static Window *s_progress_window;
static TextLayer *s_progress_layer;

static void prv_progress_load(Window *window) {
  Layer *root = window_get_root_layer(window);
  const GRect bounds = layer_get_bounds(root);
  const bool large = bounds.size.h >= 200;
  s_progress_layer = text_layer_create(GRect(TEXT_LEFT, 0, bounds.size.w - 2 * TEXT_LEFT, 0));
  text_layer_set_text(s_progress_layer, "Creating reminder\u2026");
  text_layer_set_font(s_progress_layer,
                      fonts_get_system_font(large ? FONT_KEY_GOTHIC_28 : FONT_KEY_GOTHIC_24_BOLD));
  text_layer_set_text_alignment(s_progress_layer, GTextAlignmentCenter);
  text_layer_set_background_color(s_progress_layer, GColorClear);
  layer_set_frame(text_layer_get_layer(s_progress_layer),
                  GRect(TEXT_LEFT, 0, bounds.size.w - 2 * TEXT_LEFT, bounds.size.h));
  const int height = text_layer_get_content_size(s_progress_layer).h + 6;
  layer_set_frame(text_layer_get_layer(s_progress_layer),
                  GRect(TEXT_LEFT, (bounds.size.h - height) / 2, bounds.size.w - 2 * TEXT_LEFT,
                        height));
  layer_add_child(root, text_layer_get_layer(s_progress_layer));
}

static void prv_progress_unload(Window *window) {
  text_layer_destroy(s_progress_layer);
  window_destroy(window);
  s_progress_window = NULL;
}

static void prv_progress_open(void) {
  if (s_progress_window) {
    return;
  }
  s_progress_window = window_create();
  window_set_window_handlers(s_progress_window, (WindowHandlers) {
    .load = prv_progress_load,
    .unload = prv_progress_unload,
  });
  window_stack_push(s_progress_window, true);
}

// Call after opening the screen that replaces it.
static void prv_progress_close(void) {
  if (s_progress_window) {
    window_stack_remove(s_progress_window, false);
  }
}

static void prv_reminder_done(void) {
  s_remind_state = REMIND_IDLE;
  if (s_remind_timer) {
    app_timer_cancel(s_remind_timer);
    s_remind_timer = NULL;
  }
  if (s_remind_retry) {
    app_timer_cancel(s_remind_retry);
    s_remind_retry = NULL;
  }
}

static void prv_reminder_as_note(const char *message) {
  prv_reminder_done();
  s_dictating_new = true;
  // If it can't be saved either, the error shows instead.
  if (prv_save_text(s_remind_text)) {
    prv_after_note(message != NULL);
    if (message) {
      prv_open_message(message, MESSAGE_AS_NOTE);
    }
  }
  prv_progress_close();
}

static void prv_reminder_answered(uint32_t id, int result) {
  if (s_remind_state == REMIND_IDLE || id != s_remind_id) {
    return;
  }
  if (result == REMINDED_OK) {
    prv_reminder_done();
    s_close_after_message = s_from_quick_launch && s_after_reminder == AFTER_CLOSE;
    s_from_quick_launch = false;
    prv_show_success("Reminder set");
    prv_progress_close();
  } else if (result == REMINDED_NOT_ALLOWED) {
    prv_reminder_as_note("Allow timeline in the Pebble app.\nSaved as note.");
  } else {
    prv_reminder_as_note("Couldn’t set reminder.\nSaved as note.");
  }
}

static void prv_reminder_timeout(void *data) {
  s_remind_timer = NULL;
  if (s_remind_state == REMIND_SENT) {
    // The phone has it but didn't answer: it may still make the pin.
    APP_LOG(APP_LOG_LEVEL_WARNING, "The phone did not answer about the reminder");
  }
  prv_reminder_as_note("Couldn’t set reminder.\nSaved as note.");
}

static void prv_reminder_chosen(ReminderChoice choice) {
  if (choice == REMINDER_AS_NOTE) {
    s_dictating_new = true;
    if (prv_save_text(s_remind_text)) {
      prv_after_note(false);
    }
    return;
  }
  if (!connection_service_peek_pebble_app_connection()) {
    prv_reminder_as_note("No phone.\nSaved as note.");
    return;
  }
  s_remind_id = (uint32_t)time(NULL);
  s_remind_state = REMIND_WAITING;
  s_remind_timer = app_timer_register(REMIND_WAIT_MS, prv_reminder_timeout, NULL);
  prv_send_reminder();
  prv_progress_open();
}

// New text from dictation or the keypad: a reminder if it has a time in it
// (and the settings allow), otherwise a note or the end of the open note.
static void prv_new_text(const char *text) {
  const bool from_quick_launch = s_quick_launch;
  s_quick_launch = false;
  s_from_quick_launch = from_quick_launch && s_dictating_new;
  const bool look = s_dictating_new && s_remind_state == REMIND_IDLE &&
                    (s_reminders == REMINDERS_EVERYWHERE ||
                     (s_reminders == REMINDERS_QUICK_LAUNCH && from_quick_launch));
  if (look) {
    const time_t now = time(NULL);
    const struct tm *local = localtime(&now);
    const WhenTime today = { local->tm_year + 1900, local->tm_mon + 1, local->tm_mday,
                             local->tm_hour, local->tm_min };
    if (when_find(text, today, s_remind_default, s_day_start, &s_remind_at, s_remind_title,
                  sizeof(s_remind_title))) {
      strncpy(s_remind_text, text, sizeof(s_remind_text) - 1);
      s_remind_text[sizeof(s_remind_text) - 1] = '\0';
      reminder_screen_open(s_remind_at, s_remind_title, prv_reminder_chosen);
      return;
    }
  }
  if (prv_save_text(text)) {
    prv_after_note(false);
  }
}

static void prv_keyboard_done(const char *text) {
  if (text) {
    prv_new_text(text);
  }
  s_quick_launch = false;
}

// How many bytes the keypad may take: a whole note, or what is left of the
// open one.
static int prv_room_for_text(void) {
  if (s_dictating_new) {
    return MAX_TEXT_BYTES;
  }
  const int index = prv_find_note(s_note_id);
  const int used = index < 0 ? 0 : (int)(strlen(s_notes[index].text) + strlen(APPEND_SEPARATOR));
  return used < MAX_TEXT_BYTES ? MAX_TEXT_BYTES - used : 0;
}

// Use the same keypad for Back, a dictation failure, and offline entry.
static bool prv_try_keyboard(void) {
  const int room = prv_room_for_text();
  if (!keyboard_available() || room <= 0) {
    return false;
  }
  keyboard_open(room, prv_strip_create, prv_keyboard_done);
  return true;
}

static void prv_dictation_done(DictationSession *session,
                               DictationSessionStatus status,
                               char *transcription, void *context) {
  s_dictation_active = false;
  if (status == DictationSessionStatusSuccess && transcription && transcription[0]) {
    prv_new_text(transcription);
    return;
  }
  // Dictation failed or was cancelled. On a touchscreen, offer the keypad.
  if (!prv_try_keyboard()) {
    s_quick_launch = false;
  }
}

static void prv_dictation_unavailable(void) {
  if (!prv_try_keyboard()) {
    // Watches without a touchscreen still need the existing error message.
    s_quick_launch = false;
    prv_show_message("Dictation not\navailable.");
  }
}

static void prv_start_dictation(bool new_note, bool from_quick_launch) {
  if (s_dictation_active) {
    return;
  }
  s_dictating_new = new_note;
  s_quick_launch = from_quick_launch;

  // When the companion is already disconnected, go straight to typing.
  // If the connection drops between this check and starting dictation, the
  // create/start failures below (or the completion callback) do the same.
  if (!connection_service_peek_pebble_app_connection() && prv_try_keyboard()) {
    return;
  }
  if (!s_dictation) {
    s_dictation = dictation_session_create(DICTATION_BUFFER, prv_dictation_done, NULL);
  }
  if (!s_dictation) {
    prv_dictation_unavailable();
    return;
  }
  s_dictation_active = true;
  if (dictation_session_start(s_dictation) != DictationSessionStatusSuccess) {
    s_dictation_active = false;
    prv_dictation_unavailable();
  }
}

// ---------------------------------------------------------------------------
// The note screen
// ---------------------------------------------------------------------------

static void prv_note_refresh(void) {
  const int index = prv_find_note(s_note_id);
  if (!s_note_window || index < 0) {
    return;
  }
  const Note *note = &s_notes[index];
  prv_format_time(note->id, s_header_text, sizeof(s_header_text));
  text_layer_set_text(s_note_header, s_header_text);
  text_layer_set_text(s_note_body, note->text);

  const GRect bounds = layer_get_bounds(scroll_layer_get_layer(s_scroll));
  const int width = bounds.size.w - 2 * TEXT_LEFT;
  const int top = PBL_IF_ROUND_ELSE(4, 2);
  layer_set_frame(text_layer_get_layer(s_note_header), GRect(TEXT_LEFT, top, width, 22));
  layer_set_frame(text_layer_get_layer(s_note_body), GRect(TEXT_LEFT, top + 22, width, 4000));
  const GSize size = text_layer_get_content_size(s_note_body);
  layer_set_frame(text_layer_get_layer(s_note_body),
                  GRect(TEXT_LEFT, top + 22, width, size.h + 6));
  scroll_layer_set_content_size(
      s_scroll, GSize(bounds.size.w, top + 22 + size.h + PBL_IF_ROUND_ELSE(60, 12)));
}

static void prv_action_performed(ActionMenu *menu, const ActionMenuItem *item,
                                 void *context) {
  s_chosen_action = (int)(uintptr_t)action_menu_item_get_action_data(item);
}

static void prv_actions_closed(ActionMenu *menu, const ActionMenuItem *item,
                               void *context) {
  action_menu_hierarchy_destroy(s_action_root, NULL, NULL);
  s_action_root = NULL;

  const int action = s_chosen_action;
  s_chosen_action = ACTION_NONE;
  if (action == ACTION_APPEND) {
    prv_start_dictation(false, false);
  } else if (action == ACTION_TOP) {
    if (!prv_push_to_top(s_note_id)) {
      prv_show_message("Couldn’t save.\nStorage may be full.");
      return;
    }
    // Back to the list, with the note selected at the top.
    prv_notes_changed();
    menu_layer_set_selected_index(s_menu, (MenuIndex) { .section = 0, .row = 1 },
                                  MenuRowAlignCenter, false);
    window_stack_remove(s_note_window, true);
  } else if (action == ACTION_DELETE) {
    prv_delete_note(s_note_id);
    prv_notes_changed();
  }
}

static void prv_open_note_actions(void) {
  if (s_action_root) {
    return;
  }
  s_chosen_action = ACTION_NONE;
  s_action_root = action_menu_level_create(3);
  action_menu_level_add_action(s_action_root, "Append (dictate)",
                               prv_action_performed, (void *)(uintptr_t)ACTION_APPEND);
  if (prv_find_note(s_note_id) > 0) {  // not already at the top
    action_menu_level_add_action(s_action_root, "Push to top",
                                 prv_action_performed, (void *)(uintptr_t)ACTION_TOP);
  }
  ActionMenuLevel *confirm = action_menu_level_create(1);
  action_menu_level_add_action(confirm, "Yes, delete", prv_action_performed,
                               (void *)(uintptr_t)ACTION_DELETE);
  action_menu_level_add_child(s_action_root, confirm, "Delete");

  ActionMenuConfig config = {
    .root_level = s_action_root,
    .colors = {
      // The stock Pebble look: white text on black.
      .background = GColorBlack,
      .foreground = GColorWhite,
    },
    .align = ActionMenuAlignCenter,
    .did_close = prv_actions_closed,
  };
  action_menu_open(&config);
}

static void prv_note_select_click(ClickRecognizerRef recognizer, void *context) {
  prv_open_note_actions();
}

static void prv_note_click_config(void *context) {
  window_single_click_subscribe(BUTTON_ID_SELECT, prv_note_select_click);
}

// A circle centred on the layer's right edge: only its left half shows.
static void prv_menu_hint_update_proc(Layer *layer, GContext *ctx) {
  const GRect bounds = layer_get_bounds(layer);
  graphics_context_set_fill_color(ctx, GColorBlack);
  graphics_fill_circle(ctx, GPoint(bounds.size.w, bounds.size.h / 2), MENU_HINT_RADIUS);
}

static void prv_note_load(Window *window) {
  Layer *root = window_get_root_layer(window);
  const GRect bounds = layer_get_bounds(root);

  s_note_strip = prv_strip_create(root);

  s_scroll = scroll_layer_create(
      GRect(0, STRIP_HEIGHT, bounds.size.w, bounds.size.h - STRIP_HEIGHT));
  scroll_layer_set_click_config_onto_window(s_scroll, window);
  scroll_layer_set_callbacks(s_scroll, (ScrollLayerCallbacks) {
    .click_config_provider = prv_note_click_config,
  });
  scroll_layer_set_shadow_hidden(s_scroll, true);

  // When the note was written: secondary, so smaller and regular weight.
  s_note_header = text_layer_create(GRect(0, 0, bounds.size.w, 22));
  text_layer_set_font(s_note_header, fonts_get_system_font(FONT_KEY_GOTHIC_18));
  text_layer_set_background_color(s_note_header, GColorClear);
  text_layer_set_text_alignment(s_note_header,
                                PBL_IF_ROUND_ELSE(GTextAlignmentCenter, GTextAlignmentLeft));

  // The note itself: the main text, so bold.
  s_note_body = text_layer_create(GRect(0, 22, bounds.size.w, 4000));
  text_layer_set_font(s_note_body, fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD));
  text_layer_set_background_color(s_note_body, GColorClear);
  text_layer_set_overflow_mode(s_note_body, GTextOverflowModeWordWrap);
  text_layer_set_text_alignment(s_note_body,
                                PBL_IF_ROUND_ELSE(GTextAlignmentCenter, GTextAlignmentLeft));

  scroll_layer_add_child(s_scroll, text_layer_get_layer(s_note_header));
  scroll_layer_add_child(s_scroll, text_layer_get_layer(s_note_body));
  layer_add_child(root, scroll_layer_get_layer(s_scroll));

  s_menu_hint = layer_create(GRect(bounds.size.w - MENU_HINT_RADIUS - 1,
                                   bounds.size.h / 2 - MENU_HINT_RADIUS - 1,
                                   MENU_HINT_RADIUS + 1, 2 * MENU_HINT_RADIUS + 3));
  layer_set_update_proc(s_menu_hint, prv_menu_hint_update_proc);
  layer_add_child(root, s_menu_hint);

  prv_note_refresh();
}

static void prv_note_unload(Window *window) {
  layer_destroy(s_menu_hint);
  text_layer_destroy(s_note_header);
  text_layer_destroy(s_note_body);
  scroll_layer_destroy(s_scroll);
  layer_destroy(s_note_strip);
  s_note_strip = NULL;
  window_destroy(window);
  s_note_window = NULL;
}

static void prv_open_note(uint32_t id) {
  s_note_id = id;
  s_note_window = window_create();
  window_set_window_handlers(s_note_window, (WindowHandlers) {
    .load = prv_note_load,
    .unload = prv_note_unload,
  });
  window_stack_push(s_note_window, true);
}

// ---------------------------------------------------------------------------
// The main list
// ---------------------------------------------------------------------------

static uint16_t prv_menu_rows(MenuLayer *menu, uint16_t section, void *context) {
  return s_count + 1;  // the "+ New" row, then the notes
}

// The start of a note on one stream of text: line breaks become spaces.
static void prv_preview_text(const Note *note, char *buffer) {
  const int len = prv_fit_utf8(note->text, PREVIEW_BYTES);
  for (int i = 0; i < len; i++) {
    buffer[i] = note->text[i] == '\n' ? ' ' : note->text[i];
  }
  buffer[len] = '\0';
}

// The box a note's preview is drawn in: as many lines as it needs, up to the
// number set on the phone. Longer notes end with "...".
static GRect prv_preview_box(const char *preview, int row_width) {
  const GRect limit = GRect(TEXT_LEFT, ROW_TEXT_TOP, row_width - 2 * TEXT_LEFT,
                            s_preview_lines * PREVIEW_LINE_HEIGHT + 8);
  const GSize size = graphics_text_layout_get_content_size(
      preview, fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD), limit,
      GTextOverflowModeTrailingEllipsis,
      PBL_IF_ROUND_ELSE(GTextAlignmentCenter, GTextAlignmentLeft));
  return GRect(limit.origin.x, limit.origin.y, limit.size.w, size.h);
}

static int16_t prv_menu_cell_height(MenuLayer *menu, MenuIndex *index, void *context) {
  if (index->row == 0) {
    return PLUS_ROW_HEIGHT;
  }
  char preview[PREVIEW_BYTES + 1];
  prv_preview_text(&s_notes[index->row - 1], preview);
  const int width = layer_get_bounds(menu_layer_get_layer(menu)).size.w;
  const GRect box = prv_preview_box(preview, width);
  return box.origin.y + box.size.h + (s_show_date ? DATE_LINE_HEIGHT : 0) +
         ROW_BOTTOM_SPACE;
}

static void prv_menu_draw_row(GContext *ctx, const Layer *cell, MenuIndex *index,
                              void *context) {
  const GRect bounds = layer_get_bounds(cell);
  if (index->row == 0) {
    // "+ New": starts dictation for a new note. Same font and left edge as
    // the notes (centred on round screens, as they are).
    graphics_context_set_text_color(
        ctx, menu_cell_layer_is_highlighted(cell) ? GColorWhite : GColorBlack);
    graphics_draw_text(ctx, "+ New", fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD),
                       GRect(TEXT_LEFT, (bounds.size.h + PLUS_BAND_EXTRA - NEW_TEXT_HEIGHT) / 2 - NEW_TEXT_TOP,
                             bounds.size.w - 2 * TEXT_LEFT, 30),
                       GTextOverflowModeTrailingEllipsis,
                       PBL_IF_ROUND_ELSE(GTextAlignmentCenter, GTextAlignmentLeft), NULL);
    return;
  }
  const Note *note = &s_notes[index->row - 1];
  char preview[PREVIEW_BYTES + 1];
  prv_preview_text(note, preview);
  const GRect box = prv_preview_box(preview, bounds.size.w);
  const GTextAlignment align = PBL_IF_ROUND_ELSE(GTextAlignmentCenter, GTextAlignmentLeft);
  graphics_draw_text(ctx, preview, fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD),
                     box, GTextOverflowModeTrailingEllipsis, align, NULL);
  if (s_show_date) {
    char when[40];
    prv_format_time(note->id, when, sizeof(when));
    graphics_draw_text(ctx, when, fonts_get_system_font(FONT_KEY_GOTHIC_18),
                       GRect(box.origin.x, box.origin.y + box.size.h, box.size.w,
                             DATE_LINE_HEIGHT + 4),
                       GTextOverflowModeTrailingEllipsis, align, NULL);
  }
}

static void prv_menu_select(MenuLayer *menu, MenuIndex *index, void *context) {
  if (index->row == 0) {
    prv_start_dictation(true, false);
  } else {
    prv_open_note(s_notes[index->row - 1].id);
  }
}

static void prv_main_load(Window *window) {
  Layer *root = window_get_root_layer(window);
  const GRect bounds = layer_get_bounds(root);

  s_main_strip = prv_strip_create(root);

  s_menu = menu_layer_create(
      GRect(0, STRIP_HEIGHT, bounds.size.w, bounds.size.h - STRIP_HEIGHT));
  menu_layer_set_callbacks(s_menu, NULL, (MenuLayerCallbacks) {
    .get_num_rows = prv_menu_rows,
    .get_cell_height = prv_menu_cell_height,
    .draw_row = prv_menu_draw_row,
    .select_click = prv_menu_select,
  });
  menu_layer_set_highlight_colors(s_menu, GColorBlack, GColorWhite);
  menu_layer_set_click_config_onto_window(s_menu, window);
  layer_add_child(root, menu_layer_get_layer(s_menu));
}

static void prv_main_unload(Window *window) {
  menu_layer_destroy(s_menu);
  layer_destroy(s_main_strip);
  s_main_strip = NULL;
}

// Called after any change to the notes: brings both screens up to date.
static void prv_notes_changed(void) {
  if (s_menu) {
    menu_layer_reload_data(s_menu);
  }
  if (s_note_window) {
    if (prv_find_note(s_note_id) < 0) {
      // The note on screen was deleted (here or on the phone).
      window_stack_remove(s_note_window, true);
    } else {
      prv_note_refresh();
    }
  }
}

// ---------------------------------------------------------------------------
// App start and stop
// ---------------------------------------------------------------------------

static void prv_init(void) {
  const bool large_storage = persist_get_max_size() >= 64 * 1024;
  s_text_budget = large_storage ? LARGE_STORAGE_TEXT_BUDGET : SMALL_STORAGE_TEXT_BUDGET;
  s_max_notes = large_storage ? MAX_NOTES : SMALL_STORAGE_MAX_NOTES;
  prv_load();

  app_message_register_inbox_received(prv_inbox_received);
  app_message_register_outbox_sent(prv_outbox_sent);
  app_message_register_outbox_failed(prv_outbox_failed);
  app_message_open(INBOX_SIZE, OUTBOX_SIZE);

#if defined(PBL_TOUCH)
  app_touch_navigation_enable(true);  // taps and swipes drive the list and notes
#endif

  s_main_window = window_create();
  window_set_window_handlers(s_main_window, (WindowHandlers) {
    .load = prv_main_load,
    .unload = prv_main_unload,
  });
  window_stack_push(s_main_window, true);

  // Update the clock once a minute (not every second, to save battery).
  tick_timer_service_subscribe(MINUTE_UNIT, prv_tick_handler);

  // Quick Launch opens straight into dictation; what follows is set on the
  // phone (prv_after_note, and s_after_reminder in prv_reminder_answered).
  if (launch_reason() == APP_LAUNCH_QUICK_LAUNCH) {
    prv_start_dictation(true, true);
  }
}

static void prv_deinit(void) {
  if (s_remind_state != REMIND_IDLE) {
    // Closed while waiting for the phone: keep the text as a note.
    prv_add_note(s_remind_text);
  }
  tick_timer_service_unsubscribe();
  if (s_dictation) {
    dictation_session_destroy(s_dictation);
  }
  window_destroy(s_main_window);
  for (int i = 0; i < s_count; i++) {
    free(s_notes[i].text);
  }
}

int main(void) {
  prv_init();
  app_event_loop();
  prv_deinit();
}
