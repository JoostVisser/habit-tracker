# 0005: Clients work out the habit date; the server has no timezone

- Status: accepted
- Date: 2026-12-14

## Decision

A habit day runs from 04:00 to 04:00 local time. Each client works out the habit date
itself (its local time minus 4 hours) and sends it with every request that needs one:
in the path of a check-in (`PUT /habits/{id}/days/{date}`), and as a parameter where the
server needs "today" (e.g. for the current streak). The server stores habit dates as it
receives them, and every timestamp in UTC; it knows no timezone.

- The **watch** uses its local time, which follows the phone, so it follows me when I travel.
- The **panel** uses a fixed home timezone, set in its firmware config.
- The **rollover hour (4)** is a constant in each client.

## Why

I travel a lot, so the day should follow where I am, and the watch is the device I carry.
Doing the calculation on the client keeps the server free of timezone state. The panel
stays at home and is rarely used while I travel, so a fixed timezone is enough for it.

Accepted downsides: while I travel, the watch and the panel can disagree on what "today"
is. Crossing the date line can skip a calendar date, which breaks a streak; that is rare
enough to fix by hand.

## Rejected

- One fixed timezone on the server: wrong as soon as I travel.
- The server tracks my current timezone, reported by the watch: more state on the server,
  and it only helps the panel while I'm away from it.
- The rollover hour as a server setting: an endpoint for one number that never changes.
