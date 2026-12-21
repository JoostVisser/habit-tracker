# WATCH-1 C report

1S base: `1394337` (plus the later emulator-lock fix, cherry-picked) · Head: `7c8ac51` (code) ·
Agent: Claude Opus 5.6 (high) · Start/end: 2026-12-21 21:00 / 21:31 (first and last commit) ·
Review rounds: 1 by the implementer's reviewer; later rounds: (orchestrator)

## Numbers

Emulator: press sequence S1 before the tuning overlay; `logs/emulator-s1.log` is the latest run (see
Tuning overlay). QEMU timings: they catch regressions, the
watch's numbers count.

| | Emulator | Real watch (Joost) |
|---|---|---|
| Frame gap median / worst (ms) | 34 / 35 | |
| Draw median / worst (ms) | 4 / 8 | |
| Frames dropped | 0 | |
| Latency median (ms): Up/Down, Select | 1, 3 | |
| Tweens / cut | 26 / 8 | |
| App heap free at start / lowest | 108,816 / 108,816 B (98.3 % of 110,672 B) | |
| Firmware exit line | "Total Size <110672B> Used <1856B> Still allocated <0B>" | |
| Storage used, six habits | 648 B (552 B of it check-ins) | |
| Storage limit measured / reported | 1,000,704 B in 3,909 keys / 1,048,576 B | |
| Code | 2,313 lines in `src/c` (no tests); 702 lines of C tests | |
| `.pbw` / app binary | 731,915 B (most of it the phone's settings page and its source map) / 14,448 B | |
| Fonts and other resources | 59,365 B | |
| Crashes | 1, in the storage probe: see below | |
| Streak cases | 20/20, plus 5 of the window's own | |

No warning applies: the gap median is under 40 ms, the worst under 70 ms and the free heap over
25 %.

The one crash: the first version of the storage probe wrote and deleted a megabyte in one go. That
blocked the app for over 20 s and the watch rebooted. It now works in steps of 16 blocks. The app
itself never crashed.

One demo run logged gaps of about 333 ms for its whole length (about 25 s). Two later runs of the
same demo gave 34 ms with nothing dropped, and so did S1. The cause is unknown; watch for it on the
real watch.

## Screens

Taken on the emulator by `take-screens`. There are no exported design images, so there is nothing
to show beside them; the positions were checked against the design canvas's code instead
(`test/layout_host.c`). The date is the day they were taken.

| State | Emulator |
|---|---|
| Opening screen | ![](screens/01-open.png) |
| 2nd habit | ![](screens/02-sel2.png) |
| 4th habit, small header | ![](screens/03-sel4.png) |
| 5th habit, header scrolled away | ![](screens/04-sel5.png) |
| 5th habit after Select | ![](screens/05-sel5-select.png) |
| … after Select again | ![](screens/06-sel5-select2.png) |
| 6th habit | ![](screens/07-sel6.png) |
| Long name, collapsed | ![](screens/08-long-collapsed.png) |
| Long name, selected | ![](screens/09-long-selected.png) |
| Roboto Condensed | ![](screens/10-font-roboto.png) |
| Atkinson Hyperlegible | ![](screens/11-font-atkinson.png) |
| Eight habits, last one selected, no streak | ![](screens/12-eight-end-zero-streak.png) |
| No habits | ![](screens/13-empty.png) |

## Tuning overlay

Hold Select for less than 2 s to open it. Up and Down pick the option, Select steps through its
values, Back closes it. The choices are stored in the meta record; Reset brings back the defaults,
the first value of each option.

This is the fifth round. The first three, on the watch, settled the title's size (Silkscreen 32), the
half marker (left half) and the day letters (never dimmed); the fourth left two whole looks and two
dot sizes to compare. This one adds what stands above the list:

- **Header: Date** (default): the date alone, in the look's font, centred above the list.
- **Header: Dots:** a 12 px dot per habit in its colour, with today's level; no title, no date.
- **Header: Small title:** the small title and date from the start with five habits or more. A
  shorter list keeps the large ones.
- **Header: Large title:** as before: large title and date, small ones once the list scrolls.
- **Look: Gothic** (default): names Gothic 18 Bold; streak, date and day letters Gothic 14 Bold.
  All system fonts.
- **Look: Barlow:** names Barlow Semi Condensed SemiBold 16, Bold 16 in the selected row; streak
  Bold 16; date and day letters Bold 14.
- **Dots:** 10 / 12 (default) or 10 / 14 (past days / today, in a collapsed row).

The headers, taken by `take-headers` and put on one sheet by `contact-sheet-headers`:

![](tuning/header-contact-sheet.png)

- With Date, Dots and Small title the first row starts at 46 px instead of 78, so five habits are
  whole on the opening screen instead of four.
- With Date and Dots a list of four or fewer is centred together with its small header: the first row
  starts at 62 px with four habits, 110 px with one. Selecting the last of four scrolls the list 10 px,
  to keep the row in the safe band.
- The dots are 8 px apart up to seven habits and 4 px apart with eight, where the outer two would
  otherwise cross the edge circle. They stay 12 px, whatever the Dots option.
- The date and the dots scroll away with the list, cut to the edge circle like the rows.
- Without habits the title and the date show, whatever the option.

The two looks and dot sizes, under the large title, taken by `take-tuning` and put on one sheet by
`contact-sheet`:

![](tuning/contact-sheet.png)

- Barlow Bold 14 is 11 px high where Gothic 14 Bold is 9. In the Barlow look the date stands 1 px
  lower, which leaves 1 px less than Gothic both under the title and above the first row; the day
  letters and the bar stand 1 px lower too, 2 px clear of today's marker and of each other.
- A long name beside "364 days": Gothic shows "Practise the piano daily" whole, Barlow cuts it to
  "Practise the piano dai…".
- Halfway through a tween the streak's descenders can touch today's marker for a few frames, as
  with every larger streak of the first round (seen with Barlow Bold 16; not rechecked here).
- The empty list's hint and "Not saved" are still Silkscreen 12, and the overlay's own line Gothic
  18 Bold, in both looks.
- Meta's second byte holds the look version, now 6. A look stored by an earlier build is dropped for
  the defaults; the habits and check-ins stay (host test).
- The two shots of a long name beside a long streak come from a throwaway build with a year of
  check-ins for the third habit.
- S1 on the emulator, Gothic look, this round (Date header) beside the one before (large title): gap
  34 / 37 ms and 34 / 36, draw 3 / 6 ms and 3 / 7, nothing dropped in either; heap low 107,388 B
  (98.5 % of 109,064 B) and 107,924 B (98.5 % of 109,600 B); resources 33,342 B in both.

## What was hard

- **The clock (about 5 min).** On the emulator the seconds and milliseconds of `time_ms` step at
  different moments, so their sum jumps a second ahead or back. That gave false one-second gaps
  and broke the demo's timing. Frame times now add up the milliseconds alone (`stopwatch.c`).
- **The storage limit (about 10 min).** The probe expected kilobytes and met a megabyte: the
  reboot above, and a full flash that made the next installs fail for both arms until it was
  cleared.
- **Half-way frames.** Day letters hung below a row that was still growing. Only a build with a
  12 s tween showed it; the resting screens looked fine. A layout test covers it now.
- **A failed save (found in review).** A Select stored after a failed rollover was cleared at the
  next start. The next save of anything now writes everything.
- **Little else.** The SDK draws into the frame buffer directly, so rows that follow the circle
  are one `memset` per pixel row, and the first run on the emulator already matched the design.

## Deviations from the shared rules

- The header's letters are placed one by one, 1 px further apart, as the canvas has them; the text
  API has no letter spacing.
- The up triangle sits where the canvas has it, y 3 to 10, so its tip lies outside the 124 px
  circle that everything else stays in. It is well inside the screen.
- Rows and the header that scroll off end a few pixels further out than the canvas's positions, so
  they slide behind the edge instead of disappearing at the end of the tween.
- The day markers before the last three have no dot to come from. They fan out from the oldest dot
  once the row switches to its selected look. The today bar appears when it fits in the row.
- `Probe` = 2 also fills the last bytes with smaller blocks: after 256-byte blocks alone, a
  94-byte record could still fit.
- A pause of 1 to 2 s inside one tween would read a second short (see the clock, above).
- `gen-cases.mjs` is in `tools/`: Node's test runner runs every file in `test/`.
- In the `tw` lines, `dur` is the start of the last frame and a Select's `gap` repeats its latency.
  The Alloy version fills these two differently; the summary tool reads neither.
- Demo groups start 1500 ms after the last press of the group before.

## For the real build

- A crash between writing the habits and writing meta at the rollover folds the same day into the
  carry twice, so a streak longer than a year gains a day. The storage layout would need a day per
  habit record, or one record for all, to rule it out.
- Filling or clearing the whole megabyte takes the probe 30 s to 2 min on the emulator. The app
  itself uses 648 B, so this only matters to the test.

## Spike answers

- **HTTP on the Round 2:** not tested. In C it goes through the phone's JavaScript and AppMessage,
  the route the settings already use.
- **Phone out of range:** the app keeps working. With the emulator's Bluetooth off, Select stored
  its level, and it was there after a reinstall.
- **Timezone:** the habit date comes from `localtime`, which the `HZ1 day` line prints. With the
  emulator's clock moved past 04:00 the strip shifted a day and the streaks were counted again.
  A phone that changes timezone wasn't tested.
- **Smooth drawing:** yes on the emulator, 34 ms a frame with 4 ms of it drawing. The real watch
  decides.
- **Font for the names:** Gothic 18 Bold or Barlow Semi Condensed 16, both in the tuning overlay.
- **Week start:** not in this version.
