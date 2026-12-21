# Watch app

The habit tracker's Pebble app, in Alloy: JavaScript on the watch (Moddable XS), next to a
little C. How it works and what it should look like: [docs/architecture.md](docs/architecture.md).

## Building and running

Needs the Pebble SDK. From the repository root:

```sh
just watch build                 # build for all target platforms
just watch emulator              # build, then install on the gabbro emulator
just watch emulator emery        # ... or on the emery emulator
just watch phone 192.168.1.20    # build, then install on the watch paired with this phone
just watch test                  # Node tests: settings page and log summary
just watch emu-s1 spike/c        # press sequence S1 on the emulator, log in spike/c/logs
```

Every pebble command that touches the emulator runs under `tools/emu-lock`, since spokes
share one gabbro emulator.

## Target platforms

Alloy targets the modern Pebble hardware: **gabbro** (Pebble Round 2, the one this app is
for) and **emery** (Pebble Time 2). Other platforms are not supported.

## Project layout

```
src/c/mdbl.c                   C glue around the Moddable runtime
src/embeddedjs/main.js         JavaScript that runs on the watch
src/embeddedjs/manifest.json   Moddable manifest
src/pkjs/index.js              PebbleKit JS (phone-side): wiring for the settings page
src/pkjs/settings.js           Settings message and its sender (retries, pending resend)
src/pkjs/clay-config.js        The Clay settings page
src/pkjs/habits-page.js        Script inside that page: add and remove habits
resources/fonts/               Font files, their licences and resource ids (README.md)
test/                          Node tests (just watch test)
tools/emu-lock                 Runs a command under the shared emulator lock
tools/emu-s1                   Plays press sequence S1 on the emulator and summarises it
tools/hz-summary.mjs           Summarises the HZ1 timing lines of a log
package.json                   Project metadata (UUID, platforms, message keys, resources)
wscript                        Build rules; usually no need to edit
```

SDK docs and tutorials: <https://developer.repebble.com>
