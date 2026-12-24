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
A single app to take notes and add reminders to your timeline.

When you open it from Quick Launch, it starts dictation right away. Include a time in your message, like “buy milk at 3 p.m.”, and it will add it as a reminder to your timeline. Anything else will be added as a note in the app.

You can append to notes, push them to the top to keep them top of mind, or delete them from the watch app.

In the phone app settings, all of your notes are in a single text area separated by “---”. Editing the plain text in the settings is going to edit the notes in the watch app.

Can’t speak out loud? You can use the old-school 12-key keyboard instead (Pebble Time 2 and Round 2)! Just press Back on the dictation screen.

Credits: Based on Notes+ by Derek Pomery, which was inspired by Simple Notes by Christian Ciabattari.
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
