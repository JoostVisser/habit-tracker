# Fonts

The watch's fonts, built by the Pebble SDK into bitmap font resources. All are under the
SIL Open Font License 1.1; each family's `OFL.txt` is beside its files.

## Source

From [google/fonts](https://github.com/google/fonts) at commit
`ba5b6e57f9ba58c967fbe54dafb5eaa12fcc77c9`, folder `ofl/<family>/`:

| File | Source in google/fonts |
|---|---|
| `barlow-semi-condensed/BarlowSemiCondensed-Regular.ttf` | `ofl/barlowsemicondensed/BarlowSemiCondensed-Regular.ttf` |
| `barlow-semi-condensed/BarlowSemiCondensed-Bold.ttf` | `ofl/barlowsemicondensed/BarlowSemiCondensed-Bold.ttf` |
| `roboto-condensed/RobotoCondensed-Regular.ttf` | instance of `ofl/robotocondensed/RobotoCondensed[wght].ttf`, wght 400 |
| `roboto-condensed/RobotoCondensed-Bold.ttf` | instance of `ofl/robotocondensed/RobotoCondensed[wght].ttf`, wght 700 |
| `atkinson-hyperlegible/AtkinsonHyperlegible-Regular.ttf` | `ofl/atkinsonhyperlegible/AtkinsonHyperlegible-Regular.ttf` |
| `atkinson-hyperlegible/AtkinsonHyperlegible-Bold.ttf` | `ofl/atkinsonhyperlegible/AtkinsonHyperlegible-Bold.ttf` |
| `silkscreen/Silkscreen-Regular.ttf` | `ofl/silkscreen/Silkscreen-Regular.ttf` |

Roboto Condensed is a variable font in google/fonts. The static instances were made with
fonttools 4.69.1:

```sh
uvx --from fonttools fonttools varLib.instancer "RobotoCondensed[wght].ttf" wght=400 -o RobotoCondensed-Regular.ttf
uvx --from fonttools fonttools varLib.instancer "RobotoCondensed[wght].ttf" wght=700 -o RobotoCondensed-Bold.ttf
```

## Resources

`package.json` lists them in this order, so the resource ids are fixed (both spike arms and
the real build use them). The size is the number at the end of the name.

| Id | Resource | File | Characters |
|---|---|---|---|
| 1 | `FONT_BARLOW_17` | BarlowSemiCondensed-Regular | names |
| 2 | `FONT_BARLOW_BOLD_18` | BarlowSemiCondensed-Bold | names |
| 3 | `FONT_ROBOTO_17` | RobotoCondensed-Regular | names |
| 4 | `FONT_ROBOTO_BOLD_18` | RobotoCondensed-Bold | names |
| 5 | `FONT_ATKINSON_17` | AtkinsonHyperlegible-Regular | names |
| 6 | `FONT_ATKINSON_BOLD_18` | AtkinsonHyperlegible-Bold | names |
| 7 | `FONT_PIXEL_8` | Silkscreen-Regular | pixel |
| 8 | `FONT_PIXEL_10` | Silkscreen-Regular | pixel |
| 9 | `FONT_PIXEL_12` | Silkscreen-Regular | pixel |
| 10 | `FONT_PIXEL_16` | Silkscreen-Regular | pixel |
| 11 | `FONT_PIXEL_26` | Silkscreen-Regular | pixel |
| 12 | `FONT_BARLOW_16` | BarlowSemiCondensed-Regular | names |
| 13 | `FONT_BARLOW_BOLD_17` | BarlowSemiCondensed-Bold | names |
| 14 | `FONT_BARLOW_18` | BarlowSemiCondensed-Regular | names |
| 15 | `FONT_BARLOW_BOLD_19` | BarlowSemiCondensed-Bold | names |
| 16 | `FONT_BARLOW_BOLD_12` | BarlowSemiCondensed-Bold | ASCII |
| 17 | `FONT_BARLOW_BOLD_14` | BarlowSemiCondensed-Bold | ASCII |
| 18 | `FONT_BARLOW_BOLD_16` | BarlowSemiCondensed-Bold | ASCII |
| 19 | `FONT_PIXEL_28` | Silkscreen-Regular | pixel |
| 20 | `FONT_PIXEL_32` | Silkscreen-Regular | pixel |

Characters: names take `[ -~\u00a0-\u017f\u2026]` (ASCII, Latin-1, Latin Extended-A and
"…"); the others take printable ASCII `[ -~]`. Ids 12 and up serve the options of the tuning overlay
(`src/c/look.h`).
