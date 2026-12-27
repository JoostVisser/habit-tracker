# Watch

The Pebble Round 2 app: C on the watch (`src/c/`), JavaScript on the phone (`src/pkjs/`, the
settings page). How the app is built is in `docs/architecture.md`, and its decisions are in
`docs/decisions/`.

- Nothing in `watch/` reaches outside it, except `test/streak-cases.test.js`: the app will move to
  its own repository.
- Message key numbers (`package.json`) are append-only: a number never moves and is never reused.
  A field with a value per slot has 16 numbers; everything below 10100 is retired.
- The app's UUID never changes: a new one starts without the user's habits.

## Build and test

Commands (need the Pebble SDK): `just watch build|emulator|phone` (`phone` takes the phone's IP;
both installs build first) and `just watch emu-s1 <outdir>` (press sequence S1 on the emulator in a
timing build, then `tools/hz-summary.mjs` on its log). `just watch test` needs only Node, a C
compiler and `unzip`; its first run fetches the npm packages. For a screenshot halfway through a
tween, build with `TWEEN_MS=12000`; end with a plain `pebble build`. The project layout is in
`README.md`.

From `watch/`, run every command that touches the emulator through `tools/emu-own` (an emulator of
your own, no window), one session at a time per checkout, and end with `tools/emu-own --stop` once
no command still runs. Never the shared one, which the maintainer uses to look; never `--vnc`,
`pebble kill` or `pebble wipe`.
