# 0006: Check-ins are levels that are set; stats are derived

- Status: accepted
- Date: 2026-12-14

## Decision

- A habit has a `max_level` (1 for done/not done, 2 for half/done, more if ever needed).
- A check-in is `(habit, date, level)` with `0 <= level <= max_level`, one per habit and
  date (the date as in [0005](0005-day-boundary-on-the-client.md)).
- Clients **set** a level with an idempotent `PUT`, never toggle it. Undoing a check-in
  sets the level to 0; the row stays, with its `updated_at`. The last write to arrive
  wins.
- Streaks and stats are **computed from the check-ins**, never stored. Any level of 1 or
  more keeps a streak going, so a half counts.

## Why

- A number covers done/not done, half/done and anything later with one column; a `CHECK`
  constraint keeps it as strict as an enum.
- Setting a level makes retries safe: sending the same request twice gives the same result.
  A toggle sent twice undoes itself.
- Keeping level-0 rows keeps their `updated_at`, which a last-write-wins rule may need to
  compare against later.
- Stored stats can drift from the check-ins they come from. Computing them is cheap for
  one user, and a changed rule then applies to all history without a migration. That
  rewrites old streaks, which is fine here.

If the watch ever queues changes while offline, add an optional `changed_at` from the
client and let the newest change win instead of the last to arrive.

## Rejected

- A half/full flag or a None/Half/Done enum: fixed at two levels.
- Toggle endpoints: not safe to retry.
- Deleting the row on undo: loses its timestamp.
- Stored streak counters: a second copy of the facts that can disagree with them.
