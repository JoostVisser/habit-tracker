# Decision records

Decision records (ADRs) keep the significant choices: what was decided, why, and what was
rejected. They stay short and are not rewritten once accepted.

## Index

### System-wide (`docs/decisions/`)

- [0003](0003-panel-via-raspberry-pi.md): The panel reaches the backend through the Raspberry Pi. Accepted.
- [0005](0005-day-boundary-on-the-client.md): Clients work out the habit date; the server has no timezone. Accepted.
- [0006](0006-check-ins-are-set-levels.md): Check-ins are levels that are set; stats are derived. Accepted.
- [0007](0007-resource-and-view-endpoints.md): Resource endpoints plus one view endpoint per screen; camelCase JSON. Superseded by 0010.
- [0008](0008-colors-are-hue-names.md): Habit colors are hue names, drawn by each client. Accepted.
- [0009](0009-errors-as-problem-details.md): Every error is RFC 9457 problem+json. Accepted.
- [0010](0010-streaks-on-the-server-and-in-a-standalone-watch.md): 0007's endpoints, plus streaks computed in a standalone watch app, kept in step by shared cases. Superseded by 0013.
- [0013](0013-streaks-on-the-watch-itself.md): 0010's endpoints; a standalone watch app computes streaks on the watch itself, in C. Superseded by 0017.
- [0017](0017-habity-has-its-own-repo.md): 0013's endpoints; the watch app, Habity, has its own repo and its own streak cases. Accepted.

### Backend (`backend/docs/decisions/`)

- [0001](../../backend/docs/decisions/0001-fastapi-sqlalchemy-sqlite.md): FastAPI, SQLAlchemy and SQLite. Accepted.
- [0011](../../backend/docs/decisions/0011-bearer-auth.md): Device bearer tokens (`ht_` + 256 random bits), stored as a plain SHA-256 hash and revoked with `revoked_at`. Accepted.

### Watch ([habity](https://github.com/JoostVisser/habity), `docs/decisions/`)

The watch app's records from before it moved to its own repo. Habity numbers its own from 0017 on,
apart from the numbers here, and lists them in
[its own index](https://github.com/JoostVisser/habity/blob/main/docs/decisions/README.md).

- [0002](https://github.com/JoostVisser/habity/blob/main/docs/decisions/0002-alloy-on-pebble.md): Alloy on the Pebble. Superseded by 0012.
- [0012](https://github.com/JoostVisser/habity/blob/main/docs/decisions/0012-c-for-the-watch.md): C on the Pebble, after a spike of both. Accepted.
- [0014](https://github.com/JoostVisser/habity/blob/main/docs/decisions/0014-backup-is-readable-text.md): The watch's backup is readable text, made and read on the phone. Accepted.
- [0015](https://github.com/JoostVisser/habity/blob/main/docs/decisions/0015-restore-on-a-second-place.md): A restored backup goes to a second place in the watch's storage, and one write switches to it. Accepted.
- [0016](https://github.com/JoostVisser/habity/blob/main/docs/decisions/0016-touch-from-raw-events.md): The watch app reads raw touch events, not the firmware's touch navigation or recognizers. Accepted.

### Display (`display/docs/decisions/`)

- [0004](../../display/docs/decisions/0004-rust-esp-idf-slint.md): Rust on ESP-IDF with Slint, on the ESP32-S3 board. Accepted.

## When to write one

Write an ADR only for a choice that:
- is hard to undo,
- affects several components, or
- someone (or an agent) might reasonably propose the opposite of later.

Everything else goes elsewhere:
- how a module is built now goes in its `docs/architecture.md`;
- rules for agents go in a `CLAUDE.md`;
- small choices go in a commit message or a code comment.

## Rules

- **Numbers are global in this repo**, across all its folders: the next one is one higher than
  the highest in the index. Habity's own numbers don't count. File name: `NNNN-short-title.md`.
- **Location:** system-wide decisions go in `docs/decisions/`. A decision that concerns
  one module goes in `<module>/docs/decisions/`. A decision that changes how modules talk
  to each other is system-wide.
- **Short by default:** the decision, why, and the options rejected, in a few lines. Add
  context and consequences only for decisions that are big and hard to undo.
- **Accepted ADRs are not rewritten.** To change a decision, write a new ADR. Set the old
  one's status to `superseded by NNNN`; the status line is the only edit allowed.
- **Statuses:**
  - `proposed`: still being discussed
  - `accepted`
  - `superseded by NNNN`
  - `deprecated`: no longer relevant, nothing replaces it
- **Keep this index up to date** when adding an ADR or changing a status.

## Template

```markdown
# NNNN: Title

- Status: accepted
- Date: YYYY-MM-DD

## Decision

What was decided, in one or two sentences.

## Why

The reasons, briefly.

## Rejected

- Option: why not.
```
