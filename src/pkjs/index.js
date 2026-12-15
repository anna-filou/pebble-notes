// Notes++ - phone side.
//
// This code runs inside the Pebble app on the phone. It does three jobs:
//   1. Keeps a copy of every note, so they can be read, edited and copied
//      on the settings page. The rules for comparing and merging notes are
//      in notes.js.
//   2. Shows the settings page (built by Clay): all notes in one text box,
//      and how the list on the watch looks.
//   3. Keeps the phone's notes and the watch's notes in step.
//   4. Puts reminders on the timeline when the watch asks (dictated text with
//      a time in it; the watch finds the time and asks first).
//
// How the phone and the watch stay in step
// ----------------------------------------
// Every note has an id (the time it was created, in seconds) and the time it
// was last changed. Both sides also remember recent deletions, with the time
// of the deletion.
//   - When the watch app opens, the phone says hello. The watch sends all its
//     notes and the deletions the phone hasn't heard about yet.
//   - The phone merges them with its own copy. Where the two sides disagree
//     about a note, the later change wins: a newer edit beats an older edit
//     or deletion, and a newer deletion beats an older edit.
//   - The phone sends back what the watch is missing or should delete, then
//     "done".
// The phone keeps every note; the watch holds the top of the list, as many
// as fit (it says how much room it has). Notes below that stay on the phone
// and on the settings page, and go back to the watch when there is room. A
// watch that is full moves its bottom notes to the phone to make room for a
// new one, and says so with a "deletion" at time 0.
// Every change on the watch, and every Save on the settings page, starts the
// same exchange again (if the watch app is open).

var Clay = require('@rebble/clay');
var clayConfig = require('./config');
var textareaComponent = require('./textarea');
var pageScript = require('./page-script');
var noteRules = require('./notes');

// We handle opening and closing the settings page ourselves (below) instead of
// letting Clay send the box's text straight to the watch. pageScript sets the
// button colours and makes the Copy button work.
var clay = new Clay(clayConfig, pageScript, { autoHandleEvents: false });
clay.registerComponent(textareaComponent);

// ---------------------------------------------------------------------------
// Limits and messages (must match the watch code in src/c/main.c)
// ---------------------------------------------------------------------------

var MAX_DELETED = 200;      // deletions the phone remembers
var SEND_RETRIES = 3;       // tries per message before giving up

var CMD = {
  HELLO: 1,    // phone -> watch: the phone is ready; send your notes
  BEGIN: 2,    // watch -> phone: the watch's notes follow
  NOTE: 3,     // watch -> phone: one note
  DELETED: 4,  // watch -> phone: a note deleted on the watch
  END: 5,      // watch -> phone: that was all
  PUT: 6,      // phone -> watch: add this note, or replace it
  REMOVE: 7,   // phone -> watch: delete this note, or take it off the watch
  DONE: 8,     // phone -> watch: no more changes; we are in step
  REMIND: 9,   // watch -> phone: make this reminder
  REMINDED: 10 // phone -> watch: COUNT says how it went (REMINDED_...)
};

// How a reminder went (COUNT in CMD.REMINDED)
var REMINDED_FAILED = 0;
var REMINDED_OK = 1;
var REMINDED_NOT_ALLOWED = 2;  // the user hasn't allowed Notes++ on the timeline

var STORAGE_KEY = 'notes-plus-plus-state';

// ---------------------------------------------------------------------------
// The notes, as stored on the phone
// ---------------------------------------------------------------------------
//
// state.notes      { id: { id, changed, rank, text, onWatch } }
//                  id: when the note was made (its date); rank: its place
//                  in the list, the highest at the top
//                  onWatch: the watch had this note the last time it sent
//                  its notes
// state.deleted    { id: when }, notes deleted on either side
// state.lastSync   when the watch last sent its notes
// state.installId  which copy of the watch app that was (see main.c)
// state.shown      the notes shown in the settings box when it was last
//                  opened, in order: [{ id, text }]
// state.settings   { previewLines, showDate }: how the watch's list looks
//                  { reminders, remindDefault }: when dictation looks for
//                  reminders (0 never, 1 Quick Launch, 2 Quick Launch and
//                  the app), and the time for a day without one ("10:00")
//                  { dayStart }: the hour daytime starts (9), so "tomorrow
//                  at 2" is 14:00
//                  { afterNote, afterReminder }: what Quick Launch does once
//                  it has made a note (0 show the list, 1 open the note,
//                  2 close the app) or a reminder (0 or 2)

