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
```

## Target platforms

Alloy targets the modern Pebble hardware: **gabbro** (Pebble Round 2, the one this app is
for) and **emery** (Pebble Time 2). Other platforms are not supported.

## Project layout

```
src/c/mdbl.c                   C glue around the Moddable runtime
src/embeddedjs/main.js         JavaScript that runs on the watch
src/embeddedjs/manifest.json   Moddable manifest
src/pkjs/index.js              PebbleKit JS (phone-side) code
package.json                   Project metadata (UUID, platforms, resources)
wscript                        Build rules; usually no need to edit
```

SDK docs and tutorials: <https://developer.repebble.com>
