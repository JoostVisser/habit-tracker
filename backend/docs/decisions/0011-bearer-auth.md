# 0011: Use bearer tokens for authentication, with a SHA-256 hash

- Status: accepted
- Date: 2026-12-19

## Decision

The decision is to generate Bearer tokens for authentication, so we can provide unique tokens for
all my devices. The tokens will be stored as a SHA-256 hash, without any pepper. The bearer tokens
will be generated using `secrets.token_urlsafe(32)` (256 bits) and looked up by their hash.

All tokens will be prefixed with `ht_` so it's easy for me to recognize that these are bearer tokens
from this app, and gitleaks (`.gitleaks.toml`) can find a leaked one.

A device is revoked by setting `revoked_at`, not by deleting its row, so the history stays. Lookups
only match devices with `revoked_at IS NULL`, and names are unique among active devices only (a
partial unique index), so a revoked device's name can be reused.

## Why

- Provides security per device
- Can retract access to devices per token if necessary
- Leaked database doesn't give the original token


## Rejected

- Use a password hashing algorithm like bcrypt or argon2. Since the tokens are randomly generated
  and high-entropy, just a hash suffices in terms of security and bcrypt or argon2 are relatively
  slow in comparison.
- Use a pepper. Provides a little extra security, but extra hassle as well, so for now the trade-off
  is not worth it. It can also be added in the future.
- Delete a revoked device's row. Simpler lookups, but the record of the device is lost.
