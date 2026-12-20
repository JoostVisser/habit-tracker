# Infra architecture

## Hosts

- **OpenClaw server:** runs the backend. Reachable over Tailscale from all devices except
  the panel. How the backend runs there (systemd unit or container) is still open.
- **Raspberry Pi:** on the same LAN as the panel and on Tailscale. It forwards the panel's
  requests to the backend ([0003](../../docs/decisions/0003-panel-via-raspberry-pi.md)).
  It does that either as a reverse proxy or as a Tailscale subnet router; still open.

The backend answers `GET /health` (200, `{"status": "ok"}`) without a token, for a host or Pi
health check.

## Paths to the backend

- Watch: Pebble ─BT→ phone (Tailscale) → server
- Display: panel ─LAN→ Raspberry Pi (Tailscale) → server
