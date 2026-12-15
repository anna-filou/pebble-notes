# Notes+

Voice notes for Pebble, with two additions over Simple Notes:

1. **Append**: open a note, press SELECT (or tap), choose "Append (dictate)". New text goes on a new line.
2. **Phone copy**: every note is mirrored to the phone. Open the app's settings (gear icon in the Pebble phone app) to read, copy one note, or "Copy all". Notes deleted on the watch stay on the phone under "Saved on phone only" until you remove them there.

Other behaviour: SELECT on "+ New note" dictates; Quick Launch opens straight into dictation, saves, syncs and exits. Delete is under the same SELECT menu, with a confirm step.

## Build & install

    pebble build
    pebble install --phone <PHONE_IP>      # enable LAN developer connection in the Pebble app first
    # or: pebble install --emulator emery

Requires SDK 4.9.169+ (for touch on Time 2 / Round 2).

## Limits

Watch storage is about 4 KB per app, so the watch holds roughly 3.5 KB of text total
(max 30 notes, 1000 characters each). When it's full you'll get a message; delete a note
on the watch and it stays safe on the phone.

The phone copy lives in the Pebble app's storage for Notes+. Uninstalling the app or
clearing the Pebble app's data removes it, so use "Copy all" to move things somewhere permanent.

## Icons

- `resources/images/menu_icon~color.png` / `~bw.png`: 25×25 launcher icon (the SDK picks the right one per watch).
- `store-assets/store_icon_144.png` and `store_icon_48.png`: large and small icons for the appstore listing, plus the source `store.svg`.

## Languages

English, French, German, Spanish, Italian and Portuguese (Pebble's six system
languages); anything else falls back to English. The watch UI follows the watch's language setting (including month
names in dates); the settings page follows the watch too, falling back to the phone's
language. To add one: a new string array in `src/c/main.c` (see the `STR_xx` arrays and
`pick_language()`) and a new block in `STRINGS` in `src/pkjs/index.js`.
