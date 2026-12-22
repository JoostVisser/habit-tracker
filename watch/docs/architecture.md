# Watch architecture

The Pebble Round 2 app, in Alloy. Why Alloy: [0002](decisions/0002-alloy-on-pebble.md).

## Network path

The watch has no internet of its own. Its requests go through the Pebble app on the phone,
so the phone needs Tailscale on to reach the backend.

## Settings

The habits are set on the phone, on a settings page (Clay, `@rebble/clay`) opened from the
Pebble app. The page and its message are phone-side JavaScript in `src/pkjs/`; the watch
stores and applies them.

This page is for the standalone app, and for the spike. Once the app has a backend, a setting
chooses where the habits come from: local or remote, never both. With the backend chosen, its
habits are the ones shown, and the page's are not used.

### The page

One section per habit, headed by its name, with:

- Name: at most 24 characters.
- Colour: one of the eight hue names of [0008](../../docs/decisions/0008-colors-are-hue-names.md).
- Steps: "Done or not" (max level 1) or "Half, then full" (max level 2).

Its defaults are the six sample habits (Read, Meditate, Stretch, Journal, No social media,
Water). After a save the page shows the names as sent to the watch.

Underneath are eight fixed slots, in the watch's order; the page hides the empty ones
(`src/pkjs/habits-page.js`, which runs inside the page):

- **Add habit** shows an empty slot, below the last habit if there is one there. With eight
  habits it gives way to a line saying so.
- **Remove habit** asks for a second tap, then hides the section. The habit and its history
  go only on Save; closing the page keeps them.
- **A new habit never inherits a removed one's history.** The watch keeps a slot's history
  when its name changes, so Add only takes slots that were empty when the page opened and are
  empty on the watch too. The phone tracks the second in its localStorage
  (`habitz-used-slots`): a slot counts as used from the first send that names it, and as empty
  once the watch acknowledges a save without it. When only
  removed slots are left, the page says to save first. Two cases the phone can't see, until
  the next acknowledged save:
  - The watch is reset and reseeds itself: a slot the phone knows as empty holds a sample
    habit again.
  - The phone's localStorage is lost (the Pebble app reinstalled): the page starts from the
    sample habits, so slots 7 and 8 count as empty. A habit added there inherits the history
    of one the watch still holds.
- **An emptied name removes nothing:** the habit keeps its old name, and a new habit without a
  name is not added.

Save sends every slot in one AppMessage. A name is cut on the phone to 24 characters and 48
UTF-8 bytes, at a character boundary, so the page and the watch show the same name.

### Message keys

| Key | Number | Type | Value |
|---|---|---|---|
| `Name[0..7]` | 10000–10007 | string | the slot's name, trimmed, ≤ 24 characters; "" = empty slot |
| `Color[0..7]` | 10008–10015 | string | hue name (`red` … `pink`) |
| `MaxLevel[0..7]` | 10016–10023 | int | 1 or 2 |
| `Format` | 10024 | int | 1; a message without it is ignored |
| `Reset` | 10025 | int | test hook: 1 = wipe storage and reseed |
| `Probe` | 10026 | int | test hook: 1 = measure storage, 2 = measure and keep it full |

The page never sends `Reset` or `Probe`; tests send them with `pebble send-app-message`, each
with `Format` = 1 (`--int 10024=1 10025=1`).

The largest message is 660 B, within the watch's 1024-byte inbox: a 1-byte count, then per
key a 7-byte header and its value. Eight names of 48 bytes plus the terminating zero
(8 × 56 = 448), eight colours of up to 6 letters plus zero (8 × 14 = 112), eight int32 steps
(8 × 11 = 88) and `Format` (11).

### On the watch

- A message without `Format` = 1 is ignored.
- A habit is its slot:
  - A changed name, colour or steps keeps that slot's history.
  - Name "" clears the slot and its history.
  - A name in an empty slot starts an empty history.
  - A slot without `Name[i]` is unchanged: its `Color[i]` and `MaxLevel[i]` are ignored.
    (The phone sends a slot whole or not at all.)
- Names are trimmed and cut to 48 bytes at a UTF-8 boundary.
- An unknown colour is stored as index 255 and drawn grey.
- `MaxLevel` is clamped to 1..2; a digit string is accepted.
- Test hooks:
  - `Reset` = 1: wipe storage and reseed the sample habits. It also removes the probe blocks.
  - `Probe` = 1: write 256-byte blocks to spare keys until a write fails, log
    `HZ1 store probe`, then delete them.
  - `Probe` = 2: the same, but keep the blocks, so the next write fails.

### The phone's retry

The phone keeps the message in its localStorage (`habitz-pending`) from the save until the
watch acknowledges it, and tries to send it up to 3 times, 1 s apart. A message still there
is resent on the next `ready` (the next time the app starts with the phone connected), also
when the app stopped during the tries. A newer save replaces it.

## Spike measurement

The C app logs the time of every frame. `tools/hz-summary.mjs` reads these lines from a log;
`tools/emu-s1` plays a fixed press sequence on the emulator.

### Log lines

Each line starts `HZ1 ` and stays under 120 characters. Frame lines are buffered (at least
256 frames and 32 tweens) and printed once no tween has run for 300 ms, so logging never falls
inside a measured frame. Times are in ms (`time_ms`).

