# 0009: Errors are RFC 9457 problem details

- Status: accepted
- Date: 2026-12-17

## Decision

Every error response (4xx and 5xx) is `application/problem+json` (RFC 9457) with `type`,
`title`, `status` and `detail`. `type` is `about:blank`, so `title` is the HTTP status phrase;
`detail` is a sentence for people. Request validation errors add an `errors` list (`loc`,
`msg`, `type`), without the request values. Written by our own handlers, no library.

## Why

- One shape for every error and status, so each client has one error parser: our own errors,
  FastAPI's (unknown route, wrong method) and validation failures look alike.
- A published standard instead of a home-made shape.
- Cheap now: no client reads errors yet.

## Rejected

- FastAPI's default `{"detail": ...}`: `detail` is a string for most errors but a list for
  validation errors, so a `422` has two shapes.
- A library (such as fastapi-problem): more than four small handlers need.
