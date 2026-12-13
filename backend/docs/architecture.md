# Backend architecture

How the backend is built now. The stack choice is in
[0001](decisions/0001-fastapi-sqlalchemy-sqlite.md). Open design questions (day boundary,
levels, endpoints, authentication) are in the [system architecture](../../docs/architecture.md).

## Stack

- Python, managed with uv. The uv project lives in `backend/`, not at the repository root.
  Standalone helper scripts declare their own dependencies inline (PEP 723).
- FastAPI for the API, pydantic for request and response schemas.
- SQLAlchemy (2.0 style) for the database layer.
- SQLite as the database.

## Database

- **Migrations:** every schema change is an Alembic migration, from the first table on.
- **WAL mode:** SQLite runs with `journal_mode=WAL` and `synchronous=NORMAL`. Changes are
  appended to a separate `-wal` file first, so reads don't wait for writes.
- **Backups** must use SQLite's backup API (`sqlite3 db ".backup file"`) or Litestream. A
  plain copy of the database file can miss changes that are still in the `-wal` file.

## Layout

Not yet created. Planned:
- `src/habit_tracker/`: the app package
- `alembic/`: migrations
- `tests/`
- `scripts/`
