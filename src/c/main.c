// Notes+ : voice notes with append, and a phone-side copy shown on the settings page.
#include <pebble.h>

// ---------------------------------------------------------------------------
// Limits & storage layout
// ---------------------------------------------------------------------------
// Pebble persistent storage is small (~4 KB per app) and each key holds at
// most 256 bytes, so each note is split across up to CHUNKS_PER_NOTE keys.
#define MAX_NOTES        30
#define MAX_TEXT_LEN     1000
#define CHUNK_SIZE       PERSIST_DATA_MAX_LENGTH   // 256
#define CHUNKS_PER_NOTE  4                         // 4 * 256 >= 4 + MAX_TEXT_LEN
#define STORAGE_BUDGET   3500                      // stay safely under the app's quota
#define KEY_COUNT        1
#define KEY_NOTE_BASE    100
#define DICTATION_BUF    512
#define APPEND_SEPARATOR "\n"

enum { CMD_READY = 1, CMD_BEGIN = 2, CMD_NOTE = 3, CMD_END = 4 };
enum { MODE_NEW, MODE_APPEND };
enum { PENDING_NONE, PENDING_APPEND, PENDING_DELETE };

typedef struct {
  int32_t ts;     // creation time (also the note's id on the phone)
  char *text;
} Note;


// ---------------------------------------------------------------------------
// Localisation: language follows the watch's system language.
// To add a language: add a string array below and a check in pick_language().
// ---------------------------------------------------------------------------
typedef enum {
  S_NEW_NOTE, S_DICTATE, S_NO_NOTES, S_APPEND, S_DELETE, S_YES_DELETE,
  S_TOO_MANY, S_STORAGE_FULL, S_OUT_OF_MEMORY, S_SAVE_FAILED,
  S_NOT_FOUND, S_TOO_LONG, S_NO_DICTATION, S_COUNT
} StrId;

static const char *const STR_EN[S_COUNT] = {
  [S_NEW_NOTE]      = "+ New note",
  [S_DICTATE]       = "Dictate",
  [S_NO_NOTES]      = "No notes yet",
  [S_APPEND]        = "Append (dictate)",
  [S_DELETE]        = "Delete",
  [S_YES_DELETE]    = "Yes, delete",
  [S_TOO_MANY]      = "Too many notes.\nDelete one first.",
  [S_STORAGE_FULL]  = "Watch storage full.\nDelete a note first.",
  [S_OUT_OF_MEMORY] = "Out of memory.",
  [S_SAVE_FAILED]   = "Couldn't save fully.\nStorage may be full.",
  [S_NOT_FOUND]     = "Note not found.",
  [S_TOO_LONG]      = "Note is too long\nto append to.",
  [S_NO_DICTATION]  = "Dictation not\navailable.",
};

static const char *const STR_FR[S_COUNT] = {
  [S_NEW_NOTE]      = "+ Nouvelle note",
  [S_DICTATE]       = "Dicter",
  [S_NO_NOTES]      = "Aucune note",
  [S_APPEND]        = "Compléter (dicter)",
  [S_DELETE]        = "Supprimer",
  [S_YES_DELETE]    = "Oui, supprimer",
  [S_TOO_MANY]      = "Trop de notes.\nSupprimez-en une.",
  [S_STORAGE_FULL]  = "Stockage plein.\nSupprimez une note.",
  [S_OUT_OF_MEMORY] = "Mémoire insuffisante.",
  [S_SAVE_FAILED]   = "Sauvegarde incomplète.\nStockage plein ?",
  [S_NOT_FOUND]     = "Note introuvable.",
  [S_TOO_LONG]      = "Note trop longue\npour la compléter.",
  [S_NO_DICTATION]  = "Dictée non\ndisponible.",
};


static const char *const STR_DE[S_COUNT] = {
  [S_NEW_NOTE]      = "+ Neue Notiz",
  [S_DICTATE]       = "Diktieren",
  [S_NO_NOTES]      = "Noch keine Notizen",
  [S_APPEND]        = "Ergänzen (diktieren)",
  [S_DELETE]        = "Löschen",
  [S_YES_DELETE]    = "Ja, löschen",
  [S_TOO_MANY]      = "Zu viele Notizen.\nBitte eine löschen.",
  [S_STORAGE_FULL]  = "Speicher voll.\nBitte Notiz löschen.",
  [S_OUT_OF_MEMORY] = "Zu wenig Arbeitsspeicher.",
  [S_SAVE_FAILED]   = "Nicht vollständig\ngespeichert.",
  [S_NOT_FOUND]     = "Notiz nicht gefunden.",
  [S_TOO_LONG]      = "Notiz zu lang\nzum Ergänzen.",
  [S_NO_DICTATION]  = "Diktieren nicht\nverfügbar.",
};

