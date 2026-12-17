# Art harness reference

`tools/art/art --project <folder> <command>`. The launcher is Python 3 with Pillow and numpy through a Nix
shebang; Nix is the only prerequisite. stdout carries the result (JSON or a path), stderr the messages.
Exit codes: 0 pass, 2 input or usage error, 3 a check failed.

## Commands

| Command | What it does | Output |
|---|---|---|
| `ingest` | Copies the dumped 1x frames named in `project.toml` into `base/`; refuses alpha other than 0 and 255 | `base/*.png`, `out/base-text/<id>.txt`, `out/ingest.json` |
| `label-seed <frame> [--like <frame>] [--force]` | First label guess from the recipe's `[seed]` rules; `--like` copies corrected labels where a 3x3 patch of 1x pixels is the same under the best shift | `frames/<id>.toml` |
| `show <frame>` | Base colour letters beside the labels, with row and column numbers | text |
| `set-row <frame> <row> <letters>` | Replaces one label row; the width must match | the row |
| `render [frames]` | Paints frames | `out/render/<id>_<2x>_<2y>.png` |
| `check [frames]` | Every guardrail on every labelled frame | `out/check/report.json`, summary on stderr |
| `check <frame> --png <file>` | Picture checks on an outside PNG for that base (an earlier attempt) | JSON on stdout |
| `look [frames] [--scale N]` | Looking sheet and 10x view per frame | `out/look/<id>.png`, `out/look/<id>-big.png` |
| `sheet [--scale N]` | NES, first try (`[paths] first_try`) and harness frame at equal scale | `sheet.png` |
| `gif [anims] [--scale N]` | Animation of the harness frames and of the NES frames at the hold lengths, and a strip | `out/gif/<anim>-harness.gif`, `-nes.gif`, `-strip.png` |
| `mock [frames] [--nes] [--scale N]` | The frame in the dumped room | `out/mock/<id>.png` |
| `pack` | Runs `check`; copies only passing frames; removes the pack file of a failed frame | `pack/mod.toml`, `pack/sprites@2x/<group>/<id>_<2x>_<2y>.png` |

## Project folder

```
project.toml   frames, paths, animations, references, room, pack fields, limits
recipe.toml    how every frame is painted
frames/<id>.toml   labels, landmarks, patches of one frame
base/          the 1x frames (from ingest)
out/           render, check, look, gif, mock
pack/          the mod
sheet.png
```

### project.toml

```toml
frames = ["04_12_20", "05_12_20"]      # dump names: <hex id>_<anchor x>_<anchor y>
[paths]
dump = "../art/dump/raw/sprites/00"     # where ingest reads
first_try = "../art/pack/sprites@2x/00" # optional, for sheet
[anims.walk]
frames = ["05", "06", "07", "06"]
hold = [8, 8, 8, 8]                     # game frames at 60 Hz per picture
[refs]
large = { path = "../refs/ref3.png", crop = [x, y, w, h] }
[room]
tilemap = "..."; tiles = "..."; at = [x, y]   # the anchor's place in 1x room pixels
air = ["08"]; air_rise = 20
[pack]
group = "00"; id = "..."; name = "..."      # also version, author, description, game, prg_sha256
[limits]                                    # overrides, see Checks
```

### frames/<id>.toml

```toml
labels = """
...HHHH...        # one letter per 1x pixel, '.' = transparent; must cover the base exactly
"""
[landmarks]        # optional, 1x pixels; overrides a landmark the recipe derives
spec = [2, 16]
[absent]           # a required part or stamp that this frame does not show, with the reason
Q = "the head is turned away"
[flex]             # a rigid part that differs from the reference frame here, with the reason
K = "the beak is open in the jump"
[[label_patch]]    # 2x label pixels: a letter, '.' to clear, space to keep
at = [28, 31]
rows = ["O"]
why = "JAGGIES at 28,32"
[[patch]]          # 2x colour pixels: a [legend] letter, '.' to clear, space to keep
at = [10, 20]
rows = ["kk"]
why = "..."
```

### recipe.toml

```toml
order = "NGAC..."            # every label letter, front to back
[light]
dir = [-0.55, -0.65, 0.52]   # towards the light: x left, y up, z to the viewer
[palette]                    # every colour a frame may use
ink = "#14121f"
[legend]                     # letters for stamps and colour patches
k = "ink"
[materials.coat]
labels = "C"                 # the letters this material paints
form = "coat"                # letters with one form share a light field (default: the material name)
ramp = ["blue_d", "blue", "blue_l"]   # dark to light
steps = [0.3, 0.78]          # chord position where the tone changes (0 far edge, 1 lit edge)
shade = "chord"              # or "flat" with flat_tone = <ramp index>
light_max = 99               # lit tones reach at most this far from the lit edge, art px
shadow_max = 99
outline = "ink"              # colour on the silhouette edge
line = "blue_d"              # colour of the line drawn on this part where a part in front meets it
edge = true                  # false: this part draws no line on the parts behind it
edge_color = ""              # the line this part draws on parts behind it; "" = their own `line`
[[shadow]]                   # a part shades the part under it
from = "R"; onto = "FE"; dx = 0; dy = 1; n = 2; drop = 1
[landmarks]                  # derived per frame from the 2x label map
spec = "topleft:Q"           # centroid | left | right | top | bottom | topleft | topright | bottomleft | bottomright
[stamps.spectacles]
on = "spec"; offset = [0, 0]
rows = ["wwlllwwwl", "wwlllwwwl", "llllllll "]   # legend letters, space = keep
clip = true                  # only on opaque pixels
[required]
parts = "HBRFEPKQCZ"; stamps = ["spectacles"]
[rigid]
parts = "HBRFEePKQ"; reference = "04"
[volume]
torso = "CAOU"
[seed]
rules = [ { color = "#ffffff", label = "F", y = [5, 13] } ]   # y: rows below the figure's top; ay: rows from the anchor; x
```

