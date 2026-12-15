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
