# 0007: Resource endpoints plus one view endpoint per screen

- Status: superseded by 0010
- Date: 2026-12-14

## Decision

The API has two layers:

- **Resources:** habits and their check-ins, with plain REST endpoints. Changes are state
  changes of nouns (POST, PUT, PATCH), not action endpoints such as `/check`.
- **Views:** one read-only endpoint per client screen (`/overview`, `/habits/{id}/detail`),
  shaped for a small client and built from the resources. A screen needs one request.

JSON on the wire is camelCase; the Python code stays snake_case, with pydantic's
`alias_generator` translating between them.

## Why

- Every watch request goes over Bluetooth, the phone and Tailscale, so one request per
  screen keeps it fast.
- Screens change more often than the data model. Views can follow them without touching
  the resources; parameters (`days`, `from`, `to`) instead of hard-coded ranges let them
  follow without a change at all.
- Each route keeps one response shape, so the OpenAPI schema the clients read stays exact.
- Streak and stats rules live once, on the server, not in both clients.
- camelCase is what the JavaScript watch app expects and what Rust's `serde` can rename
  to; each codebase stays idiomatic.

## Rejected

- Views folded into resources (`GET /habits/{id}?date=…` returning stats when a date is
  given): one URL with two response shapes.
- An `?include=` / expand parameter on resources: more machinery than one user needs.
- GraphQL: a heavy layer for two small clients with fixed screens.
- Clients computing streaks from raw check-ins: the rules would exist twice, once in
  firmware.
- snake_case on the wire: simpler, but unidiomatic in both clients.
