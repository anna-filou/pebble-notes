# Store listing

The text and images for the Pebble store listing, ready to paste into the
Developer Dashboard (https://developer.repebble.com/dashboard). See
STORE-CHECKLIST.md for what the store needs.

## App name

Notes++: Voice Notes & Reminders

The name on the watch stays "Notes++" (`displayName` in package.json): it
fits every launcher, and opening the app from the launcher opens the notes.
The store name is typed in separately. Store search counts words in the name
more than words in the description, so "Reminders" goes in the name.

## Short description

Voice notes and timeline reminders, always in sync with your phone.

## Description

Plain text: the store shows no formatting.

```
Voice notes and reminders for your Pebble, always in sync with your phone. A fork of Notes+ by Derek Pomery.

Quick Launch: set Notes++ as a Quick Launch shortcut (Settings > Quick Launch on the watch) and a long press starts dictation right away. Say “Buy oat milk” and it’s saved as a note. Say a time, like “Take pills at 8pm” or “Call mum tomorrow at 6”, and the watch offers to put a reminder on your timeline instead. Opened from the app list, Notes++ shows your notes.

Always in sync: your notes sync both ways between the watch and the app’s settings page on your phone. Write, edit or delete a note on either one and the other follows. The phone keeps every note; the watch holds as many as fit, up to 100.

Features:
- Quick Launch straight into dictation
- Say a time and get a timeline reminder instead of a note
- Two-way sync with your phone: read, write, edit, delete and download your notes in the settings
- Notes stay on the watch, to read without your phone
- Add to a note by voice, or push it to the top of the list
- A keypad for typing when dictation fails (Pebble Time 2, Pebble Round 2)
- The time and date always at the top
- Every Pebble with a microphone: Pebble Time, Pebble Time Round, Pebble 2, Pebble 2 Duo, Pebble Time 2 and Pebble Round 2

Notes++ is a fork of Notes+ by Derek Pomery, which added appending and a copy of the notes on the phone to Simple Notes. Notes++ adds timeline reminders, writing and editing notes on the phone with sync in both directions, room for more notes, the keypad, push to top, and the clock at the top.

Source code: https://github.com/anna-filou/pebble-notes
```

## Category

Tools & Utilities (where Notes+ and most note apps are).

## Images

- Store icons: design/icons/store-icon-80.png and store-icon-144.png, drawn
  by design/icons/draw-store-icons.py from the launcher icon, on Chrome
  Yellow (`#FFAA00`).
- Banner: design/banner-720x320.png, drawn by design/draw-banner.py. It
  shows the two ways in: the app opens to the notes, Quick Launch to
  dictation and reminders.
- Screenshots: screenshots/<platform>_<n>_<what>.png. Upload the first five
  of each platform, in order; the first is the app's picture in store lists.
  emery and gabbro (the touch watches) end with the keypad; the others with
  the note's menu.

## Source code

https://github.com/anna-filou/pebble-notes
