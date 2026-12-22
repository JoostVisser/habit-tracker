# Watch

The Pebble Round 2 app. New watch code is written in C (`docs/decisions/0012-c-for-the-watch.md`).
Until the C app lands, `src/` still holds the Alloy (JavaScript) scaffold: don't build on it. How
the app is built is in `docs/architecture.md`, and its decisions are in `docs/decisions/`.

## Build and test

Commands (need the Pebble SDK): `just watch build|emulator|phone`; `just watch test` (Node, no
SDK) and `just watch emu-s1 <outdir>` (press sequence S1 on the emulator, then
`tools/hz-summary.mjs` on its log; it fails on the Alloy scaffold, which logs nothing to
summarise). `emulator` takes a platform
(`gabbro`, the default, or `emery`), `phone` the phone's IP; both build first. Target platforms
and the project layout are in `README.md`. Wrap every pebble command that touches the emulator
in `tools/emu-lock` (one session per lock, at most 10 minutes; never `--vnc`, `pebble kill` or
`pebble wipe`): other spokes share the gabbro emulator.
