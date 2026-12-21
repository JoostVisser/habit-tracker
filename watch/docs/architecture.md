# Watch architecture

The Pebble Round 2 app, in Alloy. Why Alloy: [0002](decisions/0002-alloy-on-pebble.md).

## Network path

The watch has no internet of its own. Its requests go through the Pebble app on the phone,
so the phone needs Tailscale on to reach the backend.

## Settings

The habits are set on the phone, on a settings page (Clay, `@rebble/clay`) opened from the
Pebble app. The page and its message are phone-side JavaScript in `src/pkjs/`; the watch
stores and applies them.

### The page

Eight fixed slots, "Habit 1" to "Habit 8", each with:

- Name: at most 24 characters. Empty means no habit in that slot.
- Colour: one of the eight hue names of [0008](../../docs/decisions/0008-colors-are-hue-names.md).
- Steps: "Done or not" (max level 1) or "Half, then full" (max level 2).

Its defaults are the six sample habits (Read, Meditate, Stretch, Journal, No social media,
Water) and two empty slots (red, green). After a save the page shows the saved values.
Save sends every slot in one AppMessage.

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

### On the watch

- A message without `Format` = 1 is ignored.
- A habit is its slot:
  - A changed name, colour or steps keeps that slot's history.
  - Name "" clears the slot and its history.
  - A name in an empty slot starts an empty history.
  - A missing `Name[i]` key leaves the slot as it is.
- Names are trimmed and cut to 48 bytes at a UTF-8 boundary.
- An unknown colour is stored as index 255 and drawn grey.
- `MaxLevel` is clamped to 1..2; a digit string is accepted.
- Test hooks:
  - `Reset` = 1: wipe storage and reseed the sample habits. It also removes the probe blocks.
  - `Probe` = 1: write 256-byte blocks to spare keys until a write fails, log
    `HZ1 store probe`, then delete them.
  - `Probe` = 2: the same, but keep the blocks, so the next write fails.

### The phone's retry

The phone tries to send the message up to 3 times, 1 s apart. If none is acknowledged, it
keeps the message in its localStorage (`habitz-pending`) and resends it on the next `ready`
(the next time the app starts with the phone connected). A newer save replaces it.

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