```
HZ1 start arm=c heap=<free B> total=<B> xs=na
HZ1 day today=<YYYY-MM-DD> local=<YYYY-MM-DDTHH:MM>
HZ1 f n=<tween> i=<frame> t=<ms since press> gap=<ms> draw=<ms>
HZ1 tw n=<tween> kind=<down|up|select> src=<btn|demo> cut=<0|1> frames=<k> dur=<ms> gap=<med>/<max> draw=<med>/<max> drop=<k> lat=<ms>
HZ1 heap low=<free B> n=<tween>
HZ1 lost frames=<k>
HZ1 demo start | HZ1 demo end tweens=<k> | HZ1 demo cancel
HZ1 settings applied added=<k> removed=<k> changed=<k> | HZ1 settings ignored format=<v|none>
HZ1 store bytes=<used> | HZ1 store probe bytes=<k> keys=<k> max=<persist_get_max_size> err=<code>
HZ1 error store key=<k> code=<n>
```

- `n` counts tweens from 1 after each `start`; a Select is a tween of kind `select` with 1 frame.
- `cut=1`: a press came during the tween, which ended at once without drawing the rest.
- `gap`: for frame i ≥ 1, start(i) − start(i−1). For i = 0 it is start(0) − press time, the
  tween's `lat`.
- `draw`: the layer's update proc from entry to exit.
- `med` = sorted[floor((k − 1) / 2)].
- `drop` = Σ max(0, floor((gap + 16) / 33) − 1) over frames i ≥ 1 (a frame is due every 33 ms).
- Heap: `heap_bytes_free()`, sampled after every frame; total = free + `heap_bytes_used()`.
- `arm` and `xs` are left from the comparison with an Alloy version, and always the same.

### Warnings

`hz-summary` prints a `WARN` line for each, as a problem to explain, not a failure:

- the median frame gap over 40 ms (below 25 fps);
- the worst frame gap over 70 ms;
- the lowest free heap under 25 % of the total. (The firmware's exit line "Heap Usage for
  App … Total Size" gives the total: 122,496 B for the scaffold on the Round 2.)

### Sequence S1

From the opening screen (first habit selected, large header, list at the top), five groups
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
- Real watch (`pebble emu-button` is emulator-only): holding Select 2 s or more starts a demo
  that jumps to the opening screen, waits 1500 ms and plays S1 through the same handlers
  (`src=demo`); any real press cancels it. Run `pebble logs --phone <ip>` into a file, then
  `node tools/hz-summary.mjs <file>`.

## Spike: open questions

To answer before the real build:

- Can Alloy make HTTP requests on the Round 2, and how?
- What happens when the phone is out of range? Show cached data, queue changes, or refuse?
  If it queues changes, check-ins need a `changed_at` (see
  [0006](../../docs/decisions/0006-check-ins-are-set-levels.md)).
- Does the watch's local time follow the phone's timezone when I travel? The habit date is
  worked out from it ([0005](../../docs/decisions/0005-day-boundary-on-the-client.md)).
- Can the screen design below be drawn and animated smoothly: rows that follow the circle,
  and one tween between two layouts at a steady frame rate?
- Which font for the habit names reads best on the real screen? Try a few as resources.
- Where does the week-start setting live (see Week below), and how does it reach the app?

## Screen design

The target for the first version; nothing of it is built yet. Sizes are in screen pixels on
the 260×260 round screen.

### List

- One row per habit, stacked with 4 px between them. A row's left and right edges follow a
  circle 6 px inside the screen's edge, so rows narrow towards the top and bottom.
- A collapsed row (28 px) has a 2 px outline in the habit's colour, its name (17 px) on the
  left, and on the right three dots for the last three days: 8 px, with today 12 px. A name
  that doesn't fit ends in "…"; the dots always stay.
- The selected row (66 px) is filled with the habit's colour, its text black. Line one: the
  name (18 px bold) and, on the right, the streak ("5 days", pixel font 10 px), hidden when
  the streak is zero. Line two: the week strip. The name line uses the full width at its
  height; the week strip has a fixed width (below).
- Colours: one shade per hue name from the palette's 64 colours (see
  [0008](../../docs/decisions/0008-colors-are-hue-names.md)).

### Week strip

- The last 7 days, today on the right: a marker per day with its letter below (pixel font
  10 px, dimmed except today's). A bar of 3 × 18 px under today's letter marks today.
- 176 px wide, centred, whatever the row's position, so the days keep the same spacing.
- Markers are circles of 10 px (today 14 px): an empty ring, half (left half filled) or
  full, following the habit's levels
  ([0006](../../docs/decisions/0006-check-ins-are-set-levels.md)).
- The week start only matters for a calendar-week view, which is not in the first version.
  If it comes back, the first day is a watch setting (Monday by default), not a backend one.

### Header and scrolling

- The app opens on a large header: "Habitz" (pixel font 26 px) and the date ("FRI 18 DEC",
  12 px, grey), resting 6 px above the first row, where the circle is wide enough for them.
  Below it as many habits as fit.
- The selected row stays between 46 and 214 px from the top, where the screen is wide
  enough for its week strip. When the next selection would leave that band, the list
  scrolls just far enough to keep it inside and to show the row after it whole; the header
  shrinks to a small one ("Habitz" 16 px, date 10 px) and then scrolls away with the list.
- Rows that are scrolled off are not drawn. A small triangle at the top or bottom edge, in
  the colour of the nearest hidden habit, points to them.
- Open: how a short list (three or four habits) uses its spare height, for example by
  giving it to a larger header.

### Motion

- Moving the selection is one tween from the old layout to the new: the old row shrinks to
  collapsed, the new one grows, the list scrolls and the header shrinks at the same time.
  Rows are matched by habit and days by date, so the three dots slide into the week strip.
  No fades: with 64 colours they would step.

## Layout

Not yet created; it follows from the spike.
