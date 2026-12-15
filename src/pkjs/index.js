// Notes++ - phone side.
//
// This code runs inside the Pebble app on the phone. It does three jobs:
//   1. Keeps a copy of every note, so they can be read, edited and downloaded
//      on the settings page. The rules for comparing and merging notes are
//      in notes.js.
//   2. Shows the settings page (built by Clay): all notes in one text box,
//      and how the list on the watch looks.
//   3. Keeps the phone's notes and the watch's notes in step.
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
// Every change on the watch, and every Save on the settings page, starts the
// same exchange again (if the watch app is open).

var Clay = require('@rebble/clay');
var clayConfig = require('./config');
var textareaComponent = require('./textarea');
var pageScript = require('./page-script');
var noteRules = require('./notes');

// We handle opening and closing the settings page ourselves (below) instead of
// letting Clay send the box's text straight to the watch. pageScript sets the
// button colours and makes the Download button work.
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
  REMOVE: 7,   // phone -> watch: delete this note
  DONE: 8      // phone -> watch: no more changes; we are in step
};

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
// state.settings   how the watch's list looks: { previewLines, showDate }

function loadState() {
  try {
    var state = JSON.parse(localStorage.getItem(STORAGE_KEY));
    if (state && state.notes) {
      state.deleted = state.deleted || {};
      state.settings = state.settings || defaultSettings();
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
  return { previewLines: 2, showDate: false };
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

// Asks the watch for its notes, and gives it the settings. Works only while
// the watch app is open; it says hello again every time the app opens.
function sayHello() {
  var settings = loadState().settings;
  Pebble.sendAppMessage({
    CMD: CMD.HELLO,
    PREVIEW_LINES: settings.previewLines,
    SHOW_DATE: settings.showDate ? 1 : 0
  }, function() {}, function() {
    console.log('The watch app is not open; it will sync when it opens');
  });
}

function receiveSnapshot(snapshot) {
  var state = loadState();
  var toWatch = noteRules.merge(state, snapshot);
  state.lastSync = now();
  saveState(state);

  var messages = [];
  toWatch.put.forEach(function(note) {
    messages.push({
      CMD: CMD.PUT,
      NOTE_ID: note.id,
      NOTE_TIME: note.changed,
      NOTE_RANK: note.rank,
      NOTE_TEXT: note.text
    });
  });
  toWatch.remove.forEach(function(gone) {
    messages.push({ CMD: CMD.REMOVE, NOTE_ID: gone.id, NOTE_TIME: gone.when });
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
    incoming = { installId: p.INSTALL_ID, notes: [], deleted: [] };
  } else if (p.CMD === CMD.NOTE && incoming) {
    incoming.notes.push({ id: p.NOTE_ID, changed: p.NOTE_TIME, rank: p.NOTE_RANK,
                          text: p.NOTE_TEXT || '' });
  } else if (p.CMD === CMD.DELETED && incoming) {
    incoming.deleted.push({ id: p.NOTE_ID, when: p.NOTE_TIME });
  } else if (p.CMD === CMD.END && incoming) {
    var snapshot = incoming;
    incoming = null;
    receiveSnapshot(snapshot);  // only ever merge a complete list
  }
});

// ---------------------------------------------------------------------------
// The settings page
// ---------------------------------------------------------------------------

// The gear icon was tapped: fill the box with the notes and show the page.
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
