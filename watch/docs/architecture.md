# Watch architecture

The Pebble Round 2 app, in C. Why C: [0012](decisions/0012-c-for-the-watch.md).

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

One section per habit, headed by its name, with:

- Name: at most 24 characters.
- Colour: one of the eight hue names of [0008](../../docs/decisions/0008-colors-are-hue-names.md).
- Steps: "Done or not" (max level 1) or "Half, then full" (max level 2).

Below them, **Header** chooses what stands above the list on the watch: "Dots, one per habit"
(the default) or "Date" (see [Header and scrolling](#header-and-scrolling)).

Its defaults are the six sample habits (Read, Meditate, Stretch, Journal, No social media,
Water). After a save the page shows the names as sent to the watch.

Underneath are ten fixed slots, in the watch's order; the page hides the empty ones
(`src/pkjs/habits-page.js`, which runs inside the page):

- **Add habit** shows an empty slot, below the last habit if there is one there. With ten
  habits it gives way to a line saying so.
- **Remove habit** asks for a second tap, then hides the section. The habit and its history
  go only on Save; closing the page keeps them.
- **A new habit never inherits a removed one's history.** The watch keeps a slot's history
  when its name changes, so Add only takes slots that were empty when the page opened and are
  empty on the watch too. The phone tracks the second in its localStorage
  (`habitz-used-slots`): a slot counts as used from the first send that names it, and as empty
  once the watch acknowledges a save without it. When only
  removed slots are left, the page says to save first. Five cases the phone can't see:
  - The watch's storage is gone and it starts over: a slot the phone knows as empty holds a
    sample habit again. Save doesn't remove it; adding a habit in its place and removing that
    does.
  - The phone's localStorage is lost (the Pebble app reinstalled): the page starts from the
    sample habits and the dots, so slots 7 to 10 count as empty. Save renames habits 1 to 6 to
    the sample names, with their days kept, and sets the header to dots; it leaves 7 to 10
    alone. A habit added there inherits the history of one the watch still holds.
  - An older version's page, with eight slots, was saved, or resent a waiting save, in between: the
    ninth and tenth habit stay on the watch, but this page no longer shows them, and a habit added
    there inherits their history.
  - A habit was removed on the page while the watch ran the spike's build, which has its own records:
    it is still there in this build, unseen by the page, and a habit added in its slot inherits its
    days. So don't edit habits on the page after going back to that build.
  - The upgrade from the spike's build is still waiting for a habit it couldn't read (see
    [Storage](#storage)): a habit removed meanwhile comes back at the next start, unseen by the page.
    As in the first case, only adding a habit in its place and removing that takes it away.
- **An emptied name removes nothing:** the habit keeps its old name, and a new habit without a
  name is not added.

Save sends the slots in one AppMessage, without the empty ones the phone counts as unused: an
empty name deletes the watch's habit, and the page didn't show one there. A name is cut on the phone to 24 characters and 48
UTF-8 bytes, at a character boundary, so the page and the watch show the same name.

Clay pastes its stored values into the page's script with `String.replace`, where `$'` or
`</script>` in a name would break the page. So while Clay makes the page, such a name is stored
escaped (`escapeName` in `settings.js`), and `habits-page.js` undoes that when the page opens.

### Message keys

| Key | Number | Type | Value |
|---|---|---|---|
| `Name[0..7]` | 10000–10007 | string | the slot's name, trimmed, ≤ 24 characters; "" = empty slot |
| `Color[0..7]` | 10008–10015 | string | hue name (`red` … `pink`) |
| `MaxLevel[0..7]` | 10016–10023 | int | 1 or 2 |
| `Format` | 10024 | int | 1; a message without it is ignored |
| `NameMore[0..1]` | 10027–10028 | string | as `Name`, for slots 8 and 9 (the ninth and tenth habit) |
| `ColorMore[0..1]` | 10029–10030 | string | as `Color`, for slots 8 and 9 |
| `MaxLevelMore[0..1]` | 10031–10032 | int | as `MaxLevel`, for slots 8 and 9 |
| `Header` | 10033 | int | 0 dots, 1 date |

The page's own ids are `Name[0..9]`, `Color[0..9]` and `MaxLevel[0..9]`.

The numbers are append-only: one never moves and is never used again. 10025 and 10026 were test
hooks of the spike's build and stay retired; the watch ignores them.

The largest message is 833 B, within the watch's 1024-byte inbox: a 1-byte count, then per
key a 7-byte header and its value. Ten names of 48 bytes plus the terminating zero
(10 × 56 = 560), ten colours of up to 6 letters plus zero (10 × 14 = 140), ten int32 steps
(10 × 11 = 110), `Format` (11) and `Header` (11).

### On the watch

- A message without `Format` = 1 is ignored.
- A habit is its slot:
  - A changed name, colour or steps keeps that slot's history.
  - Name "" clears the slot and its history.
  - A name in an empty slot starts an empty history.
  - A slot whose record can't be read (see [Storage](#storage)) takes no settings. Only name ""
    does something: it deletes the record and frees the slot.
  - A slot without `Name[i]` is unchanged: its `Color[i]` and `MaxLevel[i]` are ignored.
    (The phone sends a slot whole or not at all.) So a message from the older page with eight
    slots leaves the ninth and tenth habit alone.
- `Header` 0 or 1 is stored; without it, or with another value, the header stays as it is.
- Names are trimmed and cut to 48 bytes at a UTF-8 boundary.
- An unknown colour is stored as index 255 and drawn grey.
- `MaxLevel` is clamped to 1..2; a digit string is accepted.

### The phone's retry

The phone keeps the message in its localStorage (`habitz-pending`) from the save until the
watch acknowledges it, and tries to send it up to 3 times, 1 s apart. A message still there
is resent on the next `ready` (the next time the app starts with the phone connected), also
when the app stopped during the tries. A newer save replaces it.

## Measuring frames

A developer tool, compiled in only on request: `HABITZ_TIMING=1 pebble build` logs the time of
every frame. `tools/hz-summary.mjs` reads these lines from a log; `tools/emu-s1` makes such a
build, plays a fixed press sequence on the emulator and leaves a normal build behind.

### Log lines

Each line starts `HZ1 ` and stays under 120 characters. Frame lines are buffered (at least
256 frames and 32 tweens) and printed once no tween has run for 300 ms, so logging never falls
inside a measured frame. Times are in ms (`time_ms`).

```
HZ1 start arm=c heap=<free B> total=<B> xs=na
HZ1 day today=<YYYY-MM-DD> local=<YYYY-MM-DDTHH:MM>
HZ1 f n=<tween> i=<frame> t=<ms since press> gap=<ms> draw=<ms>
HZ1 tw n=<tween> kind=<down|up|select> src=btn cut=<0|1> frames=<k> dur=<ms> gap=<med>/<max> draw=<med>/<max> drop=<k> lat=<ms>
HZ1 heap low=<free B> n=<tween>
HZ1 lost frames=<k>
HZ1 store bytes=<used>
```

A normal build logs only these:

```
HZ1 settings applied added=<k> removed=<k> changed=<k> | HZ1 settings ignored format=<v|none>
HZ1 error store key=<k> code=<n>
HZ1 error glance code=<n>
```

- `n` counts tweens from 1 after each `start`; a Select is a tween of kind `select` with 1 frame.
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
1500 ms apart; it needs at least six habits:

| Group | Presses | Period |
|---|---|---|
| G1 | Down × 5 | 600 ms |
| G2 | Select × 6 | 600 ms |
| G3 | Up × 5 | 600 ms |
| G4 | Down × 5 | 150 ms |
| G5 | Up × 5 | 150 ms |

That gives 26 `tw` lines, 8 of them `cut=1` (4 in G4, 4 in G5). Six Selects bring today's
level back to where it started, for max level 1 or 2.

- Emulator: `just watch emu-s1 <outdir>` plays it with `pebble emu-button` and summarises
  `<outdir>/logs/emulator-s1.log`.
- Real watch (`pebble emu-button` is emulator-only): install a timing build, press by hand with
  `pebble logs --phone <ip>` running into a file, then `node tools/hz-summary.mjs <file>`.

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
- **Font for the names:** Gothic 18 Bold, a system font: the most readable on the real screen.
- **Week start:** not needed for the rolling week. If a calendar week comes, it is a watch setting
  (see Week strip).

## Screen design

As settled on the real watch. Sizes are in screen pixels on the 260×260 round screen.

### Fonts

| Text | Font |
|---|---|
| Names and streak | Gothic 18 Bold |
| Date and day letters | Gothic 14 Bold, not dimmed |
| Title | Silkscreen 32 |
| Messages (an empty list's hint, "Not saved", "1 habit can't be read") | Gothic 18 Bold |

### List

- One row per habit, stacked with 4 px between them. A row's left and right edges follow a
  circle 6 px inside the screen's edge, so rows narrow towards the top and bottom.
- A collapsed row (28 px) has a 2 px outline in the habit's colour, its name on the left, and on
  the right three dots for the last three days: 10 px, with today 14 px. A name that doesn't fit
  ends in "…"; the dots always stay.
- The selected row (66 px) is filled with the habit's colour, its text black. Line one: the
  name and, on the right, the streak ("5 days") on the same baseline, hidden when the streak is
  zero. Line two: the week strip. The name line uses the full width at its height; the week strip
  has a fixed width (below).
- Colours: one shade per hue name from the palette's 64 colours (see
  [0008](../../docs/decisions/0008-colors-are-hue-names.md)).

### Week strip

- The last 7 days, today on the right: a marker per day with its letter below. A bar of
  18 × 3 px under today's letter marks today.
- 176 px wide, centred, whatever the row's position, so the days keep the same spacing.
- Markers are the same circles as the dots, 10 px and today 14 px: an empty ring, half (left half
  filled) or full, following the habit's levels
  ([0006](../../docs/decisions/0006-check-ins-are-set-levels.md)).
- The week start only matters for a calendar-week view, which is not in the first version.
  If it comes back, the first day is a watch setting (Monday by default), not a backend one.

### Header and scrolling

- The header is one dot per habit, in its colour and with today's level, so a full row of
  dots means a finished day. The dots stay in place while the list scrolls below them.
- Up to seven habits have 12 px dots, 8 px apart. Eight are 4 px apart. Nine and ten are 10 px,
  4 px apart and 3 px lower: ten are 136 px wide, and the circle leaves 138 px there.
- A 2 px line, as wide as a dot and 3 px below it, marks the selected habit's dot in that habit's
  colour.
- With three habits or fewer the large title "Habitz" stands above the dots, and nothing scrolls.
  With four or more there are only the dots.
- With "Date" chosen on the settings page, the date ("FRI 18 DEC") stands there alone, without
  title, dots or line, and scrolls away with the list.
- Without habits, the title and the date show above "Add habits in Settings", whatever the choice.
- The selected row stays between 46 and 214 px from the top, where the screen is wide
  enough for its week strip. When the next selection would leave that band, the list
  scrolls just far enough to keep it inside and to show the row after it whole.
- No row shows above 46 px: rows that scroll off slide behind that line, clear of the dots, or
  behind the round edge at the bottom. A small triangle at the top or bottom edge, in the colour of
  the nearest hidden habit, points to them.

### Motion

- Moving the selection is one tween of 250 ms (ease in and out) from the old layout to the new: the
  old row shrinks to collapsed, the new one grows, the list scrolls and the line slides to the next
  dot at the same time. Colours and fills switch halfway.
  Rows are matched by habit and days by date, so the three dots slide into the week strip.
  No fades: with 64 colours they would step.
- The streak shows only once today's marker, which moves down from the name's line, is clear of it.
  Until then the name keeps the width it has beside the streak.
- A press during a tween jumps to its end and starts the next.

### Buttons

- The app opens on the first habit.
- Up and Down move the selection on the press. Held, they go on after 400 ms (the firmware's delay),
  a row every 150 ms, and stop at the ends of the list.
- Select steps today's level on the press, once however long it is held.
- Select also buzzes, so the level can be felt: 60 ms for half, 180 ms for full. Clearing a habit, a
  level that isn't saved and Quiet Time give no buzz. The firmware ignores a buzz during another
  one, so each press stops the app's own running one first: after quick presses the last buzz felt
  is the current level's. The app can't stop a notification's or an alarm's buzz: during one,
  Select's is lost. Closing the app cuts its buzz off, so Back within 180 ms of full can feel like
  half.

### App menu

Under the app's name the watch's app menu shows how many habits are full today, "3 of 6", and "0 of
6" from the next 04:00, also when the app isn't opened for days. Half doesn't count, nor does a habit
that can't be read. Without habits, or when storage doesn't hold what the app showed (a change that
isn't saved, storage that can't be read), there is no text.

The app sets the text (its app glance) once, on closing: the firmware drops, without telling, a
second update in the same second. It hands over both texts, the count with an expiry at 04:00.

Known limits:

- After a time zone change, the count goes back to 0 at 04:00 of the old zone, until the app is opened
  and closed.
- After the clock is set back, the text stays as it was until the clock passes the last update.
- After a crash or a forced stop, the old text stays until the next normal close.
- When the firmware removes the app from its cache, the text goes with it, until the next close.

## Layout

"Pure" modules don't use the Pebble SDK, so their tests run on the computer.

| Module in `src/c/` | What | Pure |
|---|---|---|
| `main.c` | The window and its buttons; wires the other modules together | no |
| `draw` | Draws a frame: shapes straight into the frame buffer, then the text | no |
| `layout` | Positions: the layout at rest for a selection, and any frame between two | yes |
| `overview` | The one shape the screen reads (see below) | yes |
| `progress` | The buzz for a level and the app menu's texts | yes |
| `store` | Habits and a year of check-ins, in memory and as stored bytes | yes |
| `persist_store` | Reads and writes the store's records in the watch's storage | no |
| `persist_v1` | Reads the records of the spike's build at the first start over them; goes before the store release | no |
| `streaks` | The streak rule, pinned by the shared streak cases | yes |
| `days` | Day numbers and the habit date (04:00 rollover) | yes |
| `settings` | Applies a settings message to the store | yes |
| `stopwatch` | Milliseconds since a press, for the tween | yes |
| `hzlog` | The frame timer; empty in a normal build (see Measuring frames) | no |

The standalone app computes streaks on the watch, where the days are
([0013](../../docs/decisions/0013-streaks-on-the-watch-itself.md)). The cases that define the rule
are the backend's; `test/fixtures/streak_cases.json` is a copy, and `test/streak-cases.test.js`
fails when the two differ.

**The overview is the seam for the backend.** The screen reads only an `Overview`, shaped like
`GET /overview`. The standalone app builds it from the store; a version with a backend can fill it
from the response instead.

### Storage

The records, in `persist_*` keys, little-endian; 654 B for the six sample habits:

| Key | Record | Bytes | Holds |
|---|---|---|---|
| 2 | meta | 2 | version (2), header (0 dots, 1 date) |
| 30 + i | habit i | 101 + name | version (2), colour, max level, anchor day (2 B), `carry` (2 B), `longest_before` (2 B), days (92 B), name (UTF-8, 1–48 B) |

Keys 30–39 are for the ten slots. The days are 368 levels of 2 bits; day d is in place d % 368.

**A habit is one record and one write**, and no record depends on another, so a crash can't leave
half a change. The keys themselves say which slots hold a habit.

**Each habit has its own window:** the 365 days up to its anchor, the last day a level was set (or
the day it was added). Days after the anchor read 0.

- Nothing is written when the day changes. Setting a level for a later day moves that habit's window
  there, in the same write as the level.
- A day that leaves the window is folded into `carry` (the run that ends just before the window)
  and `longest_before` (the longest run up to there), so streaks over a year stay exact.
- Opening the app while the clock is wrong changes nothing. Known and accepted: a level set while
  the clock is far ahead moves that habit's window there. Days that fall out of it are gone (the
  longest streak stays), and Select does nothing for that habit while today is before the window. The
  same goes for a habit added while the clock is over a year ahead: Select ignores it once the clock
  is right.

**What can't be read is never overwritten.** A habit's record with another version, an impossible
size or a failed read is left out, and at the start a notice says "1 habit can't be read". The record
stays until the habit is removed on the settings page. A meta that can't be read gives the dots; only
choosing a header writes it again. An unknown colour is drawn grey, and a max level outside 1–2 is
clamped.

**"Not found" isn't proof that nothing is there:** a lookup that fails looks the same.

- Until a first write to a slot where the start found no record goes well, the app looks again. If one turns
  up, it stays, the save counts as failed, and the next start finds the habit.
- When the start doesn't find meta, it reads it too, and the meta of the spike's build. Any error but
  "does not exist" gives the notice "Storage can't be read". That run saves nothing and shows no
  sample habits; the next start tries again. A meta that is found but can't be read gives the dots,
  as above.

**The first start** is one without meta. It writes the habits first and meta last, so an
upgrade that was cut off runs again and finds the same habits:

1. A slot with a record keeps it.
2. The other slots come from the records of the spike's build (keys 1, 10–17 and 20–27), which are
   only read: that build still finds its own data. For a habit damaged there, a one-byte record is
   written at its new key. That can't be read either, so the habit is left out with the notice, until
   it is removed. When the read itself failed, meta is not written, so every start
   tries again until it goes well or the habit is removed.
3. The sample habits come only when neither build stored anything. A first launch cut off
   halfway leaves only some of them.

While meta is missing (its write or such a read failed, or it got lost later), this runs at every
start. No habit is lost, but one of the spike's that was removed on the page comes back at the next
start, and a habit then added in that slot gets its days.

**A failed write** shows "Not saved". The change stays in memory, and the next save of anything
tries it again.
