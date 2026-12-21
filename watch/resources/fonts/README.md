# Fonts

The watch's fonts, built by the Pebble SDK into bitmap font resources. Each family's
licence is beside its files: the SIL Open Font License 1.1 (`OFL.txt`).

## Source

From [google/fonts](https://github.com/google/fonts) at commit
`ba5b6e57f9ba58c967fbe54dafb5eaa12fcc77c9`:

| File | Source in google/fonts |
|---|---|
| `barlow-semi-condensed/BarlowSemiCondensed-SemiBold.ttf` | `ofl/barlowsemicondensed/BarlowSemiCondensed-SemiBold.ttf` |
| `barlow-semi-condensed/BarlowSemiCondensed-Bold.ttf` | `ofl/barlowsemicondensed/BarlowSemiCondensed-Bold.ttf` |
| `silkscreen/Silkscreen-Regular.ttf` | `ofl/silkscreen/Silkscreen-Regular.ttf` |

## Resources

`package.json` lists them in this order, which sets their ids; the code uses the names. The size
is the number at the end of the name. The first three are the Barlow look of the tuning overlay
(`src/c/look.h`); the Gothic look uses the system's fonts.

| Id | Resource | File | Characters |
|---|---|---|---|
| 1 | `FONT_BARLOW_SEMIBOLD_16` | BarlowSemiCondensed-SemiBold | names |
| 2 | `FONT_BARLOW_BOLD_16` | BarlowSemiCondensed-Bold | names |
| 3 | `FONT_BARLOW_BOLD_14` | BarlowSemiCondensed-Bold | names |
| 4 | `FONT_PIXEL_12` | Silkscreen-Regular | ASCII |
| 5 | `FONT_PIXEL_16` | Silkscreen-Regular | ASCII |
| 6 | `FONT_PIXEL_32` | Silkscreen-Regular | ASCII |

Characters: names take `[ -~\u00a0-\u017f\u2026]` (ASCII, Latin-1, Latin Extended-A and
"…"); the others take printable ASCII `[ -~]`.
