# Watch architecture

The app for the Pebble Round 2 and the Pebble Time 2, in C. Why C: [0012](decisions/0012-c-for-the-watch.md).

## Network path

The watch has no internet of its own. Its requests go through the Pebble app on the phone,
so the phone needs Tailscale on to reach the backend.

## Settings

The habits are set on the phone, on a settings page (Clay, `@rebble/clay`) opened from the
Pebble app. The page and its message are phone-side JavaScript in `src/pkjs/`; the watch
stores and applies them.

This page is for the standalone app. Once the app has a backend, a setting
chooses where the habits come from: local or remote, never both. With the backend chosen, its
habits are the ones shown, and the page's are not used.

### The page

The page has two tabs, **Habits** and **Settings**, and one bar with **Save** below both.

**Habits** has a closed row per habit, in the habit's colour. One row is open at a time. In it:

- Name: at most 24 characters.
- Colour: one of the eight hue names of [0008](../../docs/decisions/0008-colors-are-hue-names.md), as dots.
- "A day can be": "Done" (max level 1) or "Half or fully done" (max level 2).

**Settings** has the settings of the watch, then "Make a backup", "Saved backups" and "Restore a
backup" as closed rows (see [Backup](#backup)). **Header** chooses what stands above the list on the watch: "Dots" (the default)
or "None" (see [Header and scrolling](#header-and-scrolling)). **Text size** chooses "Auto" (the default),
"Smaller", "Regular" or "Larger" (see [Fonts](#fonts)). The line below it is about the chosen one: how many
habits fit on the screen, which also depends on the header chosen on the page and on the connected watch, or
that Auto follows the watch. The phone tells which watch that is as the page opens; when it doesn't, the page
gives the Round 2's numbers, the smaller ones. The page doesn't know the watch's own setting, so it doesn't
say what Auto gives. **Week starts on**
chooses Monday (the default), Saturday or Sunday for the weeks of the [month view](#month-view) and of the
list's "This week".
**Days in the list** chooses what the selected habit shows: "Last 7 days" (the default) or "This week"
(see [Week strip](#week-strip)). Below it a strip shows an example of the two: the days as the list has them
on a Tuesday, whatever day it is, as all four forms differ then. The line "Example, on a Tuesday" is under
it, hidden from a screen reader, which hears the day in the strip's label.

Below Add habit, **Habity controls** is a closed row with how to open a habit's month and how to change an
earlier day, each with the [buttons](#buttons) and by [touch](#touch). It leaves out what people can guess, such
as marking and scrolling: change it when one of the two changes. It opens apart from the habits.

**The page shows what the watch shows:** each time it opens, the phone asks the watch for its habits and settings
([Messages](#messages), the head) and fills the page with them. The phone keeps no copy of its own. So a phone that
lost its data, or never saved, shows the watch's habits, and a watch that started over shows none, until a
[saved backup](#saved-backups) is put back. Then that tab
has only Add habit, Habity controls and, with a saved backup, a line that points to it.

A Save that the watch may not have yet counts too: `withSave` in `settings.js` lays the one that
[waits](#the-phones-retry), or was made since the page opened, over the watch's answer.

Underneath are ten fixed slots, in the watch's order; the page hides the empty ones
(`src/pkjs/habits-page.js`, which runs inside the page):

- **Add habit** opens an empty slot, below the last habit if there is one there, with "Done" and the first
  colour no other habit has. With ten habits it gives way to a line saying so.
- **Remove habit** asks for a second tap, then hides the row. A line below the button says what
  goes: "Remove "Read"? All its days go, also those of earlier years. After Save this can't be
  undone." A new habit, which has no days yet, gets no line. The habit and its history go only on
  Save; closing the page keeps them.
- **A new habit never inherits a removed one's history.** The watch keeps a slot's history
  when its name changes, so Add only takes slots that have nothing on the watch: no habit, none that can't be
  read, and none of which the removal failed or stopped halfway. When only such slots and removed ones are left,
  the page says to save first.
- **A habit that can't be read** has a row too: its place, such as "Habit 3", with "Can't be read" beside it.
  Opened, it says what to try and has only Remove habit. Save leaves the slot alone unless it was removed.
- **Every habit needs a name.** With a nameless one Save sends nothing: the page opens that habit and asks
  for its name. Only Remove removes a habit.

The Save bar says "No changes" or "Unsaved changes", and a dot marks the tab that has them. The page
compares what it shows now with what it showed when it opened, so a change that is undone is no change, nor
is a space around a name. Save works without changes too: it sends everything again. With unsaved
changes the backup row says that they aren't in it, and the restore row, once a text is checked, that they
will be lost.

Save doesn't put a backup back; only the restore row's own button does. What the check found is in a live
region of the row, so a screen reader says it. That text and the bar's are written only when they change, as
each write can be said again.

The page is still Clay's. Clay makes the fields and gives Save's answer, and stores nothing: the page gets the
watch's values with its other data, encoded, as `$'` or `</script>` in a name would break it (Clay fills in the
page's script with `String.replace`). `page-frame.js` moves the items Clay made into tabs and rows, and
`page-style.js` replaces Clay's look. A
page of our own would mean writing the fields and the answer again, for the same look. These functions run
inside the page, copied by their source text, so they are ES5 and use nothing from outside themselves.

Rows, tabs, choices and buttons show no press effect and no tap highlight: a phone holds those a moment
longer than the tap, so a row that opens would get its colour in two steps. Save has one, as Save itself
doesn't change. The tab bar and the Save bar have the page's own colour, with a thin line towards what
scrolls between them.

Save sends the slots in one AppMessage. An empty name deletes what the watch has in a slot, so it goes only for a
habit that was removed on the page, and for a slot that the watch has in use without showing a habit: that
finishes a removal that failed. Free slots, and habits that can't be read, are left out: the page puts a mark
(`LEAVE_OUT`) in place of their name, so this also holds when the phone's script started again meanwhile. A name
is cut on the phone to 24 characters and 48 UTF-8 bytes, at a character boundary, so the page and the watch show
the same name.

"Make a backup" holds the text of the [backup](#backup) and a button that copies it, and "Restore a backup"
a field to [put one back](#putting-a-backup-back). "Saved backups" between them lists the
[copies that the phone keeps](#saved-backups). The page can't get anything from the watch once it is open, so the
phone makes the backup first, and the page opens when that is done, or after 6 s with what is there by then:

- The watch's first answer has the habits and the settings, so with that only "Make a backup" is "Not available".
- Without any answer the page says "Your watch didn't answer. Close Habity on your watch and open it again, then
  reopen this page.", and has only "Saved backups" and "Restore a backup": no habits, no settings and no Save.
  Without a connected watch the Pebble app opens no settings page at all (read in its public source, d71ceaed4,
  and seen on a phone), so this page is for a connected watch whose Habity can't or won't answer.

When the page shows no habits (one that can't be read counts as one) and the phone has a saved backup, the Habits
tab starts with "Had habits before? Restore a backup under Settings." It doesn't follow changes made on the page.

When the backup lacks something, a line above **Copy backup** says what, and the introduction no longer
promises all habits with all their days: the habits that can't be read, by their places; the number of
days that can't be read, over all habits; and that the last changes couldn't be saved. `missingLines` in
`backup-text.js` makes these lines, from a backup as it is written or as `readBackup` gives it. Copying
works the same. The row says "Incomplete" beside its title, also while it is closed, and "Not available" when
the backup wasn't there in time.

### Message keys

| Key | Number | Type | Value |
|---|---|---|---|
| `Name[0..9]` | 10100–10109 | string | the slot's name, trimmed, ≤ 24 characters; "" = empty slot |
| `Color[0..9]` | 10116–10125 | string | hue name (`red` … `pink`) |
| `MaxLevel[0..9]` | 10132–10141 | int | 1 or 2 |
| `Format` | 10148 | int | 1; a message without it is ignored |
| `Header` | 10149 | int | 0 dots, 1 none (until 2026-12-29 the date) |
| `BackupStep` … `BackupData` | 10151–10157 | | see [Backup](#messages) |
| `WeekStart` | 10158 | int | 0 Monday, 5 Saturday, 6 Sunday |
| `ListDays` | 10159 | int | 0 last 7 days, 1 this week |
| `TextSize` | 10160 | int | 0 auto, 1 smaller, 2 regular, 3 larger |

A field with a value per slot has 16 numbers set aside, and slot i has the field's first number
plus i, so the slots can grow without moving a key. From here on the numbers are append-only: one
never moves and is never used again. 10150 is still free. Everything below 10100 is retired: earlier
builds used numbers there. A save such a build left waiting on the phone changes nothing: the watch
acknowledges it but finds no `Format` in it, and the phone then drops it.

The largest message is 866 B, within the watch's 1024-byte inbox: a 1-byte count, then per
key a 7-byte header and its value. Ten names of 48 bytes plus the terminating zero
(10 × 56 = 560), ten colours of up to 6 letters plus zero (10 × 14 = 140), ten int32 steps
(10 × 11 = 110), `Format`, `Header`, `WeekStart`, `ListDays` and `TextSize`
(5 × 11 = 55).

### On the watch

- A message without `Format` = 1 is ignored.
- A habit is its slot:
  - A changed name, colour or steps keeps that slot's history. The steps can change both ways without
    changing a day: a done day is stored as a full one, whatever the steps (see [Storage](#storage)).
  - Name "" clears the slot and its history, also the days older than a year.
  - A name in an empty slot starts an empty history.
  - A slot whose record can't be read (see [Storage](#storage)) takes no settings. Only name ""
    does something: it deletes the record, with the archive the slot may have, and frees the slot.
  - A slot without `Name[i]` is unchanged: its `Color[i]` and `MaxLevel[i]` are ignored.
    (The phone sends a slot whole or not at all.) So a message from an earlier page, with eight
    slots, leaves the ninth and tenth habit alone.
- `Header` 0 or 1 is stored; without it, or with another value, the header stays as it is. The same goes for
  `WeekStart` 0, 5 or 6, for `ListDays` 0 or 1, and for `TextSize` 0 to 3. Another text size shows at once, in
  the list or in the month that is open.
- Names are trimmed and cut to 48 bytes at a UTF-8 boundary.
- An unknown colour is stored as index 255 and drawn grey.
- `MaxLevel` is clamped to 1..2; a digit string is accepted.

### The phone's retry

What the phone keeps for the app is under `habity-…` in its localStorage: a Save or a restore that waits, and the
saved backups.

The phone keeps the message in its localStorage (`habity-pending`) from the save until the
watch acknowledges it, and tries to send it up to 3 times, 1 s apart. A message still there
is resent on the next `ready` (the next time the app starts with the phone connected), also
when the app stopped during the tries. The page shows a Save that waits as saved. A newer save replaces it, and so does a
[restored backup](#putting-a-backup-back). A run that couldn't read the
[storage](#storage) at its start acknowledges nothing, so a save made then arrives at the next start that
can. Known: after a restore whose habits can't be loaded ("Close and reopen the app") messages are still
acknowledged, so a save made before reopening is lost, with "Not saved" on the watch. The watch refuses to send
its habits then, so a page opened meanwhile has none, and no Save.

## Backup

The settings page shows all habits with all their days as text, to copy and keep outside the watch
([0014](decisions/0014-backup-is-readable-text.md)), and puts such a text back in place of everything on
the watch. The watch sends and takes its records, and the phone turns them into the text and back
(`src/pkjs/backup-link.js`, `backup-records.js`, `backup-text.js`, `restore.js`). The phone also keeps
[two of these texts](#saved-backups) by itself (`backup-copies.js`).

### The text

```
Habity backup 1
Made: 2026-12-28 09:14
Header: dots
Week starts on: Monday
List: last 7 days
Text size: auto

Habit 1: Read
Colour: purple
Steps: 2
Added: 2026-12-12
Streak before 2025-12-29: 0, best 0
2026-12 ..... ..... .2122 02112 21202 221.. .

Missing: habit 3
# Habit 3 can't be read on the watch.
End of backup, 1 habit, 13 lines
```

**The format is for good:** people keep these texts, so an app must go on reading version 1. A change that
version 1's reader can't read gets another number in the first line. Until the first release in the
store, a new line may still be added under number 1 when it may be left out: old texts stay readable.
A build from before that line refuses a text that has it, and says which line it doesn't know.
The other exception is one new value: `Header: none` came in place of `date` and stays under number 1 too,
as nothing was released yet. `Header` is `dots` or `none`. Texts from when the date was a header say `date`,
which reads as `none`; such an older build refuses `none`.

- **A month is a line** with a mark for each of its days, in fives: `0`, `1` or `2` for the stored level,
  `.` for no day (before the habit's first one, or after its last), `?` for a day that can't be read. Every
  month from the habit's first day to its anchor is there. A month that is left out has no days.
  `2` is a full day, also under `Steps: 1`. A `1` is a half day: under `Steps: 1` it shows as done, and
  as half once the steps are 2. It is put back as written.
- `Habit 1` is the watch's first slot. `Colour` is a hue name, or `grey` for one the watch doesn't know.
- `Added` is the start day. `Streak before` gives the first day of the habit's window, then `carry` and
  `longest_before` (see [Storage](#storage)).
- `Week starts on` is `Monday`, `Saturday` or `Sunday`. It is always written; a text from before there was a
  choice hasn't got it, and gives Monday.
- `List` is `last 7 days` or `this week`, always written too. An older text without it gives the last 7 days.
- `Text size` is `auto`, `smaller`, `regular` or `larger`, always written too. An older text without it gives
  auto.
- `Last changes: not saved`, below `Text size`, is only there when the watch couldn't save its last changes,
  so that they aren't in the text.
- `Missing` is a habit whose record can't be read.
- The last line counts the habits, without the missing ones, and the lines: all from the first one up to
  the last one, which doesn't count itself, and without empty lines and those that start with `#`. So a
  line that got lost anywhere shows. Someone who adds or removes a line by hand changes the number too;
  another mark in a line changes nothing.
- A line that starts with `#` is for people, such as those above a month that say which days can't be
  read. No line of ours is over 72 characters, so that mail doesn't wrap it.

The reader takes any line ends, empty lines, and extra spaces around a line or between marks, and habits and
their lines in any order. `Streak before`, `Week starts on`, `List` and `Text size` may be left out. Anything else it doesn't
know is refused with the line's number: an unknown line, a line that is there twice, a month with too few
marks. A first line that is something else and a last line that isn't there have their own message. When the
last line's numbers aren't the text's, the message gives both. What the watch can't hold is refused with its
line too: a name over 48 bytes or with a NUL character, and a done or added day outside 1970-01-01 to
2149-06-06, which are all the days that two bytes hold. A watch whose clock is wrong can write any of those,
and its own text has to be readable.

### Messages

The phone asks and the watch only answers, so all timers and tries are on the phone. Here is how a backup
is read; [below](#putting-a-backup-back) is how one is put back.

| Key | Number | Type | Value |
|---|---|---|---|
| `BackupStep` | 10151 | int | 1 read, 2 begin, 3 part, 4 end, 5 give up |
| `BackupRun` | 10152 | int | the phone's number for this read, or the import's id |
| `BackupAt` | 10153 | int | the cursor: 0, then each answer's `BackupNext`; or the part's number |
| `BackupNext` | 10154 | int | the next cursor or part; at the end −1, or −2 when something isn't saved |
| `BackupState` | 10155 | int | another number once the stored habits aren't the same ones |
| `BackupResult` | 10156 | int | 1 good, 2 done before, 3 refused, 4 not saved |
| `BackupData` | 10157 | bytes | up to 560 B; left out when there is none |

A question has the first three, and an import's part and end have data too. The answer repeats the
three. The largest answer is 634 B, of the watch's
636-byte outbox: a 1-byte count, seven 7-byte headers, six int32 values and the 560 B. An answer that
doesn't fit goes without its `BackupResult`, and the phone gives up.

- **Cursor 0 is the head,** 20 B: version (2), header, today (2 B), the slots with a habit (2 B, a bit
  each), the slots that can't be read (2 B, also a habit that the start didn't see and that is there), the
  id of what is stored (4 B, see [Storage](#storage)), 1 when something isn't saved, the week start, the
  list's days and the text size: all as stored. Then those four again, as they are on the watch's screen, and a
  record of kind 5 for each habit there: colour, max level and name. That is for the settings page. With ten names
  of 48 B it is 550 B, in an answer of 624 B. It first tries again what isn't saved.
- **Other cursors give records,** as many as fit: kind, slot, length, then its bytes. Kind 1 is a habit's
  record as stored, 2 a block's number and its days, 3 a habit that can't be read, 4 the number of a block
  that can't be read or isn't known to be there. A block without a done day isn't sent. A cursor is
  1 + 256 × slot, plus 1 + b for block b.
- **For a backup what is stored counts,** not what is on the screen: a change that isn't saved isn't in the backup. The
  text says so when the head or the last answer does, as a save can also fail on the way.
- **Each habit is consistent in itself,** but the days of different habits can be from different moments:
  a Select on the way is in the backup only when that habit's record is still to come.
- **A habit's record goes before its blocks.** A day that leaves the window between two messages is then in
  both, and the record counts.
- When a habit is added or removed, or the header, the week start, the list's days or the text size change on the way,
  `BackupState` does too, and the phone starts over, three runs at most. It also does when the
  records aren't those of the head's slots.
- A question without an answer is sent again after 3 s, or 1 s after one that wasn't delivered, three times
  in all. The page opens after 6 s, and that ends an export for the page: a watch that doesn't answer at
  all gets two. While no question can be delivered the page's export starts over until then, as the app can still
  be starting on the watch. An automatic backup has no such limit.
  An answer to another question than the last one is ignored.
- **The number of questions grows with the years,** and the 6 s don't: 6 for six habits with 1,100 days,
  and for ten habits about 5 after one year, 13 after five and 23 after ten. The time per question over
  Bluetooth still has to be measured on a phone; in the emulator, without Bluetooth, it is about 2 ms.

When the storage can't be read, AppMessage stays closed, so the watch doesn't answer the page.

### Saved backups

The phone makes a backup by itself, so that nobody has to think of it. It keeps at most two texts in its
localStorage (`src/pkjs/backup-copies.js`):

- `habity-backup-newest`: the last one.
- `habity-backup-previous`: the last one from before other habits (a reset, a fresh start or a restore), or from
  before the first incomplete one. Without it the first backup after a watch started over, with its new
  habits, would replace the only one, and so would the first after a damaged block.

Each is `{id, text}`, with the [id of the stored habits](#an-import). The date and whether it is complete
(`missingLines`) come from the text itself.

**When:** 1 s after the app starts, and 1 s after a restore ended, if one is due: `habity-backup-day` isn't
today, or the newest copy can't be read. A day starts at 04:00, as on the watch. A restore that arrived takes
that day away before it is done, so the backup after it also comes when the app closes first.

- It isn't made while a restore waits, or while the watch is asked for something else: an export for the page
  that lost its place would never open that page.
- The page's own backup is kept when one is due, and otherwise not: so this morning's still has a habit that
  was removed by mistake this afternoon. A page opened during an automatic backup takes its place.
- One that fails or is cut off leaves the copies as they are, and the next start of the app tries again. When
  it was the page's, which stops after 6 s, the phone makes one by itself 1 s after the page opened.

**What is kept:** only a text that `readBackup` accepts and that has a habit. One of other habits than `newest`
is kept only once the watch has saved everything: until then their id can still change, and one reset would count
as two and push the real habits out of `previous`. The backup stays due. The writes go in this order, as
the app can close between them and each can fail:

1. `newest` goes to `previous`, whatever is there, in two cases: the new one has another id, or it is incomplete
   and `newest` is complete. Otherwise `previous` stays, also when `newest` can't be read.
2. The new one goes to `newest`.
3. The day. Until that is written the backup is still due, and doing all of it again gives the same.

**On the page,** "Saved backups" lists them as "Newest" and "Previous", each with its date, whether it is
complete, **Copy** and **Restore**; a text that is there twice only once. They are there also when the watch
doesn't answer, as after "Storage can't be read". Restore only fills in "Restore a backup" and checks it: the two taps there stay, and nothing goes
to the watch before them.

When a backup is still due as the page opens, after its own was tried, the row says "Not saved today", also
while it is closed: the phone's storage is full, the watch gave no backup, or it hasn't saved its new habits yet.
Opened, it says that the next start
of the app tries again, and that **Copy backup** keeps one by hand if there is one to copy. It says nothing when
the watch answers that it has no habits, as there is nothing to save, or while a restore waits. The automatic backup shows
nothing by itself, on the watch or the phone.

Known:

- What is marked later on a day is in the next backup.
- The copies are on this phone only. Removing Habity from the phone may delete them, and an update of the app
  should leave them; neither was tried on a phone.
- The next such change, however much later, replaces the previous copy: a second wrong restore, or a reset after
  damaged days, which leaves the last incomplete backup and not the complete one from before the damage. Accepted.
- When meta can't be read at one start and can at the next, the id is 0 in between. A backup kept then counts as
  other habits twice, and the previous copy is lost. It takes two failed reads in a row.
- An app update puts nothing aside: when one changes days without visible damage, no older copy is left. Accepted.
- Demo data keeps the id, so the first backup after `just watch phone-demo` replaces the newest copy, and nothing
  puts that one aside. Copy a backup before it.

### Putting a backup back

A restore replaces every habit, every day, the header, the week start, the list's days and the text size, never only
a part ([0015](decisions/0015-restore-on-a-second-place.md)). It is also how demo data goes away again: copy a
backup before installing the demo.

**On the page**, which can't be opened again to tell what is wrong, so it checks the text itself:

- A restore can't be undone. The page says so above the field, before anything is pasted, and says to copy
  the current backup first and to keep it somewhere: a later copy takes its place on the clipboard. Without a
  current backup it doesn't point at one.
- "Check backup" gives the first mistake with its line, or says what is in the text: "Backup of 28 December
  2026: 6 habits, 412 days done, the last on 28 December 2026." and, when it applies, what it lacks, in the
  same `missingLines` as above **Copy backup**, and that it has days after today. A text without habits is
  refused.
- The button is then "Replace everything on the watch", and asks once more, with "This can't be
  undone." below it. The page closes with the text as
  its answer, `{"Import": text}`, which goes past Clay: that would store it with the settings.

**From text to records** (`toRecords`). The watch gets what it would have stored itself:

- A habit's window ends on the last of its done days, the day it was added, and the end of the window that
  `Streak before` gives. A done day before that window goes to a block, and becomes the start when it is
  before the day the habit was added.
- `carry` and `longest_before` come from the days before the window. At the date of `Streak before`, its
  numbers count when they are larger, as the text may lack older days. Known: so clearing an old day by hand
  doesn't make the streak shorter, unless that line is taken out too.
- A day that can't be read (`?`) counts as not done.

**The messages:** begin, with a new id; the parts from 0, each with as many records as fit in 560 B, a habit
before its blocks; then the end, with the header, the slots (2 B), the number of records (2 B), the week
start, the list's days and the text size: 8 B.

- The watch checks each record as it stores it, and at the end whether all came. Anything that can't be in
  a backup ends the import: "Not restored, try again", and the habits from before stay.
- Each message is tried three times, like a question, with 8 s for an answer to the end. One that comes
  again isn't done twice: the part before the expected one is just answered, and begin or end with the id
  that is stored gets result 2.
- **When the phone stops halfway,** nothing else tells the watch, so it counts: 35 s after the last message
  of an import that isn't finished it says "Reopen app to restore". The phone can still be trying for 33 s:
  9 s in which a part's answer may come, then the three tries of the end, of 8 s each.
- **Give up** (step 5, with the import's id) says that the phone won't go on. The watch forgets the import, if
  it still had it, and says "Not restored, try again". It writes nothing. While another import goes on it
  refuses, and with the stored id the answer is 2.
- The watch forgets an import when the app closes. It works as usual meanwhile, but what is pressed then is
  replaced with the rest. After the end it shows the list from the first habit and "Backup restored". From
  that last write until the new habits are loaded nothing is saved.

**The phone keeps the text** (`habity-import`) from before the first message until its last step, as the app
can close at any moment (`src/pkjs/restore.js`). At the next `ready`, and when the settings are opened while
it waits, it asks for the watch's head first:

- The import's id is stored: it arrived, and only the answer got lost.
- Another id, and the import is less than 2 minutes old: it starts again from begin.
- Another id, and older: it is dropped, since it would replace newer days.
- No answer: it stays, for a next time.

Whenever the phone drops a restore, also after the watch refused or couldn't save it, it sends give up, three
times at most, so that the restore ends with a notice on the watch. A page opened meanwhile doesn't stop that:
its export comes after it. The next page that has the watch's habits says it
too, once, also when that message didn't arrive: it opens on "Restore a backup", with a line at its top that
says to restore the backup again: the text of the restore itself is gone from the phone.

The watch shows nothing in three cases:

- Begin never arrives: the restore still waits on the phone, for the next `ready` or page.
- None of the three tries of give up arrives, or the app closes before one does. If the app is still open it
  can then say "Reopen app to restore", with nothing left to restore. The next page that has
  the watch's habits tells it.
- The stored text can't be read any more, which takes damaged storage on the phone: it is dropped, and the
  page doesn't tell it either.

The 2 minutes count from the start of the restore, and only when it has to start again: one that is going on
isn't cut off. Without a lost message it takes seconds. If every message gets through only on its last moment,
6 habits with three years before their window take up to 87 s, ten with three years up to 123 s, and ten with
five years up to 159 s. So only a large restore over a very bad connection, cut off after those 2 minutes, is
dropped even when the app opens again at once.

Once it has arrived the phone drops a save that still waits, makes a [backup](#saved-backups) due, and removes the
text. Each step can be done again, so a stop halfway ends the same. A grey habit gets its slot's own colour on the
page, which has no grey, and a next Save sends that. A save waits as long as the text is there, and is sent after all when
the restore failed. A page opened meanwhile says only that a backup is being restored.

## Measuring frames

A developer tool, compiled in only on request: `HABITY_TIMING=1 pebble build` logs the time of
every frame. `tools/hz-summary.mjs` reads these lines from a log; `tools/emu-s1` makes such a
build with demo habits, plays a fixed press sequence on the emulator and leaves a normal build behind.

The `HZ1` that starts a log line, and `hz` in the code, are from the app's first name. They stay: the summary, its
sample log and CI look for them.

### Log lines

Each line starts `HZ1 ` and stays under 120 characters. Frame lines are buffered (at least
256 frames and 32 tweens) and printed once no tween has run for 300 ms, so logging never falls
inside a measured frame. Times are in ms (`time_ms`).

```
HZ1 start arm=c heap=<free B> total=<B> xs=na
HZ1 day today=<YYYY-MM-DD> local=<YYYY-MM-DDTHH:MM>
HZ1 f n=<tween> i=<frame> t=<ms since press> gap=<ms> draw=<ms>
HZ1 tw n=<tween> kind=<down|up|select|hop|open|close|month> src=btn cut=<0|1> frames=<k> dur=<ms> gap=<med>/<max> draw=<med>/<max> drop=<k> lat=<ms>
HZ1 heap low=<free B> n=<tween>
HZ1 lost frames=<k>
HZ1 store bytes=<used>
```

A normal build logs only these:

```
HZ1 settings applied added=<k> removed=<k> changed=<k> | HZ1 settings ignored format=<v|none>
HZ1 error store key=<k> code=<n>
HZ1 error glance code=<n>
HZ1 error message code=<n>
HZ1 error backup code=<n>
HZ1 error font size=<n>
```

- `n` counts tweens from 1 after each `start`; a Select is a tween of kind `select` with 1 frame,
  or of kind `hop` when it finishes the day: the celebration (see Motion).
- `open` and `close` are the month view's opening and closing, `month` is from one month to another.
  The summary shows a row for these and for `hop` only when the run has one.
- `t` counts from the press. In the list, Select acts on its release and its hold after 500 ms: there
  `t` counts from that moment.
- `cut=1`: a press came during the tween, which ended at once without drawing the rest.
- `gap`: for frame i ≥ 1, start(i) − start(i−1). For i = 0 it is start(0) − press time, the
  tween's `lat`.
- `draw`: the layer's update proc from entry to exit.
- `med` = sorted[floor((k − 1) / 2)].
- `drop` = Σ max(0, floor((gap + 16) / 33) − 1) over frames i ≥ 1 (a frame is due every 33 ms).
- Heap: `heap_bytes_free()`, sampled after every frame; total = free + `heap_bytes_used()`.
- `arm`, `xs` and `src` are left from the spike, and always the same.

### Warnings

`hz-summary` prints a `WARN` line for each, as a problem to explain, not a failure:

- the median frame gap over 40 ms (below 25 fps);
- the worst frame gap over 70 ms;
- the lowest free heap under 25 % of the total. (The firmware's exit line "Heap Usage for
  App … Total Size" gives the total: 112,872 B.)

### Sequence S1

From the opening screen (first habit selected, list at the top), five groups
1500 ms apart. It needs at least six habits, and one besides the sixth that isn't full today:
otherwise G2's Selects finish the day and start celebrations, which changes the counts below. The
[demo habits](#demo-data) are like that, as Read is half done today.

| Group | Presses | Period |
|---|---|---|
| G1 | Down × 5 | 600 ms |
| G2 | Select × 6 | 600 ms |
| G3 | Up × 5 | 600 ms |
| G4 | Down × 5 | 150 ms |
| G5 | Up × 5 | 150 ms |

That gives 26 `tw` lines, 8 of them `cut=1` (4 in G4, 4 in G5). Six Selects bring today's
level back to where it started, for max level 1 or 2.

- Emulator: `just watch emu-s1 <outdir> [emery]` plays it with `pebble emu-button` and summarises
  `<outdir>/logs/emulator-s1.log`. Its build has 120 days of demo habits, which replace the emulator's.
- Real watch (`pebble emu-button` is emulator-only): install a timing build, on a watch with such
  habits, press by hand with
  `pebble logs --phone <ip>` running into a file, then `node tools/hz-summary.mjs <file>`.

## Demo data

`just watch emulator-demo [days [emery]]` and `just watch phone-demo <ip> [days]` install the app with six
demo habits and 60 to 1500 days of history, 120 by default. **They delete every habit and day on
the watch**, archives included, without asking. Over 365 days fills the archive too.

To get your own habits back afterwards, copy a [backup](#backup) from the settings page first. Then install
the normal app again and [put the backup back](#putting-a-backup-back).

The code is in `demo/`, outside `src/`, and only a build with `HABITY_DEMO_DAYS` compiles it. Both
commands build it into `build/demo.pbw` and leave the normal app in `build/watch.pbw`.

The habits, with Read, Meditate, Stretch and Journal in two steps:

| Habit | Days |
|---|---|
| Read | Half and full, with gaps; today half |
| Meditate | Never missed |
| Stretch | Since the 15th of a month, 3 to 7 weeks ago; four days in five |
| Journal | Monday to Friday, and today |
| No social media | A streak of 12 days, 39 before that; one miss in 40 days |
| Water | Today, and one day in 45 |

Only Read isn't full today, so one Select on the opening screen finishes the day. The header is set
to dots, which the celebration needs; the week start, the list's days and
the text size stay as they are.

- **It fills the storage once per build**, at the first start, and logs `HZ1 demo days=<n> saved=<0|1>`.
  A restart, or the same file installed again, keeps what was changed since. Running the command
  again makes a new build, so it starts over with fresh data.
- **Cut off, or after a failed write,** the next start does it again: key 60, which holds the build's
  number, is deleted first and written last. After a failed write the watch says "Demo not saved": it
  may show only some of the habits, and what is changed then is gone at the next start.
- **A normal build over it** (`just watch phone <ip>`) keeps the demo habits as ordinary habits.
- The days don't move along: after 04:00 every habit is open again.
- The app itself stores the days, a year at a time, so the archive is what real use would leave.
  Known: when a block left behind by an older build can't be read, every start fails with `saved=0` and that notice.

The settings page shows the demo habits like any other.

## Spike: answers

What the spike ([report](spike-alloy-or-c.md)) showed for each question asked before it:

- **HTTP requests on the Round 2:** not tested. In C they go through the phone's JavaScript and
  AppMessage, the route the settings already use. (Alloy's documented route is `fetch()` through
  the phone-side package `@moddable/pebbleproxy`.)
- **Phone out of range:** the standalone app doesn't need the phone. With Bluetooth off on the
  emulator, Select still stored its level. Whether a version with a backend queues changes is still open; if it
  does, check-ins need a `changed_at` (see
  [0006](../../docs/decisions/0006-check-ins-are-set-levels.md)).
- **Local time when I travel:** not tested. The habit date
  ([0005](../../docs/decisions/0005-day-boundary-on-the-client.md)) comes from the watch's
  `localtime`; with the emulator's clock moved past 04:00 the day changed as it should. The
  `HZ1 day` log line, in a timing build (see Measuring frames), shows both.
- **Smooth drawing:** yes, in C. On the real watch a frame takes 16 ms to draw and comes every
  34 ms (medians).
- **Font for the names:** Gothic Bold, a system font: at 18 px it was the most readable on the real screen.
  The size is now a setting, which follows the watch's Text Size unless another is chosen (see [Fonts](#fonts)).
- **Week start:** not needed for the last 7 days. The month view's weeks and the list's "This week" start on
  Monday, or on the day chosen on the [settings page](#the-page).

## Screen design

As settled on the real watch. Only "This week", the specks in the list, a selected day before the habit's
first one, a month with only specks and the larger text size (28 px names) have been on the emulator only.
The regular one (24 px) has run on the real watch. Sizes are in screen pixels on the
Round 2's 260×260 round screen; three with slashes, such as 28/32/38 px, are for the smaller, regular and larger
text size. What differs on the Time 2's rectangle, which has only been on the emulator, is under
[The Time 2](#the-time-2).

### Fonts

The text has three sizes. **Text size** on the [settings page](#the-page) chooses one, and a change shows at
once. Auto, the default, follows the watch's own setting (Settings, Display, Text Size). The app reads that one
once, at the start, so a change there counts from the next start. The fixed screen when the storage can't be
read always follows the watch, as the app's setting is in that storage.

| Text Size on the Round 2 | `preferred_content_size()` | The app at Auto | Habits whole at the opening |
|---|---|---|---|
| Smaller | 1, medium (also 0, small) | smaller | 5 |
| Default, also when never set | 2, large | regular | 4 |
| Larger | 3, extra large | larger | 3 |

The SDK's `pebble.h` says that only Emery has extra large; the Round 2 has it too. The watch's own menus
have 24 px titles at Smaller and Default and 28 px at Larger. All that differs between the three is in
`metrics`.

| Text | Smaller | Regular | Larger |
|---|---|---|---|
| Names | Gothic 18 Bold | Gothic 24 Bold | Gothic 28 Bold |
| Streak; the month view's other texts | Gothic 18 Bold | Gothic 24 Bold | the same as regular |
| Day letters, not dimmed | Gothic 14 Bold | Gothic 18 Bold | the same as regular |
| Title | Silkscreen 32 | the same | the same |
| Messages (an empty list's hint, "Not saved", "1 habit can't be read", "Too old to change", "Wrong date? Not saved", the fixed screen when the storage can't be read) | Gothic 18 Bold | Gothic 24 Bold | the same as regular |

At larger only the names grow. At 28 px a long streak would take more room from the name beside it, and
"Streak 365, best 365" wouldn't fit the month's last line. A name is never drawn smaller to fit: it is cut
with "…", sooner at a larger size, in the list as well as in the month.

A notice or a line of the month view wider than 162 px at the regular or larger size is in Gothic 18 Bold, whole,
as the circle has no more room at the month's last line: "Wrong date? Not saved", "10 habits can't be
read", "Not restored, try again", "Reopen app to restore", "Close and reopen the app" and streaks from
1000 days ("Streak 1000, best 1000").

### List

- One row per habit, stacked with 4 px between them. A row's left and right edges follow a
  circle 6 px inside the screen's edge, so rows narrow towards the top and bottom.
- A collapsed row (28/32/38 px) has a 2 px outline in the habit's colour, its name on the left, and on
  the right three dots for the last three days: 10 px, with today 14 px, and a speck for a day before
  the habit's first one (below). A name that doesn't fit ends in "…"; the dots always stay.
- The selected row (66/72/82 px) is filled with the habit's colour, its text black. Line one: the
  name and, on the right, the streak ("5 days") on the same baseline, hidden when the streak is
  zero. Line two: the week strip. The name line uses the full width at its height; the week strip
  has a fixed width (below).
- Colours: one shade per hue name from the palette's 64 colours (see
  [0008](../../docs/decisions/0008-colors-are-hue-names.md)).

### Week strip

- Seven days, each a marker with its letter below: the last 7 days, with today on the right, or this week.
  The [settings page](#the-page) chooses. A bar of 14 × 3 px under today's letter, as wide
  as its marker, marks today.
- **This week** is the week that today is in, from the day that weeks start on, so today moves one place to
  the right each day. The days after today are 4 px specks. On the week's last day the two are the same, and
  on its first one the days before today are only in the other rows' dots and in the month view.
- Only the selected habit's strip changes. The other rows' dots stay the last three days, and the streak
  counts as before.
- 176 px wide, centred, whatever the row's position, so the days keep the same spacing.
- Markers are the same circles as the dots, 10 px and today 14 px: an empty ring, half (left half
  filled) or full, following the habit's levels
  ([0006](../../docs/decisions/0006-check-ins-are-set-levels.md)).
- A day before the habit's first one is a solid 4 px speck around the same centre, so that a new habit
  doesn't look like one that was missed. The first day is the day the habit was added, or an earlier
  one that is filled in (see [Storage](#storage)).
- Today is always a circle, also before the first day (flown west, or the clock was set back): Select
  still sets it. That makes it the first day, and clearing it undoes that.
- The week start and the choice between the two are watch settings, not backend ones.

### Header and scrolling

- The header is one dot per habit, in its colour and with today's level, so a full row of
  dots means a finished day. The dots stay in place while the list scrolls below them.
- Up to seven habits have 12 px dots, 8 px apart. Eight are 4 px apart. Nine and ten are 10 px,
  4 px apart and 3 px lower: ten are 136 px wide, and the circle leaves 138 px there.
- A 2 px line, as wide as a dot and 3 px below it, marks the selected habit's dot in that habit's
  colour.
- The dots are cut at the screen's own edge, not at the rows' circle: during the celebration (see
  Motion) 6 to 10 dots go past that circle.
- On the Round 2, with three habits or fewer the large title "Habity" stands above the dots, and nothing scrolls.
  With four or more there are only the dots. At the regular and larger text size the title shows with one
  or two habits: with three there is no room for it.
- The opening screen shows 5/4/3 habits whole. At larger, three rows fill the list below the dots
  exactly, so a list of three never scrolls there.
- With "None" chosen on the settings page nothing stands above the list: no title, dots or line. One habit
  more shows whole, 6/5/4, from the opening screen on. Those rows are in the middle of the screen, from
  17 to 243 px at smaller, 22 to 238 at regular and 26 to 234 at larger. A shorter list is in the middle too,
  or higher when it would have to move there for its last habit: five habits at smaller, four at regular and
  three at larger start at 20, 32 and 46 px, and stay in place.
- A selected row whose name and streak don't both fit keeps the streak and cuts the name with "…", with two
  exceptions. At larger a name that fits the line without the streak shows whole, and the streak goes, on
  every row and with either header: "Morning walk" loses "365 days" in the first row. Only a name that is
  too long even alone is cut there, beside its streak.
- The other is the first row without a header, high in the circle: selected, it has 98/120/138 px for its
  name and its streak in a long list. The streak shows if the whole name fits beside it, or if a cut name
  keeps 64 px. Otherwise the name has the whole line. Another selected row that is scrolled up to there
  does the same.
- Both go by what the row has at rest, so the streak doesn't come and go while the list moves.
- Known: once another habit is selected, the first row without a header has about 56 px for its name at
  smaller, so "Meditate" is cut there. The lowest row cuts names the same way.
- Without habits, the title shows above "Add habits in the / Pebble app on your phone", whatever the choice. Their
  ink, from the title's capitals to the last line's descenders, is in the middle of the screen, and the second line
  is the font's size and 2 px below the first. When there are habits but none can be read, it says "Habits can't be
  read / Restore a backup", so that the watch doesn't look new. Buttons and touch do nothing there, except that
  Back and a swipe right close the app.
- Unless a finger scrolls it away or taps it (see Touch), the selected row stays between 46 and 214/212/212 px from
  the top, where the screen is wide enough for its week strip; without a header the first rows stand
  higher. At regular with dots the last of four habits or more stands lower, from 154 to 226 px, so that
  three rows fit above it. They stay where they are when the selection goes there from the habit before.
  When the next selection would leave that band, or the row after it wouldn't show whole, the list
  scrolls. It scrolls by whole rows, so the selected row keeps its place on the screen until the last
  habit, which stands lower.
- Known: at regular with dots a selected habit that ends at 226 px, the last one or a low one after a tap (such
  as the fourth on the opening screen), is partly under a notice while that shows: it covers the lower part
  of the day letters and the line under today's, but not today's marker.
- Below the dots no row shows above 46 px: rows that scroll off slide behind that line, clear of the dots.
  Without a header they slide behind the round edge, as they do at the bottom. A small triangle at the top or
  bottom edge, its point 3 px from it, in the colour of the nearest hidden habit, points to them.

### Month view

One habit's month, over the whole screen in its colour, all else black. Holding Select on a habit
opens it.

- From the top: the name (cut to 134/124/120 px with "…", which most 24-character names need, and at
  regular and larger shorter ones too), the month's name, the day letters, the days and a line of text.
  The month's name has its baseline at 63/61/63 px: at regular that is nearly midway between
  the name and the day letters.
- Weeks start on Monday, Saturday or Sunday, as the [settings page](#the-page) says, and the day letters go
  along. They have the week strip's columns and are 21 px apart. A month takes 4 to 6 of them.
- A day is the same circle as in the list, 10 px and today 14 px. A day before the habit's first one
  or after today is a 4 px speck, as in the list, which doesn't count. That goes for a today before the
  first day too, which the list shows as a circle. While a day before the first one is selected, it is
  an empty circle instead: it can be filled in.
- Every day since the habit's first one shows, however long ago: those before the habit's window come
  from its archive (see [Storage](#storage)). When a part of the archive can't be read, its days are
  specks that don't count, and the line below says "Days can't be read".
- An earlier year's months have the year: "December 2025".
- The line below says "Streak 2, best 20" in today's month and "22 of 30 days" in an earlier one,
  where half counts, as in a streak. Only days with a circle count; an earlier month with only
  specks says "Not started yet". "Best" counts every day since the habit's first one. A notice ("Not
  saved") takes the line's place for 3 s.
- Up goes a month earlier and Down a month later, to today's. Up stops at the month of the day a year
  before today, also when the habit is newer: days before its first one can be filled in. When the first
  day is older, Up stops at that day's month. A black triangle at that edge shows that there is one.
- Select (or a tap, see Touch) starts editing: a frame of 24 × 22 px surrounds one day, the month's name
  makes place for that day ("Today, 18 Dec", "Yesterday, 17 Dec", "Wed 16 Dec", in another year
  "Fri 19 Dec 2025") and the line below says "Edit days". Select starts on today, in an earlier month on
  that month's last day; a tap starts on the tapped day.
- Days before the habit's first one can be filled in. The earliest one becomes the first day, so the
  empty days after it are missed ones; clearing it makes them specks again. Left empty, a day is a speck
  again once another one is selected.
- While editing, Up stops at the same day, a year before today or the habit's first day when that is
  older, but never goes past the oldest day of the habit's window, though older circles can show before
  it. The window is the year up to the habit's last level, so for a habit left alone it holds days over
  a year ago: those can be changed from its first day on, but not filled in before it. After a clock that
  ran ahead the window starts less than a year ago, and Up stops there; without editing it still goes
  on to an older first day.
- Older days are only to look at. In a month whose last day is before the window, Select says "Too old
  to change". When today itself is before it (see the wrong clock under [Storage](#storage)), Select
  says "Wrong date? Not saved", here and in the list.
- At 04:00 the month and the edited day stay on screen, also a day before the first one; on the 1st the
  month becomes an earlier one. After a clock set back, a later month or day becomes today's; so
  does an edited day before the window, once a clock that was over a year behind is right again.
- While nothing is edited, a month before the earliest one Up reaches becomes that one, or today's when
  that comes first. This happens when a day passes, after a clock that was behind is corrected, and
  after editing when a first day over a year ago was cleared.
- When the habit is removed on the phone, the list comes back.

Known limits:

- Days before the habit's window can't be changed ("Too old to change"). Accepted: the streaks don't
  read the archive. They start from two totals (`carry` and `longest_before`) for everything before the
  window. Changing an older day would mean reading the habit's whole archive to work those out again,
  and writing a second record in step with the habit's. That isn't worth it for a day over a year ago.

`month` works out what shows and `month_layout` where. A month is built when something changes, and
its frames only read it.

### Motion

- Moving the selection is one tween of 250 ms (ease in and out) from the old layout to the new: the
  old row shrinks to collapsed, the new one grows, the list scrolls and the line slides to the next
  dot at the same time. Colours and fills switch halfway.
  Rows are matched by habit and days by date, so the three dots slide into the week strip. In "This week" a
  dot of a day before this week slides to where its place would be and goes halfway. The strip's other days
  come out of the oldest dot, and those after today out of today's.
  No fades: with 64 colours they would step.
- The streak shows only once today's marker, which moves down from the name's line, is clear of it.
  Until then the name keeps the width it has beside the streak.
- Known: in "This week", early in the week, the dots of a row that isn't filled reach far to the left around
  halfway, and its name is cut shorter there for a frame or two. With today in the first column the narrowest
  row leaves its name 37/41/45 px halfway; the same row has 112/116/120 px at that moment in "Last 7 days".
- A press during a tween jumps to its end and starts the next. One with nowhere to go changes nothing,
  except that it ends the celebration.
- Opening a month is one tween of 320 ms, over the list at rest. The row's colour grows to the whole
  screen, the name moves to the top and the seven days move to their places in the month. A day of
  the month before or after has no place there: it stays where it was and goes halfway. Days before the habit's
  first one are specks from the start; a today before the first day shrinks to one. From 60 % on the
  month's other days grow in, each once the colour is under it; those that end as specks have their
  size at once. Each line of text shows once it is clear of the name and lies inside the colour. From a row
  high in the circle, without a header, a name too wide for it stays cut until all of it lies inside too.
- Closing is the same tween backwards, always from today's month: an earlier one doesn't have the
  row's days.
- From one month to another takes 250 ms. The days slide up or down between the day letters and the
  line below; the texts switch halfway.
- When Select fills the last habit of today, the header's dots celebrate for 1.14 s: each hops 8 px, one
  after another from left to right (240 ms each, their starts spread over 420 ms), then all together
  twice (240 ms each). The line under the selected dot and the rest of the screen stay. One dot
  hops, waits 420 ms and hops twice.
  - It starts with that press, once the level is saved, and plays again after clearing and refilling.
    A habit that can't be read doesn't count.
  - It doesn't play without a header, for a level set in the month view (today's too), for one
    that isn't saved, or when a settings message, a removal, 04:00 or a start leaves only full habits.
    Another habit that isn't saved doesn't stop it: every dot on screen is full.
  - Any button going down, a finger coming down, 04:00 and an applied settings message end it at once. A
    notice doesn't.
- A drag scrolls the list and leaves the selection alone: the selected row stays tall, also half out of
  view. It has no duration: each move of the finger draws a frame, pixel for pixel after the first 10 px.
  Let go, the list settles in 125 ms. A press or a new drag then jumps to its end, as with a tween.
  - After a flick (250 px/s or more at the lift) it rolls on instead: to the place to rest nearest to where that
    speed (3600 px/s at most) would bring it in 240 ms, and at least one place on. It starts at the
    finger's speed and slows down (ease-out cubic), so it takes 3 x distance / speed, and 100 ms at
    least: 0.7 s from the opening screen at 300 px/s, up to 1.2 s for the slowest flick. The firmware's own
    lists roll the same way, but in 720 ms at most, and they stop between rows.
  - It rests only where every row is whole or hidden: with some habit's row where the first one stands on the
    opening screen. The first such place is the opening screen, the last one the first where the last
    habit is whole in view. A list that shows whole doesn't move.
  - The last habit, when selected, can stand up to 29 px further than that end; at regular and larger with
    dots it stands right there. A drag there only goes back. A tap on another habit can
    leave the list between two places; a drag goes on from there.
  - Between two places the frame is the tween's between two layouts. So a row that comes into view slides
    from behind the edge, a bit faster than the finger, and the triangles switch halfway.
  - With the selected row out of view one more row fits: 6/5/4 below the dots, 7/6/5 without a header.
    Scrolled to the bottom, the selected row can be too low in the circle for all its day letters: those that
    don't fit don't show.

### Buttons

- The app opens on the first habit.
- Up and Down move the selection on the press. With the selected habit scrolled out of view (see Touch) they
  start from the row nearest to the middle of the screen. Held, they go on after 400 ms (the firmware's delay),
  a row every 150 ms, and stop at the ends of the list.
- Select steps today's level on the release. Held for 500 ms it opens the habit's month instead, and
  its release then does nothing. Both do nothing when Up, Down, 04:00 or a settings message has put
  another habit or day under Select since the press. With the selected habit out of view as Select goes
  down, the list goes back to it at once, and neither does anything: no level changes unseen.
- Any button that goes down during the celebration (see Motion) ends it and still does its own job.
  Select ends it when it goes down, before its release or hold acts.
- In the month view Up and Down change the month. Held, they go on every 300 ms.
- Select in the month view starts editing. Then Up and Down move to the day before or after, also
  into another month and every 100 ms when held, and Select steps that day's level. These all act on
  the press.
- Back undoes one thing: editing, then the month view, then the app. After editing, the month stays, also
  one with only specks. Every level is saved at once, so there is nothing to cancel. The app handles
  Back in the list too: once a window has handled it, the firmware's own Back doesn't return.
- Select also buzzes, so the level can be felt: 60 ms for half, 180 ms for full. A change that isn't
  saved, clearing included, gives three 100 ms buzzes, 100 ms apart, instead, and so does a Select
  that is refused ("Too old to change", "Wrong date? Not saved"). A saved clear is silent, and in
  Quiet Time everything is. The firmware ignores a buzz during another one, so each press stops the
  app's own running one first: after quick presses the last buzz felt is the last press's. The app
  can't stop a notification's or an alarm's buzz: during one, Select's is lost. Closing the app cuts
  its buzz off, so Back within 180 ms of full can feel like half. Back within 200 ms of the three
  feels like a single buzz, within 400 ms like two.

### Touch

Everything can be done with the buttons alone; without touch, or with it switched off, nothing else
changes. The app reads the raw touch events
([0016](decisions/0016-touch-from-raw-events.md)); `gesture` makes gestures of them.

| Gesture | In the list | In the month view |
|---|---|---|
| Tap: up within 300 ms | Selects another habit; steps today's level of the selected one, as Select does | Puts the cursor on the day, which starts editing |
| Held for 500 ms | Opens the month of the habit under the finger, with a 40 ms buzz | Steps the level of the day under the cursor; nothing without a cursor |
| Drag or swipe up, down | Scrolls the list (see Motion); the selection stays | From 30 px: up is a later month, down an earlier one |
| Swipe right, from 30 px | Leaves the app, as Back does | As Back does |
| Swipe left | Nothing | Nothing |

- A finger may lie up to 10 px off in x or y for a tap or a long press. Further off, the direction is the
  axis that is at least twice the other, and then it stays. A swipe counts where the finger ends, at any
  speed: there too, at least twice as far along its axis as beside it. So a drag down that starts to the
  side isn't a swipe right.
- **Only two touches change a day.** In the list, a tap on the selected habit, when that habit was under
  the finger as it came down, on the same day. In the month view, a long press, when the cursor was on the
  same day as the finger came down. While the rows or the months move, a tap or a long press does nothing.
- A tap in the month view never changes a level. It counts from y 85 to 216, where the days are, and inside
  the circle, and gives the nearest day of this month: also between two days, and on a place of the month
  before or after. A day still to come gives today, and one further back than Up goes gives the oldest day it
  reaches. A month wholly before the window is refused, as with Select.
- A long press in the month view may be anywhere inside the circle, so that the finger doesn't hide the
  day. It steps once, however long it lasts, and with the buzz of the new level; a clear has the 40 ms
  buzz, where Select has none. What the finger does after it does nothing: no swipe.
- A drag never changes the selection or a day. Let go, the list goes to the nearest place to rest. A drag of
  30 px or more within 300 ms goes at least one place on, also when it isn't halfway.
- A flick makes the list roll on (see Motion). Its speed is that of the last three positions, at most 100 ms
  apart; a finger that lies still for 50 ms before the lift has none. A finger that comes down stops the list
  there, and can drag or flick it on. Lifted without that, it does nothing else: the list goes to the
  nearest place to rest. Select during a roll only goes back to the selected habit, and Up and Down start
  from the row nearest to the middle at that moment, also when the selected habit is in view.
- While editing, a swipe up or down also changes the month, and ends the editing. When there is no such
  month, the editing goes on.
- Up, Down, or Select out of view brings the list to where it stands for the selected habit. A tap or Select
  on the selected habit leaves it where it is. A month closes to the habit's own place.
- A tap on another habit leaves the list where it is, so that a second tap in the same place steps the level.
  The row grows up from below the habit that was selected, and down from above it, as that one makes the
  room. When that one is out of view, the row grows down, or by a whole row up when it is low, and a row at
  the edge goes. The bar never stands lower than the last habit's own (214/212/212 px at its bottom, 226
  at regular with dots) or higher than the first one's, and the last row never ends higher than when it is
  selected; the list moves as far as that needs.
- So the bar of a low row can end up to 29 px above the finger. When the selected habit is the lowest one on
  the screen, the empty space right under its bar therefore counts as that habit, for a tap and a long press:
  29 px at most, and down to where the lowest row on the opening screen of a long list ends (240/226/212 px, or 243/238/234
  without a header), and inside the circle. On the Time 2 a row's bar always reaches the finger, so there a
  touch under the last bar does nothing.
- A button, 04:00, an applied settings message, a finished restore and a notification (the app loses the
  focus) end the touch, and a roll after it: the rest of it does nothing. After a button a dragged list is at the
  nearest place to rest, and the button acts from there; after the others it is back at its selected habit.
  Without a finger on it a scrolled list stays where it is under a notification. A touch during the
  celebration only ends that.
- Editing by touch ends with a swipe right, or with one up or down to another month; the buttons go on
  from the day that was tapped. A tap doesn't end it, and there is no time limit.
- A touch that starts while Select is held, or while a notification covers the app or
  still slides away, does nothing until it lifts. Select then acts as without it. One exception: opening
  or closing the month, and starting or ending the editing, make the firmware forget a button that is down.
  A touch after the Select that did it counts, also when Select is still held.
- A notice doesn't stop a touch: a tap on it selects the habit hidden under it, and a long press opens that
  habit's month. It never checks one in: when the selected row or the space under it is under the notice, a tap there does nothing.
- The firmware can leave out the lift, when a notification comes, or report it at (0, 0): a lift counts at
  the last position before it.
- The storage error screen has no touch.

### The Time 2

The Time 2 has a rectangular screen of 200 × 228 px. The app looks and works there as on the Round 2, with the
same fonts, motion, buttons and touch; only places and sizes differ. A line goes to Gothic 18 Bold only above 192 px, so
more of them stay in 24 px, such as "Close and reopen the app". `metrics` and the constants of `screen`,
`layout` and `month_layout` hold both shapes' numbers, `storage_error` picks its font by shape, and each watch's
build takes its own.

| | Smaller | Regular | Larger |
|---|---|---|---|
| Collapsed / selected row | 23 / 60 px | 28 / 66 px | 33 / 76 px |
| Habits whole at the opening, below the dots / without a header | 6 / 7 | 5 / 6 | 4 / 5 |
| Most habits with the large title | 5 | 4 | 3 |

- One habit more is whole than on the Round 2, at every text size and with either header. For that the rows are
  less high, and 2 px apart.
- Every row is as wide as the others, from x 4 to 196, with square corners. So no name or streak gives way for being in the
  first row, and the week strip (182 px wide) fits at any height. Rows slide off at the screen's own top and bottom.
- The dots are 8 px apart, however many there are, and all fit; nine and ten are 10 px here too. Below them no
  row shows above 30 px.
- The large title's letters start 10 px from the top or lower. To make room for it, a list of five habits at
  smaller or four at regular ends lower than other lists with dots, at 222 and 218 px. A list with the title never scrolls.
- The triangles are 10 × 5 px, in the middle of the top and bottom edge, 1 px clear of any whole row. In the
  celebration a dot in the middle can hop behind the upper one for a moment.
- A notice starts at 208 px below the dots and at 202 px without a header: a few px lower when the selected row ends
  just below that, and higher when it would otherwise cover only part of a collapsed row, as that one goes whole. It
  goes down to the bottom edge. It may cover part of the last habit, also when that is selected, but never the
  selected row's marker of today.
- In the month view the weeks are 20 px apart and the name has 184 px. Six weeks fit, with the frame around an
  edited day.
- A tap counts over a row's whole width; between two rows it does nothing. In the month view it counts from
  y 72 to 197.
- The fixed screen when the storage can't be read is in Gothic 18 Bold at every text size: at 24 px its longest
  line is 203 px wide.

### App menu

Under the app's name the watch's app menu shows how many habits are full today, "3 of 6", and "0 of
6" from the next 04:00, also when the app isn't opened for days. Half doesn't count, nor does a habit
that can't be read. Without habits, or when storage doesn't hold what the app showed (any change that
isn't saved, also of another habit or the header, or storage that can't be read), there is no text.

The app sets the text (its app glance) once, on closing: the firmware drops, without telling, a
second update in the same second. It hands over both texts, the count with an expiry at 04:00.

Known limits:

- After a time zone change, the count goes back to 0 at 04:00 of the old zone, until the app is opened
  and closed.
- After the clock is set back, the text stays as it was until the clock passes the last update.
- After a crash or a forced stop, the old text stays until the next normal close.
- When the firmware removes the app from its cache, the text goes with it, until the next close.

## Layout

"Pure" modules don't use the Pebble SDK, so their tests run on the computer. The whole app,
`main.c`, `motion`, `touch` and `moment` included, runs there too, on a fake of the SDK
(`test/fakes`): its tests press buttons, send messages and move the clock, and check what was saved,
shown and felt. Drawing isn't part of that.

| Module in `src/c/` | What | Pure |
|---|---|---|
| `main.c` | The window, its buttons, notices and messages, and carrying out a press; wires the other modules together | no |
| `motion` | What the screen shows of the list and the month: at rest, in a tween, or where a finger or a roll has the list | no |
| `touch` | Which press a finger means, and what ends a touch without one | no |
| `state` | What the app shows, and what a press or a touch changes in it | yes |
| `gesture` | What a finger does: a tap, a drag or a swipe | yes |
| `draw` | Draws a frame: shapes straight into the frame buffer, then the text | no |
| `layout` | Positions: the layout at rest for a selection, any frame between two, and the row at a point | yes |
| `screen` | The screen's size, centre and edge, and what lies inside it: round on the Round 2, a rectangle on the Time 2 | yes |
| `metrics` | The sizes that differ between the three text sizes: fonts, rows and what moves with them | yes |
| `month` | One habit's month: how far back it goes and what shows of it | yes |
| `month_layout` | Positions in the month view, and any frame of its opening | yes |
| `overview` | The one shape the list reads (see below) | yes |
| `progress` | The buzz for a level, whether the day is finished, and the app menu's texts | yes |
| `store` | Habits and their last year of check-ins, in memory and as stored bytes | yes |
| `archive` | The days older than that: which ones leave a habit's year, and their stored bytes | yes |
| `persist_store` | Reads and writes the store's and the archive's records in the watch's storage | no |
| `streaks` | The streak rule, pinned by the shared streak cases | yes |
| `days` | Day numbers and the habit date (04:00 rollover) | yes |
| `settings` | Applies a settings message to the store | yes |
| `settings_message` | Reads a settings message | no |
| `backup` | The answer to the phone's question for a backup (see [Backup](#backup)) | yes |
| `backup_message` | Reads that question and sends the answer | no |
| `storage_error` | The fixed screen when the storage can't be read | no |
| `stopwatch` | Milliseconds since a press, for the tween | yes |
| `moment` | A stopwatch on the watch's own clock | no |
| `hzlog` | The frame timer; empty in a normal build (see Measuring frames) | no |

The standalone app computes streaks on the watch, where the days are
([0013](../../docs/decisions/0013-streaks-on-the-watch-itself.md)). The cases that define the rule
are the backend's; `test/fixtures/streak_cases.json` is a copy, and `test/streak-cases.test.js`
fails when the two differ.

**The overview is the seam for the backend.** The list reads only an `Overview`, shaped like
`GET /overview`. The standalone app builds it from the store; a version with a backend can fill it
from the response instead. The month view reads the store itself. The watch's overview also says which
days are before the habit's first one. `GET /overview` doesn't: it sends 0 for them and no first day, so
a version with a backend needs that from elsewhere. The day letters and today's place in the strip are in it
too, from the watch's own date and settings.

### Storage

The records, in `persist_*` keys, little-endian; 674 B for six habits (the `HZ1 store` log
line, which doesn't count the archive):

| Key | Record | Bytes | Holds |
|---|---|---|---|
| 3 | meta | 10 | version (3), header (0 dots, 1 none; until 2026-12-29 1 was the date), side (0 or 1), id (4 B), week start (0 Monday, 5 Saturday, 6 Sunday), list's days (0 last 7, 1 this week), text size (0 auto, 1 smaller, 2 regular, 3 larger) |
| 40 + i, or 50 + i | habit i | 103 + name | version (3), colour, max level, anchor day (2 B), start day (2 B), `carry` (2 B), `longest_before` (2 B), days (92 B), name (UTF-8, 1–48 B) |
| 20000 + 1000 × i + b, or 500 more | block b of habit i's archive | 93 | version (1, the archive's own), days (92 B) |

**Every habit has two places,** or sides, and meta says which side is in use: side 0 is 40 + i with its
archive from 20000, side 1 is 50 + i with its archive from 20500. An import fills the other one (see
[An import](#an-import), below). b is at most 178, so the two never meet.

Keys 40–59 are for the ten slots, and 20000–29678 for their archives. Keys 1, 2, 10–17, 20–27, 30–39
and 1000–9200 are never used again: earlier builds kept their records there, which the app doesn't
read, count as data or delete. Key 60 is never used for anything else either: a demo build keeps its
number there (see [Demo data](#demo-data)), and a normal build never reads, writes or deletes it. The
days are 368 levels of 2 bits; day d is in place d % 368, and in
block d / 368 of the archive. A level is 0 (empty), 1 (half) or 2 (full). A full day is a 2 also when
the max level is 1, so a change of the max level never touches a day; a half day from before such a
change shows as done, and is half again when the max level is 2 again.

**A build that changes the format of a habit or an archive block** writes the new records under new
keys and leaves the old ones in place, so that an older build still finds its data. A later release
removes them.

**A habit is one record**, and a level, a name or a removed habit without old days is one write, so a
crash can't leave half a change. The keys themselves say which slots hold a habit.

**Each habit has its own window:** the 365 days up to its anchor, the last day a level was set (or
the day it was added). Days after the anchor read 0.

- Nothing is written when the day changes. Setting a level for a later day moves that habit's window
  there, in the same write as the level.
- A day that leaves the window is folded into `carry` (the run that ends just before the window)
  and `longest_before` (the longest run up to there), so streaks over a year stay exact.
- Opening the app while the clock is wrong changes nothing. Known and accepted: a level set while
  the clock is far ahead moves that habit's window there. While today is before the window, Select
  changes nothing and says "Wrong date? Not saved". The days that left the window are in the archive:
  the month view shows them, but the list, which reads only the window, shows them empty, from the
  habit's first day on. The same notice comes for a habit added while the clock was over a year ahead,
  once the clock is right.

**Days older than a habit's year go to its archive**, a record per 368 days, and stay there until the
habit is removed. For a year of days from every one of ten habits that is about 1 KB, of the 1 MiB
the firmware's source allows an app.

- The save that moves a window first adds the days that leave it to their blocks, then writes the
  habit. Cut off in between, the habit still has those days, and the next save writes them again as
  they are then, 0 included. So a cut-off loses no day, and none counts twice.
- That is one more write for the first level of a day, three writes in all after a long pause. Other
  saves are one write and read nothing. A block in which nothing was done has no record.
- A window moves only from a record that is stored: while a habit's last change isn't saved, a level
  for a later day first tries that again, and otherwise changes nothing and says "Not saved".
- **A block that can't be read, twice in a row, lets days go:** one with another version or size, or
  whose read fails while a lookup finds it. The days that leave the window and belong in it are
  lost, and the habit is saved, with its streaks right and its other blocks written. The block
  itself is never written over. A new level is worth more than one of a year ago: otherwise that
  habit could never be saved for a later day again. Known: when such a block can be read again later,
  the month view shows the days that were let go as not done, while the streaks still count them.
- When a write to the archive fails, or it isn't known whether a block is there, no day is let go:
  the save is refused ("Not saved") and tried again later. That goes for a block that isn't found
  (see "Not found" below) and for a read that fails while a lookup finds no block either. Such a read
  says nothing about the block: the firmware gives an error, too, when it can't open the app's
  storage at all.
- Within the window the habit's record counts, never the archive; before the habit's first day nothing
  does.
  So a block that was left behind, by an older build that didn't know the archive or by a removal
  that didn't find it, doesn't show, unless it has days after the new habit's first day (set while the
  clock was ahead) that this habit skipped.
- Archived levels can't change. The streaks don't need them (`carry` and `longest_before`).
- Removing a habit deletes its blocks first and then its record, which is what tells the blocks: cut
  off halfway, the habit is there without its oldest days until the phone sends the removal again.
  For a habit that can't be read, all 179 possible blocks are deleted.
- Nothing is kept in memory: the month view reads a block or two for each month with days before the
  window. Known: while a window's move isn't saved ("Not saved"), the days that just left it show as
  not done there.

**A habit's first day** is the start day in its record, or the earliest done day in its window when that
is before the start. The list and the month view need it to tell "not done" from "didn't have this habit
yet". It is worked out each time, so clearing an earlier day needs nothing undone.

- The start day is the day the habit was added, which can't be worked out later. Changing the habit on
  the settings page keeps it. Removed and added again, it starts on the new day, if the page was saved in
  between: emptied and filled in one save, the watch sees only a new name.
- The start moves only when a done day before it leaves the window: it moves to that day, in the write
  that moves the window. The day can't be changed from then on, and the first day stays the same.
- The days that leave go to the archive from the first day on, and a removal deletes the blocks from
  there, so both include days that were filled in.
- Known: when that write fails after the archive's, and the day is then cleared, the archive keeps a
  level for a day before the first one, and removing the habit may leave its block. It doesn't show,
  with the same exception as any block that was left behind (see the archive, above).
- Known: earlier builds moved the start at once, to any earlier day that was set. Such a start stays
  there, also once that day is cleared. A habit added while the clock is behind also keeps a start that
  is too early.

**What can't be read is never overwritten.** A habit's record with another version, an impossible size or a
failed read is left out, and at the start a notice says "1 habit can't be read". The record stays until the
habit is removed on the settings page, which has a row for it. A meta that can't be read gives the dots, Monday, the last 7 days and Auto;
only choosing another header, week start, list or text size, or an import, writes it again. An unknown value of
one of these four gives that same default, and the others stay. An unknown colour is
drawn grey, a max level outside 1–2 is clamped, and a start day after the anchor reads as the anchor.

**Which side counts without meta,** or with one that can't be read twice in a row: the one that has habits.
When both have some, nothing tells which is right, and the storage counts as unreadable. Nothing is deleted
in either case. Two bytes of meta, of a build from before there were sides, read as side 0 with id 0, and
seven, of one from before there was a week start, give Monday, the last 7 days and Auto. Eight, of one from before
the choice for the list, give the last 7 days and Auto, and nine, of one from before the text size, give Auto.
Bytes after the tenth are left for a later build. Known: a
build that writes seven to nine reads ten too, but once it writes meta, what it doesn't know is back at its
default.

**"Not found" isn't proof that nothing is there:** a lookup that fails looks the same.

- Until a first write to a slot where the start found no record goes well, the app looks again. If one turns
  up, it stays, the save counts as failed, and the next start finds the habit.
- An archive block counts as not there only when two looks don't find it and a look in between does
  find the habit's own record. When a block isn't found in any other way, the save fails and is tried
  again, and the month view says "Days can't be read". A habit without a record, new or just removed, has no days that left its
  window, so no block is looked up for it. Known: when only the block's own two looks fail and the
  one for the habit doesn't, a new block replaces up to 367 archived days.
- When meta isn't found, the app also reads it. Unless that says "does not exist" too, the storage
  can't be read, and a fixed screen takes the place of the list.

**When the storage can't be read,** the app shows only a message, also when some habits could be read:
"Storage can't be read" and three things to try, with reinstalling the app last, as that deletes the
data. The [saved backups](#saved-backups) go with it, so that step says to copy one from the settings first.
It stays until Back closes the app; the other buttons and 04:00 do nothing. That run saves
nothing and takes no settings: AppMessage stays closed, so the phone keeps a save (see
[The phone's retry](#the-phones-retry)). The next start tries again.

**The first start** is one without meta. When no slot has a record it has no habits, and writes only meta;
otherwise the slots keep what they have. When meta can't be written, the next save of anything writes it, with
what was chosen meanwhile. When a start sees no habit, whatever meta says, it looks for every record again: when
there is one after all, the storage can't be read, and the start says so. A removed habit's record goes last, so
a removal that was cut off leaves the habit or an empty list, never that message. Known: a habit that both looks
miss looks like an empty list. When meta got lost later, the habits stay, the header is the dots, weeks start on
Monday, the list has the last 7 days and the text size is Auto again.

**A failed write** shows "Not saved". The change stays in memory, and the next save of anything tries it
again. Select tells it only for its own habit, so the others keep their buzz and the celebration. A
start and a settings message tell it while anything isn't saved, also when the same settings come again.
The header, the week start, the list's days and the text size don't wait for a habit.
Known: a removal or one of these four that isn't saved has no habit to press, so only the 3 s notice after a
settings message tells it, though every save tries it again. When Stretch is removed on the phone and
its delete keeps failing, later presses feel normal and Stretch is back at the next start. The settings page
then shows it again too, and until then never gives its place to a new habit.

#### An import

A [restored backup](#putting-a-backup-back) replaces all of this, and one write decides it:

1. **Begin** empties the side that isn't in use: per habit its blocks and then its record, as a removal does.
   When meta can't be read it is written first: without it, an import cut off halfway would leave habits on
   both sides. So it is after an import whose last write failed: that can have arrived all the same, and meta
   then names the side that is emptied here. Any failure means no import.
2. **The parts** go to that side, a habit before its blocks, so a record always tells which blocks there are.
3. **The end** writes meta, with that side, the backup's header, week start, list's days and text size, and the import's
   id. Then the app loads again.

Until that write a start finds the habits from before, whatever was cut off or failed, and after it nothing
more has to go well. When the write itself fails, it can have arrived all the same. So meta is written again
at once for the side in use, and when that fails too, by the next save or the next import. Known: if the app
closes before one of these went well, the next start can still find the import, though the watch and the
phone said that it wasn't restored.

- What is on the other side is deleted at every start whose meta was read well: an import that was cut off,
  or the habits it replaced. When that fails, the next start tries again.
- **The id** tells one set of stored habits from another: the import's, or the time of the first start. When
  that start couldn't save it, the next one that finds a habit takes 0. The phone sees by it that an import
  arrived.
- Known: when meta gets lost while both sides hold habits, which takes a failed clearing too, the storage
  can't be read any more, and there is no app to restore a backup with. Reinstalling is what is left.
- Known: a build from before there were sides reads only side 0. After an import to side 1 it shows an empty
  list and the dots, whatever the header was. Back on this build the restored habits are there again, but not
  what was added in between. It is the other way round once that build wrote meta: that has no side, so side 0
  counts, and the first start of this build deletes the restored habits. Every Save sends the header, so with
  none as header any Save there does it, and it also fills side 0 with the page's habits, without their days.