static const char *const STR_ES[S_COUNT] = {
  [S_NEW_NOTE]      = "+ Nueva nota",
  [S_DICTATE]       = "Dictar",
  [S_NO_NOTES]      = "Sin notas",
  [S_APPEND]        = "Añadir (dictar)",
  [S_DELETE]        = "Eliminar",
  [S_YES_DELETE]    = "Sí, eliminar",
  [S_TOO_MANY]      = "Demasiadas notas.\nElimina una.",
  [S_STORAGE_FULL]  = "Almacenamiento lleno.\nElimina una nota.",
  [S_OUT_OF_MEMORY] = "Memoria insuficiente.",
  [S_SAVE_FAILED]   = "Guardado incompleto.\n¿Almacenamiento lleno?",
  [S_NOT_FOUND]     = "Nota no encontrada.",
  [S_TOO_LONG]      = "Nota demasiado larga\npara añadir.",
  [S_NO_DICTATION]  = "Dictado no\ndisponible.",
};

static const char *const STR_IT[S_COUNT] = {
  [S_NEW_NOTE]      = "+ Nuova nota",
  [S_DICTATE]       = "Detta",
  [S_NO_NOTES]      = "Nessuna nota",
  [S_APPEND]        = "Aggiungi (detta)",
  [S_DELETE]        = "Elimina",
  [S_YES_DELETE]    = "Sì, elimina",
  [S_TOO_MANY]      = "Troppe note.\nEliminane una.",
  [S_STORAGE_FULL]  = "Archivio pieno.\nElimina una nota.",
  [S_OUT_OF_MEMORY] = "Memoria insufficiente.",
  [S_SAVE_FAILED]   = "Salvataggio incompleto.\nArchivio pieno?",
  [S_NOT_FOUND]     = "Nota non trovata.",
  [S_TOO_LONG]      = "Nota troppo lunga\nper aggiungere.",
  [S_NO_DICTATION]  = "Dettatura non\ndisponibile.",
};

static const char *const STR_PT[S_COUNT] = {
  [S_NEW_NOTE]      = "+ Nova nota",
  [S_DICTATE]       = "Ditar",
  [S_NO_NOTES]      = "Nenhuma nota",
  [S_APPEND]        = "Acrescentar (ditar)",
  [S_DELETE]        = "Apagar",
  [S_YES_DELETE]    = "Sim, apagar",
  [S_TOO_MANY]      = "Notas demais.\nApague uma.",
  [S_STORAGE_FULL]  = "Armazenamento cheio.\nApague uma nota.",
  [S_OUT_OF_MEMORY] = "Memória insuficiente.",
  [S_SAVE_FAILED]   = "Gravação incompleta.\nArmazenamento cheio?",
  [S_NOT_FOUND]     = "Nota não encontrada.",
  [S_TOO_LONG]      = "Nota longa demais\npara acrescentar.",
  [S_NO_DICTATION]  = "Ditado\nindisponível.",
};

static const char *const *s_strings = STR_EN;
#define TR(id) (s_strings[(id)])

static void pick_language(void) {
  setlocale(LC_ALL, "");                 // month names etc. in strftime follow the watch
  const char *loc = i18n_get_system_locale();
  if (!loc) return;
  if      (strncmp(loc, "fr", 2) == 0) s_strings = STR_FR;
  else if (strncmp(loc, "de", 2) == 0) s_strings = STR_DE;
  else if (strncmp(loc, "es", 2) == 0) s_strings = STR_ES;
  else if (strncmp(loc, "it", 2) == 0) s_strings = STR_IT;
  else if (strncmp(loc, "pt", 2) == 0) s_strings = STR_PT;
}

static Note s_notes[MAX_NOTES];
static int s_count;

static Window *s_main_window;
static MenuLayer *s_menu;

static Window *s_note_window;
static ScrollLayer *s_scroll;
static TextLayer *s_note_header;
static TextLayer *s_note_body;
static int s_note_idx = -1;
static char s_header_buf[40];

