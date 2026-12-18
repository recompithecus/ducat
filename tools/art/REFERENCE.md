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
| `sheet [--scale N]` | NES, each `[sheet] columns` folder (earlier attempts) and this render at equal scale | `sheet.png` |
| `measure` | Ratios of each reference from the marks in `project.toml`, and their mean; ruler pictures with the marks drawn | `out/ref/measure.json`, `out/ref/<name>.png` |
| `parts [--scale N]` | Every library part and variant painted alone, beside the reference crops | `parts.png`, `head.png` |
| `gif [anims] [--scale N]` | Animation of the harness frames, of the NES frames, and of both side by side, at the hold lengths; strips | `out/gif/<anim>-harness.gif`, `-nes.gif`, `-both.gif`, `-strip.png`, `-both-strip.png` |
| `mock [frames] [--nes] [--scale N]` | The frame in the dumped room | `out/mock/<id>.png` |
| `pack` | Renders, runs `check`; copies only passing frames; removes the pack file of a failed frame | `pack/mod.toml`, `pack/sprites@<scale>x/<group>/<id>_<x>_<y>.png` (anchor in art pixels) |
| `style <png>...` | Measures a style target in the recipe's `[style.families]`: share of the silhouette edge in ink and in the lightest tone of a family, tones per family, colours, lone pixels; and the range over the files | JSON |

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
scale = 2                               # art pixels per game pixel: 2 (default) or 1.5; see "Scale 1.5"
frames = ["04_12_20", "05_12_20"]      # dump names: <hex id>_<anchor x>_<anchor y>
[canvas]
pad = [3, 4, 3, 0]                      # 1x pixels added left, top, right, bottom; the file-name anchor grows with it
[sheet]
this = "round 2"                        # caption of this render
columns = [ { name = "first try", path = "../art/pack/sprites@2x/00" } ]
[paths]
dump = "../art/dump/raw/sprites/00"     # where ingest reads
[anims.walk]
frames = ["05", "06", "07", "06"]
hold = [8, 8, 8, 8]                     # game frames at 60 Hz per picture
[refs.large]
path = "../refs/ref3.png"
crop = [x, y, w, h]
[refs.large.marks]                      # reference pixels, read off out/ref/large.png; for `measure`
head_top = 22                           # also head_bottom, torso_top, torso_bottom, feet_bottom,
head_left = 172                         # head_right, torso_left, torso_right, feet_left, feet_right, foot_left, foot_right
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
[landmarks]        # 1x pixels of the dumped frame: where the game puts things
beak = [1, 17.5]
foot_near = [5.5, 31.5]
[[place]]          # rig frames: placements back to front
part = "head"
name = "head"      # default: the part's name; must be unique in the frame
on = "beak"        # the pivot goes on this NES landmark or on "<placement>.<point>" (+ offset = [dx, dy]) ...
# at = [8, 43]     # ... or on this point, art pixels of the dumped 2x canvas
variant = "open"   # optional, a variant the part declares
flip = false       # mirror left-right
rot = 0            # 0, 90, 180, 270 clockwise; nothing else
[absent]           # a required part, placement or stamp that this frame does not show, with the reason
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
detail = false               # true: a deliberate single pixel (glint, button); the speck pass and ORPHAN_PIXELS skip it
[[shadow]]                   # a part shades the part under it
from = "R"; onto = "FE"; dx = 0; dy = 1; n = 2; drop = 1
[landmarks]                  # derived per frame from the 2x label map
spec = "topleft:Q"           # centroid | left | right | top | bottom | topleft | topright | bottomleft | bottomright
[stamps.spectacles]
on = "spec"; offset = [0, 0]
rows = ["wwlllwwwl", "wwlllwwwl", "llllllll "]   # legend letters, space = keep
clip = true                  # only on opaque pixels
[parts.head]                 # a library part: a label grid at 2x, painted like any label map
pivot = [0, 34]              # the cell a placement positions
points = { beak = [0, 34] }  # named cells; they become landmarks "<placement>.<point>"
rows = ["....HHHH....", "..."]
[parts.head.variants.open]   # cells that differ: letters, '.' to clear, space to keep
at = [0, 36]
rows = ["..MMMM"]
[parts.torso.variants.lean]  # or a drawing of its own, with its own pivot and points where they differ
replace = true
pivot = [12, 0]
rows = ["...", "..."]
[rig]
line = "ink"                 # the line a part in front draws on the part behind
required = ["head", "torso"] # placement names every frame needs
joints = [["head", "torso"]] # pairs that must touch or overlap
[rig.match]                  # art point against NES landmark
"foot_near.contact" = { nes = "foot_near", tol = 4 }
[rig.proportions]            # size of a group of placements over another ("figure" = everything)
head_h = { of = ["head"], to = "figure", target = 0.51, tol = 0.06, frames = ["04"] }   # axis = "h" (default) or "w"
[rig.motion]
points = ["foot_near.contact", "foot_far.contact"]   # leg landmarks that must move between neighbouring frames
bob = "torso.pivot"                                   # the point whose height must change over an animation
[rig.features]               # letters that must read against what is around them
spectacles = "q"
[required]                   # traced frames only
parts = "HBRFEPKQCZ"; stamps = ["spectacles"]
[rigid]
parts = "HBRFEePKQ"; reference = "04"
[volume]
torso = "CAOU"
[seed]
rules = [ { color = "#ffffff", label = "F", y = [5, 13] } ]   # y: rows below the figure's top; ay: rows from the anchor; x
```

How a rig frame is built: each placement's grid is painted alone (fill tones and the lines inside the
part), mirrored and turned first so the light stays upper left; the placements are stacked back to front;
where a part in front meets a part behind, the part behind takes a line pixel; the silhouette takes the
outline; specks left by the stacking are absorbed. Crease lines (coat folds, knuckles) are letters in the
part grid whose material is flat, shares the host's form and has `edge = false`.

How shading works: for each form, a ray goes from the pixel towards the light and one away from it, until
each leaves the form (a part in front, up to 3 art px wide, does not stop the ray). The pixel's place on
that chord picks the ramp tone. Small and large parts therefore both read as one lit volume. Lone tone
pixels are absorbed. Features 2 art px thick or less keep a fill pixel: only their far side gets the outline.

## Scale 1.5

`scale = 1.5` in `project.toml`: 3 art pixels for 2 game pixels (docs/MODS.md "Denser art").

- The art canvas is the 1x frame times 1.5, rounded up (16x16 gives 24x24). The file-name anchor is the 1x
  anchor times 1.5, in art pixels. The pack folder is `sprites@1.5x`.
- `[canvas] pad` must give whole art pixels: even numbers of 1x pixels.
- Landmarks stay in 1x pixels; placements (`at`) and parts are in art pixels.
- Only frames built from parts: a traced frame (no `[[place]]`) is refused, because Scale2x has no 1.5x form.
  A rig frame may leave out the `labels` block.
- `--scale` of `look`, `sheet`, `gif` and `mock` must be even, so a game pixel is whole on the picture.

## Typed edges (a lineless style)

For a style target with no ink outline, where each form's edge is the shadow tone of its own material.

```toml
[style]
edges = "typed"          # default "ink": the painter shades and outlines. "typed": the painter adds nothing
ink = "ink"              # the palette name of the line colour
detail = "n"             # letters that may be a single pixel (a glint)
[style.letters]          # each letter is ONE palette colour, typed where it shows
K = "ink"
y = "yellow"
[style.families]         # dark to light; the edge checks and `style` read them
gold = ["brown", "orange", "yellow"]
```

- A part is then a picture typed colour by colour. No outline pass, no line between parts, no tone pass, no
  absorbed speck: the render is the typed letters. The orphan check still reports lone pixels.
- Measure the target first: `art --project P style <target frames>`; copy the ranges into `[limits]`
  (`edge_ink_min`, `edge_ink_max`, `edge_light_max`, `family_tones_max`, `colors_min`, `colors_max`).
- `[rig] fixed = ["body"]`: placements that keep their place about the anchor and their pixels in every frame.

## Checks

Limits are in `project.toml [limits]`; the defaults are in `duckart/project.py`. P: also runs on an outside
PNG. R: rig frames only. T: traced frames only. The rest run on both.

| Reason code | Measures | Default limit |
|---|---|---|
| `CANVAS_NOT_2X` P | Canvas size against the 1x frame times the project scale (the code keeps its name at 1.5) | equal |
| `FEET_OFF_LINE` P | Lowest opaque row against the scaled lowest row of the 1x frame | 0 px |
| `ALPHA_NOT_BINARY` P | Alpha values in the file | 0 and 255 only |
| `COLOR_OUTSIDE_PALETTE` | Opaque colours that the recipe palette lacks | none |
| `TOO_MANY_COLORS` P | Opaque colours in the frame | `colors_max` 32 |
| `TOO_FEW_COLORS` P | The same, against the least the style target uses; only when `colors_min` is set | `colors_min` 0 |
| `SILHOUETTE_IOU_LOW`, `SILHOUETTE_OUTSIDE`, `SILHOUETTE_HOLES` P | Information only, never a failure: overlap with the Scale2x base, pixels outside it, holes inside it | `iou_min` 0.94, 0, 0 |
| `JAGGIES` P | Places on the four outer profiles where run lengths go up, down, up on a 1-pixel staircase | `jaggies_max` 0 |
| `ORPHAN_PIXELS` P | Pixels with no same-colour 8-neighbour; stamp and patch pixels exempt | `orphans_max` 0 |
| `EDGE_INK_SHARE` | Typed edges only (they replace the two outline checks): share of the silhouette edge in the ink colour | `edge_ink_min` 0 to `edge_ink_max` 1 |
| `EDGE_LIGHT_SHARE` | Typed edges: share of the silhouette edge in the lightest tone of a family with two or more tones | `edge_light_max` 1 |
| `FAMILY_TONES` | Typed edges: tones used per colour family; colours in no family | `family_tones_max` 3, none |
| `CENTRE_OFF` R | Figure box centre minus the game frame's box centre, art px, x and y | `centre_tol` 99 (not gated until set) |
| `FIXED_PART_DIFFERS` R | `[rig] fixed` placements against the first frame: place about the anchor, and pixels where both frames show the part | 0 |
| `OUTLINE_OPEN` | Silhouette edge pixels that are not an outline colour; thin features exempt | `outline_open_max` 0 |
| `OUTLINE_THICK` | 2x2 blocks of outline on the silhouette edge (rig frames: of outline pixels only; blocks that include a line between parts are counted beside it) | `outline_thick_max` 0 |
| `BANDING` | Pixels in 1-pixel-wide tone bands, 4 or more long, between a darker and a lighter tone | `band_px_max` 0 |
| `PILLOW_SHADING` | Per shaded piece of `pillow_form_px` (60) or more: mean ramp step of the half facing the light minus the other half | `pillow_min` 0.15 |
| `PART_PIXELS_DIFFER` R | Pixels of a placed part that differ from the part painted alone (lines between parts, outline, absorbed specks and counted patch pixels excepted); also the share of each part that shows | 0 |
| `PIXEL_FROM_NO_PART` R | Opaque pixels that come from no library part | the frame's patch pixels |
| `RIG_PART_MISSING` R | Required placements the frame lacks and does not declare absent | none |
| `PART_CROSSES_CANVAS` R | Cells of a placed part outside the grown canvas | 0 |
| `JOINT_GAP` R | Joint partners that touch or overlap by fewer cells than the limit; the figure in more than one piece. The value also lists every placement with its variant, flip and turn | `joint_min_px` 3 |
| `LANDMARK_OFF` R | Art point minus NES landmark, the larger of x and y | `landmark_tol` 4 art px, or the match's own `tol` |
| `PAST_CANVAS` R | Art pixels the figure goes past the dumped 2x canvas, per side | `past_canvas_max` 8 |
| `PROPORTION_OFF` R | Height or width of one group of placements over another or over the figure, against the target the recipe took from the measured references | the proportion's `tol`, else `proportion_tol` 0.08 |
| `FIGURE_FILL` R | Figure bounding box over the dumped 2x canvas | height 0.8 to 1.15, width 0.7 to 1.15 |
| `TOO_MANY_VARIANTS` R | Declared variants per library part | `variants_max` 4 |
| `WALK_FROZEN` R | Largest move of a `[rig.motion]` point between neighbouring animation frames; passes when the rig declares no points | `walk_move_min` 4 art px |
| `BOB_OFF` R | Vertical travel of the `[rig.motion] bob` point over an animation | `bob_min` 1 to `bob_max` 3 art px |
| `CANVAS_PAD_LOOSE` R | Canvas pad against what the frames go past the dumped canvas plus `pad_slack_max` (1 art px), rounded up to a game pixel | equal or smaller |
| `CONTRAST_LOW` R | Touching placements and named features: share of the common border where the two colours differ by `contrast_luma_min` (28) in luma, or by `contrast_hue_min` (30 degrees) in hue with both saturated; borders shorter than `contrast_border_px` (6) are skipped; two line pixels count as separated, and a fill pixel beside a line pixel needs half the difference | `contrast_share_min` 0.6 |
| `PART_MISSING` T | Required part letters with fewer than `part_min_px` (2) art px | none |
| `STAMP_MISSING` T | Required stamps: share of the stamp's pixels in the final picture | `stamp_intact_min` 0.9 |
| `TOO_MANY_PATCH_PIXELS` | Hand-typed pixels of the frame (label and colour patches) | `patch_px_max` 24 |
| `RIGID_PART_DRIFT` T | Rigid parts against the reference frame: area change, shift inside the rigid group | `rigid_area_tol` 0.10, `rigid_shift_max` 1 px |
| `VOLUME_DRIFT` T | Neighbouring animation frames: area change of each `[volume]` group; area ratio of the whole figure against the same ratio of the 1x frames | `volume_area_tol` 0.35, `volume_total_tol` 0.05 |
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
| `duckart/scale.py` | Nearest at any scale and Scale2x on integer maps |
| `duckart/paint.py` | The painter: label map to pixels |
| `duckart/rig.py` | Library parts, placements, the composed frame |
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
- The cut-out rig (parts reused at integer offsets, mirror and 90-degree turns only) is the part of Spine
  style tools that the research kept; it is 190 lines here.
- loonghao/pixel-pipeline: stable SCREAMING_SNAKE reason codes; exit codes by status; JSON on stdout
  and logs on stderr; outline derived from the body mask, never drawn by hand; orphan absorption and a
  jaggy rule as deterministic passes; refusal instead of a silent pass. Not taken: its converter from
  illustrations (there is no source illustration), its Oklab quantiser, its Aseprite plug-in.
