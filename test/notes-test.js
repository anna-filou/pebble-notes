// Tests for src/pkjs/notes.js: the settings box's text, edit detection and
// merging. Run with: node test/notes-test.js
var assert = require('assert');
var rules = require('../src/pkjs/notes');

var passed = 0;
function test(name, fn) {
  fn();
  passed++;
  console.log('ok  ' + name);
}

// --- The box's text ---------------------------------------------------------

// A note id: the time it was made, in the phone's time zone.
function at(year, month, day, hour, minute) {
  return new Date(year, month - 1, day, hour, minute, 7).getTime() / 1000;
}

test('box text round trip, with the date above each note', function() {
  var notes = [{ id: at(2026, 12, 15, 13, 15), text: 'One' },
               { id: at(2026, 12, 15, 5, 9), text: 'Two\nlines' },
               { id: at(2026, 1, 2, 0, 0), text: 'Three' }];
  var text = rules.boxText(notes);
  assert.strictEqual(text, '2026-12-15 13:15\nOne\n---\n2026-12-15 05:09\nTwo\nlines\n' +
                           '---\n2026-01-02 00:00\nThree');
  assert.deepStrictEqual(rules.parseBox(text), ['One', 'Two\nlines', 'Three']);
});

test('a date line is only dropped as the first line of a note', function() {
  assert.deepStrictEqual(
      rules.parseBox('\n 2026-12-15 13:15 \nA\n2026-12-15 13:15\n---\nB\n---\n2026-12-15 13:15'),
      ['A\n2026-12-15 13:15', 'B']);
});

test('the date line is read as the note\'s date', function() {
  assert.deepStrictEqual(
      rules.parseBoxEntries('2026-12-15 13:15\nA\n---\nB\n---\n 2026-01-02 03:04 \n\nC'),
      [{ text: 'A', date: '2026-12-15 13:15' }, { text: 'B', date: null },
       { text: 'C', date: '2026-01-02 03:04' }]);
});

test('dates are read in the phone\'s time zone; impossible dates are not dates', function() {
  assert.strictEqual(rules.parseDateLine('2026-12-15 13:15'), at(2026, 12, 15, 13, 15) - 7);
  assert.strictEqual(rules.dateLine(rules.parseDateLine('2026-03-01 00:00')), '2026-03-01 00:00');
  assert.strictEqual(rules.parseDateLine('2026-02-30 10:00'), null);
  assert.strictEqual(rules.parseDateLine('2026-12-15 25:00'), null);
  assert.strictEqual(rules.parseDateLine('15 Dec 2026'), null);
});

test('parse drops empty notes and trims blank lines and spaces', function() {
  assert.deepStrictEqual(
      rules.parseBox('\n  A  \n\n---\n\n---\n---\nB\n\n  ---  \r\nC\r\n'),
      ['A', 'B', 'C']);
});

test('dashes inside a line are text, not a separator', function() {
  assert.deepStrictEqual(rules.parseBox('a --- b\n----\nc'), ['a --- b\n----\nc']);
});

test('long notes are cut to 1000 bytes without splitting characters', function() {
  var long = new Array(600).join('é');  // 599 x 2 bytes
  var note = rules.parseBox(long)[0];
  assert.ok(rules.byteLength(note) <= 1000);
  assert.strictEqual(note.length, 500);
  var emoji = new Array(300).join('😀');  // 299 x 4 bytes
  var cut = rules.parseBox(emoji)[0];
  assert.strictEqual(cut.length % 2, 0);
  assert.ok(rules.byteLength(cut) <= 1000);
});

// --- Edit detection ---------------------------------------------------------

// diffNotes without its list of unchanged notes, which most tests don't need.
function diff(before, after) {
  var result = rules.diffNotes(before, after);
  delete result.same;
  return result;
}

test('unchanged notes are listed as the same, wherever they moved', function() {
  assert.deepStrictEqual(rules.diffNotes(['A', 'B', 'C'], ['C', 'A', 'B x']).same,
                         [[0, 1], [2, 0]]);
});

test('nothing changed', function() {
  var d = diff(['a', 'b'], ['a', 'b']);
  assert.deepStrictEqual(d, { edits: [], deleted: [], added: [] });
});

test('new notes above an edited note', function() {
  var d = diff(
      ['Buy oat milk and bread on the way home'],
      ['Call the dentist about Thursday', 'Ideas for the garden',
       'Buy oat milk and bread on the way home, and coffee']);
  assert.deepStrictEqual(d.edits, [[0, 2]]);
  assert.deepStrictEqual(d.deleted, []);
  assert.deepStrictEqual(d.added, [0, 1]);
});

