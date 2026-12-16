# 0008: Habit colors are hue names, drawn by each client

- Status: accepted
- Date: 2026-12-15

## Decision

A habit's color is a name from a fixed palette, not an RGB value. Each client maps every
name to the shade that looks best on its own screen. The palette:

`red` · `orange` · `yellow` · `green` · `teal` · `blue` · `purple` · `pink`

- On the wire and in the database the color is the lowercase name. The backend validates it
  against the palette; it is stored as a plain string, so adding a hue needs no migration.
- Clients need a fallback for a name they don't know, so the backend can add a hue before
  every client draws it.
- Names describe the hue, not a meaning (`teal`, not `health`).

## Why

- The Pebble draws from a small fixed palette and the panel from full color: one RGB value
  can't look right on both.
- Eight hues with a clear match among the Pebble SDK's named colors stay easy to tell apart
  on the watch. The panel takes its shades from an existing palette (Tailwind's 500 shades
  or Apple's system colors), which use the same names.

## Rejected

- RGB or hex values: right on at most one screen, and any value is allowed, including ones
  the watch can't tell apart.
- Meaning-based names: meanings change with the habits; hues don't.
- A larger palette: more names than the watch can show distinctly.
