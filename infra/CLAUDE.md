# Infra

Deployment and network config. How it fits together is in `docs/architecture.md`.

- `pi/`: the Raspberry Pi on the panel's LAN, which forwards to the backend
- `server/`: how the backend runs on the OpenClaw server

Never put secrets (tokens, keys) in this folder; reference them from the host instead.
