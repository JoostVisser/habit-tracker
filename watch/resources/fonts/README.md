# Fonts

The watch's fonts, built by the Pebble SDK into bitmap font resources. Each family's
licence is beside its files: the SIL Open Font License 1.1 (`OFL.txt`) for all but Ubuntu Condensed,
which is under the Ubuntu Font Licence 1.0 (`UFL.txt`).

## Source

From [google/fonts](https://github.com/google/fonts) at commit
`ba5b6e57f9ba58c967fbe54dafb5eaa12fcc77c9`:

| File | Source in google/fonts |
|---|---|
| `barlow-semi-condensed/BarlowSemiCondensed-Regular.ttf` | `ofl/barlowsemicondensed/BarlowSemiCondensed-Regular.ttf` |
| `barlow-semi-condensed/BarlowSemiCondensed-SemiBold.ttf` | `ofl/barlowsemicondensed/BarlowSemiCondensed-SemiBold.ttf` |
| `barlow-semi-condensed/BarlowSemiCondensed-Bold.ttf` | `ofl/barlowsemicondensed/BarlowSemiCondensed-Bold.ttf` |
| `carlito/HabitzNames-Bold.ttf` | subset of `ofl/carlito/Carlito-Bold.ttf` |
| `jersey-20/Jersey20-Regular.ttf` | `ofl/jersey20/Jersey20-Regular.ttf` |
| `pt-sans-narrow/PT_Sans-Narrow-Web-Regular.ttf` | `ofl/ptsansnarrow/PT_Sans-Narrow-Web-Regular.ttf` |
| `pt-sans-narrow/PT_Sans-Narrow-Web-Bold.ttf` | `ofl/ptsansnarrow/PT_Sans-Narrow-Web-Bold.ttf` |
| `saira-semi-condensed/SairaSemiCondensed-SemiBold.ttf` | `ofl/sairasemicondensed/SairaSemiCondensed-SemiBold.ttf` |
| `silkscreen/Silkscreen-Regular.ttf` | `ofl/silkscreen/Silkscreen-Regular.ttf` |
| `ubuntu-condensed/UbuntuCondensed-Regular.ttf` | `ufl/ubuntucondensed/UbuntuCondensed-Regular.ttf` |

Carlito Bold is over the repo's 500 KB limit for a file, so only the characters of the names are
kept (made with fonttools 4.69.1; at 17 px every glyph is the same as the original's):

```sh
uvx --from fonttools fonttools subset Carlito-Bold.ttf --unicodes="U+0020-007E,U+00A0-017F,U+2026" \
  --layout-features='*' --hinting --glyph-names --notdef-outline --name-IDs='*' --output-file=HabitzNames-Bold.ttf
```

Its licence reserves the name "Carlito" for the unmodified font, so the font's family, full, unique
and PostScript names (name ids 1, 4, 3 and 6) were then changed to "Habitz Names".

## Resources

`package.json` lists them in this order, which sets their ids; the code uses the names. The size
is the number at the end of the name. The first twelve serve the name option of the tuning overlay
(`src/c/look.h`), beside the system's Gothic; `FONT_BARLOW_BOLD_16` is also the streak's.

| Id | Resource | File | Characters |
|---|---|---|---|
| 1 | `FONT_PT_NARROW_21` | PT_Sans-Narrow-Web-Regular | names |
| 2 | `FONT_PT_NARROW_BOLD_21` | PT_Sans-Narrow-Web-Bold | names |
| 3 | `FONT_UBUNTU_20` | UbuntuCondensed-Regular | names |
| 4 | `FONT_BARLOW_SEMIBOLD_16` | BarlowSemiCondensed-SemiBold | names |
| 5 | `FONT_BARLOW_BOLD_16` | BarlowSemiCondensed-Bold | names |
| 6 | `FONT_SAIRA_SEMIBOLD_17` | SairaSemiCondensed-SemiBold | names |
| 7 | `FONT_CARLITO_BOLD_17` | HabitzNames-Bold | names |
| 8 | `FONT_PT_NARROW_18` | PT_Sans-Narrow-Web-Regular | names |
| 9 | `FONT_PT_NARROW_BOLD_18` | PT_Sans-Narrow-Web-Bold | names |
| 10 | `FONT_BARLOW_17` | BarlowSemiCondensed-Regular | names |
| 11 | `FONT_BARLOW_BOLD_18` | BarlowSemiCondensed-Bold | names |
| 12 | `FONT_JERSEY_20` | Jersey20-Regular | names |
| 13 | `FONT_PIXEL_12` | Silkscreen-Regular | ASCII |
| 14 | `FONT_PIXEL_16` | Silkscreen-Regular | ASCII |
| 15 | `FONT_PIXEL_32` | Silkscreen-Regular | ASCII |

Characters: names take `[ -~\u00a0-\u017f\u2026]` (ASCII, Latin-1, Latin Extended-A and
"…"); the others take printable ASCII `[ -~]`.