static DictationSession *s_dictation;
static int s_dict_mode;
static int s_dict_target;

static ActionMenuLevel *s_action_root;
static int s_pending_action;

static bool s_quick_launch;
static bool s_exit_pending;
static AppTimer *s_exit_timer;

// Phone sync state
static bool s_js_ready;
static int s_sync_pos = -1;   // -1 idle, 0 = BEGIN, 1..count = notes, count+1 = END
static bool s_sync_dirty;
static int s_sync_retries;
static AppTimer *s_retry_timer;

static void request_sync(void);
static void show_message(const char *text);

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------
static void format_time(int32_t ts, char *buf, size_t len) {
  time_t t = (time_t)ts;
  struct tm *tm = localtime(&t);
  strftime(buf, len, clock_is_24h_style() ? "%d %b %Y  %H:%M" : "%d %b %Y  %I:%M %p", tm);
}

static uint32_t chunk_key(int note, int chunk) {
  return KEY_NOTE_BASE + note * CHUNKS_PER_NOTE + chunk;
}

static int storage_used(void) {
  int used = 0;
  for (int i = 0; i < s_count; i++) {
    used += 4 + (int)strlen(s_notes[i].text);
  }
  return used;
}

static void exit_now(void *data) {
  s_exit_timer = NULL;
  window_stack_pop_all(false);
}

static void exit_when_synced(uint32_t fallback_ms) {
  s_exit_pending = true;
  if (s_exit_timer) app_timer_cancel(s_exit_timer);
  s_exit_timer = app_timer_register(fallback_ms, exit_now, NULL);
  if (s_sync_pos < 0 && !s_sync_dirty && s_js_ready) {
    // Nothing left to send.
    request_sync();
  }
}

// ---------------------------------------------------------------------------
// Persistence
// ---------------------------------------------------------------------------
static bool write_note(int i) {
  const Note *n = &s_notes[i];
  int tlen = strlen(n->text);
  int total = 4 + tlen;
  uint8_t *buf = malloc(total);
  if (!buf) return false;
  memcpy(buf, &n->ts, 4);
  memcpy(buf + 4, n->text, tlen);

  bool ok = true;
  int off = 0;
  int c = 0;
  while (off < total && c < CHUNKS_PER_NOTE) {
    int len = total - off;
    if (len > CHUNK_SIZE) len = CHUNK_SIZE;
    if (persist_write_data(chunk_key(i, c), buf + off, len) < 0) {
      ok = false;
      break;
    }
    off += len;
    c++;
  }
  free(buf);
  for (; c < CHUNKS_PER_NOTE; c++) {
    if (persist_exists(chunk_key(i, c))) persist_delete(chunk_key(i, c));
  }
  return ok;
}

static bool save_all(void) {
  bool ok = true;
  for (int i = 0; i < s_count; i++) {
    if (!write_note(i)) ok = false;
  }
  for (int i = s_count; i < MAX_NOTES; i++) {
    for (int c = 0; c < CHUNKS_PER_NOTE; c++) {
      if (persist_exists(chunk_key(i, c))) persist_delete(chunk_key(i, c));
    }
  }
  persist_write_int(KEY_COUNT, s_count);
  return ok;
}

static void load_notes(void) {
  int stored = persist_exists(KEY_COUNT) ? persist_read_int(KEY_COUNT) : 0;
  if (stored < 0 || stored > MAX_NOTES) stored = 0;

  s_count = 0;
  for (int i = 0; i < stored; i++) {
    int total = 0;
    for (int c = 0; c < CHUNKS_PER_NOTE && persist_exists(chunk_key(i, c)); c++) {
      total += persist_get_size(chunk_key(i, c));
    }
    if (total < 4) continue;

    uint8_t *buf = malloc(total);
    if (!buf) break;
    int off = 0;
    for (int c = 0; c < CHUNKS_PER_NOTE && off < total && persist_exists(chunk_key(i, c)); c++) {
      int n = persist_read_data(chunk_key(i, c), buf + off, total - off);
      if (n > 0) off += n;
    }
    if (off < 4) { free(buf); continue; }

    int tlen = off - 4;
    char *text = malloc(tlen + 1);
    if (!text) { free(buf); break; }
    Note note;
    memcpy(&note.ts, buf, 4);
    memcpy(text, buf + 4, tlen);
    text[tlen] = '\0';
    note.text = text;
    free(buf);
    s_notes[s_count++] = note;
  }
  if (s_count != stored) save_all();  // repack if anything was unreadable
}

