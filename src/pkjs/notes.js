// Notes++ - the rules for the notes on the phone side.
//
// Turning the notes into the settings box's text and back, working out what
// was edited in the box, and merging the watch's notes with the phone's.
// Nothing here talks to the watch or the Pebble app, so it can be tested on
// its own (see test/notes-test.js).

var MAX_TEXT_BYTES = 1000;  // longest note, in bytes (must match src/c/main.c)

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

// The settings box's text: the notes, newest first, with a "---" line
// between each two.
function boxText(notes) {
  return notes.map(function(note) {
    return note.text;
  }).join('\n' + SEPARATOR + '\n');
}

// Splits the box's text back into notes. A line holding only "---" separates
// two notes. Blank lines and spaces at the start and end of a note are
// dropped, and so are empty notes.
function parseBox(text) {
  var notes = [];
  var lines = [];
  function finish() {
    var note = fitToLimit(lines.join('\n').trim()).trim();
    if (note.length > 0) {
      notes.push(note);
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
// notes in it after editing (after), both lists of texts.
//   - Notes whose text is unchanged are found first, in order.
//   - Between two unchanged notes, a removed text and an added text that are
//     alike count as one note, edited. The most alike pairs are matched first.
//   - Anything left over was deleted, or is new.
//
// Returns { edits: [[beforeIndex, afterIndex]], deleted: [beforeIndex],
//           added: [afterIndex] }.
function diffNotes(before, after) {
  // Longest common subsequence of identical texts.
  var n = before.length;
  var m = after.length;
  var table = [];
  for (var i = 0; i <= n; i++) {
    table.push([]);
    for (var j = 0; j <= m; j++) {
      table[i].push(0);
    }
  }
  for (i = n - 1; i >= 0; i--) {
    for (j = m - 1; j >= 0; j--) {
      table[i][j] = before[i] !== null && before[i] === after[j]
          ? table[i + 1][j + 1] + 1
          : Math.max(table[i + 1][j], table[i][j + 1]);
    }
  }

  var result = { edits: [], deleted: [], added: [] };
  var gapBefore = [];
  var gapAfter = [];
  function closeGap() {
    var candidates = [];
    gapBefore.forEach(function(b) {
      gapAfter.forEach(function(a) {
        var score = before[b] === null ? 0 : similarity(before[b], after[a]);
        if (score >= EDIT_SIMILARITY) {
          candidates.push({ before: b, after: a, score: score });
        }
      });
    });
    candidates.sort(function(x, y) { return y.score - x.score; });
    var usedBefore = {};
    var usedAfter = {};
    candidates.forEach(function(c) {
      if (!usedBefore[c.before] && !usedAfter[c.after]) {
        usedBefore[c.before] = true;
        usedAfter[c.after] = true;
        result.edits.push([c.before, c.after]);
      }
    });
    gapBefore.forEach(function(b) {
      if (!usedBefore[b]) {
        result.deleted.push(b);
      }
    });
    gapAfter.forEach(function(a) {
      if (!usedAfter[a]) {
        result.added.push(a);
      }
    });
    gapBefore = [];
    gapAfter = [];
  }

  i = 0;
  j = 0;
  while (i < n || j < m) {
    if (i < n && j < m && before[i] !== null && before[i] === after[j]) {
      closeGap();
      i++;
      j++;
    } else if (j >= m || (i < n && table[i + 1][j] >= table[i][j + 1])) {
      gapBefore.push(i++);
    } else {
      gapAfter.push(j++);
    }
  }
  closeGap();
  result.added.sort(function(x, y) { return x - y; });
  return result;
}

// ---------------------------------------------------------------------------
// Merging the watch's notes with the phone's
// ---------------------------------------------------------------------------

// snapshot: { installId, notes: [{ id, changed, text }], deleted: [{ id, when }] }
// Updates state and returns what to send to the watch:
// { put: [note], remove: [{ id, when }] }.
function merge(state, snapshot) {
  var watchNotes = {};
  snapshot.notes.forEach(function(note) { watchNotes[note.id] = note; });
  var watchDeleted = {};
  snapshot.deleted.forEach(function(gone) { watchDeleted[gone.id] = gone.when; });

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
    if (phoneNote && phoneNote.onWatch && !watchNote && watchGone === undefined) {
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
        text: best.note.text,
        onWatch: !!watchNote
      };
      state.notes[id] = note;
      delete state.deleted[id];
      if (!watchNote || watchNote.changed !== note.changed ||
          watchNote.text !== note.text) {
        toWatch.put.push(note);
      }
    }
  });

  return toWatch;
}

module.exports = {
  MAX_TEXT_BYTES: MAX_TEXT_BYTES,
  SEPARATOR: SEPARATOR,
  byteLength: byteLength,
  fitToLimit: fitToLimit,
  boxText: boxText,
  parseBox: parseBox,
  similarity: similarity,
  diffNotes: diffNotes,
  merge: merge
};
