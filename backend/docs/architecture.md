# Backend architecture

How the backend is built now. The stack choice is in
[0001](decisions/0001-fastapi-sqlalchemy-sqlite.md). The rules every component shares (dates,
check-ins, freshness, authentication) and the open questions are in the
[system architecture](../../docs/architecture.md).

## Stack

- Python, managed with uv. The uv project lives in `backend/`, not at the repository root.
  Standalone helper scripts declare their own dependencies inline (PEP 723).
- FastAPI for the API, pydantic for request and response schemas. The schemas use an
  `alias_generator` so the JSON is camelCase while the Python stays snake_case
  ([0010](../../docs/decisions/0010-streaks-on-the-server-and-in-a-standalone-watch.md)).
- SQLAlchemy (2.0 style) for the database layer.
- SQLite as the database.

## Database

### Tables

Every column is `NOT NULL` unless marked `"nullable"`. Update this diagram in the same
commit as the migration that changes the schema.

```mermaid
erDiagram
    habit ||--o{ check_in : has
    habit {
        int id PK
        string name
        int max_level "CHECK >= 1"
        int display_order
        string color
        datetime created_at
        datetime updated_at
        datetime archived_at "nullable"
    }
    check_in {
        int habit_id PK, FK
        date check_in_date PK
        int level "CHECK >= 0"
        datetime created_at
        datetime updated_at
    }
    device {
        int id PK
        string name "unique among active"
        string device_token_hash UK
        datetime created_at
        datetime updated_at
        datetime revoked_at "nullable"
    }
```

- **Ids are integers, not UUIDs:** one database and no client creates ids offline, so
  UUIDs would only make URLs and watch payloads longer. In SQLite an `INTEGER PRIMARY KEY`
  is the table's own row id, the fastest key there is.
- **`habit`:** `id` (integer primary key), `name`, `max_level`, `display_order`, `color`,
  `created_at`, `updated_at`, `archived_at` (nullable: set means archived). Only
  `archived_at` may be null.
- **`check_in`:** the current state only, one row per habit and day, overwritten on each
  `PUT` ([0006](../../docs/decisions/0006-check-ins-are-set-levels.md)). Primary key
  `(habit_id, check_in_date)`, with `habit_id` first so it also serves "check-ins of a
  habit between two dates". Plus `level`, `created_at` and `updated_at`.
- **`device`:** one row per client (the watch, the panel) that may call the API: `id`, `name`,
  `device_token_hash` (the SHA-256 hex of its token; never the token), `created_at`,
  `updated_at`, `revoked_at` (nullable: set means revoked; the row stays as history). Names are
  unique among active devices only (partial unique index `uq_device_name_active`, `WHERE
  revoked_at IS NULL`); the hash is unique. No link to the other tables.
- **Constraints:** `CHECK (max_level >= 1)` and `CHECK (level >= 0)`. A SQLite `CHECK`
  can't look at another table, so `level <= max_level` is checked by the API on write;
  reads cap the level instead.
- **Order:** `display_order` is renumbered 0..n-1 by `PUT /habits/order`, in one
  transaction. No unique constraint on it: SQLite checks uniqueness row by row during an
  `UPDATE`, so renumbering would collide halfway. Sort by `display_order, created_at, id`.
- **Timestamps** are UTC. SQLite has no timezone type: `UtcDateTime` stores them as naive
  UTC and reads them back UTC-aware, so the JSON ends in `Z`.
- **The `PUT` on a check-in** is an upsert: `INSERT … ON CONFLICT (habit_id, check_in_date)
  DO UPDATE`, one statement, so two `PUT`s at once can't both insert. A core statement
  skips the ORM's `onupdate`, so it sets `updated_at` itself. The level is stored as sent
  and capped on read.
- **Reads in one SELECT:** sqlite3 sends no `BEGIN` for a `SELECT` and `db.py` doesn't
  change that, so two queries in one request can see different states. `/overview`, the
  detail view and the check-ins list each come from one statement, so `max_level`, the
  levels and the streaks agree; the detail view's one statement also gives the habit (a
  404 when it has no row). The overview's and the detail view's conditions on `check_in`
  sit in the outer join's `ON`, so a habit without check-ins still gets its row.

### Running

- **Migrations:** every schema change is an Alembic migration, from the first table on,
  in `migrations/versions/YYYY/MM/`.
- **Local database:** `data/habits.db`, gitignored. It and `.env` resolve from the working
  directory, so commands run from `backend/`; a deployment sets an absolute
  `HABITS_DATABASE_URL`.
- **WAL mode:** SQLite runs with `journal_mode=WAL` and `synchronous=NORMAL`. Changes are
  appended to a separate `-wal` file first, so reads don't wait for writes.
- **Backups** must use SQLite's backup API (`sqlite3 db ".backup file"`) or Litestream. A
  plain copy of the database file can miss changes that are still in the `-wal` file.

## Authentication

Every API route needs a device's bearer token
([0011](decisions/0011-bearer-auth.md)).

