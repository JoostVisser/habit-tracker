# Architecture

The system as it is now. Each module's own `docs/architecture.md` has its details. Why
the big choices were made is in the decision records ([index](decisions/README.md)).

## Goals

- **Habit trackers that are always at hand, without the phone.** A dedicated touch panel
  at home and the watch on my wrist. A phone app may come later.
- **Learn while building.** Co-developed with AI: I write the core parts and AI reviews,
  explains and writes boilerplate. Later the project may move to mostly AI-written code.
  Learning targets:
  - FastAPI and API design
  - proper database management (ORM, migrations)
  - Rust on embedded hardware
- **Keep it small.** One user, a handful of devices. Simple solutions beat scalable ones.

## Components

```
 Pebble Round 2 ──BT──▶ phone (Tailscale) ──┐
                                            ├──▶ backend on OpenClaw server
 ESP32-4848S040 ──LAN──▶ Raspberry Pi ──────┘    (reachable over Tailscale)
                         (Tailscale)
```

| Component | Folder | Hardware | Stack | Decision |
|---|---|---|---|---|
| Backend | `backend/` | OpenClaw server | Python, uv, FastAPI, SQLAlchemy, Alembic, SQLite | [0001](../backend/docs/decisions/0001-fastapi-sqlalchemy-sqlite.md) |
| Watch app | `watch/` | Pebble Round 2 | Alloy (JavaScript) | [0002](../watch/docs/decisions/0002-alloy-on-pebble.md) |
| Display app | `display/` | Guition ESP32-4848S040 (ESP32-S3, 4" 480×480 touch) | Rust, ESP-IDF, Slint | [0004](../display/docs/decisions/0004-rust-esp-idf-slint.md) |
| LAN gateway | `infra/pi/` | Raspberry Pi on the panel's network | Reverse proxy or Tailscale subnet router | [0003](decisions/0003-panel-via-raspberry-pi.md) |

## Build order

1. Backend
2. Pebble app
3. Display app

Each one starts with a small trial run (a spike) of whatever is riskiest, before the real
build. Where possible, build thin end-to-end slices: a minimal backend that a minimal client
uses, then grow both.

## Open design questions

Raised on 2026-12-13, to discuss before building the backend:

- **Day boundary and timezone.** When does a day roll over (e.g. 4 am)? Store timestamps in
  UTC and key check-ins by local date.
- **Habit levels.** A `max_level` per habit (1 or 2, maybe more later) instead of a
  half/full flag. Check-in = `(habit, date, level)`.
- **Set, don't toggle.** Updates are idempotent, e.g. `PUT /habits/{id}/days/{date}` with a
  level, so that retries are safe. The last write wins.
- **Derived data.** Streaks and stats are computed from the check-in log, not stored.
- **Client endpoints.** Small payloads made for the watch and display, e.g. `GET /today`.
  Maybe commit the generated `openapi.json` so client work can read the API without running
  the backend.
- **Freshness.** The display polls, using a version number or ETag; maybe SSE later.
- **Authentication.** A bearer token per device. Needed at least for the LAN path (see
  [0003](decisions/0003-panel-via-raspberry-pi.md)).
- **Backups.** SQLite's backup API or Litestream; a plain file copy can miss changes still in
  the WAL file.
