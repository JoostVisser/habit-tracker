# Watch architecture

The Pebble Round 2 app, in Alloy. Why Alloy: [0002](decisions/0002-alloy-on-pebble.md).

## Network path

The watch has no internet of its own. Its requests go through the Pebble app on the phone,
so the phone needs Tailscale on to reach the backend.

## Spike: open questions

To answer before the real build:

- Can Alloy make HTTP requests on the Round 2, and how?
- What happens when the phone is out of range? Show cached data, queue changes, or refuse?
  If it queues changes, check-ins need a `changed_at` (see
  [0006](../../docs/decisions/0006-check-ins-are-set-levels.md)).
- Does the watch's local time follow the phone's timezone when I travel? The habit date is
  worked out from it ([0005](../../docs/decisions/0005-day-boundary-on-the-client.md)).
- How does a list layout work on the round screen?

## Layout

Not yet created; it follows from the spike.