// ---------------------------------------------------------------------------
// Note operations
// ---------------------------------------------------------------------------
static const char *add_note(const char *text) {
  int len = strlen(text);
  if (len > MAX_TEXT_LEN) len = MAX_TEXT_LEN;
  if (s_count >= MAX_NOTES) return TR(S_TOO_MANY);
  if (storage_used() + 4 + len > STORAGE_BUDGET) return TR(S_STORAGE_FULL);

  char *copy = malloc(len + 1);
  if (!copy) return TR(S_OUT_OF_MEMORY);
  memcpy(copy, text, len);
  copy[len] = '\0';

  for (int i = s_count; i > 0; i--) s_notes[i] = s_notes[i - 1];
  s_notes[0].ts = (int32_t)time(NULL);
  s_notes[0].text = copy;
  s_count++;

  if (!save_all()) return TR(S_SAVE_FAILED);
  request_sync();
  return NULL;
}

static const char *append_note(int idx, const char *text) {
  if (idx < 0 || idx >= s_count) return TR(S_NOT_FOUND);
  Note *n = &s_notes[idx];
  int old_len = strlen(n->text);
  int sep_len = strlen(APPEND_SEPARATOR);
  int add_len = strlen(text);
  int new_len = old_len + sep_len + add_len;

  if (new_len > MAX_TEXT_LEN) return TR(S_TOO_LONG);
  if (storage_used() + sep_len + add_len > STORAGE_BUDGET) return TR(S_STORAGE_FULL);

  char *grown = malloc(new_len + 1);
  if (!grown) return TR(S_OUT_OF_MEMORY);
  memcpy(grown, n->text, old_len);
  memcpy(grown + old_len, APPEND_SEPARATOR, sep_len);
  memcpy(grown + old_len + sep_len, text, add_len);
  grown[new_len] = '\0';
  free(n->text);
  n->text = grown;

  if (!write_note(idx)) return TR(S_SAVE_FAILED);
  request_sync();
  return NULL;
}

static void delete_note(int idx) {
  if (idx < 0 || idx >= s_count) return;
  free(s_notes[idx].text);
  for (int i = idx; i < s_count - 1; i++) s_notes[i] = s_notes[i + 1];
  s_count--;
  save_all();
  request_sync();
}

// ---------------------------------------------------------------------------
// Phone sync: BEGIN(count) -> NOTE x count -> END, one message at a time
// ---------------------------------------------------------------------------
static void sync_finished(void) {
  s_sync_pos = -1;
  s_sync_retries = 0;
  if (s_exit_pending) exit_now(NULL);
}

static void sync_send_next(void);

static void retry_cb(void *data) {
  s_retry_timer = NULL;
  sync_send_next();
}

static void schedule_retry(void) {
  if (++s_sync_retries > 5) {
    sync_finished();
    return;
  }
  if (!s_retry_timer) s_retry_timer = app_timer_register(1000, retry_cb, NULL);
}

static void sync_send_next(void) {
  if (s_sync_pos < 0) return;
  DictionaryIterator *it;
  if (app_message_outbox_begin(&it) != APP_MSG_OK) {
    schedule_retry();
    return;
  }
  if (s_sync_pos == 0) {
    dict_write_int32(it, MESSAGE_KEY_Cmd, CMD_BEGIN);
    dict_write_int32(it, MESSAGE_KEY_Count, s_count);
  } else if (s_sync_pos <= s_count) {
    const Note *n = &s_notes[s_sync_pos - 1];
    dict_write_int32(it, MESSAGE_KEY_Cmd, CMD_NOTE);
    dict_write_int32(it, MESSAGE_KEY_Index, s_sync_pos - 1);
    dict_write_int32(it, MESSAGE_KEY_Time, n->ts);
    dict_write_cstring(it, MESSAGE_KEY_Text, n->text);
  } else {
    dict_write_int32(it, MESSAGE_KEY_Cmd, CMD_END);
  }
  app_message_outbox_send();
}

static void request_sync(void) {
  if (!s_js_ready) return;           // phone will ask when it's ready
  if (s_sync_pos >= 0) {             // mid-sync: restart once current message lands
    s_sync_dirty = true;
    return;
  }
  s_sync_pos = 0;
  s_sync_retries = 0;
  sync_send_next();
}