function loadState() {
  try {
    var state = JSON.parse(localStorage.getItem(STORAGE_KEY));
    if (state && state.notes) {
      state.deleted = state.deleted || {};
      var defaults = defaultSettings();
      state.settings = state.settings || {};
      Object.keys(defaults).forEach(function(key) {
        if (state.settings[key] === undefined) {
          state.settings[key] = defaults[key];
        }
      });
      state.shown = (state.shown || []).filter(function(note) {
        return note && typeof note === 'object';
      });
      // Saved before 1.4: notes were in date order, so their date is their
      // place.
      Object.keys(state.notes).forEach(function(id) {
        state.notes[id].rank = noteRules.rankOf(state.notes[id]);
      });
      return state;
    }
  } catch (e) {
    console.log('Could not read saved notes: ' + e);
  }
  return { notes: {}, deleted: {}, lastSync: 0, installId: null, shown: [],
           settings: defaultSettings() };
}

function defaultSettings() {
  return { previewLines: 2, showDate: false, reminders: 2, remindDefault: '10:00',
           dayStart: 9, afterNote: 0, afterReminder: 0 };
}

function saveState(state) {
  // Forget the oldest deletions once there are many.
  var ids = Object.keys(state.deleted);
  if (ids.length > MAX_DELETED) {
    ids.sort(function(a, b) { return state.deleted[b] - state.deleted[a]; });
    ids.slice(MAX_DELETED).forEach(function(id) { delete state.deleted[id]; });
  }
  localStorage.setItem(STORAGE_KEY, JSON.stringify(state));
}

function now() {
  return Math.floor(Date.now() / 1000);
}

// The notes in list order: highest rank first, then newest first.
function sortedNotes(state) {
  return Object.keys(state.notes).map(function(id) {
    return state.notes[id];
  }).sort(function(a, b) {
    return noteRules.rankOf(b) - noteRules.rankOf(a) || b.id - a.id;
  });
}

// The first free id at or after a time. A note's id is when it was made.
function freeId(state, when) {
  var id = when;
  while (state.notes[id] || state.deleted[id]) {
    id++;
  }
  return id;
}

// An id for a note made on the phone now.
function newId(state) {
  return freeId(state, now());
}

// ---------------------------------------------------------------------------
// Messages between the watch and the phone
// ---------------------------------------------------------------------------

var incoming = null;  // the watch's notes, while they are arriving

// Sends messages one at a time, each after the previous one arrived.
function sendAll(messages, done) {
  var index = 0;
  var triesLeft = SEND_RETRIES;
  function sendNext() {
    if (index >= messages.length) {
      done(true);
      return;
    }
    Pebble.sendAppMessage(messages[index], function() {
      index++;
      triesLeft = SEND_RETRIES;
      sendNext();
    }, function() {
      triesLeft--;
      if (triesLeft > 0) {
        setTimeout(sendNext, 500);
      } else {
        done(false);
      }
    });
  }
  sendNext();
}

// "10:00" -> 600. Anything else -> 600 too.
function minutesOf(text) {
  var match = /^(\d{1,2}):(\d{2})/.exec(text || '');
  if (!match || +match[1] > 23 || +match[2] > 59) {
    return 10 * 60;
  }
  return +match[1] * 60 + +match[2];
}

// Asks the watch for its notes, and gives it the settings. Works only while
// the watch app is open; it says hello again every time the app opens.
function sayHello() {
  var settings = loadState().settings;
  Pebble.sendAppMessage({
    CMD: CMD.HELLO,
    PREVIEW_LINES: settings.previewLines,
    SHOW_DATE: settings.showDate ? 1 : 0,
    REMINDERS: settings.reminders,
    REMIND_DEFAULT: minutesOf(settings.remindDefault),
    DAY_START: settings.dayStart,
    AFTER_NOTE: settings.afterNote,
    AFTER_REMINDER: settings.afterReminder
  }, function() {}, function() {
    console.log('The watch app is not open; it will sync when it opens');
  });
}