- **Tokens:** `ht_` + `secrets.token_urlsafe(32)` (256 random bits), shown once when the device
  is made (`just backend device-create <name>`) and stored only as a plain SHA-256 hex digest. A
  random 256-bit token can't be guessed, so a slow, salted hash would add nothing, and a fast,
  deterministic one lets the lookup be one indexed `WHERE device_token_hash = ? AND revoked_at IS
  NULL`: no secret is ever compared in Python. `.gitleaks.toml` flags a committed token.
- **The check:** `device/auth.py`'s `require_device` reads the header with `HTTPBearer(auto_error=False)`
  and raises `UnauthorizedError` for a missing header, another scheme, an unknown or a revoked
  token, all with one detail. `main` turns it into a problem+json `401` with `WWW-Authenticate:
  Bearer`.
- **Where it applies:** `main` includes every feature router into one protected parent router
  (`auth_router`, `dependencies=[Depends(require_device)]`), and that into `app`. Only `/docs`,
  `/openapi.json` and `/health` sit on `app` itself, open. A new router goes into `auth_router`;
  `tests/test_auth_coverage.py` fails when a route answers without a token.
- **Health:** `GET /health` is liveness only (`{"status": "ok"}`, no database) and is left out of
  the OpenAPI schema.
- **OpenAPI:** `HTTPBearer` adds the `HTTPBearer` security scheme (Scalar's Authorize field) and
  `auth_router` documents the `401` on every protected operation, as a `Problem`.
- **Devices:** made, listed and revoked from the command line (`cli.py`, a typer app installed
  as `habits`; `just backend device-create|device-list|device-revoke`), never over HTTP. The CLI
  uses `HABITS_DATABASE_URL`, so on the server it writes the real database.

## Tests

- **Migrated schema:** `tests/conftest.py` builds a template database with `alembic upgrade
  head` once per test session and copies it per test, so tests run on the schema the
  migrations make, CHECK constraints included (`alembic check` doesn't compare those).
- **Per-test engine:** each copy is opened with `create_db_engine`, so the pragmas
  (`foreign_keys`, WAL) are on as in the app.
- **Overrides:** the app gets its engine from the `get_engine` dependency (built on first
  use and cached, nothing at import). The `client` fixture overrides `get_engine`, so
  requests and the `session` fixture share the test database. It also makes a device and
  sends its token on every request, so the real auth check always runs (never overridden);
  `unauthorized_client` sends none, for the 401 tests.
- **No real database:** the suite never uses the developer's `HABITS_DATABASE_URL`; Alembic takes the
  template's URL from `sqlalchemy.url` in its config.
- **Helpers:** `tests/` is a package; plain helpers are modules imported as `tests.<module>`
  (`assertions`, `clock`, `factories`, `migrations`, `streak_cases`), fixtures live in `conftest.py`.
  pytest runs in importlib mode, so test files never import each other or `conftest`.
- **Feature tests** live in `tests/<feature>/` (packages, so importlib mode names them
  `tests.<feature>.test_*`); helpers, fixtures and the cross-cutting tests stay at the top.
- **Streak cases as data:** `tests/streak_cases.json` holds the streak rule as cases ("these
  check-ins and maxLevel, this `today`, this streak and longest streak"), with check-ins in
  the API's camelCase `{date, level}` shape. `test_streaks.py` runs them against
  `streaks.py`, `overview/test_overview.py` through `/overview` and `detail/test_detail.py`
  through `/habits/{habit_id}/detail`; a standalone watch app's JS copy of the rule runs the same file
  ([0010](../../docs/decisions/0010-streaks-on-the-server-and-in-a-standalone-watch.md)).
- **Server clock:** the check-in `PUT` and the views get the server's date from the
  `clock.server_today` dependency (for the bound on a client's day); tests override it,
  never the real clock, with the `conftest.fixed_server_date` fixture (2026-12-18,
  `tests.clock.SERVER_TODAY`).

## Code structure

The app package is `src/habit_tracker_api/`.

- **One package per feature:** `habits/`, `check_ins/`, `overview/`, `detail/`, each with `router.py`
  (thin: validates with its `schemas.py` and calls its `service.py`), `service.py` (the rules;
  raises `NotFoundError` or `UnprocessableError`) and `schemas.py`.
- **`device/`** has no router or schemas (devices aren't managed over HTTP): `service.py` (tokens,
  create, revoke, list) and `auth.py` (`require_device`, which `main` puts on the protected
  router). `cli.py`, at the top, is the `habits` command line; it calls `device.service`.
- **Shared at the top:** `models.py` (one metadata for Alembic), `schemas.py` (the `Schema`
  base, `Problem`), `db.py`, `errors.py` (`UnauthorizedError` too), `config.py`, `streaks.py`, `clock.py`
  (the server's UTC date, the bound on a client's day, the from/to check and `MAX_DAYS`),
  and `etag.py` (the views' ETag, the SHA-256 of the body, the `304` on a matching
  `If-None-Match`, and the `200`/`304` docs both views share).
- **Imports go one way:** a feature imports shared modules and, where needed, another
  feature's service (from `habits.service`: `get_habit`, and the `is_active` filter), never
  its router; only `main` imports routers, and it turns those errors, and FastAPI's own, into
  problem+json.
- **`streaks.py` is pure:** levels and streaks from (day, level) pairs, no database or
  FastAPI, so the rule is tested on its own.
