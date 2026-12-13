# Watch architecture

The Pebble Round 2 app, in Alloy. Why Alloy: [0002](decisions/0002-alloy-on-pebble.md).

## Network path

The watch has no internet of its own. Its requests go through the Pebble app on the phone,
so the phone needs Tailscale on to reach the backend.

## Spike: open questions

To answer before the real build:

- Can Alloy make HTTP requests on the Round 2, and how?
- What happens when the phone is out of range? Show cached data, queue changes, or refuse?
- How does a list layout work on the round screen?

## Layout

Not yet created; it follows from the spike.
