# 0002: The Pebble app is written in Alloy

- Status: superseded by [0012](0012-c-for-the-watch.md)
- Date: 2026-12-13

## Decision

The Pebble Round 2 app is written in Alloy (JavaScript on PebbleOS). A spike comes first,
because Alloy is young. If it fails, supersede this ADR.

## Why

Alloy should be enough for a simple habit list, and it is much easier to write than
native C.

## Rejected

- Native C SDK: more work for the same result. This is the fallback if the spike fails.
