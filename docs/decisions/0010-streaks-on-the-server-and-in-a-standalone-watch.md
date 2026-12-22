# 0010: Resource and view endpoints; streaks also in a standalone watch app

- Status: superseded by 0013
- Date: 2026-12-18
- Supersedes: [0007](0007-resource-and-view-endpoints.md)

## Decision

The API keeps 0007's two layers:

- **Resources:** habits and their check-ins, with plain REST endpoints. Changes are state
  changes of nouns (POST, PUT, PATCH), not action endpoints such as `/check`.
- **Views:** one read-only endpoint per client screen (`/overview`, `/habits/{id}/detail`),
  shaped for a small client and built from the resources. A screen needs one request.

JSON on the wire is camelCase; the Python code stays snake_case, with pydantic's
`alias_generator` translating between them.

What changes: **clients of the backend still never compute streaks**, but a **standalone
watch app**, a later version with no backend (for the Pebble app store), may compute them
in its phone-side JavaScript. The rule then exists twice, the server's and the watch's,
and is defined by one set of cases: `backend/tests/streak_cases.json`, which both run. The
server stays the reference; a change to the rule changes the cases first.

## Why

- 0007's reasons for the layers and camelCase still hold: every watch request goes over
  Bluetooth, the phone and Tailscale, so one request per screen keeps it fast; views follow
  the screens without touching the resources; each route keeps one response shape.
- A standalone watch app has no server to ask, so it needs the rule itself.
- 0007 rejected clients computing streaks because the rule would exist twice, once in
  firmware. Shared cases as data keep the two copies from drifting, and the copy is in
  JavaScript, not the panel's firmware.

## Rejected

- Keep 0007 as it is and no standalone watch app: it rules out the app-store version.
- Backend clients computing streaks too (say, the watch after a check-in, to skip a second
  request): two sources of truth while a server is there to ask.
- One implementation for both (the server running JavaScript, or the watch calling a
  hosted rule): a second runtime on the server, or no standalone app.
- From 0007, still rejected: views folded into resources (one URL with two response
  shapes); an `?include=` / expand parameter (more machinery than one user needs); GraphQL
  (a heavy layer for two small clients with fixed screens); snake_case on the wire
  (unidiomatic in both clients).