test('a deleted note and a new unrelated note are not an edit', function() {
  var d = diff(['Keep', 'Old shopping list', 'Keep too'],
                          ['Keep', 'Phone the bank', 'Keep too']);
  assert.deepStrictEqual(d.edits, []);
  assert.deepStrictEqual(d.deleted, [1]);
  assert.deepStrictEqual(d.added, [1]);
});

test('typo fix and deletion elsewhere', function() {
  var d = diff(['Meeting with Sam at 3', 'Pick up parcel', 'Gym'],
                          ['Meeting with Sam at 4', 'Gym']);
  assert.deepStrictEqual(d.edits, [[0, 0]]);
  assert.deepStrictEqual(d.deleted, [1]);
  assert.deepStrictEqual(d.added, []);
});

test('moving notes around changes nothing', function() {
  var d = diff(['a note', 'b note', 'c note'], ['c note', 'a note', 'b note']);
  assert.deepStrictEqual(d, { edits: [], deleted: [], added: [] });
});

test('moved and edited, with a new note', function() {
  var d = diff(
      ['Call the dentist about Thursday', 'Buy oat milk and bread on the way home', 'Ideas for the garden'],
      ['Call the dentist about moving Thursday to next week', 'Ideas for the garden',
       'Buy oat milk and bread on the way home', 'Book title: The Overstory']);
  assert.deepStrictEqual(d.edits, [[0, 0]]);
  assert.deepStrictEqual(d.deleted, []);
  assert.deepStrictEqual(d.added, [3]);
});

test('two identical notes, one deleted', function() {
  var d = diff(['same', 'same'], ['same']);
  assert.deepStrictEqual(d.deleted, [1]);
  assert.deepStrictEqual(d.added, []);
});

test('everything deleted', function() {
  var d = diff(['a', 'b'], []);
  assert.deepStrictEqual(d.deleted, [0, 1]);
});

// --- Merging ----------------------------------------------------------------

function freshState() {
  return { notes: {}, deleted: {}, lastSync: 0, installId: 7, shown: [] };
}

test('first sync: the watch notes are copied to the phone', function() {
  var s = freshState();
  var out = rules.merge(s, { installId: 7, notes: [{ id: 100, changed: 100, text: 'A' }], deleted: [] });
  assert.deepStrictEqual(out, { put: [], remove: [] });
  assert.strictEqual(s.notes[100].text, 'A');
  assert.strictEqual(s.notes[100].onWatch, true);
});

test('a note made on the phone is sent to the watch', function() {
  var s = freshState();
  s.notes[200] = { id: 200, changed: 200, text: 'P', onWatch: false };
  var out = rules.merge(s, { installId: 7, notes: [], deleted: [] });
  assert.strictEqual(out.put.length, 1);
  assert.strictEqual(s.notes[200].text, 'P');
});

test('later change wins: phone edit beats older watch version', function() {
  var s = freshState();
  s.notes[100] = { id: 100, changed: 300, text: 'phone', onWatch: true };
  var out = rules.merge(s, { installId: 7, notes: [{ id: 100, changed: 200, text: 'watch' }], deleted: [] });
  assert.strictEqual(s.notes[100].text, 'phone');
  assert.strictEqual(out.put[0].text, 'phone');
});

test('later change wins: watch append beats older phone edit', function() {
  var s = freshState();
  s.notes[100] = { id: 100, changed: 300, text: 'phone', onWatch: true };
  var out = rules.merge(s, { installId: 7, notes: [{ id: 100, changed: 400, text: 'watch' }], deleted: [] });
  assert.strictEqual(s.notes[100].text, 'watch');
  assert.strictEqual(out.put.length, 0);
});

test('deleted on the phone: removed from the watch', function() {
  var s = freshState();
  s.deleted[100] = 500;
  var out = rules.merge(s, { installId: 7, notes: [{ id: 100, changed: 200, text: 'A' }], deleted: [] });
  assert.deepStrictEqual(out.remove, [{ id: 100, when: 500 }]);
  assert.strictEqual(s.notes[100], undefined);
});

test('deleted on the phone, but edited on the watch later: kept', function() {
  var s = freshState();
  s.deleted[100] = 500;
  var out = rules.merge(s, { installId: 7, notes: [{ id: 100, changed: 600, text: 'A2' }], deleted: [] });
  assert.strictEqual(out.remove.length, 0);
  assert.strictEqual(s.notes[100].text, 'A2');
  assert.strictEqual(s.deleted[100], undefined);
});