function receiveSnapshot(snapshot) {
  var state = loadState();
  var toWatch = noteRules.merge(state, snapshot);
  state.lastSync = now();
  saveState(state);

  // Removes first, to make room for the notes that follow.
  var messages = [];
  toWatch.remove.forEach(function(gone) {
    messages.push({ CMD: CMD.REMOVE, NOTE_ID: gone.id, NOTE_TIME: gone.when });
  });
  toWatch.put.forEach(function(note) {
    messages.push({
      CMD: CMD.PUT,
      NOTE_ID: note.id,
      NOTE_TIME: note.changed,
      NOTE_RANK: note.rank,
      NOTE_TEXT: note.text
    });
  });
  messages.push({ CMD: CMD.DONE });

  sendAll(messages, function(ok) {
    console.log(ok ? 'In step with the watch (sent ' + toWatch.put.length +
                     ' notes, ' + toWatch.remove.length + ' deletions)'
                   : 'Could not send changes to the watch; will retry next time');
  });
}

// The phone side has started (this happens when the watch app opens, and
// when the settings page opens).
Pebble.addEventListener('ready', function() {
  sayHello();
});

Pebble.addEventListener('appmessage', function(e) {
  var p = e.payload || {};
  if (p.CMD === CMD.BEGIN) {
    incoming = { installId: p.INSTALL_ID, notes: [], deleted: [],
                 room: p.ROOM_NOTES ? { notes: p.ROOM_NOTES, bytes: p.ROOM_BYTES } : null };
  } else if (p.CMD === CMD.NOTE && incoming) {
    incoming.notes.push({ id: p.NOTE_ID, changed: p.NOTE_TIME, rank: p.NOTE_RANK,
                          text: p.NOTE_TEXT || '' });
  } else if (p.CMD === CMD.DELETED && incoming) {
    incoming.deleted.push({ id: p.NOTE_ID, when: p.NOTE_TIME });
  } else if (p.CMD === CMD.END && incoming) {
    var snapshot = incoming;
    incoming = null;
    receiveSnapshot(snapshot);  // only ever merge a complete list
  } else if (p.CMD === CMD.REMIND) {
    makeReminder(p.NOTE_ID, p.REMIND_AT, p.NOTE_TEXT || 'Reminder');
  }
});

// ---------------------------------------------------------------------------
// Reminders
// ---------------------------------------------------------------------------

// Makes the reminder and tells the watch how it went. The Pebble app asks
// the user to allow Notes++ on the timeline when it is installed (Timeline
// in usesPermissions, package.json). Until they allow it, the Pebble app
// drops pins without saying so; hence the check first. Asking for a pin
// anyway shows the user the question again.
function makeReminder(id, at, title) {
  function answer(result) {
    Pebble.sendAppMessage({ CMD: CMD.REMINDED, NOTE_ID: id, COUNT: result });
  }
  if (!Pebble.permissions || typeof Pebble.permissions.query !== 'function') {
    // A phone app without permissions: pins are always allowed.
    answer(insertReminder(id, at, title) ? REMINDED_OK : REMINDED_FAILED);
    return;
  }
  Pebble.permissions.query('Timeline').then(function(state) {
    if (state === 'granted') {
      answer(insertReminder(id, at, title) ? REMINDED_OK : REMINDED_FAILED);
    } else {
      console.log('Timeline not allowed (' + state + ')');
      if (state === 'prompt') {
        insertReminder(id, at, title);  // dropped, but asks the user again
      }
      answer(REMINDED_NOT_ALLOWED);
    }
  }, function(error) {
    console.log('Could not check the timeline permission: ' + error);
    answer(insertReminder(id, at, title) ? REMINDED_OK : REMINDED_FAILED);
  });
}

