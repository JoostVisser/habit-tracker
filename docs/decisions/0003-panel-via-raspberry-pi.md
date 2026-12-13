# 0003: The panel reaches the backend through the Raspberry Pi

- Status: accepted
- Date: 2026-12-13

## Decision

The ESP32 panel talks to a Raspberry Pi on the same LAN, and the Pi forwards to the
backend over Tailscale. There are two ways to do the forwarding: a reverse proxy on the
Pi, or the Pi as a Tailscale subnet router. That choice is still open.

## Why

The ESP32 cannot run Tailscale, and the Pi is already on both networks. This path is not
protected by Tailscale, so the API needs authentication (e.g. a bearer token per
device).

## Rejected

- Exposing the backend to the LAN directly from the server: the server is reached over
  Tailscale, not the panel's LAN.