static void outbox_sent(DictionaryIterator *it, void *ctx) {
  if (s_sync_pos < 0) return;
  s_sync_retries = 0;
  if (s_sync_dirty) {
    s_sync_dirty = false;
    s_sync_pos = 0;
  } else if (++s_sync_pos > s_count + 1) {
    sync_finished();
    return;
  }
  sync_send_next();
}

static void outbox_failed(DictionaryIterator *it, AppMessageResult reason, void *ctx) {
  if (s_sync_pos >= 0) schedule_retry();
}

static void inbox_received(DictionaryIterator *it, void *ctx) {
  Tuple *t = dict_find(it, MESSAGE_KEY_Cmd);
  if (t && t->value->int32 == CMD_READY) {
    s_js_ready = true;
    request_sync();
  }
}

// ---------------------------------------------------------------------------
// Little auto-dismissing message window
// ---------------------------------------------------------------------------
static Window *s_msg_window;
static TextLayer *s_msg_layer;
static AppTimer *s_msg_timer;
static char s_msg_buf[64];

static void msg_timeout(void *data) {
  s_msg_timer = NULL;
  if (s_msg_window) window_stack_remove(s_msg_window, true);
}

static void msg_load(Window *w) {
  Layer *root = window_get_root_layer(w);
  GRect b = layer_get_bounds(root);
  s_msg_layer = text_layer_create(GRect(PBL_IF_ROUND_ELSE(20, 6), b.size.h / 2 - 60, b.size.w - 2 * PBL_IF_ROUND_ELSE(20, 6), 120));
  text_layer_set_text(s_msg_layer, s_msg_buf);
  text_layer_set_font(s_msg_layer, fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD));
  text_layer_set_text_alignment(s_msg_layer, GTextAlignmentCenter);
  text_layer_set_background_color(s_msg_layer, GColorClear);
  text_layer_set_text_color(s_msg_layer, GColorWhite);
  layer_add_child(root, text_layer_get_layer(s_msg_layer));
}

static void msg_unload(Window *w) {
  if (s_msg_timer) { app_timer_cancel(s_msg_timer); s_msg_timer = NULL; }
  text_layer_destroy(s_msg_layer);
  window_destroy(w);
  s_msg_window = NULL;
}

static void show_message(const char *text) {
  if (s_msg_window) window_stack_remove(s_msg_window, false);
  strncpy(s_msg_buf, text, sizeof(s_msg_buf) - 1);
  s_msg_buf[sizeof(s_msg_buf) - 1] = '\0';
  s_msg_window = window_create();
  window_set_background_color(s_msg_window, PBL_IF_COLOR_ELSE(GColorDarkCandyAppleRed, GColorBlack));
  window_set_window_handlers(s_msg_window, (WindowHandlers){ .load = msg_load, .unload = msg_unload });
  window_stack_push(s_msg_window, true);
  vibes_double_pulse();
  s_msg_timer = app_timer_register(2500, msg_timeout, NULL);
}

// ---------------------------------------------------------------------------
// Dictation
// ---------------------------------------------------------------------------
static void note_refresh(void);

static void dictation_cb(DictationSession *session, DictationSessionStatus status,
                         char *transcription, void *ctx) {
  bool saved = false;
  if (status == DictationSessionStatusSuccess && transcription && transcription[0]) {
    const char *err = (s_dict_mode == MODE_NEW)
                          ? add_note(transcription)
                          : append_note(s_dict_target, transcription);
    if (err) {
      show_message(err);
    } else {
      saved = true;
      menu_layer_reload_data(s_menu);
      if (s_dict_mode == MODE_NEW) {
        menu_layer_set_selected_index(s_menu, (MenuIndex){ .section = 0, .row = 1 },
                                      MenuRowAlignCenter, false);
      } else if (s_note_window) {
        note_refresh();
      }
    }
  }

  if (s_quick_launch) {
    s_quick_launch = false;
    if (saved) exit_when_synced(4000);
    else if (status == DictationSessionStatusSuccess) s_exit_timer = app_timer_register(2800, exit_now, NULL);  // let the error show
    else exit_now(NULL);
  }
}

static void start_dictation(int mode, int target) {
  s_dict_mode = mode;
  s_dict_target = target;
  if (!s_dictation) {
    s_dictation = dictation_session_create(DICTATION_BUF, dictation_cb, NULL);
  }
  if (s_dictation) {
    dictation_session_start(s_dictation);
  } else {
    show_message(TR(S_NO_DICTATION));
  }
}

