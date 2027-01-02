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
 Pebble watch ────BT──▶ phone (Tailscale) ──┐
                                            ├──▶ backend on OpenClaw server
 ESP32-4848S040 ──LAN──▶ Raspberry Pi ──────┘    (reachable over Tailscale)
                         (Tailscale)
```

| Component   | Folder                                          | Hardware                                            | Stack                                            | Decision                                                                                       |
| ----------- | ----------------------------------------------- | --------------------------------------------------- | ------------------------------------------------ | ---------------------------------------------------------------------------------------------- |
| Backend     | `backend/`                                      | OpenClaw server                                     | Python, uv, FastAPI, SQLAlchemy, Alembic, SQLite | [0001](../backend/docs/decisions/0001-fastapi-sqlalchemy-sqlite.md)                            |
| Watch app   | [habity](https://github.com/JoostVisser/habity) | Pebble Round 2, Pebble Time 2                       | C (Pebble SDK), JavaScript for its settings page | [0012](https://github.com/JoostVisser/habity/blob/main/docs/decisions/0012-c-for-the-watch.md) |
| Display app | `display/`                                      | Guition ESP32-4848S040 (ESP32-S3, 4" 480×480 touch) | Rust, ESP-IDF, Slint                             | [0004](../display/docs/decisions/0004-rust-esp-idf-slint.md)                                   |
| LAN gateway | `infra/pi/`                                     | Raspberry Pi on the panel's network                 | Reverse proxy or Tailscale subnet router         | [0003](decisions/0003-panel-via-raspberry-pi.md)                                               |

## Build order

1. Backend
2. Pebble app
3. Display app

Each one starts with a small trial run (a spike) of whatever is riskiest, before the real
build. Where possible, build thin end-to-end slices: a minimal backend that a minimal client
uses, then grow both.

## Design rules

- **Dates:** clients work out the habit date (rollover at 04:00 local time) and send it;
  the server has no timezone ([0005](decisions/0005-day-boundary-on-the-client.md)).
- **Check-ins:** a level per habit and date, set with an idempotent `PUT`; undo sets 0.
  Streaks and stats are computed from the check-ins, and a half keeps a streak going
  ([0006](decisions/0006-check-ins-are-set-levels.md)). The current streak counts back from
  yesterday while today has no check-in yet: today is still open. The longest streak is
  the longest such run up to `today`, over all history.
- **Where the watch's habits come from:** the standalone watch app has no backend; its habits
  are made on a settings page on the phone ([watch](https://github.com/JoostVisser/habity/blob/main/docs/architecture.md#settings)).
  Once the app has a backend, a setting chooses the source, local or remote, never both: with
  the backend chosen, its habits are the ones shown and the page's are not used.
- **Freshness:** with a backend, the watch fetches when the app opens. The panel polls on a
  timer, with an ETag (a hash of the body), so an unchanged answer is a cheap `304`. SSE may
  come later, with a version number.
- **Authentication:** a bearer token per device (`Authorization: Bearer <token>`), stored
  hashed on the server; a missing or bad token is a `401`
  ([0011](../backend/docs/decisions/0011-bearer-auth.md)).

## API

Resources, plus one view per screen ([0017](decisions/0017-habity-has-its-own-repo.md)).
JSON is camelCase. Every request carries the device's bearer token,
except `GET /health` (liveness, `{"status": "ok"}`), `/docs` and `/openapi.json`.

| Layer    | Endpoint                                      | What                                                                                                                                                                                                                                                                                                           | Used by        |
| -------- | --------------------------------------------- | -------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | -------------- |
| Resource | `GET /habits?status`                          | Habits in `status`: `active` (default), `archived` or `all`                                                                                                                                                                                                                                                    | management UI  |
| Resource | `POST /habits`                                | Create: `{"name", "maxLevel", "color"}` (`maxLevel` defaults to 1, `color` to the next in the palette); `201` with the habit; it goes to the end of the order                                                                                                                                                  | management UI  |
| Resource | `GET /habits/{habit_id}`                      | The plain habit, archived ones too                                                                                                                                                                                                                                                                             | management UI  |
| Resource | `PATCH /habits/{habit_id}`                    | Rename, change `maxLevel` or `color`, archive with `{"archived": true}`                                                                                                                                                                                                                                        | management UI  |
| Resource | `PUT /habits/order`                           | Replace the order: a JSON array of exactly the active habit ids, else `422`; returns the habits in the new order                                                                                                                                                                                               | management UI  |
| Resource | `PUT /habits/{habit_id}/check-ins/{day}`      | Set the level: `{"level"}`; `0` undoes. Returns the stored check-in `{date, level}`; clients fetch `/overview` again                                                                                                                                                                                           | short press    |
| Resource | `GET /habits/{habit_id}/check-ins?from&to`    | Check-ins in a range, both ends included, sparse: `[{date, level}]`, level 0 left out; archived habits too                                                                                                                                                                                                     | history        |
| View     | `GET /overview?today&days`                    | `{today, days, habits}`: the active habits in display order, each with name, `maxLevel`, `color`, the `level` at `today`, the last `days` levels as a dense array (`days` 7 by default, 1..366) and the current streak. ETag, `304`                                                                            | main screen    |
| View     | `GET /habits/{habit_id}/detail?today&from&to` | `{today, from, to, habit: {id, name, maxLevel, color, archivedAt}, stats: {currentStreak, longestStreak}, levels}`: the levels from `from` to `to` as a dense array (both required, at most 366 days; days after `today` show but never count) and the streaks up to `today`. Archived habits too. ETag, `304` | detail screens |

- **Dates** come from the client: in the path (`{day}`) for a check-in, as `today`
  in the query for views ([0005](decisions/0005-day-boundary-on-the-client.md)).
  A GET is described by its URL alone; no request bodies on GETs.
- **Errors** are RFC 9457 problem details: `application/problem+json` with `type`, `title`,
  `status` and `detail`; request validation errors add an `errors` list
  ([0009](decisions/0009-errors-as-problem-details.md)). A value that the parameter's
  declared type or schema rejects (`days=367`) gives a validation `422` with `errors`; a
  rule that needs more than that (other parameters, the server date, stored data) gives a
  problem with `detail` only.
- **Validation:** `level` above the habit's `maxLevel`, a `day` (or a view's `today`) more
  than one day after the server's UTC date, or a check-in on an archived habit is a `422`.
  A view's `to` may run past `today`. The day bound is loose on purpose: with the 04:00
  rollover, no client's date is further ahead, whatever its time zone. Past days are
  allowed, so a missed day can be fixed. No client does that through the API yet: the watch
  app offers it, on its own storage.
- **Levels are capped when read.** Lowering `maxLevel` leaves stored check-ins alone;
  every response shows `min(level, maxLevel)`, so raising it again restores them.
- **Order:** the active habits in `GET /habits` (any `status`) and the views are in display
  order; clients never see a position number. Only `PUT /habits/order` changes it, so no
  request quietly moves other habits. New and unarchived habits go to the end.
- **Color** is a name from a small fixed palette (e.g. `"blue"`), not an RGB value: each
  client draws each name in whatever looks best on its screen, and needs a fallback for a
  name it doesn't know. The palette is `red`, `orange`, `yellow`, `green`, `teal`, `blue`,
  `purple`, `pink` ([0008](decisions/0008-colors-are-hue-names.md)).
- **Archiving** is a soft delete: the habit and its check-ins stay, and it drops out of
  `GET /habits` and `/overview` (the detail view still serves it, with `archivedAt`).
  `GET /habits?status=archived` lists the archived habits, most recently archived first;
  `status=all` lists the active habits, then the archived ones.
  There is no `DELETE`.
- **No client screen for creating habits in the backend yet:** until there is one, FastAPI's
  `/docs` page is the management UI. It needs a device token in its Authorize field (Scalar's
  auth field), made with `just backend device-create <name>`.

## Open design questions

- **`openapi.json` in the repo?** Committing the generated schema lets client work read
  the API without running the backend.
- **Panel→Pi encryption.** The LAN leg is outside Tailscale, so the panel's token travels
  in plain HTTP unless the Pi serves HTTPS. Accept that on a home LAN, or not?

## Later

- **Backups** (should-have): SQLite's backup API or Litestream; a plain file copy can miss
  changes still in the WAL file.
- **Streak allowing single skip days** (no two misses in a row; needs a better name).
- **Changelog or release notes.**
