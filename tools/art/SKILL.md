---
name: art-harness
description: Draw 2x or 1.5x pixel-art sprite frames for the DuckTales recomp as new art built from library parts (tools/art/art). Use when making, fixing or extending denser sprite frames, their parts, their recipe or their pack, or when a frame fails a guardrail check.
---

# Art harness: parts drawn once, posed per frame

2x art is NEW art at 2x detail, with proportions from the style references. It is not the NES shape traced at
double size. You type small structural text; code makes the pixels; a frame enters the pack only when every
check passes.

- **Parts**: each body part is drawn ONCE as a small label grid at 2x (one letter per art pixel, the letter
  names the material): head with hat, torso, upper arm, lower arm, hand, leg, foot, tail, cane. A grid stays
  under about 30x40 letters, the size where typed grids work.
- **Recipe**: one file for all frames: palette, a material per letter (colour ramp, shading steps, outline,
  line), the light direction, the parts, the rig rules. Change it and every frame changes.
- **Pose**: per frame, a list of placements, back to front: part, where its pivot goes, mirror, a turn in
  90-degree steps, a declared variant. A part is never rotated softly. Parts hang on each other
  (`on = "head.neck"`), so a moved head moves the body.
- **Proportions come from the references by measurement**: you type marks on each reference crop,
  `measure` turns them into ratios, and the recipe's targets are those ratios.
- **The NES frame gives only**: the canvas and anchor, the ground line, which pose it is, and landmarks
  (feet contact, hand, cane tip, beak tip). The art may leave the NES outline and may go past the dumped
  canvas; the canvas and the anchor numbers in the file name then grow together (`[canvas] pad`).
- **Painter**: every part is shaded alone, the same way wherever it is placed; then lines between parts and
  one outline are added. Same inputs give the same bytes.

File formats, every check and every limit: [REFERENCE.md](REFERENCE.md). Read it before the first edit.

Two project settings change the method; both are in REFERENCE.md:

- **`scale = 1.5`** (3 art pixels per 2 game pixels): for a pack beside art at that density. Rig frames only.
- **`[style] edges = "typed"`**: for a lineless style target (coloured edges, no ink outline). Each letter is
  one colour and the painter adds nothing; measure the target with `style` first and set the edge limits from
  it. Use it for a small sprite (about 24x24) typed whole; view the game's frame beside every round, and keep
  its view and pose: a redraw that changes the view (a side profile for a three-quarter head) loses the
  character even when every check passes.

## Rules

- No image-generation model, in any step. Style references are for style, proportions and pose; copy no
  pixel from them.
- Parts, recipe, poses, renders and the pack are art for a ROM game and live in the project folder outside
  Git. Only tool code and synthetic tests are in Git.
- The scripts are light and may run on the workstation. Unit tests run on a build host: `tests/run.sh`.
- Run every command under `timeout`.

## Loop

`A=tools/art/art; P=<project folder>`

1. **Ingest** once: `$A --project $P ingest`. Done when `base/` holds every frame of `project.toml`.
2. **Measure the references** once: `$A --project $P measure` writes `out/ref/<name>.png` (the crop with
   rulers in reference pixels). Read off hat top, beak bottom, collar, coat hem, feet bottom and the left
   and right edges of head, torso and feet; type them under `[refs.<name>.marks]`; run `measure` again and
   check the drawn marks. Copy the mean ratios into `[rig.proportions]` as targets, with a tolerance that
   covers the spread between the references. Done when the marks sit on the features in the picture.
3. **Landmarks**: `$A --project $P show <frame>` prints the NES frame as letters with row and column
   numbers. Type the frame's `[landmarks]` in 1x pixels: beak tip, each foot's contact point, the hand, the
   cane tip. The frame file also keeps the NES label grid (`label-seed` writes a first guess); it must
   cover the NES pixels, and it is not drawn in a rig frame.
4. **Parts**: draw or change a part's grid in `recipe.toml [parts.<name>]`. Look at it:
   `$A --project $P parts` writes `parts.png` (every part and variant alone at 8x, beside the reference
   crops) and `head.png`. Done when each part reads on its own at 8x.
