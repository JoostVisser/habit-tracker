# Display

Firmware for the Guition ESP32-4848S040 touch panel: Rust (with the standard library, on
ESP-IDF) and Slint. How it is built is in `docs/architecture.md`, and its decisions are in
`docs/decisions/`.

## Rules

- **Learning module (Rust).** Explain and review; implement only when asked.
- **Board-specific code (display, touch, pins) stays in its own module**, so a move to
  other hardware only means rewriting that module.

## Build and test

No code yet.
