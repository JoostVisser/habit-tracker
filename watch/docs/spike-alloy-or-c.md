# Spike: Alloy or C for the watch app

Run on 21 and 22 December 2026. The same slice (the habit list with its animation, storage and
settings) was built twice to the same rules, on the Pebble Round 2:

- C, with the Pebble C SDK: [PR #15](https://github.com/JoostVisser/habit-tracker/pull/15),
  [report and screenshots](https://github.com/JoostVisser/habit-tracker/blob/feature/WATCH-1-c-spike/watch/spike/c/REPORT.md)
- Alloy, JavaScript: [PR #16](https://github.com/JoostVisser/habit-tracker/pull/16),
  [report and screenshots](https://github.com/JoostVisser/habit-tracker/blob/feature/WATCH-1-alloy-spike/watch/spike/alloy/REPORT.md)

Both are drafts that are never merged; their branches are kept.

## Verdict

**C** ([0012](decisions/0012-c-for-the-watch.md)). Feel on the real watch decided, with the
numbers as support. With both apps on the same Round 2, C's transitions were smooth. The Alloy app
showed no animation at all and felt much more sluggish.

## Numbers

All from press sequence S1 (26 tweens, 8 cut short by the next press; see
[Spike measurement](architecture.md#spike-measurement)). On the emulator the two are close; the
real watch separates them.

| | C, emulator | Alloy, emulator | C, real watch | Alloy, real watch |
|---|---|---|---|---|
| Frame gap, median / worst (ms) | 34 / 35 | 33 / 35 | 34 / 105 | 43 / 58 |
| Drawing a frame, median / worst (ms) | 4 / 8 | 7 / 10 | 16 / 22 | 42 / 56 |
| Frames dropped | 0 | 0 | 2 | 12 |
| Frames in a full tween | 9 | 9 | 9 | 7 (one had 6) |
| Select to its frame, median (ms) | 3 | 10 | 8 | 52 |
| Free heap at start (B) | 108,816 (98.3 %) | 28,044 (23.0 %) | not logged | 28,044 (23 %) |
| Lowest free heap (B) | 108,816 (98.3 %) | 17,684 (14.5 %) | 108,896 (98.4 %) | 13,488 (11 %) |
| App heap in total (B) | 110,672 | 122,120 | 110,672 | 122,120 |

| | C | Alloy |
|---|---|---|
| Source lines, without tests | 2,313 | 1,456 JavaScript + 28 C |
| Code on the watch (B) | 14,448 | 40,937 JavaScript + 756 C |
| `.pbw` (B) | 731,915 | 759,173 |
| Storage used by six habits (B) | 648 | 648 |
| Storage limit measured, emulator | 1,000,704 B | about 7.6 KB per key-value path |
| Shared streak cases passed | 20 of 20 | 20 of 20 |
| Crashes, emulator | 1, in the storage test hook (fixed) | 0 in the finished app |

How to read them:

- **Alloy's frames were logged, not seen.** Its log has 7 frames per tween, but none of the
  frames in between showed on the display. The log times the app's drawing code, not what the
  panel shows, so Alloy's frame numbers don't mean it animated. Why they never showed was not
  investigated.
- A frame is due every 33 ms. Drawing takes Alloy 42 ms on the watch, so it can't keep up; C needs
  about half of the 33 ms.
- C's worst gap, 105 ms, is one frame: the last of the last tween. Both its dropped frames are in it.
- Alloy's 40 KB of JavaScript could have stayed in flash on the real watch, outside the heap.
  It didn't: the free heap at start is the same as on the emulator.
- Alloy's real-watch run includes three Selects pressed by hand before the sequence. They count in
  the Select median only.
- The C numbers are from before its look was tuned on the watch (its emulator log is the one at
  [670cd25](https://github.com/JoostVisser/habit-tracker/blob/670cd25/watch/spike/c/logs/emulator-s1.log);
  the branch now has a later run). Later builds stayed at a 34 ms
  median gap on the emulator, with over 98 % of the heap free.

The other logs are on the branches, except the Alloy app's from the real watch, which was not
committed. This is what `tools/hz-summary.mjs` prints for it:

```
kind    tweens  cut  gap med/max  draw med/max  drop  lat med
down        10    4        43/58         41/56     7        3
up          10    4        43/53         42/50     5        3
select       9    0          -/-         42/44     0       52
all         29    8        43/58         42/56    12        5
heap start 28044 B (23%) · low 13488 B (11%) · total 122120 B
WARN gap median 43 > 40
WARN heap low 11% < 25%
```

## What was hard

In C:

- The storage test hook expected kilobytes and met a megabyte: writing it in one go rebooted the
  emulated watch and filled its flash. It now works in small steps.
- Frames halfway through a tween: day letters hung below a row that was still growing, which only a
  slowed-down build showed. A layout test covers it.
- A Select stored after a failed save was cleared at the next start. After a failure, the next save
  now writes everything.

In Alloy:

- Memory, the only real problem (about 45 minutes). The first complete version had 1,948 B left in
  its worst case; after trimming, 6,228 B (5.1 %). That worst case is eight long names with all fonts.
- Silent failures: an error while loading is one log line and a black screen, and `Message` without
  `keys` drops every message without a word.
- Easy: drawing code, and testing the logic in Node.

In both: the emulator's clock jumps by about a second, so the times are differences modulo 1000.

## Left for the real build

- One demo run of the C app on the emulator had frame gaps of about 333 ms for its whole 25 s. The
  cause is unknown. Later emulator runs and the real-watch run didn't show it.
- A crash halfway through the 04:00 rollover can count a day twice in a streak longer than a year.
  Ruling it out needs another storage layout: the anchor day in each habit's record, or one record for
  everything.
- The C app writes the sample habits over the user's when its main record can't be read.
- Halfway through a tween, the streak text touches today's marker for a few frames.
