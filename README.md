# Habit Tracker

Habit trackers that are always at hand, without reaching for the phone: a dedicated 4" ESP32
touch panel, backed by a small self-hosted API, and a Pebble Round 2 and Time 2 watch app, which
works without it.

| Folder     | What                                                                 |
| ---------- | -------------------------------------------------------------------- |
| `backend/` | API and database: Python, FastAPI, SQLAlchemy, SQLite                |
| `display/` | ESP32-4848S040 touch panel firmware: Rust, ESP-IDF, Slint            |
| `infra/`   | Raspberry Pi gateway and server setup                                |
| `docs/`    | System architecture and decisions                                    |

The watch app, Habity, has its own repo: [JoostVisser/habity](https://github.com/JoostVisser/habity).

Start with [`docs/architecture.md`](docs/architecture.md).

After cloning: `just setup` (needs uv, just and prek: `uv tool install prek`).
