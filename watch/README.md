# Watch app

The habit tracker's app for the Pebble Round 2 and the Pebble Time 2, Habity: C on the watch
([0012](docs/decisions/0012-c-for-the-watch.md)) and JavaScript on the phone for the settings page.
How the app works and what it looks like: [docs/architecture.md](docs/architecture.md).

## Building and running

Needs the Pebble SDK. CI builds with pebble-tool 5.5.0 and SDK 4.44 (pinned in
`.github/workflows/ci.yml`, job `watch-build`); to install the same versions here, with uv and Node:

```sh
uv tool install pebble-tool==5.5.0
pebble sdk install 4.44
```

From the repository root:

```sh
just watch build                 # build, for both watches in one app file
just watch emulator              # build, then install on the Round 2's emulator
just watch emulator emery        # the same on the Time 2's
just watch phone 192.168.1.20    # build, then install on the watch paired with this phone
just watch test                  # Node tests and C host tests; needs no SDK
just watch emu-s1 build/s1       # press sequence S1 on the emulator with demo habits, log in build/s1/logs
just watch emulator-demo         # replace the emulator's habits with demo habits
just watch phone-demo 192.168.1.20 1100   # the same on the watch: deletes every habit and day there
```

The demo commands take a number of days, 60 to 1500 and 120 by default (docs/architecture.md,
Demo data). `emu-s1` and `emulator-demo` also take `emery` as their last argument, for the Time 2's
emulator: `just watch emulator-demo 120 emery`.

`emu-s1` measures frame times; its build replaces the emulator's habits with demo habits. For a
developer build by hand, from `watch/`:

```sh
HABITY_TIMING=1 pebble build     # logs every frame (docs/architecture.md, Measuring frames)
TWEEN_MS=12000 pebble build      # slow tweens, to take a screenshot halfway
pebble build                     # the normal app again
```

From `watch/`, with `tools/emu-own` in front (`tools/emu-own just emulator`), a command runs on
an emulator of this checkout's own, without a window; `tools/emu-own --stop` ends it and removes
its data. Agents always use it. Without it, commands use the shared emulators, one per platform, under the
`tools/emu-lock` lock.

## Target platforms

- **gabbro**, the Pebble Round 2: a round screen of 260 × 260 px.
- **emery**, the Pebble Time 2: a rectangular one of 200 × 228 px. The Pebble Time 2 version was only tried on
  the emulator.

## Project layout

```
src/c/                         The watch app (its modules: docs/architecture.md, Layout)
src/pkjs/index.js              PebbleKit JS (phone-side): wiring for the settings page
src/pkjs/settings.js           Settings message and its sender (retries, pending resend)
src/pkjs/clay-config.js        The Clay settings page
src/pkjs/habits-page.js        Script inside that page: add and remove habits, copy a backup or a saved one, check one to put back
src/pkjs/page-frame.js         Tabs, rows and the Save bar inside that page, what counts as a change, and the example strip's days
src/pkjs/page-style.js         The page's look
src/pkjs/backup-link.js        Asks the watch for its habits, or sends it a backup, a message at a time
src/pkjs/backup-records.js     Turns the watch's records into habits and days, and back
src/pkjs/backup-text.js        Writes and reads the backup's text
src/pkjs/backup-copies.js      The backups that the phone keeps by itself
src/pkjs/restore.js            Puts a backup back, also when the app closes halfway
demo/                          Demo habits, only in a demo build
resources/fonts/               The title font, its licence and source (README.md)
test/*.test.*                  Node tests: phone side, tools and message keys
test/*_host.c                  C tests of src/c, on this computer
test/fake-page.js              The settings page without a browser, for its tests
test/sample_habits.h           Six habits with a week of days, for the C tests
test/fakes/                    The Pebble SDK calls those need, faked
test/fixtures/                 Test data, with a copy of the backend's streak cases
tools/emu-own                  Runs a command on this checkout's own emulators, without a window
tools/emu-touch                Plays a tap, a long press or a swipe on one of those
tools/emu-lock                 Runs a command under the shared emulator lock
tools/emu-s1                   Plays press sequence S1 on the emulator and summarises it
tools/host-tests               Builds and runs the C tests, those of the layout and the whole app for both watches
tools/gen-cases.mjs            Turns the fixtures into C headers for them
tools/hz-summary.mjs           Summarises the HZ1 timing lines of a log
package.json                   Project metadata (UUID, platforms, message keys, resources)
wscript                        Build rules, with the two developer options and the demo build
```

SDK docs and tutorials: <https://developer.repebble.com>