// ---------------------------------------------------------------------------
// Note detail window
// ---------------------------------------------------------------------------
static void note_refresh(void) {
  if (!s_note_window || s_note_idx < 0 || s_note_idx >= s_count) return;
  Note *n = &s_notes[s_note_idx];
  format_time(n->ts, s_header_buf, sizeof(s_header_buf));
  text_layer_set_text(s_note_header, s_header_buf);
  text_layer_set_text(s_note_body, n->text);

  GRect b = layer_get_bounds(window_get_root_layer(s_note_window));
  int pad = PBL_IF_ROUND_ELSE(22, 6);
  int w = b.size.w - 2 * pad;
  int top = PBL_IF_ROUND_ELSE(28, 4);
  layer_set_frame(text_layer_get_layer(s_note_header), GRect(pad, top, w, 24));
  layer_set_frame(text_layer_get_layer(s_note_body), GRect(pad, top + 24, w, 4000));
  GSize sz = text_layer_get_content_size(s_note_body);
  layer_set_frame(text_layer_get_layer(s_note_body), GRect(pad, top + 24, w, sz.h + 6));
  scroll_layer_set_content_size(s_scroll, GSize(b.size.w, top + 24 + sz.h + PBL_IF_ROUND_ELSE(60, 16)));
}

static void action_performed(ActionMenu *menu, const ActionMenuItem *item, void *ctx) {
  s_pending_action = (int)(uintptr_t)action_menu_item_get_action_data(item);
}

static void actions_closed(ActionMenu *menu, const ActionMenuItem *item, void *ctx) {
  action_menu_hierarchy_destroy(s_action_root, NULL, NULL);
  s_action_root = NULL;

  int action = s_pending_action;
  s_pending_action = PENDING_NONE;
  if (action == PENDING_APPEND) {
    start_dictation(MODE_APPEND, s_note_idx);
  } else if (action == PENDING_DELETE) {
    delete_note(s_note_idx);
    menu_layer_reload_data(s_menu);
    if (s_note_window) window_stack_remove(s_note_window, true);
  }
}

static void open_note_actions(void) {
  if (s_action_root) return;
  s_pending_action = PENDING_NONE;
  s_action_root = action_menu_level_create(2);
  action_menu_level_add_action(s_action_root, TR(S_APPEND), action_performed,
                               (void *)(uintptr_t)PENDING_APPEND);
  ActionMenuLevel *confirm = action_menu_level_create(1);
  action_menu_level_add_action(confirm, TR(S_YES_DELETE), action_performed,
                               (void *)(uintptr_t)PENDING_DELETE);
  action_menu_level_add_child(s_action_root, confirm, TR(S_DELETE));

  ActionMenuConfig cfg = {
    .root_level = s_action_root,
    .colors = {
      .background = PBL_IF_COLOR_ELSE(GColorChromeYellow, GColorWhite),
      .foreground = GColorBlack,
    },
    .align = ActionMenuAlignCenter,
    .did_close = actions_closed,
  };
  action_menu_open(&cfg);
}

static void note_select_click(ClickRecognizerRef rec, void *ctx) {
  open_note_actions();
}

static void note_click_config(void *ctx) {
  window_single_click_subscribe(BUTTON_ID_SELECT, note_select_click);
}

static void note_load(Window *w) {
  Layer *root = window_get_root_layer(w);
  GRect b = layer_get_bounds(root);

  s_scroll = scroll_layer_create(b);
  scroll_layer_set_click_config_onto_window(s_scroll, w);
  scroll_layer_set_callbacks(s_scroll, (ScrollLayerCallbacks){ .click_config_provider = note_click_config });
  scroll_layer_set_shadow_hidden(s_scroll, true);

  s_note_header = text_layer_create(GRect(0, 0, b.size.w, 24));
  text_layer_set_font(s_note_header, fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD));
  text_layer_set_text_color(s_note_header, PBL_IF_COLOR_ELSE(GColorDarkGray, GColorBlack));
  text_layer_set_background_color(s_note_header, GColorClear);
  text_layer_set_text_alignment(s_note_header, PBL_IF_ROUND_ELSE(GTextAlignmentCenter, GTextAlignmentLeft));

  s_note_body = text_layer_create(GRect(0, 24, b.size.w, 4000));
  text_layer_set_font(s_note_body, fonts_get_system_font(FONT_KEY_GOTHIC_24));
  text_layer_set_background_color(s_note_body, GColorClear);
  text_layer_set_overflow_mode(s_note_body, GTextOverflowModeWordWrap);
  text_layer_set_text_alignment(s_note_body, PBL_IF_ROUND_ELSE(GTextAlignmentCenter, GTextAlignmentLeft));

  scroll_layer_add_child(s_scroll, text_layer_get_layer(s_note_header));
  scroll_layer_add_child(s_scroll, text_layer_get_layer(s_note_body));
  layer_add_child(root, scroll_layer_get_layer(s_scroll));

  note_refresh();
}

