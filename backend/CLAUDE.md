# Backend

The API and database: Python, uv, FastAPI, SQLAlchemy, Alembic, SQLite. How it is built is
in `docs/architecture.md`, and its decisions are in `docs/decisions/`.

## Rules

- **Learning module.** I write the core (models, the first endpoints, the first tests)
  myself. Explain, review and write boilerplate; implement core parts only when asked.
- **Every schema change goes through an Alembic migration.** Never change the database
  by hand. The same commit updates the ER diagram and table notes in
  `docs/architecture.md`.

## Build and test

No code yet.
