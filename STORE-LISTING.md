# Store listing

The text and images for the Pebble store listing, ready to paste into the
Developer Dashboard (https://developer.repebble.com/dashboard). See
STORE-CHECKLIST.md for what the store needs.

## App name

Notes++: Dictated Notes & Reminders

This is also the name in the watch's launcher: an app installed from the
store takes its name from the store listing, not from `displayName` in
package.json (which only names a sideloaded .pbw). See "App names" in
AGENTS.md. To keep "Notes++" on the watch, the store App name has to be
"Notes++", with "dictated notes and reminders" in the descriptions for
search.

## Short description

Dictate notes and set timeline reminders on your Pebble.

## Description

Plain text: the store shows no formatting.

```
Say “Buy oat milk” to save a note, or “Call Mom at 6 pm” and Notes++ asks if you want to set a reminder on your Pebble timeline. Set up Quick Launch to start dictating with a long press.

Add to an existing note by dictating another line, or move a note to the top of the list to keep it top of mind. On Pebble Time 2 and Pebble Round 2, press Back from dictation to type on the watch keypad instead.

To write or edit notes on your phone, open Notes++ settings in the Pebble app. Notes are plain text. They sync both ways when Notes++ is open on the watch and your phone is connected.

Setting a reminder by voice requires a connected phone and works in English.

Based on Notes+ by Derek Pomery, which was inspired by Simple Notes by Christian Ciabattari.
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
  The first is the list with 1 line per note and dates shown; emery and
  gabbro (the touch watches) end with the keypad, the others with the note's
  menu. The banner and the README show the list with 3 lines and no dates
  (emery_8_list_3_lines.png).

## Source code

https://github.com/anna-filou/pebble-notes