static void note_unload(Window *w) {
  text_layer_destroy(s_note_header);
  text_layer_destroy(s_note_body);
  scroll_layer_destroy(s_scroll);
  window_destroy(w);
  s_note_window = NULL;
  s_note_idx = -1;
}

static void open_note(int idx) {
  s_note_idx = idx;
  s_note_window = window_create();
  window_set_window_handlers(s_note_window, (WindowHandlers){ .load = note_load, .unload = note_unload });
  window_stack_push(s_note_window, true);
}

// ---------------------------------------------------------------------------
// Main list
// ---------------------------------------------------------------------------
static uint16_t menu_num_rows(MenuLayer *ml, uint16_t section, void *ctx) {
  return s_count + 1;
}

static int16_t menu_cell_height(MenuLayer *ml, MenuIndex *idx, void *ctx) {
  return PBL_IF_ROUND_ELSE(menu_layer_is_index_selected(ml, idx) ? 60 : 40, 52);
}

static void menu_draw_row(GContext *g, const Layer *cell, MenuIndex *idx, void *ctx) {
  if (idx->row == 0) {
    menu_cell_basic_draw(g, cell, TR(S_NEW_NOTE), s_count ? TR(S_DICTATE) : TR(S_NO_NOTES), NULL);
    return;
  }
  const Note *n = &s_notes[idx->row - 1];
  static char preview[64];
  static char when[40];
  int i = 0;
  for (; i < (int)sizeof(preview) - 1 && n->text[i]; i++) {
    preview[i] = (n->text[i] == '\n') ? ' ' : n->text[i];
  }
  preview[i] = '\0';
  format_time(n->ts, when, sizeof(when));
  menu_cell_basic_draw(g, cell, preview, when, NULL);
}

static void menu_select(MenuLayer *ml, MenuIndex *idx, void *ctx) {
  if (idx->row == 0) start_dictation(MODE_NEW, -1);
  else open_note(idx->row - 1);
}

static void main_load(Window *w) {
  Layer *root = window_get_root_layer(w);
  s_menu = menu_layer_create(layer_get_bounds(root));
  menu_layer_set_callbacks(s_menu, NULL, (MenuLayerCallbacks){
    .get_num_rows = menu_num_rows,
    .get_cell_height = menu_cell_height,
    .draw_row = menu_draw_row,
    .select_click = menu_select,
  });
  menu_layer_set_highlight_colors(s_menu, GColorBlack, GColorWhite);
  menu_layer_set_click_config_onto_window(s_menu, w);
  layer_add_child(root, menu_layer_get_layer(s_menu));
}

static void main_unload(Window *w) {
  menu_layer_destroy(s_menu);
}

// ---------------------------------------------------------------------------
// App lifecycle
// ---------------------------------------------------------------------------
static void init(void) {
  pick_language();
  load_notes();

  app_message_register_inbox_received(inbox_received);
  app_message_register_outbox_sent(outbox_sent);
  app_message_register_outbox_failed(outbox_failed);
  app_message_open(256, 1200);

#if defined(PBL_TOUCH)
  app_touch_navigation_enable(true);   // taps/swipes drive the menu and scroll views
#endif

  s_main_window = window_create();
  window_set_window_handlers(s_main_window, (WindowHandlers){ .load = main_load, .unload = main_unload });
  window_stack_push(s_main_window, true);

  if (launch_reason() == APP_LAUNCH_QUICK_LAUNCH) {
    s_quick_launch = true;
    start_dictation(MODE_NEW, -1);
  }
}

static void deinit(void) {
  if (s_dictation) dictation_session_destroy(s_dictation);
  window_destroy(s_main_window);
  for (int i = 0; i < s_count; i++) free(s_notes[i].text);
}

int main(void) {
  init();
  app_event_loop();
  deinit();
}
