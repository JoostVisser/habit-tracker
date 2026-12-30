# Watch

The app for the Pebble Round 2 (`gabbro`) and the Pebble Time 2 (`emery`): C on the watch
(`src/c/`), JavaScript on the phone (`src/pkjs/`, the settings page). How the app is built is in
`docs/architecture.md`, and its decisions are in `docs/decisions/`.

- Nothing in `watch/` reaches outside it, except `test/streak-cases.test.js`: the app will move to
  its own repository.
- Message key numbers (`package.json`) are append-only: a number never moves and is never reused.
  A field with a value per slot has 16 numbers; everything below 10100 is retired.
- One build makes both watches' apps. What differs is chosen when compiling, with `PBL_ROUND` and
  `PBL_RECT`, in `screen`, the constants of `layout`, `month_layout` and `metrics`, and the font of
  `storage_error`: a change there needs both, and a look at both emulators.
- The app's UUID never changes: a new one starts without the user's habits.
- A message about a failure says what to do next.
- Anything the settings page starts on the watch ends with a notice on the watch, also when it is
  given up.

## Build and test

Commands (need the Pebble SDK): `just watch build|emulator|phone` (`phone` takes the phone's IP;
both installs build first) and `just watch emu-s1 <outdir>` (press sequence S1 on the emulator in a
timing build with demo habits, which replace the emulator's, then `tools/hz-summary.mjs` on its log).
`just watch emulator-demo [days]` replaces the emulator's habits with demo habits. All three
emulator commands take the Round 2's, or the Time 2's with `emery` as the last argument
(`emulator-demo 120 emery`). Agents never run `phone-demo`, which deletes every habit and day on the
watch. `just watch test` needs only Node, a C compiler and `unzip`; its first run fetches the npm
packages. It runs `main.c`, `motion.c`, `touch.c` and `moment.c` on a fake of the SDK: a new SDK
call in any of them needs its fake in `test/fakes`. That whole-app test (`test/main_host.c`) and the
layout tests run for both watches, with `BY_SHAPE` for a number that differs. For a screenshot
halfway through a tween, build with `TWEEN_MS=12000`; end with a plain `pebble build`. The project
layout is in `README.md`.

CI (`.github/workflows/ci.yml`) runs `just watch test` in the job `watch`, and `just watch build` in
`watch-build`, which installs the SDK and keeps the built `watch.pbw` with the run for 7 days. It
also makes a demo build and checks that its log text (`HZ1 demo`) and one of its habits
(`No social media`) aren't in the normal app, for both watches and the settings page.
`watch-build` runs on every push to `main`, and on a pull request only when the job `changes` finds
a change in `watch/`, `ci.yml`, the root `justfile` or `backend/justfile` (`just` reads it too): add
to that list whatever else the build starts to read. A compile error or warning turns it red, except
the kinds of warning the SDK lets through (such as an unused variable or function): those only show
in the build's output. On an SDK update, the versions, checksums and package date at the top of
`watch-build` move together, and so do the versions that `README.md` repeats under "Building and
running". A new uv version there needs its new `checksum`.

From `watch/`, run every command that touches the emulator through `tools/emu-own` (emulators of
your own, no window), one session at a time per checkout, and end with `tools/emu-own --stop` once
no command still runs. Never the shared ones, which the maintainer uses to look; never `--vnc`,
`pebble kill` or `pebble wipe`. `tools/emu-own tools/emu-touch tap|hold|swipe …` plays a touch there
(a swipe over 2.5 s starts as a long press), on the Time 2's with `--emulator emery` before the gesture.
