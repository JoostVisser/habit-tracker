# Backend

The API and database: Python, uv, FastAPI, SQLAlchemy, Alembic, SQLite. How it is built is
in `docs/architecture.md`, and its decisions are in `docs/decisions/`.

## Rules

- **Learning module.** I write the core (models, the first endpoints, the first tests)
  myself. Explain, review and write boilerplate; implement core parts only when asked.
- **Every schema change goes through an Alembic migration.** Never change the database
  by hand. The same commit updates the ER diagram and table notes in
  `docs/architecture.md`.
- **One package per feature** (`router.py`, `service.py`, `schemas.py`). A feature may import
  another feature's service, never its router; only `main.py` imports routers. Models stay in
  the shared `models.py` (Alembic reads one metadata). Detail: "Code structure" in
  `docs/architecture.md`.

## Build and test

Commands: `just backend dev|test|fmt|lint|check|migrate|new-migration|migration-status|device-create|device-list|device-revoke`
(the device recipes run `uv run habits device …` against `HABITS_DATABASE_URL`; run `migrate` first). `check` is the full
gate (lint, types, migrations applied to a temporary DB and in sync with the models, tests).

- The pre-push hook checks the working tree, not the commits being pushed: uncommitted
  changes count, and a push from a stale checkout checks old code.
- If a hook rewrites files, `git add` them and commit again; never `--no-verify`.
