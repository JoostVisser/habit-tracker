# Display architecture

Firmware for the Guition ESP32-4848S040. Why this stack:
[0004](decisions/0004-rust-esp-idf-slint.md).

## Hardware

- ESP32-S3 (Xtensa: Rust needs Espressif's compiler fork, installed with `espup`)
- 16 MB flash, 8 MB PSRAM
- 4" 480×480 IPS panel: ST7701S driver over a 16-bit RGB parallel interface, initialised
  over a separate 3-wire SPI bus
- GT911 capacitive touch over I²C

## Stack

- Rust with the standard library on ESP-IDF (`esp-idf-svc`, `esp-idf-hal`, `esp-idf-sys`).
- ESP-IDF's C components do the hardware work:
  - the `esp_lcd` RGB panel driver, with bounce buffers against screen drift
  - the ST7701S and GT911 drivers from Espressif's component registry
  - Wi-Fi, HTTP and TLS

  They are pulled into the build through `esp-idf-sys` and called through generated
  bindings.
- Slint's software renderer draws changed regions into a framebuffer of about 460 KB in
  PSRAM.
- The `.slint` UI also runs on the desktop against a mock backend, for working on the UI
  without flashing the board.
- Slint's royalty-free license does not cover embedded hardware. This firmware uses Slint
  under GPLv3, so if the firmware is published, it must be under GPLv3 too.

## Network path

The panel reaches the backend through the Raspberry Pi on the LAN
([0003](../../docs/decisions/0003-panel-via-raspberry-pi.md)).

## Time

The clock is set over SNTP. The panel uses a fixed home timezone from its config (a POSIX
`TZ` string, as ESP-IDF expects), not the timezone I'm in when I travel. The habit date is
its local time minus 4 hours ([0005](../../docs/decisions/0005-day-boundary-on-the-client.md)).

## Spike

One checkpoint per step:

1. Flash a known-good ESPHome or C example, to prove the hardware and get the pin map.
2. Rust ESP-IDF template: build, flash, log output.
3. Initialise the ST7701S and the RGB panel; fill the screen with one colour.
4. Slint "hello world" with GT911 touch input.
5. Wi-Fi plus an HTTP GET to the backend through the Pi.

Step 3 carries the most risk. If it fails badly, see plan B in 0004.

## Layout

Not yet created. Expected:
- `Cargo.toml`, `rust-toolchain.toml` and `sdkconfig.defaults` at the module root
- `ui/` for the `.slint` files
- a board module for the display, touch and pins
