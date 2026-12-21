# Watch

The Pebble Round 2 app, written in Alloy (JavaScript). How it is built is in
`docs/architecture.md`, and its decisions are in `docs/decisions/`.

## Build and test

Commands (need the Pebble SDK): `just watch build|emulator|phone`. `emulator` takes a platform
(`gabbro`, the default, or `emery`), `phone` the phone's IP; both build first. Target platforms
and the project layout are in `README.md`.
