# 0001: Backend in Python with FastAPI, SQLAlchemy and SQLite

- Status: accepted
- Date: 2026-12-13

## Decision

The backend is Python (uv, pydantic) with FastAPI for the API, SQLAlchemy as the ORM, and
SQLite as the database. Schema changes go through Alembic.

## Why

- Python is well known to me, and speed is not a bottleneck.
- It is a chance to learn FastAPI, API design and proper database management.
- SQLite is plenty for one user and a handful of devices, and there is no server to run.

## Rejected

- Rust backend: speed doesn't matter here, and the Rust learning goes to the display.
- A database server (e.g. Postgres): unnecessary for one user.
