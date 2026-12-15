# Notes++

Voice notes for Pebble, kept in step with your phone. Dictate a note on the
watch, then read, edit or download it on your phone, or write a note on the
phone and read it on the watch.

<img src="screenshots/emery_1_list.png" alt="The list of notes" width="200"> <img src="screenshots/emery_2_note.png" alt="A note" width="200"> <img src="screenshots/emery_3_actions.png" alt="Append or delete" width="200"> <img src="screenshots/emery_4_keypad.png" alt="The keypad" width="200">

## How it works

- The **+** at the top of the list opens dictation. The note is saved on the
  watch. Each note in the list shows its first lines.
- Open a note to read it in full. The half circle on the right edge shows
  that SELECT opens a menu: **Append (dictate)**, which adds to the note on
  a new line, **Push to top**, and **Delete**. Notes are listed by when they
  were made, so pushing a note to the top gives it today's date.
- The time and date are always shown at the top of the screen.
- **Quick Launch:** assign Notes++ to a long press of UP or DOWN in the
  watch's Settings → Quick Launch. It then opens straight into dictation,
  saves the note, syncs it and closes.
- Taps and swipes work on watches with a touch screen.

## Typing instead of dictating

On a watch with a touch screen (Pebble Time 2, Pebble Round 2), a keypad
opens when dictation fails or you press BACK on the dictation screen: no
phone, no signal, or somewhere you can't speak.

- Tap a key for its first letter, again for the next: 2 once is "a",
  twice "b". After a short pause the next tap starts a new letter.
- Hold a key for its digit; hold the space key for 0.
- The arrow gives a capital for the next letter, then all capitals, then
  lower case. Notes and sentences start with a capital by themselves.
- Delete removes a letter; hold it to remove a word.
- SELECT saves the note. BACK leaves without saving; if you typed
  something, press it twice.

The touch sensor is only switched on while the keypad is showing.

## Your notes on the phone

Open the app's settings in the Pebble phone app. All notes are in one text
box, newest first, with a line of three dashes (`---`) between notes. Each
note starts with the date it was made, such as `2026-12-15 13:15`.

- Edit or delete any note, or write a new one, then press **Save**. New
  notes go to the top.
- Notes are listed by date, on the watch and in the box. To move a note,
  change its date. Give a new note a date line of its own to file it at that
  date. Moving notes around in the box without changing dates changes
  nothing.
- **Download as .txt** saves the box's text as a file.
- **List on the watch:** how many lines of each note the list shows (1, 2
  or 3), and whether it shows the date.

<img src="screenshots/phone_settings.png" alt="The settings page" width="300">

The watch and the phone each keep a copy of every note, so the watch works
without the phone. They catch up whenever Notes++ is open on the watch and
the phone is connected. If a note was changed on both sides in the meantime,
the later change wins. A note deleted on one side is deleted on the other.

## Limits

| Watch | Notes | Text in total |
| --- | --- | --- |
| Pebble Time 2, Pebble 2 Duo, Pebble Round 2 | 100 | about 20,000 characters |
| Pebble Time, Pebble Time Round, Pebble 2 | 30 | about 3,000 characters |

A note holds up to 1,000 characters. The newer watches give each app 1 MB of
storage; the older ones 4 KB.

Removing the app from the watch erases the watch's copy. The phone keeps its
copy and sends it back when the app is installed again.

## Design

Black and white, built to look and feel like a stock Pebble app: system
fonts, the standard menu and action menu, and a settings page made with
[Clay](https://github.com/pebble-dev/clay).

## Building

You need the [Pebble SDK](https://developer.repebble.com).

```sh
pebble package install @rebble/clay   # once, to fetch the settings library
pebble build
pebble install --emulator emery       # run in the emulator
pebble install --cloudpebble          # or send to your own watch
node test/notes-test.js               # tests for the phone-side rules
gcc -I src/c -o /tmp/t9-test test/t9-test.c src/c/t9.c && /tmp/t9-test   # tests for the keypad rules
```

Built for every Pebble with a microphone: Pebble Time, Pebble Time Round,
Pebble 2, Pebble 2 Duo, Pebble Time 2 and Pebble Round 2.

## Project layout

```
src/c/main.c             the watch app
src/c/keyboard.c         the touch keypad: drawing and touches
src/c/t9.c               the keypad's typing rules
src/pkjs/index.js        phone side: stores the notes and syncs with the watch
src/pkjs/notes.js        the rules: the settings box's text, edits, merging
src/pkjs/config.js       the settings page
src/pkjs/textarea.js     multi-line text box for the settings page
src/pkjs/page-script.js  button colours and the Download button
test/notes-test.js       tests for notes.js
test/t9-test.c           tests for t9.c
resources/images/        launcher icon
design/icons/candidates/ launcher icon candidates and the scripts that draw them
screenshots/             screenshots (emulator, clock set to 10:30)
notes/                   preferences
```

## Credits

- Based on [Notes+](https://apps.repebble.com) by Derek Pomery (version
  1.1.0), which added appending and a phone copy of the notes. Notes+ was
  itself inspired by a Simple Notes app. Thank you, Derek.
- Notes++ adds the clock strip, writing and editing notes on the phone with
  sync in both directions, and a stock Clay settings page.

## Licence

Not decided yet. Notes+ was published without a licence, so its author's
permission is needed first.
