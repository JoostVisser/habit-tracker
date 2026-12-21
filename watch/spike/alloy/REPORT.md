# WATCH-1 alloy report

1S base: `1394337` (plus the emulator lock fix, `228187c`) · Head: see the PR · Agent: Claude Opus 5.6 (high) · Start/end: 20:52 / 22:23 (2026-12-21) · Review rounds: (orchestrator)

## Numbers

| | Emulator | Real watch (Joost) |
|---|---|---|
| gap median / worst (ms) | 33 / 35 | |
| draw median / worst (ms) | 7 / 10 | |
| drop total | 0 | |
| latency median (ms) | 1 (up, down), 10 (select) | |
| tweens, cut | 26, 8 | |
| heap start (B, % of total) | 28,044 (23.0 %) | |
| heap low, S1, six habits | 17,684 (14.5 %) | |
| heap low, eight 48-byte names, demo × 4, all fonts | 6,228 (5.1 %) | |
| heap total; firmware exit line | 122,120; "Used <104732B>" (S1's own exit is logged at the next install, in `emulator-behaviours.log`) | |
| storage bytes (six habits) / probe max | 648 / 6,656 beside the records | |
| code: lines of src, without tests | 1,456 JS + 28 C | same |
| .pbw / app binary / JavaScript mod (B) | 759,173 / 756 / 40,937 | same |
| crashes | 0 in the finished app | |
| streak cases | 20/20, plus the store's tests (carry, ring, clock going back) | same |

- **Heap warning (low under 25 %)**: see "What was hard". In the emulator the 40 KB mod is loaded
  into the app's heap. The SDK's loader maps it from flash where it can
  (`applib_resource_mmap_or_load`), so the real watch may have up to 40 KB more; the `start` line shows it.
- **Logs**: `logs/emulator-s1.log` (the table), `emulator-behaviours.log` (demo, fonts, settings, probe, full
  store) and `emulator-stress.log` (the eight long names).
- **Clock**: `Date.now()` on the gabbro emulator jumps by −990 or +1,010 ms around each second. Gaps and
  draws are therefore differences modulo 1000, and the hold and the demo run on timers.
- **Storage**: one key-value path holds about 7.6 KB (the records plus the probe's 6,656 B, or 7,680 B in an
  empty path); a second path gets its own 7.6 KB. A `days` write takes 0–1 ms.
- Emulator timings are QEMU's; the watch's count.

## Screens

No design PNGs in `watch/docs/design/` yet, so only the emulator's. The geometry follows the design canvas's code.

| State | Emulator |
|---|---|
| Opening | ![](screens/01-open.png) |
| 2nd selected | ![](screens/02-sel2.png) |
| 4th selected | ![](screens/03-sel4.png) |
| 5th selected | ![](screens/04-sel5.png) |
| 5th, Select | ![](screens/05-sel5-select.png) |
| 5th, Select again | ![](screens/06-sel5-select2.png) |
| 6th selected | ![](screens/07-sel6.png) |
| Long name, collapsed | ![](screens/08-long-collapsed.png) |
| Long name, selected | ![](screens/09-long-selected.png) |
| Roboto Condensed | ![](screens/10-font-roboto.png) |
| Atkinson Hyperlegible | ![](screens/11-font-atkinson.png) |
| Eight habits, last selected, no streak | ![](screens/12-eight-end-zero-streak.png) |
| No habits | ![](screens/13-empty.png) |

## What was hard

- **Memory (about 45 min)**: the only real problem. XS uses 16-byte slots, and a function costs about 13
  of them, one per outer name it uses. Loading 12 modules takes 26 KB, and the first complete version had 1,948 B
  left in the worst case. Trimming (arrow functions, no key map, no per-row arrays, no cut-text maps, unused
  fonts dropped) brought that to 8,852 B; guarding every storage call then took
  2.6 KB back (6,228 B). Setting fixed engine sizes ends in "memory full" at start. Not done:
  bundling and minifying the modules before the build, which freed another 12 KB in a trial.
- **`Message` without `keys` never becomes readable (10 min)**: the constructor accepts it, but messages
  are dropped without a word. The app overrides the class's private `match`.
- **Silent failures**: an exception while loading `main` is one log line and a black screen, and the
  `Instrumentation` module reads 0 for everything; only the C creation flag gives numbers.
- **Clock jumps on the emulator (10 min)**, see above.
- Easy: drawing. Poco's native circles, text and rectangles were enough and fast, and the pure modules run
  unchanged in Node.

## Deviations from the shared rules

- `draw` also covers working out the frame's layout (`blend()`), not only Poco's begin to end, so it reads
  slightly high.
- The triangles' tips lie outside the 124 px circle (inside the screen), as on the canvas.
- A header line disappears once the circle is too narrow for it, not at the canvas's scroll offset; the
  resting states are the same.
- A row appears or disappears in one frame when it crosses the list's edge; it is not clipped.
- The minute event runs on a timer, so after a clock jump the day can change up to a minute late. A
  normal 04:00 is on time.
- `HZ1 error store` has `code=-1`: Pebble's key-value store throws without a code.
- A press that cancels the demo does nothing else.

## Spike answers

- **HTTP requests**: not tried here.
- **Phone out of range**: everything works without the phone; Select stored with Bluetooth off.
- **Local time and timezone**: `new Date()` gives the watch's local time (`HZ1 day` line). Travel is not tested.
- **Smooth drawing**: yes on the emulator, 33 ms frames with 8 ms of drawing.
- **Font**: all three switch with a held Select; Barlow fits the most text. Joost's pick on the watch.
- **Antialiased fonts (Alloy's own BMF format)**: not tried; each would be loaded on top of a tight heap.
- **Week start**: not needed for the rolling week.
