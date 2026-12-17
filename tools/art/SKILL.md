---
name: art-harness
description: Draw 2x pixel-art sprite frames for the DuckTales recomp from the dumped NES frames with the label-and-recipe harness (tools/art/art). Use when making, fixing or extending 2x sprite frames, their recipe or their pack, or when a frame fails a guardrail check.
---

# Art harness: the NES frame is the rig

You type small structural text. Code makes the pixels. A frame enters the pack only when every check passes.

- **Labels**: one letter per 1x pixel of the dumped frame, naming the body part (about 24x32 letters).
- **Recipe**: one file for all frames: palette, a material per part (colour ramp, shading steps, outline),
  the light direction, cast shadows, landmarks and small detail stamps. Change it and every frame changes.
- **Renderer**: labels scaled 2x with Scale2x on the label map, then painted from the recipe. Same inputs
  give the same bytes.
- **Patches**: a few hand-typed 2x pixels per frame, each with a reason, counted against a budget.

File formats, every check and every limit: [REFERENCE.md](REFERENCE.md). Read it before the first edit.

## Rules

- No image-generation model, in any step. Style references are for style and pose; copy no pixel from them.
- Labels, recipe, renders and the pack are derived from ROM art. They live in the project folder outside
  Git. Only tool code and synthetic tests are in Git.
- The scripts are light and may run on the workstation. Unit tests run on a build host: `tests/run.sh`.
- Run every command under `timeout`.

## Loop

`A=tools/art/art; P=<project folder>`

1. **Ingest** once: `$A --project $P ingest`. Done when `base/` holds every frame of `project.toml`.
2. **Seed labels**: `$A --project $P label-seed <frame>`; for a frame whose head or body equals a corrected
   frame, add `--like <that frame>`. Done when `frames/<id>.toml` exists.
3. **Correct labels as text**: `$A --project $P show <frame>` prints the base colours beside the labels
   with row and column numbers. Fix rows with `$A --project $P set-row <frame> <row> '<letters>'`.
   - Give every black NES pixel to the part it outlines. The renderer draws its own 1-pixel outline and
     its own lines between parts.
   - Label the limb in front and the limb behind with different letters (`L` and `l`). The far limb gets a
     darker ramp, and a line appears between them.
   - Keep NES highlight pixels as their own letter (hat sheen, eye glint): they carry the artist's light.
   - The same part gets the same letter in every frame.
   Done when `render` runs without a label error.
4. **Render and check**: `$A --project $P check` (it writes `out/check/report.json`; exit 3 on a failure).
   Each failed check prints its reason code, its number, its limit and the pixel places. Fix the cause in
   this order: labels, recipe, stamp, and only then a patch.
5. **Look**, every round, with the read tool: `$A --project $P look <frame>` writes `out/look/<id>.png`
   (NES, render with grid and rulers, parts, diff against the base, tones, style references) and
   `out/look/<id>-big.png` (render at 10x with art-pixel rulers). After a recipe change also run `sheet`
   (all frames, NES and earlier attempt at equal scale), `gif` (animation at the game's hold lengths) and
   `mock` (the frame in the dumped room).
6. **Critique in writing**, one line per item, against the fixed list below. Write what is wrong and which
   file fixes it. An item with nothing wrong gets "ok" only after you looked at it in the 10x view.
7. **Change one category**, then go to step 4. One round changes labels, or the recipe, or stamps, not all.
8. **Pack**: `$A --project $P pack`. It runs every check again and refuses each failed frame.

### Critique list

| Item | Look for |
|---|---|
| Silhouette read | At 2x size, is the pose clear? Does the diff show only 1-pixel corner changes? |
| Face | Eyes, pupils, glints, spectacles, beak line: all present, same in every frame |
| Hands | Each hand a separate light shape with an edge; not merged with sleeve or belly |
| Legs | Near and far leg separate, feet on the ground line, spats read |
| Volume | Head, torso the same size in neighbouring frames (GIF and `VOLUME_DRIFT`) |
| Light | Light side upper left on every part; no part lit from another side |
| Material | Coat, feathers, beak, hat each read as their own colour family |
| Cluster quality | No specks, no 1-pixel bands, no zigzag edges in the 10x view |

### Stop rule

Stop when every frame passes `check`, every critique item is "ok" or names a limit of the method, and two
rounds in a row changed no item. Stop also after two failed tries at the same fix: write the item down as
open, with the tool or guardrail that is missing, and move on.

### A human decides

- The style: palette, how far a frame may leave the NES silhouette (`iou_min`, `outside_tolerance`).
- Any raised limit in `project.toml [limits]`. Say which limit, the old and new number, and why.
- Whether a frame that passes every check is good enough to ship. The checks measure defects, not charm.

## What bites

- **Scale2x rounds every outer corner** by one art pixel and makes 2,4,2,4 runs on slopes of 1 in 3. The
  `JAGGIES` check lists the places; one label-patch pixel per place fixes them.
- **Order decides lines.** `order` in the recipe lists the letters front to back. A line is drawn on the
  part behind. A part that should cast no line takes `edge = false` (pupil, glint, lens).
- **One form, several pieces.** Parts with the same `form` share one light field. Two feet with one letter
  are still shaded apart, piece by piece.
- **Stamps are clipped** to opaque pixels and never replace the outline. A stamp that loses more than 10 %
  of its pixels fails `STAMP_MISSING`: move its landmark or offset.
- **The NES frames change size themselves** (walk B is 22 % smaller than walk A). `VOLUME_DRIFT` compares
  with the NES ratio for the whole figure, so only drift that the harness adds fails.
