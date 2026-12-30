# 0017: Resource and view endpoints; the watch app has its own repo and streak cases

- Status: accepted
- Date: 2026-12-30
- Supersedes: [0013](0013-streaks-on-the-watch-itself.md)

## Decision

The API keeps 0013's two layers:

- **Resources:** habits and their check-ins, with plain REST endpoints. Changes are state
  changes of nouns (POST, PUT, PATCH), not action endpoints such as `/check`.
- **Views:** one read-only endpoint per client screen (`/overview`, `/habits/{id}/detail`),
  shaped for a small client and built from the resources. A screen needs one request.

JSON on the wire is camelCase; the Python code stays snake_case, with pydantic's
`alias_generator` translating between them.

**Clients of the backend still never compute streaks.** The standalone watch app, Habity,
moves to [its own repo](https://github.com/JoostVisser/habity) and computes them on the watch, in C, by
its own rule with its own cases. The rule in `backend/tests/streak_cases.json` is the
backend's alone; the two are no longer kept equal.

## Why

- 0013's reasons for the layers and camelCase still hold.
- Pebble users can open issues on a repo that is about the watch app only, and it is the
  source link on the app's store page.
- The standalone app shares no data with the backend, so its streak rule can change on its own.

## Rejected

- Comparing the watch's copy of the cases with the backend's file from the new repo: it ties
  the two repos' changes together for an app that has no backend.
- A submodule at `watch/`: a link is enough for now.
- From 0013 and 0010, still rejected: views folded into resources, an `?include=` parameter,
  GraphQL, snake_case on the wire.