5. **Pose**: write the frame's `[[place]]` list, back to front. Put pivots on landmarks (`on = "beak"`) or
   on points of other placements (`on = "torso.hip_near"`), or on canvas points (`at = [x, y]`, art pixels
   of the dumped 2x canvas). A pose that a rigid part cannot do takes a declared variant (a leaning torso,
   a striding leg, an open beak); draw the variant once, never bend a part per frame.
6. **Check**: `$A --project $P check` (report in `out/check/report.json`; exit 3 on a failure). Each failed
   check prints its reason code, number, limit and places. Fix the cause in this order: pose, part, recipe,
   and only then a patch.
7. **Look**, every round, with the read tool: `$A --project $P look <frame>` writes `out/look/<id>.png`
   (NES, render with grid and rulers, parts, diff, tones, references) and `out/look/<id>-big.png` (10x with
   art-pixel rulers: read pivot coordinates from it). After a part or recipe change also run `sheet` (all
   frames beside the NES frame and earlier attempts at equal scale), `gif` (animation at the game's hold
   lengths) and `mock` (the frame in the dumped room).
8. **Critique in writing**, one line per item of the list below: what is wrong and which file fixes it.
   Compare the head and the whole figure with the reference crops and with the earlier attempts on the
   sheet. An item gets "ok" only after you looked at it in the 10x view.
9. **Change one category** (one part, or poses, or the recipe), then go to step 6.
10. **Pack**: `$A --project $P pack`. It renders, runs every check again and refuses each failed frame.

### Critique list

| Item | Look for |
|---|---|
| Read at size | At 2x on the sheet, is it Scrooge at a glance, and is the pose the NES pose? |
| Face | Eyes large with pupils and glints, spectacles readable, beak full; friendly, not tired or angry |
| Hat | A real top hat: tall, flat top, band, brim |
| Hands | Each hand a light shape with knuckle lines; it holds what it should |
| Legs and feet | Legs join torso and feet; feet on the ground line where the game puts them |
| Proportions | Head, torso and legs as in the references; the same in every frame |
| Light | Light side upper left on every part |
| Material | Coat, feathers, beak, hat, spats each their own colour family; touching parts read apart |
| Cluster quality | No specks, no 1-pixel bands, no zigzag edges, no ink blobs where parts meet |
| Motion | In `out/gif/<anim>-both-strip.png` and the GIF: a stride, a body bob, nothing pops that the NES frames do not also change |
| Fill | The figure uses most of the frame's height and a sensible width |

### Stop rule

Stop when every frame passes `check`, every critique item is "ok" or names a limit of the method, and two
rounds in a row changed no item. Stop also after two failed tries at the same fix: write the item down as
open, with the tool or guardrail that is missing, and move on.

### A human decides

- The style: palette, proportions, how far a frame may go past the dumped canvas (`past_canvas_max`).
- Any raised limit in `project.toml [limits]`. Say which limit, the old and new number, and why.
- Whether a frame that passes every check is good enough to ship. The checks measure defects, not charm.

## What bites

- **Order is depth.** Placements are back to front; inside a part, `order` in the recipe lists the letters
  front to back. A line is drawn on whatever is behind.
- **A flipped or turned part is shaded after the flip**, so the light stays upper left. Its pixels equal
  the same part with the same flip and turn in any other frame, not the unflipped part.
- **Joints are named pairs** (`[rig] joints`). A part that floats also fails "one piece". A part the pose
  really hides takes a line under `[absent]` with the reason.
- **Lines between parts are ink** (`[rig] line`). Where a part edge runs beside the outline they make a
  2x2 ink blob; the report counts them under `OUTLINE_THICK` as `ink_blocks_with_lines`. Move the part by a
  pixel.
- **A detail pixel** (glint, button) needs `detail = true` on its material, or the speck pass removes it.
- **The pad is checked both ways.** Art past the canvas without a pad fails `PART_CROSSES_CANVAS`; a pad
  larger than the frames use (plus 1 art px, rounded up to a game pixel) fails `CANVAS_PAD_LOOSE`. The
  file names change with the pad: remove old files from the pack folder.
- **Traced mode** still exists: a frame with no `[[place]]` is painted from its NES label grid scaled 2x.
  It follows the NES outline and is kept for comparison only.
