# Fonts

The watch's fonts, built by the Pebble SDK into bitmap font resources. All are under the
SIL Open Font License 1.1; each family's `OFL.txt` is beside its files.

## Source

From [google/fonts](https://github.com/google/fonts) at commit
`ba5b6e57f9ba58c967fbe54dafb5eaa12fcc77c9`, folder `ofl/<family>/`:

| File | Source in google/fonts |
|---|---|
| `barlow-semi-condensed/BarlowSemiCondensed-Regular.ttf` | `ofl/barlowsemicondensed/BarlowSemiCondensed-Regular.ttf` |
| `barlow-semi-condensed/BarlowSemiCondensed-Medium.ttf` | `ofl/barlowsemicondensed/BarlowSemiCondensed-Medium.ttf` |
| `barlow-semi-condensed/BarlowSemiCondensed-Bold.ttf` | `ofl/barlowsemicondensed/BarlowSemiCondensed-Bold.ttf` |
| `roboto-condensed/RobotoCondensed-Regular.ttf` | instance of `ofl/robotocondensed/RobotoCondensed[wght].ttf`, wght 400 |
| `roboto-condensed/RobotoCondensed-Bold.ttf` | instance of `ofl/robotocondensed/RobotoCondensed[wght].ttf`, wght 700 |
| `ibm-plex-sans-condensed/IBMPlexSansCondensed-Regular.ttf` | `ofl/ibmplexsanscondensed/IBMPlexSansCondensed-Regular.ttf` |
| `ibm-plex-sans-condensed/IBMPlexSansCondensed-Bold.ttf` | `ofl/ibmplexsanscondensed/IBMPlexSansCondensed-Bold.ttf` |
| `fira-sans-condensed/FiraSansCondensed-Regular.ttf` | `ofl/firasanscondensed/FiraSansCondensed-Regular.ttf` |
| `fira-sans-condensed/FiraSansCondensed-Bold.ttf` | `ofl/firasanscondensed/FiraSansCondensed-Bold.ttf` |
| `saira-semi-condensed/SairaSemiCondensed-Medium.ttf` | `ofl/sairasemicondensed/SairaSemiCondensed-Medium.ttf` |
| `saira-semi-condensed/SairaSemiCondensed-Bold.ttf` | `ofl/sairasemicondensed/SairaSemiCondensed-Bold.ttf` |
| `sofia-sans-condensed/SofiaSansCondensed-Regular.ttf` | instance of `ofl/sofiasanscondensed/SofiaSansCondensed[wght].ttf`, wght 400 |
| `sofia-sans-condensed/SofiaSansCondensed-Bold.ttf` | instance of `ofl/sofiasanscondensed/SofiaSansCondensed[wght].ttf`, wght 700 |
| `jersey-20/Jersey20-Regular.ttf` | `ofl/jersey20/Jersey20-Regular.ttf` |
| `silkscreen/Silkscreen-Regular.ttf` | `ofl/silkscreen/Silkscreen-Regular.ttf` |

Roboto Condensed and Sofia Sans Condensed are variable fonts in google/fonts. The static
instances were made with fonttools 4.69.1:

```sh
uvx --from fonttools fonttools varLib.instancer "RobotoCondensed[wght].ttf" wght=400 -o RobotoCondensed-Regular.ttf
uvx --from fonttools fonttools varLib.instancer "RobotoCondensed[wght].ttf" wght=700 -o RobotoCondensed-Bold.ttf
uvx --from fonttools fonttools varLib.instancer "SofiaSansCondensed[wght].ttf" wght=400 -o SofiaSansCondensed-Regular.ttf
uvx --from fonttools fonttools varLib.instancer "SofiaSansCondensed[wght].ttf" wght=700 -o SofiaSansCondensed-Bold.ttf
```

## Resources

`package.json` lists them in this order, which sets their ids; the code uses the names. The size
is the number at the end of the name. All but `FONT_PIXEL_32` serve the options of the tuning
overlay (`src/c/look.h`).

| Id | Resource | File | Characters |
|---|---|---|---|
| 1 | `FONT_BARLOW_17` | BarlowSemiCondensed-Regular | names |
| 2 | `FONT_BARLOW_BOLD_18` | BarlowSemiCondensed-Bold | names |
| 3 | `FONT_BARLOW_MEDIUM_18` | BarlowSemiCondensed-Medium | names |
| 4 | `FONT_PLEX_17` | IBMPlexSansCondensed-Regular | names |
| 5 | `FONT_PLEX_BOLD_17` | IBMPlexSansCondensed-Bold | names |
| 6 | `FONT_FIRA_18` | FiraSansCondensed-Regular | names |
| 7 | `FONT_FIRA_BOLD_18` | FiraSansCondensed-Bold | names |
| 8 | `FONT_SAIRA_MEDIUM_17` | SairaSemiCondensed-Medium | names |
| 9 | `FONT_SAIRA_BOLD_17` | SairaSemiCondensed-Bold | names |
| 10 | `FONT_ROBOTO_18` | RobotoCondensed-Regular | names |
| 11 | `FONT_ROBOTO_BOLD_18` | RobotoCondensed-Bold | names |
| 12 | `FONT_SOFIA_19` | SofiaSansCondensed-Regular | names |
| 13 | `FONT_SOFIA_BOLD_19` | SofiaSansCondensed-Bold | names |
| 14 | `FONT_JERSEY_20` | Jersey20-Regular | names |
| 15 | `FONT_BARLOW_BOLD_16` | BarlowSemiCondensed-Bold | ASCII |
| 16 | `FONT_PIXEL_10` | Silkscreen-Regular | ASCII |
| 17 | `FONT_PIXEL_12` | Silkscreen-Regular | ASCII |
| 18 | `FONT_PIXEL_16` | Silkscreen-Regular | ASCII |
| 19 | `FONT_PIXEL_32` | Silkscreen-Regular | ASCII |

Characters: names take `[ -~\u00a0-\u017f\u2026]` (ASCII, Latin-1, Latin Extended-A and
"…"); the others take printable ASCII `[ -~]`.
