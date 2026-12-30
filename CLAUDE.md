# Habit Tracker

A personal habit tracker: a FastAPI backend with two clients, a watch app for the Pebble Round 2
and Time 2, and a dedicated ESP32 touch panel.

## Modules

- `backend/`: the API and database (Python, FastAPI, SQLAlchemy, SQLite)
- `watch/`: the Pebble Round 2 and Time 2 app (C, with a JavaScript settings page)
- `display/`: the ESP32-4848S040 touch panel firmware (Rust, ESP-IDF, Slint)
- `infra/`: deployment and network config: `pi/` (LAN gateway), `server/` (backend host)
- `docs/`: the whole system: `architecture.md`, and system-wide decisions in `decisions/`
- `briefs/`: work-package briefs for agents (Herdr)

Each module has its own `CLAUDE.md` and `docs/`. Work in a module needs the root `docs/`
and that module's `docs/` only; skip the other modules.

## Documentation

- **`docs/architecture.md` and `<module>/docs/architecture.md`** describe the system and
  each module as they are now. Update them in place when something changes.
- **ADRs (decision records)** keep the significant choices and why they were made. Read the
  index and rules in `docs/decisions/README.md` before writing one. In short:
  - Write one only for a choice that is hard to undo, affects several components, or that
    someone might reasonably propose the opposite of later.
  - Keep it short: the decision, why, and what was rejected.
  - Never rewrite an accepted ADR: supersede it with a new one.
- **Rules for agents** go in the relevant `CLAUDE.md`.

## Code

Code reads top to bottom: callers first, the helpers they call below them.

## Build and test

Run `just setup` once (installs the git hooks with prek). Run `just backend check` before pushing.
prek runs file checks (merge markers, YAML/TOML, large files, whitespace), ruff, the lock check,
gitleaks and actionlint at commit, and `just backend check` at push. CI (`.github/workflows/ci.yml`)
runs the same check, `just watch test` (Node and C tests, no Pebble SDK), the commit-stage hooks on
all files, and gitleaks over the full git history (its hook only scans staged changes). It also
builds the watch app (`watch-build`) when a PR can affect it, and on every push to `main`. The hooks
need only uv, just and prek: prek fetches its own Go toolchain for gitleaks and actionlint. Each
module's `CLAUDE.md` holds its commands.

- Spokes push a feature/<KEY>-<slug> branch (`git push -u origin spoke/<KEY>:feature/<KEY>-<slug>`)
  and open a PR; the maintainer reviews and merges; agents never merge.
- PR descriptions follow `.github/pull_request_template.md`. The implementer writes everything
  except Reviews 2 and later, which the orchestrator fills in after each review round. The
  footer's "Planned by" part is copied from the first line of the ticket's plan.
