# 0013: Resource and view endpoints; the standalone watch app computes streaks on the watch

- Status: superseded by 0017
- Date: 2026-12-22
- Supersedes: [0010](0010-streaks-on-the-server-and-in-a-standalone-watch.md)

## Decision

The API keeps 0010's two layers:

- **Resources:** habits and their check-ins, with plain REST endpoints. Changes are state
  changes of nouns (POST, PUT, PATCH), not action endpoints such as `/check`.
- **Views:** one read-only endpoint per client screen (`/overview`, `/habits/{id}/detail`),
  shaped for a small client and built from the resources. A screen needs one request.

JSON on the wire is camelCase; the Python code stays snake_case, with pydantic's
`alias_generator` translating between them.

**Clients of the backend still never compute streaks.** What changes is where a **standalone
watch app**, one with no backend, computes them: on the watch itself, in C, no longer in its
phone-side JavaScript. The rule still exists twice and is still defined by one set of cases,
`backend/tests/streak_cases.json`. The watch tests run a copy inside `watch/`, which a test
keeps equal. The server stays the reference; a change to the rule changes the cases first.

## Why

- 0010's reasons for the layers, camelCase and shared cases still hold.
- The standalone app keeps its days on the watch and works without the phone, so the streak
  has to be computed where the days are.
- A copy of the cases keeps `watch/` free of paths outside it, so it can move to a repository
  of its own. At that move we decide: either compare the copy with the backend's file from
  there, or let the watch app have its own streak rule.

## Rejected

- Streaks in the phone's JavaScript (0010): with the phone away there is nothing to show, and
  every check-in would cross Bluetooth twice.
- No standalone app, or backend clients computing streaks too: rejected in 0010, for the same
  reasons now.
- From 0010, still rejected: views folded into resources, an `?include=` parameter, GraphQL,
  snake_case on the wire.
