# Notes++

[![Get it on the Pebble App Store](https://img.shields.io/badge/Get_it_on-Pebble_App_Store-FFAA00)](https://apps.repebble.com/5a5a858e2e3c43a1add323e8)

Dictate notes on your Pebble, kept in step with your phone. Read and edit
them on your phone, or write a note on the phone and read it on the
watch. Say a time ("Take pills at 8pm") and Notes++ offers to set a timeline
reminder instead.

<table>
  <tr>
    <td align="center"><img src="screenshots/emery_8_list_3_lines.png" alt="The list of notes" width="200"><br>The list</td>
    <td align="center"><img src="screenshots/emery_2_note.png" alt="A note" width="200"><br>A note</td>
    <td align="center"><img src="screenshots/emery_6_actions.png" alt="Append, push to top or delete" width="200"><br>Its menu</td>
    <td align="center"><img src="screenshots/emery_5_keypad.png" alt="The keypad" width="200"><br>The keypad</td>
  </tr>
  <tr>
    <td align="center"><img src="screenshots/emery_3_reminder.png" alt="A reminder" width="200"><br>A reminder</td>
    <td align="center"><img src="screenshots/emery_4_reminder_set.png" alt="Reminder set" width="200"><br>Reminder set</td>
    <td align="center"><img src="screenshots/emery_7_saved_as_note.png" alt="Couldn’t set the reminder, so it was saved as a note" width="200"><br>Saved as a note instead</td>
  </tr>
</table>

## How it works

- **+ New** at the top of the list opens dictation. The note is saved on the
  watch. Each note in the list shows its first lines.
- Open a note to read it in full. The half circle on the right edge shows
  that SELECT opens a menu: **Append (dictate)**, which adds to the note on
  a new line, **Push to top**, and **Delete**. Pushing a note to the top
  moves it without changing its date.
- The time and date are always shown at the top of the screen (only the
  time on round watches, to leave more room for the notes).
- **Quick Launch:** assign Notes++ to a long press of UP or DOWN in the
  watch's Settings → Quick Launch. It then opens straight into dictation.
  What follows is set on the phone, separately for a note and a reminder:
  the list with the new note (the default), the new note itself (to append
  to it; notes only), or back to the watchface.
- Taps and swipes work on watches with a touch screen.

## Reminders

If a new note has a time in it, such as "Take pills at 8pm", the watch
offers to make it a reminder instead. Under a bell, it asks "Create
reminder?" and shows when, and the text without the time words ("Take
pills"):

- SELECT sets the reminder: a pin on the timeline at that time, and one buzz
  when it comes. Once the phone has made the pin, Pebble's smiling star
  confirms it, on green. If it can't, the text is saved as a note. How it
  buzzes is up to the watch's notification settings, as for every timeline
  reminder.
- DOWN saves the text as a note instead.
- BACK discards it.

The reminder is not added to the list of notes. To remove it, open its pin
on the timeline and choose Remove.

The phone makes the pin, so it has to be connected. If it isn't, or doesn't
answer within 8 seconds, the text is saved as a note ("No phone: saved as a
note"). Once the pin is on the watch, it buzzes even with the phone away.

The Pebble app asks you to allow Notes++ on your timeline when you install
it. If you haven't allowed it, the watch says "Allow timeline in the Pebble
app" and saves the text as a note; the Pebble app asks again. You can
change it on Notes++'s page in the Pebble app.

What counts as a time:

| You say | Reminder |
| --- | --- |
| "8pm", "8 p.m.", "8:30", "20:00", "at 20.30" | then |
| "at 8", "8 o'clock" (no am or pm) | the next 8 o'clock, morning or evening |
| "at three", "three pm", "at three thirty", "half past three", "a quarter to four", "ten past three" | the same, written in words (dictation sometimes writes them so) |
| "at 12" | the next noon or midnight |
| "noon", "midnight" | 12:00, 00:00 |
| "in 20 minutes", "in 2 hours", "in an hour", "in half an hour" | that long from now |
| "tomorrow", "the day after tomorrow", "Friday", "December 20", "in 3 days" | that day at 10:00 (set on the phone) |
| "tomorrow at 2pm", "Friday at 3pm", "December 20 at 10am" | that day and time |
| "tomorrow at 9", "tomorrow at 2", "Friday at 8" (a day, no am or pm) | a daytime hour, in the 12 hours from 9:00 (09:00, 14:00, 20:00); “Daytime starts at” on the phone changes 9:00 |
| "tonight at 8", "at 8 in the evening", "at 8 in the morning" | 20:00, 20:00, 08:00 |

- A weekday is always 1 to 7 days ahead: "Tuesday", said on a Tuesday, is
  next week's. A date that has passed this year is next year's.
- A number on its own is not a time: "Buy 8 eggs" stays a note.
- "Today", "tonight" or "this evening" without a time stay a note.
- Repeating reminders aren't possible on the timeline: "every day at 8pm"
  makes one reminder, at the next 20:00, titled "... every day".
- English only.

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
box, in the watch's order, with a line of three dashes (`---`) between notes. Each
note starts with the date it was made, such as `2026-12-15 13:15`.

- Edit or delete any note, or write a new one, then press **Save**.
- The box is in the same order as the list on the watch. Move a note in the
  box to move it on the watch; a new note goes where you write it.
- Change a note's date by changing its date line. A new note without one is
  dated when you save it.
- **Copy all notes** copies the box's text, to paste into another app.
- **List on the watch:** how many lines of each note the list shows (1, 2
  or 3), and whether it shows the date.
- **Reminders:** when the watch looks for a time (Quick Launch and the app,
  Quick Launch only, or never), and the time for a day without one (10:00
  unless you change it).
- **Quick Launch:** what the watch does after a note (show the list, open
  the note, or close the app) and after a reminder (show the list, or close
  the app).

<img src="screenshots/phone_settings.png" alt="The settings page" width="300">

The watch and the phone each keep a copy of every note, so the watch works
without the phone. They catch up whenever Notes++ is open on the watch and
the phone is connected. If a note was changed on both sides in the meantime,
the later change wins. A note deleted on one side is deleted on the other.

## Limits

The phone keeps every note. The watch holds the top of the list, as much as
it has room for:

| Watch | Notes | Text in total |
| --- | --- | --- |
| Pebble Time 2, Pebble 2 Duo, Pebble Round 2 | 100 | about 20,000 characters |
| Pebble Time, Pebble Time Round, Pebble 2 | 30 | about 3,000 characters |

A note holds up to 1,000 characters. The newer watches give each app 1 MB of
storage; the older ones 4 KB.

Notes below that stay on the phone, in the settings, where you can read and
edit them as usual. When the watch is full, a new note goes to the top and
the bottom note moves to the phone. When you delete notes on the watch, the
next sync brings notes back from the phone to fill the room.

Removing the app from the watch erases the watch's copy. The phone keeps its
copy and sends it back when the app is installed again.

## Design

Black and white, built to look and feel like a stock Pebble app: system
fonts, the standard menu, action menu and action bar, and a settings page made with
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
gcc -I src/c -o /tmp/when-test test/when-test.c src/c/when.c && /tmp/when-test   # tests for reminder times
```

Built for every Pebble with a microphone: Pebble Time, Pebble Time Round,
Pebble 2, Pebble 2 Duo, Pebble Time 2 and Pebble Round 2.

## Store submission

Before submitting to the Pebble store or releasing an update, work through
`STORE-CHECKLIST.md` and tick what is done.

## Project layout

```
src/c/main.c             the watch app
src/c/keyboard.c         the touch keypad: drawing and touches
src/c/t9.c               the keypad's typing rules
src/c/when.c             finds a reminder time in dictated text
src/c/reminder_screen.c  the screen that offers a reminder
src/pkjs/index.js        phone side: stores the notes and syncs with the watch
src/pkjs/notes.js        the rules: the settings box's text, edits, merging
src/pkjs/config.js       the settings page
src/pkjs/textarea.js     multi-line text box for the settings page
src/pkjs/page-script.js  button colours, full-width items, the Copy button
test/notes-test.js       tests for notes.js
test/t9-test.c           tests for t9.c
test/when-test.c         tests for when.c
resources/images/        launcher icon, action bar icons (tick, note), bell, warning sign, confirmation animation
design/icons/candidates/ launcher icon candidates and the scripts that draw them
screenshots/             screenshots (emulator, clock set to 10:30)
notes/                   preferences and ideas for later
STORE-CHECKLIST.md       what the Pebble store needs
```

## Credits

- Based on [Notes+](https://apps.repebble.com/notes_6c3b99402ffd45569323b7aa)
  by Derek Pomery (version 1.1.0, [source](https://m8y.org/pebble/)), which
  added appending and a phone copy of the notes. Notes+ was inspired by
  [Simple Notes](https://apps.repebble.com/simple-notes_a34cb50e5ee0477abf0a4780)
  by [Christian Ciabattari](https://github.com/ciabattarichri).
- The bell and the warning sign are Pebble's own icons, from
  [PebbleOS](https://github.com/coredevices/PebbleOS) (Apache 2.0). The
  smiling star is Pebble's confirmation animation, from Pebble's
  [pdc-sequence](https://github.com/pebble-examples/pdc-sequence) example
  (MIT).
- Notes++ adds the clock strip, writing and editing notes on the phone with
  sync in both directions, timeline reminders, room for more notes, a touch
  keypad, push to top, and a stock Clay settings page.