How shading works: for each form, a ray goes from the pixel towards the light and one away from it, until
each leaves the form (a part in front, up to 3 art px wide, does not stop the ray). The pixel's place on
that chord picks the ramp tone. Small and large parts therefore both read as one lit volume. Lone tone
pixels are absorbed. Features 2 art px thick or less keep a fill pixel: only their far side gets the outline.

## Checks

Limits are in `project.toml [limits]`; the defaults are in `duckart/project.py`. Checks marked P also run
on an outside PNG.

| Reason code | Measures | Default limit |
|---|---|---|
| `CANVAS_NOT_2X` P | Canvas size against twice the 1x frame (the file name doubles the anchor) | equal |
| `FEET_OFF_LINE` P | Lowest opaque row against the doubled lowest row of the 1x frame | 0 px |
| `ALPHA_NOT_BINARY` P | Alpha values in the file | 0 and 255 only |
| `COLOR_OUTSIDE_PALETTE` | Opaque colours that the recipe palette lacks | none |
| `TOO_MANY_COLORS` P | Opaque colours in the frame | `colors_max` 32 |
| `SILHOUETTE_IOU_LOW` P | Overlap (IoU) of the opaque mask with the Scale2x base | `iou_min` 0.94 |
| `SILHOUETTE_OUTSIDE` P | Opaque pixels more than `outside_tolerance` (1) art px outside the nearest-2x base | `outside_px_max` 0 |
| `SILHOUETTE_HOLES` P | Transparent pixels more than 2 art px inside the nearest-2x base | 0 |
| `JAGGIES` P | Places on the four outer profiles where run lengths go up, down, up on a 1-pixel staircase | `jaggies_max` 0 |
| `ORPHAN_PIXELS` P | Pixels with no same-colour 8-neighbour; stamp and patch pixels exempt | `orphans_max` 0 |
| `OUTLINE_OPEN` | Silhouette edge pixels that are not an outline colour; thin features exempt | `outline_open_max` 0 |
| `OUTLINE_THICK` | 2x2 blocks of outline colour on the silhouette edge | `outline_thick_max` 0 |
| `BANDING` | Pixels in 1-pixel-wide tone bands, 4 or more long, between a darker and a lighter tone | `band_px_max` 0 |
| `PILLOW_SHADING` | Per shaded piece of `pillow_form_px` (60) or more: mean ramp step of the half facing the light minus the other half | `pillow_min` 0.15 |
| `PART_MISSING` | Required part letters with fewer than `part_min_px` (2) art px | none |
| `STAMP_MISSING` | Required stamps: share of the stamp's pixels in the final picture | `stamp_intact_min` 0.9 |
| `TOO_MANY_PATCH_PIXELS` | Hand-typed pixels of the frame (label and colour patches) | `patch_px_max` 24 |
| `RIGID_PART_DRIFT` | Rigid parts against the reference frame: area change, shift inside the rigid group | `rigid_area_tol` 0.10, `rigid_shift_max` 1 px |
| `VOLUME_DRIFT` | Neighbouring animation frames: area change of each `[volume]` group; area ratio of the whole figure against the same ratio of the 1x frames | `volume_area_tol` 0.35, `volume_total_tol` 0.05 |
| `NOT_DETERMINISTIC` | Two renders from the same inputs give the same PNG bytes | equal |
| `RENDER_STALE` | `out/render` holds the PNG that the current labels and recipe give | equal |

Label errors stop the render before any check: a base pixel without a label, a label on a transparent
pixel, a `?`, a letter in no material, a wrong row width.

## Code

| File | Owns |
|---|---|
| `art` | Launcher (Nix shebang) |
| `duckart/project.py` | Project folder, limits, ingest |
| `duckart/labels.py` | Frame files, validation, seeding, text view |
| `duckart/recipe.py` | Recipe parsing and its errors |
| `duckart/scale.py` | Nearest 2x and Scale2x on integer maps |
| `duckart/paint.py` | The painter |
| `duckart/checks.py` | The guardrails |
| `duckart/look.py` | Looking tools |
| `duckart/run.py` | Render, check, report, pack |
| `duckart/cli.py` | Commands |
| `tests/` | pytest on synthetic sprites; `tests/run.sh` |

## What came from where

- schlessera/semantic-sprite-skinning: the template as a semantic rig (one label per pixel); one recipe
  painted on all frames; reading text views beside pictures; a row-rewrite command instead of string
  search; later-wins and order pitfalls turned into parse errors; copy labels between frames where the
  template pixels match (its head tracking); a looking sheet after every change; "human complaints
  outrank the score". Not taken: its similarity score against a mockup (there is no mockup here, and its
  notes say the score rewards speckle).
- loonghao/pixel-pipeline: stable SCREAMING_SNAKE reason codes; exit codes by status; JSON on stdout
  and logs on stderr; outline derived from the body mask, never drawn by hand; orphan absorption and a
  jaggy rule as deterministic passes; refusal instead of a silent pass. Not taken: its converter from
  illustrations (there is no source illustration), its Oklab quantiser, its Aseprite plug-in.
