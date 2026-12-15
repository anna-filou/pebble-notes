// Notes++ - the rules for the notes on the phone side.
//
// Turning the notes into the settings box's text and back, working out what
// was edited in the box, and merging the watch's notes with the phone's.
// Nothing here talks to the watch or the Pebble app, so it can be tested on
// its own (see test/notes-test.js).

var MAX_TEXT_BYTES = 1000;  // longest note, in bytes (must match src/c/main.c)
var NOTE_HEADER_BYTES = 12; // what the watch counts per note besides its text (same)
var MOVED_TO_PHONE = 0;     // a "deletion" at time 0: moved off the watch for room

// The line that separates two notes in the settings box.
var SEPARATOR = '---';

// ---------------------------------------------------------------------------
// Text
// ---------------------------------------------------------------------------

// Size of a piece of text once sent to the watch, in bytes. Plain letters are
// one byte each; accented letters and emoji are more.
function byteLength(text) {
  return unescape(encodeURIComponent(text)).length;
}

// Shortens text to fit the watch's limit without cutting a character in half.
function fitToLimit(text) {
  while (byteLength(text) > MAX_TEXT_BYTES) {
    var cut = text.length - 1;
    var code = text.charCodeAt(cut);
    if (code >= 0xDC00 && code <= 0xDFFF && cut > 0) {
      cut--;  // don't split a two-part character such as an emoji
    }
    text = text.slice(0, cut);
  }
  return text;
}

// When a note was made, as the first line of its text in the box: the
// phone's local time, written "2026-12-15 13:15". Note ids are the time the
// note was made, in seconds.
var DATE_LINE = /^\d{4}-\d{2}-\d{2} \d{2}:\d{2}$/;

function dateLine(id) {
  var date = new Date(id * 1000);
  function two(n) {
    return (n < 10 ? '0' : '') + n;
  }
  return date.getFullYear() + '-' + two(date.getMonth() + 1) + '-' +
         two(date.getDate()) + ' ' + two(date.getHours()) + ':' +
         two(date.getMinutes());
}

// The settings box's text: the notes in list order, each under the date it
// was made, with a "---" line between each two.
function boxText(notes) {
  return notes.map(function(note) {
    return dateLine(note.id) + '\n' + note.text;
  }).join('\n' + SEPARATOR + '\n');
}

// The time a date line stands for, in seconds, or null if it isn't a real
// date ("2026-02-30 10:00" is not).
function parseDateLine(line) {
  var m = /^(\d{4})-(\d{2})-(\d{2}) (\d{2}):(\d{2})$/.exec(String(line).trim());
  if (!m) {
    return null;
  }
  var date = new Date(+m[1], +m[2] - 1, +m[3], +m[4], +m[5], 0);
  var seconds = Math.floor(date.getTime() / 1000);
  return dateLine(seconds) === m[0] ? seconds : null;
}

// Splits the box's text back into notes: [{ text, date }]. A line holding
// only "---" separates two notes. A note's first line, if it is a date such
// as "2026-12-15 13:15", is its date (date is null if there is none); it is
// not part of the text. Blank lines and spaces at the start and end of a note
// are dropped, and so are empty notes.
function parseBoxEntries(text) {
  var notes = [];
  var lines = [];
  function finish() {
    while (lines.length > 0 && lines[0].trim() === '') {
      lines.shift();
    }
    var date = null;
    if (lines.length > 0 && DATE_LINE.test(lines[0].trim())) {
      date = lines.shift().trim();
    }
    var note = fitToLimit(lines.join('\n').trim()).trim();
    if (note.length > 0) {
      notes.push({ text: note, date: date });
    }
    lines = [];
  }
  String(text || '').split(/\r\n|\r|\n/).forEach(function(line) {
    if (line.trim() === SEPARATOR) {
      finish();
    } else {
      lines.push(line);
    }
  });
  finish();
  return notes;
}

// The texts alone.
function parseBox(text) {
  return parseBoxEntries(text).map(function(entry) {
    return entry.text;
  });
}

// How alike two texts are, from 0 (nothing in common) to 1 (the same): the
// share of pairs of neighbouring letters they have in common (the "Dice
// coefficient"). Fixing a typo or adding a sentence keeps it high.
function similarity(a, b) {
  a = a.toLowerCase();
  b = b.toLowerCase();
  if (a === b) {
    return 1;
  }
  if (a.length < 2 || b.length < 2) {
    return 0;
  }
  var pairs = {};
  for (var i = 0; i < a.length - 1; i++) {
    var pair = a.substr(i, 2);
    pairs[pair] = (pairs[pair] || 0) + 1;
  }
  var shared = 0;
  for (i = 0; i < b.length - 1; i++) {
    pair = b.substr(i, 2);
    if (pairs[pair] > 0) {
      pairs[pair]--;
      shared++;
    }
  }
  return 2 * shared / (a.length - 1 + b.length - 1);
}

// Two texts at least this alike count as one note, edited.
var EDIT_SIMILARITY = 0.5;

