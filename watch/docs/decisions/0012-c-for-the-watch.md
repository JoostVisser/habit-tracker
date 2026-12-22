# 0012: The Pebble app is written in C

- Status: accepted
- Date: 2026-12-22
- Supersedes: [0002](0002-alloy-on-pebble.md)

## Decision

The Pebble Round 2 app is written in C, with the Pebble C SDK. The phone-side code (the settings
page) stays JavaScript.

## Why

0002 chose Alloy pending a spike. The spike built the same habit list in both and compared them on
a real Round 2 ([report](../spike-alloy-or-c.md)):

- **Feel, which decided:** C's transitions are smooth. The Alloy app showed no animation at all and
  felt much more sluggish. Why its frames never showed was not investigated, so this is about the
  app we built, not proof that Alloy can't animate.
- **Speed:** drawing a frame takes 16 ms in C and 42 ms in Alloy, where one is due every 33 ms.
- **Memory:** C leaves 98 % of the app's heap free; Alloy started at 23 % and fell to 11 %.
- **Effort:** 0002 expected C to be more work for the same result. C took about 55 % more lines,
  but the result was better, and little of it was hard.

## Rejected

- Alloy: shorter code and easy to test in Node, but the screen design is built around the animation.
  Finding out why it didn't show would still leave drawing too slow for the frame rate, and little
  free heap to grow into.
- Alloy with its JavaScript bundled and minified: freed about 12 KB in a trial, which helps the
  memory only.