test('deleted on the watch: deleted on the phone', function() {
  var s = freshState();
  s.notes[100] = { id: 100, changed: 200, text: 'A', onWatch: true };
  rules.merge(s, { installId: 7, notes: [], deleted: [{ id: 100, when: 300 }] });
  assert.strictEqual(s.notes[100], undefined);
  assert.strictEqual(s.deleted[100], 300);
});

test('deleted on the watch, edited on the phone later: sent back', function() {
  var s = freshState();
  s.notes[100] = { id: 100, changed: 400, text: 'A2', onWatch: true };
  var out = rules.merge(s, { installId: 7, notes: [], deleted: [{ id: 100, when: 300 }] });
  assert.strictEqual(s.notes[100].text, 'A2');
  assert.strictEqual(out.put.length, 1);
});

test('gone from the watch without a record: deleted unless edited since last sync', function() {
  var s = freshState();
  s.lastSync = 1000;
  s.notes[100] = { id: 100, changed: 500, text: 'old', onWatch: true };
  s.notes[101] = { id: 101, changed: 1500, text: 'edited since', onWatch: true };
  var out = rules.merge(s, { installId: 7, notes: [], deleted: [] });
  assert.strictEqual(s.notes[100], undefined);
  assert.strictEqual(s.notes[101].text, 'edited since');
  assert.strictEqual(out.put.length, 1);
});

test('reinstalled watch app (new install id): phone notes are all sent, none deleted', function() {
  var s = freshState();
  s.notes[100] = { id: 100, changed: 500, text: 'A', onWatch: true };
  s.notes[101] = { id: 101, changed: 600, text: 'B', onWatch: true };
  var out = rules.merge(s, { installId: 8, notes: [], deleted: [] });
  assert.strictEqual(Object.keys(s.notes).length, 2);
  assert.strictEqual(out.put.length, 2);
  assert.strictEqual(s.installId, 8);
});

test('a note without a place takes its date as its place', function() {
  assert.strictEqual(rules.rankOf({ id: 100 }), 100);
  assert.strictEqual(rules.rankOf({ id: 100, rank: 5 }), 5);
  var s = freshState();
  var out = rules.merge(s, { installId: 7, notes: [{ id: 100, changed: 100, text: 'A' }],
                             deleted: [] });
  assert.strictEqual(s.notes[100].rank, 100);
  assert.deepStrictEqual(out.put, []);
});

test('a note moved on the watch keeps its date and moves on the phone', function() {
  var s = freshState();
  s.notes[100] = { id: 100, changed: 100, rank: 100, text: 'A', onWatch: true };
  rules.merge(s, { installId: 7, notes: [{ id: 100, changed: 300, rank: 900, text: 'A' }],
                   deleted: [] });
  assert.strictEqual(s.notes[100].rank, 900);
  assert.strictEqual(s.notes[100].id, 100);
});

test('a note moved on the phone is sent to the watch', function() {
  var s = freshState();
  s.notes[100] = { id: 100, changed: 300, rank: 900, text: 'A', onWatch: true };
  var out = rules.merge(s, { installId: 7, notes: [{ id: 100, changed: 100, rank: 100, text: 'A' }],
                             deleted: [] });
  assert.strictEqual(out.put.length, 1);
  assert.strictEqual(out.put[0].rank, 900);
});

test('places: notes already in order keep theirs', function() {
  assert.deepStrictEqual(rules.placeRanks([50, 40, 30], 1000), [50, 40, 30]);
});

test('places: a note moved to the top changes only its own', function() {
  assert.deepStrictEqual(rules.placeRanks([10, 50, 40, 30], 1000), [1000, 50, 40, 30]);
});

test('places: a note moved down goes between its new neighbours', function() {
  assert.deepStrictEqual(rules.placeRanks([40, 30, 50, 20], 1000), [40, 30, 25, 20]);
  assert.deepStrictEqual(rules.placeRanks([40, 30, 20, 50], 1000), [40, 30, 20, 10]);
});

test('places: new notes go where they are in the box', function() {
  assert.deepStrictEqual(rules.placeRanks([undefined, 50, 40], 1000), [1000, 50, 40]);
  assert.deepStrictEqual(rules.placeRanks([50, undefined, 40], 1000), [50, 45, 40]);
  assert.deepStrictEqual(rules.placeRanks([undefined, undefined], 1000), [1001, 1000]);
});

test('places: without room between neighbours, all are numbered again', function() {
  var ranks = rules.placeRanks([5, 4, undefined, 3], 1000);
  assert.deepStrictEqual(ranks, [1000, 999, 998, 997]);
});