// Works out what changed between the notes shown in the box (before) and the
// notes in it after editing (after), both lists of texts. Order doesn't
// matter: the watch sorts notes by when they were made, so moving a note in
// the box changes nothing.
//   1. A text found unchanged is the same note.
//   2. Of the rest, a removed text and an added text that are alike count as
//      one note, edited. The most alike pairs are matched first.
//   3. Anything left over was deleted, or is new.
//
// Returns { same: [[beforeIndex, afterIndex]] (text unchanged),
//           edits: [[beforeIndex, afterIndex]], deleted: [beforeIndex],
//           added: [afterIndex] }, each list in order.
function diffNotes(before, after) {
  var usedBefore = {};
  var usedAfter = {};
  var same = [];

  // 1. Unchanged texts. Two identical notes match one each.
  after.forEach(function(text, a) {
    for (var b = 0; b < before.length; b++) {
      if (!usedBefore[b] && before[b] === text) {
        usedBefore[b] = true;
        usedAfter[a] = true;
        same.push([b, a]);
        return;
      }
    }
  });

  // 2. Edits.
  var candidates = [];
  before.forEach(function(oldText, b) {
    if (usedBefore[b] || oldText === null) {
      return;
    }
    after.forEach(function(newText, a) {
      if (usedAfter[a]) {
        return;
      }
      var score = similarity(oldText, newText);
      if (score >= EDIT_SIMILARITY) {
        candidates.push({ before: b, after: a, score: score });
      }
    });
  });
  candidates.sort(function(x, y) { return y.score - x.score; });
  var edits = [];
  candidates.forEach(function(c) {
    if (!usedBefore[c.before] && !usedAfter[c.after]) {
      usedBefore[c.before] = true;
      usedAfter[c.after] = true;
      edits.push([c.before, c.after]);
    }
  });
  edits.sort(function(x, y) { return x[0] - y[0]; });

  // 3. Deleted and new.
  same.sort(function(x, y) { return x[0] - y[0]; });
  var result = { same: same, edits: edits, deleted: [], added: [] };
  before.forEach(function(text, b) {
    if (!usedBefore[b]) {
      result.deleted.push(b);
    }
  });
  after.forEach(function(text, a) {
    if (!usedAfter[a]) {
      result.added.push(a);
    }
  });
  return result;
}

// ---------------------------------------------------------------------------
// Merging the watch's notes with the phone's
// ---------------------------------------------------------------------------

// snapshot: { installId, notes: [{ id, changed, text }], deleted: [{ id, when }] }
// A note's place in the list: the highest is at the top. Notes from before
// version 1.4 have none and take their date (id), which was their order.
function rankOf(note) {
  return typeof note.rank === 'number' ? note.rank : Number(note.id);
}

// The places for the notes in the box, from the top, so they show in that
// order: ranks[i] is the current rank of the i-th note, or undefined for a
// new one; top is a rank above every note. Returns the new ranks. It changes
// as few as it can, since each change is a message to the watch: the longest
// run of notes already in order keeps its ranks, and the others get ranks
// between their new neighbours.
function placeRanks(ranks, top) {
  var n = ranks.length;
  // The longest run (not necessarily together) of known ranks that already
  // go down the box: best[i] is its length ending at i, from[i] the note
  // before it.
  var best = [];
  var from = [];
  var end = -1;
  for (var i = 0; i < n; i++) {
    best[i] = 0;
    from[i] = -1;
    if (typeof ranks[i] !== 'number') {
      continue;
    }
    best[i] = 1;
    for (var j = 0; j < i; j++) {
      if (best[j] > 0 && ranks[j] > ranks[i] && best[j] + 1 > best[i]) {
        best[i] = best[j] + 1;
        from[i] = j;
      }
    }
    if (end < 0 || best[i] > best[end]) {
      end = i;
    }
  }
  var keep = [];
  for (i = end; i >= 0; i = from[i]) {
    keep[i] = true;
  }

  var result = ranks.slice();
  var start = 0;  // first note of the run of notes to place
  for (i = 0; i <= n; i++) {
    if (i < n && !keep[i]) {
      continue;
    }
    var count = i - start;  // notes start .. i-1 need ranks
    if (count > 0) {
      var low = i < n ? ranks[i] : 0;
      if (start === 0) {
        // At the top: just above the note below, or at top.
        var base = Math.max(top, low + 1);
        for (j = 0; j < count; j++) {
          result[start + j] = base + count - 1 - j;
        }
      } else {
        var high = ranks[start - 1];
        if (high - low - 1 < count) {
          return renumber(n, top);  // no room: rare, as ranks are times
        }
        for (j = 0; j < count; j++) {
          result[start + j] = high - Math.floor((j + 1) * (high - low) / (count + 1));
        }
      }
    }
    start = i + 1;
  }
  return result;
}

// Every note a new rank, from top down.
function renumber(n, top) {
  var result = [];
  for (var i = 0; i < n; i++) {
    result.push(Math.max(top, n) - i);
  }
  return result;
}

