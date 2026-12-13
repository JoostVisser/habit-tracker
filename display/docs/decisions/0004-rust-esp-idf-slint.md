# 0004: Display firmware in Rust on ESP-IDF with Slint, on the ESP32-S3 board

- Status: accepted
- Date: 2026-12-13

## Decision

The display firmware is Rust with the standard library on ESP-IDF (`esp-idf-svc`), with
Slint for the UI, on the Guition ESP32-4848S040 already owned. Board-specific code
(display, touch, pins) stays in its own module.

## Why

- Learning Rust is a goal of the project.
- ESP-IDF solves the hard hardware problems, and they are proven there:
  - the RGB panel driver, with bounce buffers against PSRAM screen drift
  - drivers for the ST7701S and GT911
  - Wi-Fi, HTTP and TLS
- What is left to write in Rust is the glue to these components, which is a manageable
  amount of Rust to learn on.
- Slint's UI runs on the desktop too, so the UI can be iterated on without flashing.

## Rejected

- **Bare-metal Rust (`esp-hal`, embassy):** the purest Rust, but its RGB panel, networking
  and TLS support are younger. Expect to fight the platform more than build the app. It is
  a good follow-up project.
- **C + LVGL, or ESPHome + LVGL:** ready-made configs exist for this board, but it doesn't
  serve the goal of learning Rust. This is the fallback if Rust fails.
- **An ESP32-P4 board (now):** better graphics hardware (MIPI-DSI, a 2D accelerator, upstream
  Rust toolchain). But it is less proven in Rust, and its Wi-Fi goes through an ESP32-C6
  co-processor, which is unverified from Rust. It is plan B if the spike fails on the
  S3's display.

## Consequences

- The Slint firmware is GPLv3 if it is ever published, because Slint's royalty-free license
  excludes embedded hardware.
- Building needs Espressif's Xtensa Rust toolchain (`espup`) and a C toolchain for ESP-IDF.