// Puts a pin on the timeline at the time, with a reminder (one buzz) at the
// same time. at is the watch's local time, "2026-12-15 20:00". Returns true
// if the phone took it.
function insertReminder(id, at, title) {
  var match = /^(\d{4})-(\d{2})-(\d{2}) (\d{2}):(\d{2})$/.exec(at || '');
  if (!match || typeof Pebble.insertTimelinePin !== 'function') {
    console.log('Cannot make the reminder: ' + (match ? 'no timeline pins here' : at));
    return false;
  }
  var time = new Date(+match[1], +match[2] - 1, +match[3], +match[4], +match[5]).toISOString();
  var icon = 'system://images/NOTIFICATION_REMINDER';
  try {
    Pebble.insertTimelinePin({
      id: 'reminder-' + id,
      time: time,
      layout: { type: 'genericPin', title: title, tinyIcon: icon },
      reminders: [{
        time: time,
        layout: { type: 'genericReminder', title: title, tinyIcon: icon }
      }]
    });
  } catch (error) {
    console.log('Cannot make the reminder: ' + error);
    return false;
  }
  console.log('Reminder at ' + time + ': ' + title);
  return true;
}

// ---------------------------------------------------------------------------
// The settings page
// ---------------------------------------------------------------------------

// The gear icon was tapped: fill the box with the notes and show the page.
// The most notes the watch holds: 100 where each app has 1 MB of storage
// (Pebble Time 2, Pebble 2 Duo, Pebble Round 2), 30 on the older watches
// (MAX_NOTES and SMALL_STORAGE_MAX_NOTES in main.c).
function watchMaxNotes() {
  var watch = Pebble.getActiveWatchInfo && Pebble.getActiveWatchInfo();
  var platform = watch && watch.platform;
  return ['basalt', 'chalk', 'diorite'].indexOf(platform) >= 0 ? 30 : 100;
}

Pebble.addEventListener('showConfiguration', function() {
  var state = loadState();
  var notes = sortedNotes(state);
  state.shown = notes.map(function(note) {
    return { id: note.id, text: note.text };
  });
  saveState(state);
  clay.setSettings('NOTES', noteRules.boxText(notes));
  clay.setSettings('PREVIEW_LINES', String(state.settings.previewLines));
  clay.setSettings('SHOW_DATE', state.settings.showDate);
  clay.setSettings('REMINDERS', String(state.settings.reminders));
  clay.setSettings('REMIND_DEFAULT', state.settings.remindDefault);
  clay.setSettings('DAY_START', String(state.settings.dayStart));
  clay.setSettings('AFTER_NOTE', String(state.settings.afterNote));
  clay.setSettings('AFTER_REMINDER', String(state.settings.afterReminder));
  clayConfig[1].defaultValue = clayConfig.introText(watchMaxNotes());
  Pebble.openURL(clay.generateUrl());
});