// Updates state and returns what to send to the watch:
// { put: [note], remove: [{ id, when }] }, removes to be sent first.
//
// The phone keeps every note. The watch holds the top of the list, as much
// as fits: snapshot.room = { notes, bytes } (no room given: everything).
// Notes below that are taken off the watch with a remove at the watch's own
// change time, which the watch doesn't count as a deletion. The watch also
// moves notes to the phone itself when a new one doesn't fit, and reports
// them as deletions at time 0 (MOVED_TO_PHONE).
function merge(state, snapshot) {
  var watchNotes = {};
  snapshot.notes.forEach(function(note) { watchNotes[note.id] = note; });
  var watchDeleted = {};
  var movedToPhone = {};
  snapshot.deleted.forEach(function(gone) {
    if (gone.when === MOVED_TO_PHONE) {
      movedToPhone[gone.id] = true;
    } else {
      watchDeleted[gone.id] = gone.when;
    }
  });

  // A different copy of the watch app (for example after it was removed and
  // installed again): the phone's notes are all new to it.
  if (state.installId !== snapshot.installId) {
    Object.keys(state.notes).forEach(function(id) {
      state.notes[id].onWatch = false;
    });
    state.installId = snapshot.installId;
  }

  var ids = {};
  [state.notes, state.deleted, watchNotes, watchDeleted].forEach(function(map) {
    Object.keys(map).forEach(function(id) { ids[id] = true; });
  });

  var toWatch = { put: [], remove: [] };
  Object.keys(ids).forEach(function(id) {
    var phoneNote = state.notes[id];
    var watchNote = watchNotes[id];
    var watchGone = watchDeleted[id];

    // The watch had this note last time but neither has it nor reports
    // deleting it (its list of deletions was full). Count it as deleted
    // around the last sync, so an edit on the phone since then still wins.
    // (Unless the watch moved it to the phone to make room.)
    if (phoneNote && phoneNote.onWatch && !watchNote && watchGone === undefined &&
        !movedToPhone[id]) {
      watchGone = state.lastSync;
    }

    // Every version of this note, and when it was made. The latest wins; at
    // equal times a note beats a deletion, and the watch's copy beats the
    // phone's.
    var candidates = [];
    if (watchNote) {
      candidates.push({ time: watchNote.changed, note: watchNote });
    }
    if (phoneNote) {
      candidates.push({ time: phoneNote.changed, note: phoneNote });
    }
    if (watchGone !== undefined) {
      candidates.push({ time: watchGone, gone: true });
    }
    if (state.deleted[id] !== undefined) {
      candidates.push({ time: state.deleted[id], gone: true });
    }
    var best = candidates[0];
    candidates.forEach(function(candidate) {
      if (candidate.time > best.time || (candidate.time === best.time &&
                                         best.gone && !candidate.gone)) {
        best = candidate;
      }
    });

    if (best.gone) {
      delete state.notes[id];
      state.deleted[id] = best.time;
      if (watchNote) {
        toWatch.remove.push({ id: Number(id), when: best.time });
      }
    } else {
      var note = {
        id: Number(id),
        changed: best.note.changed,
        rank: rankOf(best.note),
        text: best.note.text,
        onWatch: !!watchNote
      };
      state.notes[id] = note;
      delete state.deleted[id];
      if (!watchNote || watchNote.changed !== note.changed ||
          rankOf(watchNote) !== note.rank || watchNote.text !== note.text) {
        toWatch.put.push(note);
      }
    }
  });

  // What fits on the watch: the top of the list, until a note doesn't fit.
  var room = snapshot.room;
  if (room) {
    var onWatch = {};
    var count = 0;
    var bytes = 0;
    var listed = Object.keys(state.notes).map(function(id) {
      return state.notes[id];
    }).sort(function(a, b) {
      return rankOf(b) - rankOf(a) || b.id - a.id;
    });
    for (var i = 0; i < listed.length; i++) {
      var size = NOTE_HEADER_BYTES + byteLength(listed[i].text);
      if (count + 1 > room.notes || bytes + size > room.bytes) {
        break;
      }
      onWatch[listed[i].id] = true;
      count++;
      bytes += size;
    }
    toWatch.put = toWatch.put.filter(function(note) { return onWatch[note.id]; });
    listed.forEach(function(note) {
      if (!onWatch[note.id]) {
        note.onWatch = false;
        var watchNote = watchNotes[note.id];
        if (watchNote) {
          toWatch.remove.push({ id: note.id, when: watchNote.changed });
        }
      }
    });
    toWatch.put.sort(function(a, b) { return rankOf(b) - rankOf(a) || b.id - a.id; });
  }

  return toWatch;
}

module.exports = {
  MAX_TEXT_BYTES: MAX_TEXT_BYTES,
  SEPARATOR: SEPARATOR,
  byteLength: byteLength,
  fitToLimit: fitToLimit,
  dateLine: dateLine,
  parseDateLine: parseDateLine,
  boxText: boxText,
  parseBox: parseBox,
  parseBoxEntries: parseBoxEntries,
  similarity: similarity,
  diffNotes: diffNotes,
  rankOf: rankOf,
  placeRanks: placeRanks,
  merge: merge
};