test('merging twice changes nothing more', function() {
  var s = freshState();
  s.notes[200] = { id: 200, changed: 200, text: 'P', onWatch: false };
  s.deleted[150] = 400;
  var snapshot = { installId: 7, notes: [{ id: 100, changed: 100, text: 'A' }, { id: 150, changed: 100, text: 'gone' }], deleted: [] };
  rules.merge(s, snapshot);
  // The watch applies the changes; its next list:
  var after = { installId: 7, notes: [{ id: 200, changed: 200, text: 'P' }, { id: 100, changed: 100, text: 'A' }], deleted: [] };
  var out = rules.merge(s, after);
  assert.deepStrictEqual(out, { put: [], remove: [] });
  assert.deepStrictEqual(Object.keys(s.notes).sort(), ['100', '200']);
});

// --- The watch holds as much as fits ----------------------------------------

// Notes 1 (bottom) to n (top), ranked by id.
function phoneNotes(s, n, onWatch) {
  for (var id = 1; id <= n; id++) {
    s.notes[id] = { id: id, changed: id, rank: id, text: 'N' + id, onWatch: onWatch };
  }
}
function watchCopy(ids) {
  return ids.map(function(id) { return { id: id, changed: id, rank: id, text: 'N' + id }; });
}

test('room: only the top notes that fit are sent, top first', function() {
  var s = freshState();
  phoneNotes(s, 5, false);
  var out = rules.merge(s, { installId: 7, notes: [], deleted: [], room: { notes: 3, bytes: 1000 } });
  assert.deepStrictEqual(out.put.map(function(n) { return n.id; }), [5, 4, 3]);
  assert.strictEqual(Object.keys(s.notes).length, 5);   // the phone keeps all
});

test('room: notes below it are taken off the watch, not deleted', function() {
  var s = freshState();
  phoneNotes(s, 4, true);
  var out = rules.merge(s, { installId: 7, notes: watchCopy([4, 3, 2, 1]), deleted: [],
                             room: { notes: 2, bytes: 1000 } });
  assert.deepStrictEqual(out.put, []);
  assert.deepStrictEqual(out.remove, [{ id: 2, when: 2 }, { id: 1, when: 1 }]);
  assert.strictEqual(s.notes[1].onWatch, false);
  assert.strictEqual(s.deleted[1], undefined);
  // Next sync: the watch doesn't have them, and they aren't counted as deleted.
  out = rules.merge(s, { installId: 7, notes: watchCopy([4, 3]), deleted: [],
                         room: { notes: 2, bytes: 1000 } });
  assert.deepStrictEqual(out, { put: [], remove: [] });
  assert.deepStrictEqual(Object.keys(s.notes).sort(), ['1', '2', '3', '4']);
});

test('room: counts bytes as the watch does (12 per note plus the text)', function() {
  var s = freshState();
  phoneNotes(s, 3, false);   // each note: 12 + 2 bytes
  var out = rules.merge(s, { installId: 7, notes: [], deleted: [], room: { notes: 100, bytes: 28 } });
  assert.deepStrictEqual(out.put.map(function(n) { return n.id; }), [3, 2]);
});

test('room: a note deleted on the watch makes room for the next one', function() {
  var s = freshState();
  phoneNotes(s, 3, false);
  s.notes[3].onWatch = true;
  s.notes[2].onWatch = true;
  var out = rules.merge(s, { installId: 7, notes: watchCopy([3]), deleted: [{ id: 2, when: 50 }],
                             room: { notes: 2, bytes: 1000 } });
  assert.strictEqual(s.notes[2], undefined);
  assert.deepStrictEqual(out.put.map(function(n) { return n.id; }), [1]);
});

test('moved to the phone by the watch (time 0): kept, not sent back while full', function() {
  var s = freshState();
  phoneNotes(s, 3, true);
  // The watch made note 10 and moved note 1 off to make room.
  var out = rules.merge(s, { installId: 7, notes: watchCopy([10, 3, 2]),
                             deleted: [{ id: 1, when: 0 }], room: { notes: 3, bytes: 1000 } });
  assert.deepStrictEqual(out, { put: [], remove: [] });
  assert.strictEqual(s.notes[1].text, 'N1');
  assert.strictEqual(s.notes[1].onWatch, false);
  assert.strictEqual(s.notes[10].text, 'N10');
});

test('moved to the phone: sent back once there is room', function() {
  var s = freshState();
  phoneNotes(s, 3, true);
  s.notes[1].onWatch = false;
  var out = rules.merge(s, { installId: 7, notes: watchCopy([3, 2]), deleted: [],
                             room: { notes: 3, bytes: 1000 } });
  assert.deepStrictEqual(out.put.map(function(n) { return n.id; }), [1]);
});

console.log(passed + ' tests passed');
