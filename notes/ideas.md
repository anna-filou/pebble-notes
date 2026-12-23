# Ideas for later

Parked ideas for Notes++, with what is known about how they could work. None
of these is built.

## Reminders section (version 3)

A list of upcoming reminders in the app, so they can be seen, changed and
deleted there, not only on the timeline. Today a reminder is only a pin:
the app keeps no record of it.

## Repeating reminders (version 3, with the reminders section)

"Take pills every day at 8pm". The timeline has no repeating pins, and an
app is not told when one of its pins fires. The phone side of an app also
only runs while the app is open on the watch. So "make the next one when
this one fires" can't be done directly. What could work:

- The app stores the repeating reminder (on the watch and the phone).
- Each time the app is open and the phone is connected, the phone puts the
  next several occurrences on the timeline at once (say the next 2 weeks),
  each with its own pin id, such as `repeat-<id>-<date>`. Inserting a pin
  with an id that already exists only updates it, so this can run often.
- If the app isn't opened for longer than that window, the reminders run
  out. A note on the reminder ("Open Notes++ to keep this going") or a
  longer window would help.
- Deleting the repeating reminder deletes its future pins by id.

The other way is the watch's Wakeup API: the app opens itself at the time,
buzzes and shows the reminder, then schedules the next. It works without the
phone, but an app can only have 8 wakeups scheduled, and the app takes over
the screen, so it doesn't look or behave like a timeline reminder.

## Stronger alerts

Timeline reminders buzz the way the watch's notification settings say, the
same for every app. The Wakeup API (above) would let the app choose its own
vibration and screen, at the cost of the stock look.

## Earlier warning

A reminder some minutes before the time (a pin can have up to 3 reminders).
Not wanted for now: one buzz at the time.

## Vague times

"Tonight", "this evening" or "in the morning" without a time are notes for
now. They could be given fixed times on the settings page.

## Android companion app (version 3)

An Android app that shows every note and syncs with the watch: read, edit,
write (typed or by Android's voice input), append, push to top, reorder,
delete, share. Perhaps a home-screen widget or a quick-settings tile.

How Pebble companion apps work:

- The library is PebbleKit Android 2 (Kotlin,
  github.com/pebble-dev/PebbleKitAndroid2). The SDK docs' PebbleKit Android
  guide points to it; the old PebbleKit is "legacy". Its `sample/` folder
  has a matching C watchapp and Android app.
- The watchapp names its Android app in a `companionApp` block in the
  `pebble` part of package.json (`android.url`, `android.apps[].package`,
  and `required`). SDK 4.44 copies the block into the built app (checked).
- When the watchapp opens, the Pebble app binds to the Android app's
  listener service (`BasePebbleListenerService`) and keeps it awake while
  the watchapp runs: `onAppOpened`, `onMessageReceived`, `onAppClosed`. The
  Android app sends with `sendDataToPebble(uuid, …)`, can start or close the
  watchapp, insert and delete timeline pins, and list connected watches.
  Datalogging (`onDataLogReceived`) brings data the watch stored while the
  phone was away.
- The user grants the Android app access once, in the Pebble app.
- The SDK guide says PebbleKit JS and an Android companion can't be used
  together. The current Pebble app (from 1.0.7.7; also microPebble) does
  better: by default it delivers each AppMessage to both
  (`appMessageToMultipleCompanions = true` in libpebble3 `LibPebbleConfig.kt`,
  used in `CompanionAppLifecycleManager.kt`), and `"required": false`
  marks a companion that "only enhances the watchapp (e.g. alongside
  PKJS)". So Notes++ can keep its JavaScript and add the Android app.

How Notes++ could use it. The phone's notes live in PebbleKit JS's
localStorage, which the Android app can't read; the watch is the only
thing both can talk to.

- Recommended: on Android, the companion holds the phone's copy of the
  notes. When the watchapp opens, it says hello and runs today's sync (rank,
  later change wins, the watch holds what fits; the rules in notes.js ported
  to Kotlin, with the same test cases). The watch tells the JavaScript that
  a companion is there, and the JavaScript stops syncing; the settings page
  says "Edit your notes in the Notes++ app" and keeps the settings. iPhone
  users, and Android users without the app, keep today's settings page.
  The first time, the JavaScript hands its notes over through the watch, so
  nothing is lost.
- Not recommended: both phone sides keeping a copy and both syncing with the
  watch (twice the traffic, two copies that can disagree), or dropping the
  JavaScript (no iPhone, no settings page).

Limits:

- The Pebble app wakes the companion, not the other way around. Opening
  Notes++ on the watch makes the Pebble app bind to the companion's service
  and wake it, even if the companion was closed: notes made on the watch
  sync whenever the phone is connected. The Pebble app running in the
  background is not enough the other way: its `sendDataToPebble` refuses a
  message (`FailedDifferentAppOpen`) unless Notes++ is the app open on the
  watch (libpebble3 `pebblekit/two/PebbleSenderReceiver.kt`). So edits made
  in the companion wait for the next time Notes++ opens on the watch.
- Android only. An iPhone companion would be a separate project
  (PebbleKit iOS).
- Its own repo, package name and distribution (Google Play, or an APK on
  GitHub).
- Testing needs the owner's phone and watch: the Pebble emulator only runs
  the JavaScript side. Building it needs the Android SDK, which the cloud
  sessions don't have yet.

Decisions so far (December 2026; mockup:
https://claude.ai/artifact/NKPsYw8QxgzDq2yeJBGBde):

- It works on its own, without a Pebble or the Pebble app. With a watch, the
  notes also sync both ways.
- Storage: one Markdown file on the phone, which the user picks with
  Android's file picker (it can sit in an Obsidian vault). Same format as
  the settings page box: each note under its date line, notes separated by
  lines of `---`. The order in the file is the order on the watch. The file
  must not start with `---` (Obsidian reads that as properties), and a note
  with a line of just `---` in it would split in two. A file has no change
  time per note, so the app keeps its own record and compares, as notes.js
  does with the settings box (port its rules and tests to Kotlin). It reads
  the file when it opens and when Notes++ opens on the watch. Settings shows
  the file's name and folder, with Change. Syncing the file between devices
  is left to whatever syncs the vault.
- The watch list's look (preview lines, date) and Quick Launch stay on the
  Pebble app's settings page. The Android app could send them in the sync
  hello, but one place to set them is enough.
- No reminders in the Android app for now.
- List: search; drag to reorder (long press). A black floating bar at the
  bottom centre, as on the note screen, with the keyboard button and the
  orange mic. Mic: Android's speech recognition, text only (no audio kept);
  the words show as you speak and the note is saved as soon as you stop;
  Cancel discards. Keyboard: a new-note screen with Save.
- Note screen: the date (tap to change), Share and Delete in the top bar; a
  black floating bar at the bottom centre with To top, the mic (Append) and
  Copy. Delete asks "Delete note?" (Cancel / Delete), no undo.
- Sync status: one watch icon in the top bar with a badge: black tick
  (synced), orange dots (phone changes waiting), grey clock (not synced for a
  day or more), red "!" (couldn't sync); no icon without a Pebble. Tapping
  it shows one line, plus "Open Notes++ on your watch to sync." when there
  is something to do.
- No explanatory text in the UI: controls should speak for themselves.
- Widgets: resizable (taller shows more notes), one with dates and one with
  notes only. Also shown: a Quick Settings tile (dictate a note) and
  Notes++ as a share target.