// The page was closed. If Save was pressed, e.response holds the box's text.
Pebble.addEventListener('webviewclosed', function(e) {
  if (!e || !e.response) {
    return;  // closed without saving
  }
  var settings;
  try {
    settings = clay.getSettings(e.response, false);
  } catch (error) {
    console.log('Could not read the settings page: ' + error);
    return;
  }
  var text = settings.NOTES && settings.NOTES.value;

  var state = loadState();
  if (settings.PREVIEW_LINES) {
    var lines = parseInt(settings.PREVIEW_LINES.value, 10);
    state.settings.previewLines = lines >= 1 && lines <= 3 ? lines : 2;
  }
  if (settings.SHOW_DATE) {
    state.settings.showDate = !!settings.SHOW_DATE.value;
  }
  if (settings.REMINDERS) {
    var reminders = parseInt(settings.REMINDERS.value, 10);
    state.settings.reminders = reminders >= 0 && reminders <= 2 ? reminders : 2;
  }
  if (settings.REMIND_DEFAULT) {
    var minutes = minutesOf(settings.REMIND_DEFAULT.value);
    state.settings.remindDefault = ('0' + Math.floor(minutes / 60)).slice(-2) + ':' +
                                   ('0' + minutes % 60).slice(-2);
  }
  if (settings.DAY_START) {
    var dayStart = parseInt(settings.DAY_START.value, 10);
    state.settings.dayStart = dayStart >= 0 && dayStart <= 12 ? dayStart : 9;
  }
  if (settings.AFTER_NOTE) {
    var afterNote = parseInt(settings.AFTER_NOTE.value, 10);
    state.settings.afterNote = afterNote >= 0 && afterNote <= 2 ? afterNote : 0;
  }
  if (settings.AFTER_REMINDER) {
    var afterReminder = parseInt(settings.AFTER_REMINDER.value, 10);
    state.settings.afterReminder = afterReminder === 2 ? 2 : 0;
  }
  // Compare with the notes as they were shown when the page opened, so only
  // what was changed in the box counts. (The watch may have changed other
  // notes while the page was open.)
  var shown = state.shown;
  var entries = noteRules.parseBoxEntries(text);
  var after = entries.map(function(entry) { return entry.text; });
  var changes = noteRules.diffNotes(
      shown.map(function(note) { return note.text; }), after);
  var time = now();
  var moved = 0;
  var boxIds = [];  // the id of each note in the box, from the top

  // The date typed above a note, in seconds, or null if there is none.
  function typedDate(entry) {
    return entry.date ? noteRules.parseDateLine(entry.date) : null;
  }

  changes.same.concat(changes.edits).forEach(function(pair) {
    var id = shown[pair[0]].id;
    var entry = entries[pair[1]];
    var old = state.notes[id];
    var rank = old ? noteRules.rankOf(old) : undefined;
    var when = typedDate(entry);
    if (when !== null && entry.date !== noteRules.dateLine(id)) {
      // The date was changed. A note's id is its date, so the note gets a
      // new id, keeping its place, and the old id is recorded as deleted
      // (the watch then does the same).
      if (old) {
        delete state.notes[id];
      }
      state.deleted[id] = time;
      var movedId = freeId(state, when);
      state.notes[movedId] = { id: movedId, changed: time, rank: rank, text: entry.text,
                               onWatch: false };
      boxIds[pair[1]] = movedId;
      moved++;
    } else if (!old && shown[pair[0]].text === entry.text) {
      // Deleted on the watch while the page was open, and not changed here.
    } else {
      if (shown[pair[0]].text !== entry.text) {
        state.notes[id] = {
          id: id,
          changed: time,
          rank: rank,
          text: entry.text,
          onWatch: old ? old.onWatch : false
        };
        delete state.deleted[id];
      }
      boxIds[pair[1]] = id;
    }
  });
  changes.deleted.forEach(function(index) {
    var id = shown[index].id;
    if (state.notes[id]) {
      delete state.notes[id];
      state.deleted[id] = time;
    }
  });
  // New notes: dated by the line above them, or now.
  changes.added.forEach(function(index) {
    var when = typedDate(entries[index]);
    var id = when === null ? newId(state) : freeId(state, when);
    state.notes[id] = { id: id, changed: time, text: entries[index].text, onWatch: false };
    boxIds[index] = id;
  });

  // The order of the box is the order of the list. Notes that are out of
  // place (moved in the box, or new) get a new rank.
  var top = time;
  Object.keys(state.notes).forEach(function(id) {
    var rank = state.notes[id].rank;
    if (typeof rank === 'number' && rank >= top) {
      top = rank + 1;
    }
  });
  var inBox = boxIds.filter(function(id) {
    return id !== undefined && state.notes[id];
  });
  var ranks = noteRules.placeRanks(inBox.map(function(id) {
    return state.notes[id].rank;
  }), top);
  var reordered = 0;
  inBox.forEach(function(id, i) {
    var note = state.notes[id];
    if (note.rank !== ranks[i]) {
      if (typeof note.rank === 'number') {
        reordered++;
      }
      note.rank = ranks[i];
      note.changed = time;
    }
  });

  saveState(state);
  console.log('Saved: ' + changes.edits.length + ' edited, ' + moved + ' redated, ' +
              reordered + ' reordered, ' +
              changes.deleted.length + ' deleted, ' + changes.added.length + ' new');
  sayHello();  // syncs now if the watch app is open
});
