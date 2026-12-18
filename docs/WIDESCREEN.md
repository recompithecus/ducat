# Widescreen (Hor+ spike)

A wider window shows more of the room at the same pixel size, from the level data, around the
guest's unchanged 256x240 frame. Status: spike, not a release candidate. It runs as an offline
render of `ducktales_native` (headless builds) and in the native player's window behind
`[Game] Widescreen` (off by default) or `--widescreen on|off` for one run, with its sub-setting
`[Game] WidescreenActors` (off by default) or `--widescreen-actors on|off`, which makes every object
kind enter and leave at the picture's edges as the game's own objects ("Actors at the picture's
edge"), and the HUD setting `[Game] HudMode = original|compact|hidden` (Original by default) or
`--hud` ("HUD modes"). The normal picture stays the default. Status words as in
[MEMORY-MAP.md](MEMORY-MAP.md).

The method follows Super Mario Bros. Recompiled's widescreen (`mstan/SuperMarioBrosNESRecomp`,
`docs/WIDESCREEN.md`). The world outside the guest frame comes from the game's own level data, and
never from the nametables. The guest's own pass stays authoritative inside its 256 columns. The
margins are placed at the scroll that the guest frame was drawn with, not at the game camera.

| File | Contents |
|---|---|
| `src/native/native_wide_plan.[ch]` | The window solver: a pure function of the drawable size and the pixel aspect |
| `src/native/native_wide_world.[ch]` | The room, its bounds and any page as a nametable, decoded from the ROM tables of [RENDERING.md](RENDERING.md) |
| `src/native/native_wide.[ch]` | The picture: the decoded pages drawn by the native renderer, the guest frame placed on top, the seam check |
| `src/native/native_wide_menu.[ch]` | The full-screen menus (title, Land Select, the ending's screens): their border repeated in the margins |
| `tests/wide_menu_test.c` | Unit test of the menus' margins: the layout over the window ladder, the gate, the drawing (no ROM) |
| `src/native/native_wide_title.[ch]` | The title's picture with side margins: the sky, Launchpad's clouds, the ending's wall and gold, the credit rows left out ("Title") |
| `tests/wide_title_test.c` | Unit test of the title's picture: the layout over the window ladder and every width, the tiles through made-up CHR lists, the fade, the drawing (no ROM) |
| `src/native/native_wide_edge.[ch]` | Edge fill: beside a room narrower than the picture, the room's own wall material repeated outward |
| `tests/wide_edge_test.c` | Unit test of the edge fill's sources and repeat on made-up collision classes (no ROM) |
| `src/native/native_wide_dump.[ch]` | `ducktales_native --wide-*`: window PNGs, game-pixel PNGs for a video, a per-frame log |
| `src/native/native_wide_window.[ch]` | The player's window: the plan for this frame's drawable, the picture of the last machine frame, the rectangle it is drawn to |
| `src/native/native_wide_edits.[ch]` | The tile edit model: what the nametables hold beyond the level data, by world block |
| `src/native/native_wide_watch.[ch]` | The run's model, told by the game's block decoder and tile edit (6502 sites and decompiled C), and its save-state section |
| `tests/wide_plan_test.c` | Unit test of the solver (no ROM) |
| `tests/wide_edits_test.c` | Unit test of the tile edit model on a made-up map (no ROM) |
| `src/native/native_wide_actors.[ch]` | Actor drawing spike: the live objects' sprites at their signed world X, drawn in the margins (offline only) |
| `tests/wide_actors_test.c` | Unit test of the actor list and margin drawing on made-up sprite tables (no ROM) |
| `tools/wide_actors.py` | Read-only measure of the actors against the picture: activation, culling, slot pressure |
| `src/native/native_wide_hud.[ch]` | The HUD band: the HUD placed by the picture's width with its groups docked, the gameplay over it kept with the guest frame |
| `tests/wide_hud_test.c` | Unit test of the HUD plan, groups and layers on a made-up frame (no ROM) |
| `src/native/native_wide_residents.[ch]` | Resident pool: the object kinds the survey proved, activated at the picture's edges and run in isolated calls, then handed to a game slot (offline with `--wide-residents`, in the window with Widescreen actors), at its `config/game.toml` site in the frame loop ("Pool site"), and its save-state section |
| `src/native/native_wide_window_actors.[ch]` | Widescreen actors in the window: the edges of the picture the window shows after every machine frame, for the next step of the game's window, and the lists the picture draws |
| `src/native/native_wide_sections.[ch]` | The Hor+ sections after a save state's machine: the tile edit model, then the resident pool |
| `src/native/native_wide_fill.[ch]` | Band fill: the HUD band drawn from the level data, the base of a picture without the HUD or with a redesigned one (offline only, `ducktales_native --wide-band-fill on`) |
| `src/native/native_wide_plates.[ch]` | HUD modes: the plates cut from the game's HUD render, their layout as a pure function of the window's plan, and their drawing over the band fill |
| `src/native/native_wide_reveal.[ch]` | Hidden mode's reveal model: which plates show, from the game's HUD values, counted in frames of play |
| `tests/wide_plates_test.c`, `tests/wide_reveal_test.c` | Unit tests of the layout over the window ladder, the cut, the drawing, and the reveal rules (no ROM) |
| `src/native/native_wide_band.[ch]`, `tools/hud_band_coverage.py` | HUD band coverage: a measure of what the level data holds under the HUD and in the margins, and HUD-less media (offline only, `ducktales_native --wide-band-log`, `--wide-band-out`) |
| `src/native/native_wide_step.[ch]` | One object slot run by the game's own handler and builder in an isolated call, with the contact guard; the record spawn (offline only) |
| `src/native/native_wide_survey.[ch]` | The resident kind survey: every live record slot stepped next to the game and compared, by kind (offline only) |
| `src/decomp/wide.[ch]` | Widescreen actors in the game's own code: the picture's window, the saturated distance, the collision the game does not hold, the spawner's state and parked slots |
| `src/native/native_wide_objects.[ch]` | Widescreen actors as game objects: the switch and the window's sites, the edges, the level data's collision, the crossing and parked sprites, the log, the save-state section |
| `tests/wide_objects_test.c` | Unit test of the window, the builder's rule, the distance and the state on made-up RAM (no ROM) |
| `tools/wide_objects.py` | Read-only measure of Widescreen actors as game objects: entry and exit by kind, pops, owners, lost records, slots |
| `src/native/native_wide_rows.[ch]` | Continuity: the world across map rows in a row scroll, its verified world Y and each row's bounds |
| `tests/wide_pause_test.c` | Unit test of the pause screen's plates and the whole-screen checks (no ROM) |
| `tests/wide_routes_test.py` | Route checks with the ROM (`ducktales_native`): the tile edits after a row scroll, Widescreen actors' collision and the boss records ("Results: invisible blocks") |
| `tools/wide_continuity.py` | Read-only measure: the gameplay frames that are not wide, by cause and frame range |
| `src/mods/ducktales/dt_mods_art.c` | Denser art: the composed picture on the grid of 2x or 1.5x art ("2x art", "Denser art"; the pack format is in [MODS.md](MODS.md)) |

## Window solver

- Scale k = floor(min(drawable width / (256 x pixel aspect), drawable height / 240)), at least 1.
  The canvas is floor(drawable / k) game pixels on each axis. The sub-k remainder is black and
  centred, so the pixel size is the one the normal picture has at that window size.
- The horizontal budget is the canvas width minus 256, split evenly, and each side is capped at
  `NW_MAX_MARGIN` (512). The picture is 240 rows high, so the extra rows stay black (see "Not built").
- 1920x1080: k 4, 480x240, 112 + 112 columns. 2688x1216: k 5, 537x240, 140 + 141 columns.
  `tests/wide_plan_test.c` holds the whole ladder.

## Window

- Setting: `[Game] Widescreen = off|on` (`src/ui/app_present.c`, with the other picture keys), the
  Widescreen switch in Settings, Graphics (native player only), and `--widescreen on|off` for one
  run of `ducktales.exe`. The option is not saved; a change in the menu replaces it and is saved.
- Off: `native_window.c` draws exactly as before (same texture, logical size and integer scaling).
- On: each shown frame asks `nw_window_frame` with `SDL_GetRendererOutputSize`, so a resize, a
  maximise or full screen changes the width on the next frame. The window keeps its normal size
  at launch; the margins appear when the drawable is wider than the guest frame at its scale.
- Scale: the solver's whole k on both axes, times 8/7 across with Pixel aspect 8:7, drawn with
  no logical size and the remainder black. Integer scaling, Pixels and Crop overscan do not
  apply (the menu greys them out); HUD split line does (the guest frame comes from
  `app_present_guest`), and so do the sprite compositor and the scripts' drawings.
- Every frame has the picture's width at that scale. A menu (title, Land Select, the ending's
  screens) shows its own border in the margins ("Menus"). Any other frame that is not wide (a
  blanked or one-colour frame, a refused seam; "Continuity" lists what is left in play) is the guest
  frame unchanged in the middle on black, so the guest frame never changes size or position between
  kinds of frames.
- The in-game menu draws the same Hor+ picture behind it, in the HUD mode in force
  (`app_ui_set_menu_picture`, "Continuity"). Before 2026-12-17 it drew the normal picture.
- Widescreen actors: a sub-setting, in force only while Widescreen is ("Actors at the picture's
  edge"; the setting itself in "Window actors"). Off, the
  window composes exactly the picture above.

## Room and bounds

- Wide only in gameplay. All of these must be true: a land (`$F6` < 5), the HUD split on (`$EA`),
  not blanked (`$E8`), no row scroll (`$E9`), background on below the split (`$F8`), no boss fight
  (`$FB` bit 7), no camera moved by a script (`$78` bit 1), and two segments with no vertical
  playfield scroll. "Continuity" adds a land's entry (one segment), row scrolls, the boss pan and
  boss fights. Every other frame (messages that blank, scenes) is the guest frame, centred on black;
  the title and Land Select are menus ("Menus").
- Land entry: after Land Select or a respawn, a land fades in with one segment and no vertical
  scroll, the HUD in nametable 0's rows 0-5, before the game's sprite-0 split starts. Such a frame is
  composed as the split frame it becomes, with the playfield from line 47 (`single_segment` in
  `native_wide.c`, "Continuity"), so the picture is wide from the first frame the level is visible,
  and Widescreen actors' window takes that picture's edges from the same frame (`nw_result_edges`).
  One rule since the merge of 2026-12-17 ("Results: title merge").
- The room is the run of map cells in row `$F1` around the camera page whose cells hold a screen.
  `$FF` ends the run, as it stops the game's camera (`$EFE2`). The bounds are that run's pages.
- Walls: a 16-pixel column of a page whose 15 metatile rows are all collision class 1 (solid,
  `$BF00` bits 4-5, with `$CD24`'s Himalayas passage cleared as the game clears it) is a wall.
  Nothing walks through it, the probe above the row is solid and below it is the next row, and
  the camera (`$EFE2`) keeps Scrooge at screen X `$80`. So from Scrooge's side, the camera never
  shows more than 128 pixels past the near face of the nearest wall. The picture's bounds are the
  room's, narrowed to that reach on each side (`nw_world_reach`), and never inside the guest's
  view. A class 3 metatile is not solid for this: kinds 4-7 draw Scrooge behind the background and
  let him through (the Transylvania wall below). A column with a tile edit is not a wall.
- Slide: the picture follows the guest's view. Near a bound it stops at the bound, and the margin
  goes to the other side. When the room is narrower than the picture (a one-screen shaft, or bounds
  its walls narrow), the room is centred, and the columns beside it show the room's own walls
  ("Edge fill"; black before 2026-12-17).
- Boss fights are wide since 2026-12-17 ("Continuity"). The earlier decision kept the guest frame;
  it was made when the arena was thought to come from map 5. The Transylvania fight shows the land's
  own row 3, page 5 (LEVELS.md "Boss trigger and checkpoint"), so the arena is a room of the land's
  map with the same bounds and walls rule as play.

## Picture

- Each page of the room is decoded from the level data: screen (bank 4) -> 32x32 blocks with their
  9th bit -> 16x16 metatiles -> tiles and the attribute byte (tileset bank `$F7`), with the two
  opened-passage substitutions of `$CD24`. It is then drawn by `nv_render` with the frame's CHR,
  palette, control and mask, and with no sprites. Palette fades and emphasis follow the guest.
- Each decoded page then gets the tile edits its nametable blocks still hold (see "Tile edits").
- The guest frame is copied unchanged into its columns below the HUD band, so the playfield keeps
  its sprites. The band above the playfield is drawn as "HUD" says: the HUD stays in place and its
  groups dock to the picture's edges, while the gameplay drawn over the band moves with the guest
  frame.
- The seam check: inside the guest's columns the decoded background is drawn too, and is compared
  with the guest's own background on each playfield line below the first one. When more than 2 %
  (`NW_SEAM_LIMIT_PERMILLE`) of those pixels differ, the frame falls back to the guest frame.

## Edge fill

Simon's playtest of 2026-12-17 (phone, 2688x1216, Compact): narrow rooms (the Amazon's vine shaft,
Transylvania's rope shafts) showed black beside the room, and he asked for the sides to be filled
"with a pattern from the level's own walls". Where the picture's room span ends inside the picture,
the columns beside it now repeat the room's own wall material outward (`native_wide_edge.[ch]`).
The margins of a room wider than the picture are untouched: they show real level data as before.

- **Source** (`nw_edge_choose`, a pure function of the map row's collision classes and the room's
  bounds). Per side, in that side's half of the room, the wall column nearest the room's edge: a
  16-pixel column whose 15 metatiles are all class 1 (solid), the same test as "Room and bounds"
  (`nw_world_walls`) but over the bounds the picture uses. Failing one, per 16-pixel metatile row,
  the solid metatile nearest the edge in that half; a row with none takes the nearest row's.
  Failing every row, the room's outermost column. A source is a whole 32x32 block (two columns)
  when both of its columns qualify, else one column, and the nearest whole block is taken before a
  nearer lone column: half a pillar cut by a bound would repeat as stripes.
- **Repeat** (`nw_edge_source`). Margin world column x shows the source's column at x modulo the
  source's width; the source starts on a multiple of its width, so the margin continues the room's
  32x32 block grid. Tiled, never mirrored (the NES background cannot flip a tile, as "Menus" notes),
  never stretched, at the picture's scale.
- **Same world Y.** Each fill pixel is the source's pixel on the same line, so the fill scrolls with
  the room. In a row scroll ("Continuity") each row takes its own room's sources (`rows_strip`), so
  the fill stays continuous through the climb. Tile edits in the source show in the fill.
- **Never over the room.** Only columns outside the room's span are drawn, before any sprite: the
  actors' canvas stops at the room, so no object is drawn in the fill. With Compact and Hidden the
  band shows the fill too (it is the same level data's picture); Original's band is the HUD, as
  before.
- **Off.** `ducktales_native --wide-edge off` draws black as before, to compare, and so does
  `--wide-continuity off`. `--wide-log` adds ` edge=<pixels drawn>` on a frame with a fill. With
  Widescreen off nothing here runs.

| Case (Simon's screenshot) | Map | Bounds | Left source | Right source |
|---|---|---|---|---|
| Amazon vine shaft (01) | row 4 page 7, one screen | 1792-2048 | wall block 1824-1855 (stone and vines) | wall block 2016-2047 |
| Transylvania rope shaft (06) | row 5, pages 1-7, Scrooge on the rope at x 368-392 | 256-528 (walls) | wall block 256-287 (grey stone) | wall block 480-511 (grey stone; the half pillar at 512-527 stays the room's) |
| Transylvania rope beside the curtained room (07) | row 4, pages 1-7, x 288-472 | 256-608 (walls) | wall block 256-287 (stone, a pillar on its middle rows) | wall block 512-543 (grey stone) |
| Transylvania treasure room | row 7 page 1, one screen | 256-512 | wall block 256-287 (a pillar) | wall block 480-511 (a pillar) |
| Amazon pillar room (amazon_vine) | row 4 page 5, one screen | 1280-1536 | no wall column: per row, the totem pillars and the floor | the same |

Considered and left out (mocks in the proof folder): black (the playtest's complaint); the room's
outermost column (the Amazon shaft's is open sky, which reads as more room to play in); a mirror
(the NES has no flipped background tiles); the fill shaded one NES fade step darker (colour -
`$10`) to mark it as outside the playfield: Transylvania's dotted stone turns into dots on black,
which reads as a night sky, and the Amazon's totems go nearly black, so the plain material reads
more clearly as wall.

## HUD

The HUD is placed by the picture's width alone. When the world frame slides against a room's bound,
the HUD stays where it is. Its left and right groups dock to the picture's edges, and its centre
group stays at the picture's centre. The gameplay drawn over the band (Scrooge in the band, and an
object whose `$0600` bit 4 lets it into the band) stays with the guest frame. Only wide frames do
this. A frame that is not wide (a blanked frame, a refused seam) stays the guest frame, HUD
included, centred on black; a menu shows its own border ("Menus"). While paused the band is the
game's pause screen, docked by its own cut ("Continuity").

- **Plan** (`nw_hud_plan`, a pure function of the picture's width and its left budget). Each group
  is moved by a whole number of columns: left 0, centre the left budget, right the picture's width
  less 256. So the left box keeps its 9-column inset from the picture's left edge, the TIME box
  keeps its inset from the right edge, and the centre keeps its offset from the picture's centre
  (TOTAL is 3.5 columns right of the guest's centre). With no margin, every shift is 0. Nothing is
  scaled: the HUD keeps the game's art at the picture's pixel size.

| Shape | Picture | HUD shifts (left, centre, right) |
|---|---|---|
| 1920x1080 | 480 | 0, 112, 224 |
| 2688x1216 | 537 | 0, 140, 281 |
| 1600x1200 | 320 | 0, 32, 64 |
| 1240x1080 | 310 | 0, 27, 54 |
| 2560x1080 | 640 | 0, 192, 384 |
| 5120x1440 | 853 | 0, 298, 597 |
| 1080x1920 | 270 | 0, 7, 14 |

- **Groups** (the anchor table). The probe was the guest picture of `full_amazon` frame 1900. The
  HUD is nametable 0 tile rows 0-5 and three sprite groups (RENDERING.md "HUD"). The left box
  ($ and money, HP and its dots) begins at column 9. The centre holds the TOTAL label, TOTAL's $
  (tile column 12) and trailing 0 (column 20), and the lives `P.n`. The TIME box with its sprite
  digits ends at column 246. TOTAL's $ and 0 sit in the notches of the two boxes, so the cut is per
  tile row: on rows 0-2, 4 and 5 the centre is columns 104-159, and on row 3 it is columns 96-167.
  A pixel or a sprite belongs to the group of its column on its line.
- **Layers.** The band (lines 0 to the playfield's first line - 1) is drawn three times by the
  native renderer, with the band's own scroll and no split: the HUD alone (sprite 0 and the HUD's
  sprite records), the whole list (the OAM), and the gameplay sprites behind the background. A pixel
  of the whole list that is a sprite and differs from the HUD alone is gameplay. On the split line,
  a pixel from the split column on that differs from the HUD alone is the playfield. Every pixel
  keeps the guest's own colour, so the sprite compositor, the clean split line and mods' tiles stay.
  A HUD pixel that gameplay covered in the guest comes from the HUD's own render. A gameplay sprite
  behind the background is hidden where the moved HUD is opaque. The right margin of the split line
  repeats the guest's last column when that column is playfield.
- **HUD sprite records.** OAM entries 1 to n are the HUD's records when their Y and X equal the
  records (`$0340`, `$0358`, `$0140`). When Scrooge is in the band, the builder leaves the records
  out. The window's sprite compositor (No sprite flicker, on by default) still draws them, so the
  window takes them from the RAM under the same gate (`hud_records`).
- **Safety.** In each frame the groups part only when no visible HUD pixel touches another across a
  cut on the same line, and no HUD sprite straddles a cut. Otherwise the whole HUD stays at the
  picture's centre (`hud=whole` in the log). Either way it does not move with the slide.
- **Off.** `--wide-hud off` in `ducktales_native` keeps the HUD with the guest frame (the picture
  before this change), for comparison. With Widescreen off nothing here runs.

## Menus

The game's full-screen menus keep the guest frame in the middle, at the same whole scale, and fill
the margins with their own border. None of them holds more picture than its 256 columns, so nothing
is revealed; the margins continue the screen the way a wider screen of the same art would.

What each screen holds, decoded from the frame's nametables, palette, scroll and sprites
(`ducktales_native` with a proof-only dump of the video state; `full_amazon`, `full_african_mines`
with `--lag faithful`, and a poke run of the ending, `$AC` = 1, as GAME-STATE.md "Reproducing"):

| Screen | Drawn as | Past the 256 columns | Margins |
|---|---|---|---|
| Title (`$D4E6`) | one segment, scroll 0, nametable 0; backdrop `$11`; Scrooge's head is 25 sprites; columns 0-3 and 29-31 hold the blank tile `$24` | nametable 1 cleared to `$24` (`$D50C`) | the title's picture ("Title"); the blue field when its tiles do not verify |
| Land Select (`$D630`), with the LAND CLEAR tally and the bank transfer | one segment, scroll 0, nametable 0; the curtain (fabric `64 65 75`, swag, tie band `66 67 / 38 39 / 74 74`, hem `3A 3B`) in columns 0-1 and 30-31, the stage floor `A4 A5 / B4 B5` on rows 28-29 | first visit: nametable 1 blank; after a land: that land's stale screens, drawn with Land Select's tiles | the curtain fabric with its tie band and hem, the floor |
| Ending: the money pile | one segment, nametable 0: sky and a brick wall | nametable 1: the next screen (Duck Press) | the sky and the bricks |
| Ending: Duck Press | one segment, nametable 1 (X = `$100`): the page on a blue border | - | the blue border |
| Ending: "HOORAY UNCLE SCROOGE" | two segments, nametable 0 then nametable 1 (the reveal); black edges | - | black |

DuckTales has no land intro screen (Land Select fades out, the land fades in: "Room and bounds",
land entry). Game over is the time box's sprites over a wide gameplay frame. The scenes of `$78`
(the helicopter ride, the sky) run with the HUD split on and stay the guest frame on black.

- **Menu frame** (`nw_menu_frame`). Not a wide frame, the game's HUD split off (`$EA` = 0: the
  frames the log calls "no HUD split"), and every segment that shows the background starting at a
  nametable's column 0 (scroll X & `$FF` = 0, on the segment's last line too). A screen drawn in
  place, not a scene that scrolls. A segment with the background off shows only the backdrop and
  passes.
- **Margins** (`nw_menu_margins`). The guest's outermost 16 columns of background (two tiles, one
  attribute quadrant, so no palette area is cut) repeat outward from each seam: left margin column
  `x` shows guest column `(x - guest_x) mod 16`, right margin column shows `240 + (x - guest_x -
  256) mod 16`. The seam is continuous by construction, and the layout is a pure function of the
  picture's width and the guest's place in it. The source is the native renderer's background pass
  of the frame itself (its CHR, palette, scroll, segments, emphasis and fades), with the left 8
  columns shown, never a sprite. Each palette index takes the colour the guest picture shows for it
  on its background pixels (the native palette where the guest does not show it), so a palette mod
  stays continuous at the seam. Fades follow by construction: when the border's colours reach
  black the margins are black with them.
- **Unchanged.** The guest's 256 columns are the guest picture, pixel for pixel. The 240 rows stay
  240 (no vertical extension; the rows above and below stay black as in gameplay). Compact and
  Hidden draw no plate on a menu (the HUD gate is shut). With Widescreen off nothing here runs.
- **Logs.** `ducktales_native --wide-log` marks a menu frame with ` menu=1`; the window's exit line
  counts them (`[ducktales] Widescreen: <wide> of <shown> shown frames wide, <menus> menu frames`).
- **Considered and left out.** A curtain panel of a few tiles with dark wings past it: its straight
  outer edge cuts the swag and reads as a box hung in the dark. A fabric field without the tie band:
  the band stops at the seam. Flipped tiles: the NES background cannot flip a tile, so it would not
  read as the game's art. Nametable 1: never shown, it holds stale level tiles or the next screen.
  The mocks of these are in the proof folder.

## Title

With side margins the title is a picture of its own, from the round-2 brief's variant S (Launchpad's
sky; proof folder `2026-12-17-title-moneybin-v2`). Simon's playtest of 2026-12-17 asked for more
than the plain blue field. The picture uses only the game's own tiles, palette entries and scale.

- **Where.** A menu frame (above) whose loaded palette (`$0100`) is the title's: background set
  `$60` read from the PRG (`Title_Chr`, `$D534`), the backdrop `$11` in `$0110` and the cursor's
  `$2C`/`$20` in `$011A`, `$011E`, `$011F`. This holds through the title's fade-in, the title and its
  fade-out; Land Select loads its own palette. Each line's background must be on (a blanked frame
  keeps the menus' margins, the backdrop). With no margin (4:3, 8:7, or Widescreen off) the title is
  the original, credits included.
- **Kept.** The guest's rows 0-151 (the logo, the TM, GAME START, the difficulty row, Scrooge's
  sprites and the cursor) stay the guest picture, pixel for pixel. Rows 152-239 hold only the five
  green credit lines and the backdrop, so in the guest's columns they show the composition instead.
  The game still writes the lines: nothing changes in RAM, the PPU state or the machine picture.
  The About page carries the five lines word for word.
- **Composition**, back to front: the sky `$11`; Launchpad's clouds (the sky scene, `$78` = 2: top
  `9D 9E`, middle `AE 25.. AF`, bottom `BE BF`, colours `21 20 11`), 4 or 6 tiles wide, in rows 3-14
  of the margins and at least 3 tiles from each seam; the ending's brick wall (`D6`/`D7` by column
  and row parity, colours `11 16 27 0F`) on rows 24-29 across every column of the picture; piles of
  the ending's gold (colours `27 20 17`, colour 0 the sky) standing on row 23.
- **Piles.** Four sizes from the ending's pile tiles (`B4` and `B7` edges, `B5`/`B6` coins,
  `A5`/`A6` lumps, `A8 A9 / B8 B9` bags, `A7` a bag on the edge): BIG, 16x6, is the ending's own
  pile (nametable 0, rows 18-23, columns 12-27); MED 12x5, SMALL 8x4 and TINY 4x2 follow its rules.
  Each side has a list by guest tile column (the guest is 0-31, the left margin below 0, the right
  margin from 32): left (-13 BIG) (-3 TINY) (-23 SMALL) (-36 MED) (-41 TINY) (-60 BIG), right (28 MED)
  (27 SMALL) (41 TINY) (47 SMALL) (58 BIG) (78 MED). A pile shows when it fits whole in the picture
  and keeps at least one tile from every pile of its side placed before it. The first entry of
  each side crosses its seam; the second stands in for it on a narrow window. No pile tile lies in
  the guest's rows 0-151 (`wide_title_test` over every width).
- **Clouds.** Left (-8, row 6, 4 wide) (-17, 11, 6) (-23, 3, 4) (-34, 8, 6) (-44, 4, 4) (-52, 12, 4)
  (-62, 7, 6); right (36, 4, 6) (41, 12, 4) (50, 7, 4) (58, 3, 6) (66, 10, 4) (74, 5, 6) (84, 9, 4).
  A cloud shows when it fits whole.
- **Layout** (`nw_title_layout`): a pure function of the picture's width and the guest's column in
  it. Content near a seam never moves when the window grows; a wider window adds content outward.

| Window | Margins | Left | Right | Clouds |
|---|---|---|---|---|
| 1240x1080 | 27/27 | TINY across the seam | SMALL across the seam | 0 |
| 1440x1080 | 52/52 | TINY | SMALL | 0 |
| 1920x1080 | 112/112 | BIG across the seam | MED across the seam, TINY | 3 |
| 2688x1216 | 140/141 | BIG | MED, TINY | 4 |
| 3440x1440 | 158/159 | BIG | MED, TINY | 4 |
| 2560x1080 | 192/192 | BIG, SMALL | MED, TINY, SMALL | 6 |
| 5120x1440 | 298/299 | BIG, SMALL, MED | MED, TINY, SMALL | 8 |
| 3840x1080 | 352/352 | BIG, SMALL, MED, TINY | MED, TINY, SMALL, BIG | 10 |
| 1024x960 | 0/0 | the original title | | |

- **Tiles** (`nw_title_art`). Read once, at the first title frame, from the player's
  imported ROM (the PRG in memory) the way `Chr_LoadList` (`$C301`) loads them: the list pointer at
  `$C358`/`$C363` + list, records of (PRG bank << 4 | pages - 1, source page, PPU page) up to a byte
  with bit 7, the last record that writes a tile's page wins. The ending's pile screen takes list
  `$E121` + screen (9 for screens 0-3); the sky scene list 8 (`Scene_ScreenOff`, `$DF45`: scene + 6).
  Both were checked against the CHR RAM of the game's own frames (the decoded dumps of the ending's
  pile and the sky scene: CRC-32 41E557D0 and 21EC8A3D, equal to the lists read from the ROM). The
  tiles go to a buffer of the module, never to a file, the repository or the Nix store. A CRC-32 of
  each set decides: when a list, a page or a CRC does not verify, the title keeps the menus' margins
  (the blue field) for the run.
- **Fade.** Every composition colour follows the game's fade rule (`Fade_Step`, `$C28D`): shown =
  loaded - level, `$0F` when that sets bit 7. The level is the one that takes the loaded background
  colours (`$0100`) to the frame's own palette, the level most of the 12 colours agree on, the lowest
  of a tie. That is the game's fade variable `$000F` as the NMI showed it: `$000F` after the frame
  before on 188 of 188 title frames of `full_amazon` (`$F0`, left after the fade-in, read as 0; `$40`
  and `$30` both all black). `$000F` of the same frame is one frame early at each step (the NMI uploads
  a step's palette in the vblank after `Fade_Step` runs), and the margins would flash against the
  guest's own blue.
- **Colour.** Each line's emphasis and greyscale from its segment, and for each palette index the
  colour the guest picture shows for it on its background pixels, the native palette for the others
  (as the menus' margins), so a palette mod stays continuous at the seam.
- **Logs.** `--wide-log` marks the title's frames ` title=1 fade=<level>`; the window's exit line
  counts them (`... <menus> menu frames, <titles> of them the title's picture`).
- **Held back** (the brief's reasons): piles cut by the frame's edge, a dark top band, a gradient
  behind the logo, pickups or a second Scrooge on the piles, a Money Bin interior (the game has none).

## Results: title (2026-12-17, aka, ROMLESS builds on Linux)

Code ee784fb (the picture) and 47c4e6e (the About page). Base e0342af: its code is d1d6df9's
(e0342af changed docs only), so the base builds of the title merge were reused. The builds ran on
the tree before a clang-format pass that moved line breaks only. aka had no `korri-game-*` unit
(CPU pressure some avg10 0-15 at the starts); every step ran in a low-weight unit. GCC Release; the
window player in Xvfb (software rendering) with the frame harness's test hooks outside the
repository. Not Windows evidence. Proof: `proof/2026-12-17-title-moneybin-build/` in the main
checkout (ignored).

| Check | Result |
|---|---|
| Builds | `ducktales_native`, the window player and 13 unit tests: exit 0, no new warning |
| Unit tests | `wide_title_test` (new) and the other twelve (`wide_menu_test`, the wide tests, `ducktales_state_test`, `app_rom_test`): ok |
| clang-format 23.1.5 | the 10 changed C and C++ files: no change after the format pass |
| Tiles from the ROM | lists 9 (`$E121`, screens 0-3) and 8 (the sky scene) hold every tile; their CRC-32 equal the CHR RAM of the game's own frames (ending pile 41E557D0, sky scene 21EC8A3D) |
| Offline RAM hash, `full_amazon` 0-459 (the title into the Amazon) with five window shapes | identical to the base, and the 942,080-byte RAM dump too |
| Offline RAM hash, the five full routes, no option and `--wide-window 2688x1216` | identical to the base, 10 of 10; Widescreen = no option on every route |
| Offline `--wide-log` | equal to the base's but for ` title=1 fade=N` on 188 frames per shape with margins (frames 28-215), 0 at 1024x960 |
| Offline pictures, frame 150, against the brief's S mocks | 0 differing pixels at 2688x1216, 1920x1080, 2560x1080, 1240x1080, and at 1024x960 against its stress mock (the original title) |
| Fade level against `$000F` | 188 of 188 title frames equal `$000F` after the frame before (above); levels `$30` 28-32, `$20` 33-36, `$10` 37-40, `$00` 41-200, `$10` 201-204, `$20` 205-208, `$30` 209-215 |

Window: the state of `full_amazon` frame 21 loaded before window frame 151, the route's input, 420
frames (the title's fade-in, the title, START and its fade-out, Land Select, the Amazon's entry).

| Shape | Widescreen off against the base | RAM (on = off = base) | Title frames | Guest rows 0-151 = base | Credit pixels | Sky across both seams | 4:3 frames | Window frame 300 against the S mock |
|---|---|---|---|---|---|---|---|---|
| 2688x1216 | 420 of 420 identical | identical | 179 (160-338) | 420 of 420 | 0 | 420 of 420 | 0 | 0 of 3,268,608 pixels differ |
| 1920x1080 | 420 of 420 | identical | 179 | 420 of 420 | 0 | 420 of 420 | 0 | 0 of 2,073,600 |
| 2560x1080 | 420 of 420 | identical | 179 | 420 of 420 | 0 | 420 of 420 | 0 | 0 of 2,764,800 |
| 1240x1080 | 420 of 420 | identical | 179 | 420 of 420 | 0 | 420 of 420 | 0 | 0 of 1,339,200 |
| 2688x1216, Compact with Widescreen actors | - | identical to the base's | 179 | 420 of 420 | 0 | 420 of 420 | 0 | 0 of 3,268,608 |
| 1024x960 (4:3, no margin) | 420 of 420 | identical | 0 | - | - | - | - | Widescreen on = the base's on every frame (420 of 420) |
| 1171x960 with Pixel aspect 8:7 (k 4, 256 columns) | 420 of 420 | identical | 0 | - | - | - | - | Widescreen on = the base's on every frame (420 of 420) |

Title frames are the frames whose margins differ from the base's blue field; the fade's black steps
(`$30` and `$40`: window frames 157-159, and 339 until Land Select lights up) are black in both. Credit pixels: the green the base's guest
rows 152-239 show (`66EF00`) in the candidate's picture on title frames. The window's exit line
counts 318 title frames of 570 shown (the 150 frames before the load included). The About page
(the menu's self-test at 768x720 and 3840x2160) shows the five lines under the disclaimer, the
copyright sign included.

Not verified: the Windows build (MSVC, D3D, DPI), the ARM64 build and the phone, live resize over
the title, full screen, a palette mod in a run (the unit test covers the colour rule), the sprite
compositor off, Hidden, a ROM whose tiles do not verify in a run (the unit test covers the refusal),
frame rate (a title frame renders the guest once for its colours instead of the menus' two renders).

## Results: menus and land entry (2026-12-17, unzen, ROMLESS builds on Linux)

Code 22713b8 (menus) and 3b1e68d (land entry). Base 1615cef. aka had no owner session but CPU
pressure some avg10 39 at the check, so every build and run went to unzen (no `korri-game-*` unit,
no Jellyfin transcode; low-weight units, the window cases behind the shared gate of CPU pressure
under 5). GCC Release; the window player in Xvfb (software rendering) with the frame harness's test
hooks outside the repository. Not Windows evidence. Proof: `proof/2026-12-17-wide-title-select/`
in the main checkout (ignored), with the decode, the mocks and the plan.

| Check | Result |
|---|---|
| Unit tests | `wide_menu_test` (the source column over the window ladder and 1,500 offsets, the gate, the drawing: no sprite repeated, the left 8 columns, a palette mod, two segments) and the eight other wide tests: ok |
| clang-format 23.1.5 | the 8 changed C files: no change after the test file's one reflow |
| Offline RAM hash, five full routes (no option; `--wide-window` 1920x1080 and 2688x1216; the same with `--wide-hud compact`) | identical to 1615cef's on every frame, 5 of 5 routes each |
| Offline `--wide-log` against 1615cef's, both shapes | equal but for ` menu=1` on the menu frames (`full_amazon` 2,830 per shape, `full_moon` 6,450, `full_african_mines` 1,633, `full_himalayas` 393, `full_transylvania` 353) and the land entry frames, now wide: 25, 23, 22, 44 and 63 frames per shape (`full_amazon`, `full_transylvania`, `full_himalayas`, `full_moon`, `full_african_mines`); each was `why="not two segments"` before and has 0 of 49,152 seam pixels differing now (354 of 354 lines) |
| Offline, the menu frames' guest columns | the guest frame's 256 columns of the window picture equal the normal picture's: `full_amazon` frames 60, 120, 226, 280 and 300 at 2688x1216, 1920x1080, 2560x1080 and 1240x1080 (20 of 20 pictures) |
| Window, Widescreen off, against 1615cef | the picture and the RAM hash identical on every frame: the title into a land (410 frames, both shapes), the LAND CLEAR tally (120), the ending's pile, Duck Press and text screens (60 each), both shapes: 10 of 10 cases |
| Window, Widescreen on, RAM | identical to 1615cef's on every frame of the 10 cases, and equal to Widescreen off's; Compact equals Original (the title into a land, both shapes) |
| Window, Widescreen on, the guest frame | its rectangle equal to 1615cef's on every frame but the land entry's (17 of 410 frames, both shapes: the picture is wide there and slides against the room's left bound) |
| Window, 4:3 frames (margins all black while the guest's outermost 16 columns are not) | the title into a land: 274 of 410 frames before, 0 after, at 2688x1216 and at 1920x1080; the tally 120 of 120 before, 0 after; the pile and Duck Press 60 of 60 before, 0 after; the text screen 0 (black edges) |
| Window, frames drawn as menus | 443 of 560 shown frames in the title run (`menu frames` on the exit line); 266 of 270 in the tally run, 206 of 210 in each ending run |

Media: `media/title-landselect-level-2688x1216-after.mp4` and `-before-top-after-bottom.mp4` (the
same at 1920x1080), and `media/pairs/<screen>-<shape>.png` (before on top) for the title, Land
Select, the land entry, the tally and the three ending screens. In the fades the margins darken with
the border, and at a step where the border's colours are already black (the title's first fade-in
frames, Land Select's last) they are black with the guest's own background.

**Widescreen actors** (`--wide-objects on`, `--lag faithful`, 2688x1216 offline; the title into a
land in the window). The land entry frames are wide now, so the actors' window opens at the land's
first fade-in frame instead of at the first split frame, and the margins' objects spawn up to 21
frames earlier, while the land fades in. The RAM hash differs from 1615cef's from the land's first
frame of play on every route (`full_amazon` from frame 356, `full_transylvania` 376,
`full_himalayas` 416, `full_moon` 534, `full_african_mines` 376), and in the window from frame 466 of
the title run (spawns 10 against 4 by then). This follows the rule that activation follows the
picture the window shows; with actors off nothing of it runs. Since the title merge the land entry
is continuity's rule alone (`single_segment`), which covers the same frames ("Results: title merge").

Not verified: the Windows build (MSVC, D3D, DPI), the ARM64 build, full screen, live resize over a
menu, palette mods (the unit test covers the colour rule), the sprite compositor off, 8:7 pixel
aspect over a menu, the final trip's message on Land Select (no route reaches it), the ending's
later screens (the poke run's 2,600 frames), Hidden's reveal at a land entry that is now wide (a
plate shows from the first open-gate frame as before), frame rate (a menu frame adds two background
renders of the guest frame).

## Results: HUD (2026-12-16, unzen, `full_amazon`, 9,600 frames, ROMLESS builds on Linux)

aka had an owner session, so the builds and runs moved to unzen with the same harness (Nix
toolchain, `--builders ''`, low-priority units). Three offline runs of `ducktales_native` at
1920x1080 and 2688x1216: this change, this change with `--wide-hud off`, and 68e03e8.

| Check | Result |
|---|---|
| `wide_hud_test` | ok: plan shifts, group cuts, a HUD fixed while the guest slides, gameplay in front and behind, covered HUD pixels, records in the OAM and over Scrooge, a record changed after the builder ran, the split line, two unsafe frames |
| `wide_plan_test`, `wide_edits_test`, `wide_actors_test` | ok |
| RAM hash, all three runs | 535f3dfc...4c50, identical |
| `--wide-log` without the `hud=` and `band=` fields | identical to 68e03e8's, this change and `--wide-hud off` |
| Window PNGs with `--wide-hud off` against 68e03e8 | 36 of 36 identical (9 frames, 2 shapes, wide and normal) |
| Wide frames with the HUD docked | 6,596 of 6,596 at each shape; 0 kept whole (no unsafe frame) |
| Wide frames with gameplay in the band | 29: Scrooge's hat at the split line (frames 923-934, 1411-1412) and Scrooge up the vine (1363-1391), 4,714 pixels kept with the guest; 128 HUD pixels under him drawn from the HUD's render (frames 1371-1380) |
| Slide to the right bound, frames 1850-2060 at 1920x1080 | the guest's column moves 112 -> 151; the HUD boxes' outer edges stay at columns 9 and 470 on all 211 frames |

Two defects were found by these runs and fixed before the numbers above. The split line's
playfield in the right margin was painted over by the right group's backdrop (the unit test). The
HUD's sprite records were matched to the RAM after the frame, so on frame 6738 the HP dots and
four TIME sprites stayed with the guest. Records are now taken from the OAM as the builder copies
them (the HUD block while the band fetches sprites from `$1000`), or by their Y and X.

Window (Linux player in Xvfb, software rendering, state of frame 1900, compositor on):

| Check | Result |
|---|---|
| On at 2688x1216, guest at the left bound | left box at the picture's left edge, TOTAL and lives at the centre, TIME box at the right edge; 68e03e8 shows the whole HUD over the guest at the left |
| On at 1920x1080 and 2688x1216 | 441 and 466 of 700 shown frames wide (68e03e8 at 2688x1216: 463) |
| `config.ini` | `Widescreen` keeps its value in all runs |
| Off at 1920x1080 against 68e03e8 | not proven by the run: the harness times F9 by the wall clock, and 68e03e8 against itself matched 0 of 300 shots (a stray strip above the picture in one run). Off returns before any changed code (`wide_picture` in `native_window.c`). Proven since by frame: "Results: window identity by frame" |

Not verified: the Windows build, other lands and rows (the anchor table comes from the Amazon),
a frame that keeps the HUD whole (none on this route; the unit test covers it), palette or tile
mods over the HUD (a covered pixel comes from the native palette), a band object other than
Scrooge with the compositor (the records go behind it), `--decomp replace`, and live resize.

## Results: window identity by frame (2026-12-16, unzen, Linux player in Xvfb)

The F9 runs above could not compare two runs: F9 came at a wall-clock time, so the window frame
that `--present-out` names held a different machine frame in each run, and the "STATE LOADED"
note stays for 2.5 s of wall clock. This run uses a test hook outside the repository (a harness
patch of `native_window.c` under `DUCKTALES_PROOF_HOOKS`, applied the same way to both builds):
it loads the state before window frame 151, the F9 path without the note, and writes the CPU RAM
hash after every window frame. Each run shows 240 frames after the load, with no input, and reads
back every frame. Control: b182d27 with 6115dbb (the mod core's Linux build). Candidate: 943a628.
Window sized to the screen by `xdotool` during the title frames; [Game] DecompiledCode at its
default (on).

| State (route, frame) | Shape | Control against control | Candidate off against control | Candidate on against on |
|---|---|---|---|---|
| `full_amazon` 1900 | 1920x1080, 2688x1216 | 240 of 240 | 240 of 240 | 240 of 240 |
| `full_transylvania` 2500 | 1920x1080, 2688x1216 | 240 of 240 | 240 of 240 | 240 of 240 |
| `full_himalayas` 2500 | 1920x1080, 2688x1216 | 240 of 240 | 240 of 240 | 240 of 240 |
| `full_moon` 4000 | 1920x1080, 2688x1216 | 240 of 240 | 240 of 240 | 240 of 240 |

Each cell is both shapes: frames identical in decoded pixels and in the RAM hash. The candidate
with Widescreen off also matched the control with the state's tile model section loaded (240 of
240, three lands, both shapes). Widescreen on against the control: the RAM hash is identical on
240 of 240 frames everywhere, and the pixels differ on 233 (Amazon; the other 7 are black) or 240
of 240 frames, so the comparison sees a picture change.

Not verified: the African Mines (no sampled frame of its routes reached it), frames before the
load, input, scrolling and live resize in these runs, full screen, the Windows build.

## Results: room bounds (2026-12-16, unzen, ROMLESS builds on Linux)

The question: the frame proof's media showed rooms behind walls in the margins of Transylvania
(left) and the Moon (right). Are they rooms the player cannot see from there, or level data the
original shows too? Evidence from the ROM's maps (`tools/world_maps.py`), the collision classes of
the level data (checked against the game's `$0580`: 0 of 64 blocks differ on the resident pages),
the camera code and full frames of `ducktales_native` (state frames as in "Results: window
identity by frame"):

| Case | Map | What is in the margin | Verdict |
|---|---|---|---|
| Transylvania f2620, left margin at 2688x1216 | row 4, pages 1-7, view 1653 | a curtained room (world 1511-1567) past a stone wall (world 1568-1695) | Connected. The wall's two lower metatile rows (Y 160-191) are `$79`/`$7A`, class 3 kind 7 (`$D16B`: drawn behind, not solid). Holding Left from the state, Scrooge walks into the wall at frame 2675 (`$0600` bit 2 set while inside), comes out at world X 1571 at frame 2760, and the camera follows to 1413; the guest frame then shows the room |
| Moon f4120, right margin at 2688x1216 | row 4, pages 0-7, view 0 | open ground, a green overhang (page 1 columns 14-15, rows 0-3) and a background ship at world 515-537 | Connected. No wall column in pages 0-2: walking right brings the guest's view over them |
| Moon f2007, right margin | row 2, pages 0-6, view 768 after a row change | a 96-pixel wall (page 4 columns 0-5, world 1024-1119) and the room past it | Separate from Scrooge's side: the camera can reach world 1152 at most, and the picture showed to 1165 (2688x1216), 1216 (2560x1080), 1323 (5120x1440) |

With the walls (this change), at 1920x1080, 2688x1216, 2560x1080 and 5120x1440, on the five full
routes (`full_amazon`, `full_transylvania`, `full_african_mines`, `full_himalayas`, `full_moon`;
24,237 wide frames per shape):

| Check | Result |
|---|---|
| `wide_world_test` | ok: wall columns, the half block row, a class 3 metatile, the 9th block bit, the Himalayas passage open and closed, the reach both ways, Scrooge in a wall, outside the room, at the room's ends |
| `wide_edits_test`, `wide_plan_test`, `wide_actors_test`, `wide_hud_test` | ok |
| RAM hash, every route, before (57d1ef2's code) and after | identical |
| `--wide-log` without `bounds=`, before against after | identical on 4 routes; on `full_moon` 53 lines at 2688x1216, 87 at 2560x1080, 177 at 5120x1440 differ (frames 2001-2177, Moon row 2 after the row change above), 0 at 1920x1080. Each is the slide: world X lower, the guest further right |
| Transylvania f2620 and the Moon f4120 | unchanged: the bounds are 416-2048 and 0-2048, past the picture |
| Frame 2007, 2688x1216 | the picture shows world 615-1151 (was 628-1164): 13 columns past the camera's reach gone, 13 more on the left |
| Window, Moon state f2005 (header frame 2006), 2688x1216, 240 frames | Widescreen off against the build before: 240 of 240 identical (pixels, RAM). On, twice: 240 of 240 identical. On against the build before: RAM 240 of 240 identical; the picture slid by 13 columns, and at frame 270 the guest's playfield and the 524 world columns both show are identical pixel for pixel |
| The same at 5120x1440 | off 240 of 240 identical; on twice 240 of 240; on against before: RAM 240 of 240, the picture slid by 171 columns and the 682 columns both show are identical at frame 270 |
| Window, Transylvania state f2500, 2688x1216 | off 240 of 240 identical; on against the build before: 240 of 240 identical in pixels and RAM (the curtained room stays) |

The slide never cut a guest pixel: the bounds are clamped to the guest's view, and the seam fields
of the logs are unchanged.

Not verified: the Windows build; frames where a wall is in reach on routes other than these (the
routes reach no part of the African Mines); a wall opened by a tile edit while in reach (no route
edits a wall column; the unit test covers the edit mask); a state loaded without the tile model
next to a broken wall (the level data then says wall); the exact Scrooge probe offsets (the reach
is taken from his centre, so the picture may show up to his half width more than the camera can).

## Tile edits

A broken block or an opened passage changes the screen, not the map: the tile edit `$F574`
(RENDERING.md "Tile edits") queues the new metatile in `$0440`, and the original keeps it until its
column streamer draws that 32x32 block of the nametable again (MODS.md "Editing the level" says the
same of `dt.level.set`). The margins show what the nametables hold for each world block, without
reading the nametables, and keep nothing the game would not:

- **Model** (`native_wide_edits.h`). The two nametables are 128 slots of 32x32 (page parity, block
  row x 8 + column). A slot is bound to the screen index (`$24`) of the map block the game last
  decoded into it, and carries the metatiles (four tiles and the palette, by 16x16 quadrant) that
  the tile edit queued over it since. A page of the room gets the edits of the slots of its parity
  bound to its own screen index, so an edit is keyed by world block and a reused slot cannot leak
  into another page.
- **Watch** (`native_wide_watch.h`). The block decoder `$CCBD` and the tile edit `$F574` tell the
  model as they run: in the original 6502 code at two read-only `[[mod_function_hook]]` sites
  (`ducktales.widescreen.*`; the edit's comes after the decompiled routine's, so the C runs first in
  replace mode), in the decompiled C through `Level_Watch` (`decomp/level.h`), which also sees
  `dt.level.set`. The only JSRs to `$CCBD` are in `$C830`, `$CAA1` and `$CB94`, and to `$F574` in
  `$F4D8` and `$F506`, all decompiled (byte search of the ROM). A decode is bound only when `($22)`
  points at the screen of map cell (`$24` - `$2C`) / stride, page `$2C`. A decode of the row scroll
  (`$E9`) is bound to the screen it draws: the camera's screen `$2D` into the odd nametable (`$CAA1`),
  or the screen to its right (block columns 0-3) or left (4-7) into the even one (`$CB5A`/`$CB6E`),
  when `($22)` points at that screen; otherwise it unbinds its slot. Before 2026-12-17 every decode
  of the row scroll unbound its slot ("Results: invisible blocks").
- **Timing.** Uploads follow the NMI (RENDERING.md "Frame structure"): at a frame end that is not
  blanked, the decodes are handed over when `$19` is set, then the edits when `$1A` is set, and they
  apply to the next frame's picture, the frame the NMI that uploads them begins. While blanked
  (`$E8`) a decode is a direct draw and applies at once.
- **Reuse.** A decode into a slot (the streamer reusing it 512 pixels away, or drawing the same block
  again) drops its edits, as the nametable loses them. A wrapped edit (an object on another page of
  the same parity) lands on the block the slot shows, as on the console, and is counted.
- **Unknown.** At the start of each blank (the nametables may be cleared there, `$C203`), a change
  of land, leaving the lands, power-on, turning the watch on and a save state without the model,
  every slot becomes unknown. An unknown slot adds nothing: its world block shows the level data
  until the game decodes it again. A full pending list (64) does the same.
- **Save states.** F8 in the window and `--save-state` of `ducktales_native` write a section after
  the machine (`DTNWIDE1`, its size, the model) only while the watch is on; F9 and `--load-state`
  restore it, or forget it when it is absent. With Widescreen off the files are as before.
- **On and off.** The watch runs only while the Hor+ picture is in force: in the window with
  Widescreen on, in `ducktales_native` with a `--wide-window` (`--wide-edits off` draws the level
  data alone, the spike's picture). It reads the routines' inputs and returns; the RAM hash of a run
  is the same with it.

The block draw `$D068` (message box, the Moon's path opener) writes fixed nametable addresses
through `$0400` and is not watched: its frames blank or the decoder's opened-passage substitution
already draws its result.

## Results (2026-12-15, `full_amazon`, 9,600 frames, unzen, ROMLESS headless build on Linux)

| Check | Result |
|---|---|
| `wide_plan_test` | ok (14 shapes, slide cases, every view of a 2,048-pixel room) |
| RAM hash with and without `--wide-*` | identical, 9,600 lines (the render only reads the machine) |
| Same run twice | identical `--wide-log` |
| Wide frames | 6,596 of 9,600 at each shape. The rest are the title, Land Select, deaths and transitions |
| Seam: decoded background = guest background | 6,061 of 6,596 wide frames with 0 differing pixels. The other 535 differ by 18 to 412 of about 49,200 pixels (under 0.9 %), and no frame passed the 2 % limit |

The differing frames come in runs while the view stands still or moves slowly, for example frames
1749-1849 at view 1481 (206 pixels) and 6627-6977 around view 406 (206 to 412). "Results: tile
edits" below measures them.

## Results: tile edits (2026-12-15, aka, `full_amazon`, 9,600 frames, ROMLESS headless build)

Measurement first, with a scratch build (not committed) that logged, for every frame, the differing
seam pixels by 16x16 world cell, the `$0440` queue at the frame end and the streamer's state. Of the
535 frames with a seam difference (157,256 pixels):

| Class | Frames | Pixels | Where | What it is |
|---|---|---|---|---|
| Tile edit | 452 | 151,977 | cell (101, 11) frames 1749-1849; (34, 11) 6627-6977; (35, 11) 6687-6977 | Actual mutation: the queue held an edit of that cell at the frame end before (1748, 6626, 6686: tiles 66 67 76 77, a rock block become grass), and the difference starts on the next frame and lasts while the cell is in the guest's columns |
| HUD band | 83 | 5,279 | cell row 2 (lines 32-47) only, in even pages (cells 4-15, 44-47, 64-79) | Not a mutation and not the edit timing: in nametable 0 the streamer leaves tile rows 4-5 to the HUD (RENDERING.md "HUD guard"), and the seam compares them on the frames whose split falls above line 47 (hypothesis for the split line) |

No difference was a one-frame timing offset. The route queues 24 edits on 19 frames, every one
inside the guest's columns (its world X from the queue's PPU address and the camera); the other 21
change no pixel of the guest's background.

With the model (`--wide-window 1920x1080 --wide-window 2688x1216`):

| Check | Before (`--wide-edits off`, = eb30f21) | After |
|---|---|---|
| Frames with a seam difference | 535 (157,256 pixels) | 83 (5,279 pixels: the HUD band only) |
| Model counts (decomp off) | - | 1,145 decodes, 24 edits, 0 on an unknown slot, 0 wrapped, 0 overflows |
| Model counts (`--decomp replace`, the C path) | - | 1,145 decodes, 24 edits, 0 unknown, 0 wrapped; 83 frames with a seam difference |
| RAM hash with and without the watch | 535f3dfc...4c50 | the same, decomp off; replace mode also equal with and without (2393585...9af) |
| Frames 1850, 1900, 1950 (the broken rock at world X 1616 in the left margin) | the rock | grass, as the nametable holds it; frames 1749 and 6700 (edit inside the guest) unchanged |
| `--save-state 1799` with the model, then `--load-state` to frame 1999 | - | 400 of 400 log lines and 12 of 12 PNGs identical to the continuous run |
| The same from a state without the model | - | every slot unknown: the margin shows the rock (seam 206 pixels at frame 1800) |
| `wide_edits_test` | - | ok: upload timing, placement, reuse, same-frame decode and edit, blanks, lands, row scroll, a wrong `($22)`, overflow, wrapped edit, save and load |

Window (Linux build of the player in Xvfb, the harness of "Results: window", Decompiled code on, so
the C path):

| Check | Result |
|---|---|
| Widescreen off (no key), drawable 1920x1080, state f1800: eb30f21 and this change | the last 300 of 700 frame shots identical |
| Widescreen off, F8 | state file 12,828 bytes, no `DTNWIDE1` section, as before |
| On at 2688x1216, F9 of a frame 1900 state with the model | the left margin shows the broken rock as grass |
| The same state without the model | the left margin shows the rock |
| On, F8 then F9 | the file has the section (18,136 bytes); after F9 the left margin (900x816 drawable pixels) is the picture it had at F8, and its sequence of pictures after that repeats the one after F8 |

Not verified: the Windows build, `tests/quick_verify.py --runtime cycle` (the two new sites change
the ROM build's generated code; with them disabled it runs as before by construction, not by a run),
other lands, chests and the Himalayas and Moon passages, a message box over an edit, and a run that
leaves a block and comes back to it 512 pixels later.

## Results: window (2026-12-15, aka, Linux build of the native player in Xvfb)

The window build is Windows-only. These runs use a Linux build of `ducktales` (ROMLESS, Release,
GCC 15, SDL2 through sdl2-compat) in an Xvfb server, never a desktop, with a fresh `config.ini`
per run, a save state of `full_amazon` frame 1800 or 3000 from `ducktales_native` loaded with
F9, and `xdotool` to resize the window. `--present-out` reads back the renderer's pixels.

| Check | Result |
|---|---|
| Off (no key), drawable 1920x1080: the build before this change and after | the last 300 of 700 frame shots identical, frame for frame (decoded pixels) |
| On at 1920x1080, title frames | guest frame 1024x960 at (448, 60): k 4, centred, as the solver's 480x240 picture |
| On at 1920x1080, gameplay | the picture fills columns 0-1919; in 3 of 3 shots compared (view 1585, standing still) the margins outside columns 448-1471 equal the offline `--wide-out` margins pixel for pixel; the guest columns differ by the clean HUD split and the sprite compositor, which the offline render does not apply |
| On, live resize 1920x1080 -> 2688x1216 -> 1280x720 -> 1920x1080 | the next shots are 2685x1200 at (1, 8), 1278x720 at (1, 0), then 1920x960 again; 1,236 of 1,500 shown frames wide |
| `--widescreen on` with no key, 2688x1216 | 338 of 600 shown frames wide; `config.ini` keeps `Widescreen = off` |
| `--widescreen off` with `Widescreen = on` | no wide frame; `config.ini` keeps `Widescreen = on` |
| On with Pixel aspect 8:7 at 1920x1080 | title guest frame 1170 columns wide (256 x 4 x 8/7), centred |

Not verified: the Windows build (MSVC, D3D renderer, DPI scaling), full screen modes (Xvfb has
no window manager), the menu's Graphics page as drawn, `tests/window_smoke.py`, and any route
past the first room of the Amazon.

## Actors (spike: drawing proof, no activation)

Status: the margins can draw the objects the game keeps alive, at their real positions, but the
game keeps almost none of them alive outside the guest's 256 columns. Actors do not enter at the
expanded edge and they pop at the guest's edge. Safe activation at the picture's edges is not
built; the blockers are below. Nothing here changes the machine, the window or a default.

Trace (static reading of the decompiled C, confirmed by the run below):

- **Coordinates.** A world object (status `$0700` bit 5) has world X `$0730:$0720` (page 0-7, so
  16 bits never wrap). The builder (bank 5 `$80BE`) makes the 8-bit screen X `$0650` = world X -
  camera `$F3:$F2`, and draws the slot only when the high byte of that difference is 0 (the
  camera's page). Off the page it clears `$0600` bit 7 and draws nothing, and it deletes the slot
  when the low byte's distance (`|(int8)dx|`) is `$40` or more, except action `$5A`. Because only
  the low byte counts, an object `$1C0`-`$1FF` pixels away would be kept (6502 byte wrapping); the
  run saw no such object.
- **Frame order.** Objects move, the camera moves, the builder runs, then the spawner. The OAM is
  shown one frame later, so the RAM after frame f - 1 is what frame f's sprites were built from:
  the guest's view of frame f equals the camera after f - 1 on 6,596 of 6,596 wide frames.
- **Activation.** The spawner (bank 6 `$AEA0`) spawns a land record when its X enters
  [camera, camera + 255], at the edge the camera moved to; timed objects (`$B0AB`) appear at an
  offset from the camera (measured: + 248, once + 8). Both are the guest's columns.
- **Deactivation.** At least 14 kind handlers (kinds 6, 7, 8, `$0A`, `$11`, `$13`-`$17`, `$19`,
  `$1D` and two more in `enemies.c` and `props.c`) clear their own slot when `$0600` bit 7 is clear,
  that is the first frame after the builder found them off the page. The same bit gates the
  contact with Scrooge (`$F436`) and the block tests, so it cannot be widened for drawing alone.
- **Slots.** 15 object slots (1-15, `$F7BE` takes the highest free one); a spawn that finds none
  spawns nothing.

Drawing proof: `ducktales_native --wide-actors on` (no other build, no setting). For each live
world object that is not hidden, skipped (`$0600` = `$FF`) or blinked out, the builder's sprites
are rebuilt from the RAM after the frame before, with the world X as a signed int and no carry test
across X (the Y carry test and the HUD band stay), and drawn only in the margin columns, with the
frame's pattern tables, sprite size, palette, mask and background priority. The guest's columns
stay the guest's. Each log line ends with `actors=<pixels> check=<matched>/<sprites>`: the rebuilt
sprites that the builder kept in the guest's columns, matched against the shown frame's OAM.

## Results: actors (2026-12-16, aka, `full_amazon`, 9,600 frames, ROMLESS headless build)

`tools/wide_actors.py` on `--ram-dump` and `--wide-log` of the build before this change (c97c174),
then one run of this change with `--wide-actors on` at 1920x1080 and 2688x1216:

| Check | Result |
|---|---|
| RAM hash with `--wide-actors on` | 535f3dfc...4c50, as without it |
| `--wide-log` with the actor fields removed | identical to c97c174's |
| Rebuilt guest sprites found in the shown OAM | 130,177 of 130,438. The other 261 are in the 36 frames that follow a spawn: the spawner ran after the builder, so those slots are in the RAM but not in that OAM (the margin draws them one frame early) |
| Record spawns, by place | 74 of 74 in the guest's columns (at dx 254-255 walking right, the rest on entering a room) |
| Spawns without a record (timed: kinds 1 and `$0D`) | 13 of 13 in the guest's columns (dx 248, once 8) |
| Despawns in a margin | 65: 64 at dx -1 or -2 (kinds 7, 8, `$13`-`$15` by the handlers' own test; kinds 1 and `$0D` by a path not traced), 1 at dx -63 (kind 5, the snake: the builder's `$40` rule) |
| Wide frames with a live actor in a margin | 202 of 6,596 (1 or 2 actors): 176 are the snake (frames 1157-1332), the rest 1 frame each |
| Frames with margin sprite pixels drawn | 754 (121,225 pixels, the same at both shapes): the 202 above, and frames where an object on the page has sprites past the guest's edge, which the builder drops |
| Land records absent from the margins (not consumed, not hidden, not in a slot) | 17 distinct (kinds 8 blocks, 7 plants, 5 watchers, 2 a walker), on 5,990 (1920x1080) and 6,141 (2688x1216) wide frames |
| Live slots 1-15 | peak 12; no spawn lacked a free slot |
| Live slots + absent records in the picture (a lower bound for picture-wide activation) | peak 15 at 1920x1080; peak 16 at 2688x1216, over 15 on 29 frames |
| Objects kept only by the 8-bit distance | 0 |
| `wide_actors_test` | ok: signed X past the 8-bit screen X, flip, Y carry, HUD band, hidden, skipped, screen and blinking slots, slot order, margin columns only, background priority, the OAM check |

Frame 1332 at 1920x1080 shows the snake drawn on its ledge in the left margin at dx -63; in frame
1333 the builder has deleted it. Frame 871 shows a block for one frame at dx -1, gone in 872.

Not verified: other lands and rows, a route that walks left (the right edge's culling), timed
objects in the margins, the window (it does not draw actors), and the decompiled-C path
(`--decomp replace`) with the actors drawn.

### Blockers for actors that enter at the picture's edge

Each of these needs a change to the game's behaviour: an enhancement off by default, at a hook
site in `config/game.toml`, documented as changing timing (AGENTS.md). None is built.

1. **Spawn window.** `$AEA0` would have to spawn records when they enter the picture, not the
   guest. The picture's span is the window's, so the game's activation would depend on the window
   size, and an object would move and act earlier than on the console.
2. **Off-page removal.** The kind handlers above would have to keep objects that are off the page
   but in the picture, without the contact tests that share `$0600` bit 7 (a second flag, or the
   handler run in an isolated context as SMB Recompiled's resident actors are).
3. **Animation.** The builder advances an animation only for a slot on the page, so a kept object
   in a margin would freeze its frame.
4. **Slot pressure.** Picture-wide activation needs at least 16 live slots on this route at
   2688x1216 and the game has 15; the 16th spawn would fail and the record would wait until the
   window crossed it again. Wider shapes need more.
5. **Spawn lag.** A slot spawned after the builder is in the RAM one frame before the guest draws
   it; the margin drawing shows it one frame early (261 sprites on this route).

SMB Recompiled's two policies (`docs/WIDESCREEN.md` of `mstan/SuperMarioBrosNESRecomp`) map to
these: its classic policy draws a frozen preview at the record's place (a static replica, which
this spike does not do), and its viewport policy runs the original routines for residents outside
the native slots in an isolated guest context and hands them to native slots near the player
(blockers 1-4 at once).

## Actors: resident pool experiment (spike, offline)

Status: experiment, the kinds of "Resident kinds". It answers whether the viewport
policy of SMB Recompiled (residents outside the native slots, run by the original routines in an
isolated context, handed to a native slot near the player) works for DuckTales. Offline nothing
runs without its option; the window runs the same pool behind Widescreen actors ("Window
actors"), which owns the setting and the save-state section.

`ducktales_native --wide-actors on --wide-residents 02,14,1E,2F,35` (the kinds "Resident kinds"
proves; one kind, `02`, is the first experiment) at its site in each step of play ("Pool site"),
on the edges of the first `--wide-window`'s last picture:

- **Trigger.** A land record of a taken kind that is outside the spawner's window on the side the
  camera moved, not consumed and held by no live slot. Right (`$4B` bit 0): index at or past `$4C`,
  X in the picture's right margin (past camera + 255, before the picture's right edge and its room
  bound). Left (`$4B` bit 1): index below `$4D` and at or above the row's first record `$4E`, X in
  the left margin (left of the camera, at or right of the picture's left edge and its room bound).
  The record is spawned by the game's own `$AF2B` in an isolated call (`native_isolate_begin`, the
  decompiled code's mechanism; a left record with the window's left end at its own X, which `$AF2B`
  needs) and its 32 slot bytes are kept in the pool, outside the 15 slots.
- **Step.** In an isolated call per frame: the resident in a free slot of the copy, gravity and
  `$4A` set as `$8000` sets them, the kind's handler from `$802C`/`$806F` (bank 6), then the
  builder's slot routine `$80BE` (bank 5) with the camera moved so the slot is on its page, so the
  animation advances. The copy's `$0580` gets the level data's collision (`nw_world_collision`)
  for the resident's page and the neighbour its probes reach, except for each 32x32 block the game
  holds there (the tile edit model's slot bound to that page's screen): those keep the game's bytes
  and its edits. Scrooge is put 160 pixels from the resident on his side first (the contact guard,
  `nw_step_guard_x`): `$F436` compares only the low byte of the X distance, and the moved camera
  sets `$0600` bit 7, so a handler's own contact test would pass for a resident 256 pixels from him
  (natively such a slot is off the page and touches nothing). The copy is then dropped.
- **Picture.** After each frame the pool lists the builder's sprites of each resident's own 32
  bytes, made in an image of the RAM where the resident is the only live object, so a resident
  needs no free slot to be drawn. An object handed off at the edge in that frame is listed too: the
  OAM the next picture shows was built before the handoff. The next picture draws the list behind
  the live objects in the margins, and in the guest's columns on each pixel where the guest frame
  shows its background (no sprite pixel there by the native renderer's source map, and the guest's
  pixel equal to that render); a behind-background sprite only where that background is
  transparent. The guest's own sprites, the machine frame and every hash stay as they are.
- **Handoff.** When the spawner takes the record (the game's own spawn window reached it) the
  resident's bytes replace that slot's, or, when its X comes onto the camera's page first, it goes
  to the highest free slot while another slot stays free for the game's spawner (a deferral
  otherwise). From then on the game's code alone runs it.
  A handoff takes only a free slot or the slot the spawner gave the record. If the game removes a
  handed object off its page (the builder's `$40` cull), it goes back to the pool with its bytes of
  the frame before (a demotion), with `$0600` bit 7 set as every resident step leaves it (a handler
  that frees an off-page slot would free it again), and the pool releases it outside the picture
  (more than `$40` past either margin). The spawner passes the record when its window's end on the
  record's side reaches it (`$4C` past it on the right, `$4D` at or below it on the left). If the
  game removes it
  on its page (beaten, taken), a second spawn of its record is removed until the spawner passes the
  record (`$4C` past it). A spawn the builder would cull (more than `$40` past the page) is removed
  and the resident kept.
- **Audit** (at every step inside a land; `--wide-residents-audit on` runs it alone and writes
  nothing): no record in two live slots or in the pool and a slot, no handoff into a slot that is
  neither free nor the record's (a steal), and each record the spawner passed at either end with no
  slot holding it (a miss), with the free slots at that frame.
- **Slot-full harness** (`--wide-residents-full A:B`): in frames A to B the pool's slot chooser sees
  no free slot, so the deferral and the borrowed isolation slot run as with 15 live slots. The
  machine is not written.
- **Shadow** (canary, `--wide-residents-shadow RECORD`): a copy of the record's live slot is
  stepped the same way next to the game, with the real camera and with the margin settings, and
  compared with the game's slot field by field at every step. It writes nothing.

## Pool site

Status: spike. The pool's machine writes (the handoff, the removal of a second spawn) and
everything that decides them (activation, the resident steps, demotion, the audit, the listing for
the picture) run inside the machine frame, at a site `config/game.toml` declares, as AGENTS.md
requires of a gameplay change. Before this, the pool ran after each machine frame and wrote slots
between frames.

- **Site.** `ducktales.widescreen.actors` at `$DBE4` (`DT_SITE_WIDE_ACTORS`), length 8, CRC-32
  `0x99730F20` (the bytes `LDA $F2 / STA $25 / LDA #0 / STA $2E` of `FrameLoop_AfterSpawn`; computed
  from the ROM, the bytes are not committed). It is where the object spawner's RTS returns in the
  frame loop (the `JSR $AEA0` at `$DBE1`) and where the row change jumps back in (`JMP $DBE4` at
  `$E8DF`): after the objects moved, the sprites were built and the spawner took this step's
  records. So it runs once per step of play: not while paused, on the title, in Land Select, in the
  death and respawn sequence, or in a frame the console lags. The site is enabled only while the
  pool runs (`--wide-residents*` offline, Widescreen actors in the window); its callback returns 0,
  so the original instruction then runs as before.
- **Decompiled code.** Where the decompiled `FrameLoop_AfterSpawn` runs in place of the original
  (the cycle host's check and replace modes reach it at the resume point), its C first calls
  `Decomp_RaiseAfterSpawn` (replace mode only, as `Decomp_RaiseEvent`), which runs the same step on
  the C's image. On the native runtime the C never runs there: `$DBE4` is a resume point that is
  not timed, so after the decompiled spawner's RTS the original code goes on at `$DBE4` and the site
  fires (the exit line's `c=0`). The native player's default (Decompiled code on) and Original mode
  reach the pool through the same site.
- **Edges.** The step uses the edges of the last picture composed (`nw_residents_set_edge`): the
  window composes each machine frame's picture after it, offline the first `--wide-window` does. So
  at the first step after a frame that was not wide (a land's first frame, a state just loaded) the
  pool does not activate; it activates at the next step. The pool's save-state section carries the
  edges, so F9 resumes with the ones it was saved with.
- **Picture.** The step lists the residents' sprites for the next picture, as before; a frame
  without a step keeps the list.
- **Exit line.** Offline `wide residents: site steps= c= twice= skipped=` and in the window
  `sites= c= twice= skipped=`: the steps, how many the decompiled C made, steps in a frame that
  already had one, and C calls skipped because an isolated call was open.

## Results: resident pool (2026-12-16, unzen, `full_amazon`, 9,600 frames, ROMLESS headless build)

aka had no owner session but carried other agents' builds; the Hor+ harness and ROM are on unzen,
so the builds and runs went there (`nix develop --builders ''`, low-weight units). Base: d03a103.
The walker is record 148 (world X 1704, row 5); the game spawns it at frame 1727 (dx 255) and
Scrooge defeats it at frame 1802.

| Check | Result |
|---|---|
| Without `--wide-residents` | RAM hash and `--wide-log` (1920x1080 and 2688x1216, actors on) identical to d03a103 |
| Shadow of record 148, isolation | RAM hash and `--wide-log` identical to d03a103: the isolated calls leave the machine as it was |
| Shadow, before the encounter | 74 of 74 frames (1728-1801) equal in all 32 slot bytes with the real camera, and equal with the margin settings (moved camera, collision) but for the screen X and the on-page bit |
| Shadow, the encounter | from frame 1802 the game's slot has `$0690` = 1 and kind `$0B` (Scrooge's hit); the shadow is not hit. Contact is the player code's, on game slots only |
| Kind 2 handler writes outside its slot | `$10`, `$12`, `$40`-`$44` only (probe scratch); no player, sound, event or consumed byte |
| Experiment at 2688x1216: activation | frame 1633 at dx 396 (the margin's edge), 94 frames before the game's spawn |
| Natural movement | the resident walks left from 1704 to 1660, turns at the stone pillar at frame 1670 (the game's walker turns at 1660 too, at frame 1764) and walks right |
| Handoff | frame 1727, when the spawner reached the record: into the spawner's slot 8, at dx 279; spawner passed it at frame 1728; 0 duplicates, 0 deferrals, 0 isolation slots borrowed |
| After the handoff | the game's code turns it at X 1764 (frame 1757), and Scrooge's hit defeats it (kind `$0B`) at frame 1803; without the pool, at frame 1802 |
| Machine | RAM hash identical to d03a103 for frames 0-1726, different from 1727 (the handoff). At 17 sampled frames to 9,599 the land, row, camera, Scrooge's X, money and lives match d03a103; Scrooge's Y differs by 1 at frame 1850; `$C0`-`$C3`, stack and OAM bytes differ (not identified) |
| Determinism | two runs: RAM hash, `--wide-log` and resident log identical |
| Slots | peak 12 live slots in both runs; the pool used none before the handoff |
| Collision | the resident's own page was held by the game on every step (5,652 cells kept); 3,988 cells of the page ahead, which the game does not hold, came from the level data |
| Experiment at 1920x1080 | activation at frame 1652 (dx 367), handoff to the spawner's slot at frame 1727 (dx 257); on 38 frames (208 sprites) part of the resident overlapped the guest's columns |

Defects found by the canaries before these numbers: the first collision rule wrote the level data
over the game's own page, which would have made the rock Scrooge broke at frame 1748 (page 6 cell
42, `$00` -> `$40`) solid again for the resident. The rule now keeps every block the game holds.

What the experiment shows and does not show:

- **Shown.** One real walker enters at the expanded edge, moves through the level with the game's
  own handler and collision, animates, and becomes a game object at one deterministic frame with one
  identity; the game's code then gives it its wall turn and Scrooge's hit.
- **Edge cut (demonstrated).** A resident whose X is past the guest's page but whose sprites
  reach into the guest's 256 columns shows only its margin part (38 frames at 1920x1080): the
  guest's columns are the guest's, and the game's builder draws no object off its page. Natively the
  object is not drawn at all there. Removing the cut needs a change to what the guest frame shows.
- **Gameplay change.** The walker reaches Scrooge in another place and direction than on the
  console, and the activation frame depends on the picture's width (94 frames early at 2688x1216, 75
  at 1920x1080). It is an enhancement by the rules of AGENTS.md; the experiment uses frame-boundary
  writes, not a `config/game.toml` hook site.
- **Not exercised here.** The edge handoff into a free slot and its deferral: see "Results:
  resident edge handoff". The left edge, other kinds (shot throwers, kinds that test contact in
  their handler, blocks that other objects stand on), other routes and lands, `--decomp replace`,
  and the window. The resident runs after the frame on the end-of-frame RAM, not in the middle of
  `$8000`: equal for kind 2 (the shadow), not shown for kinds that read other slots.

## Results: resident edge handoff (2026-12-16, unzen, ROMLESS headless build)

The walker reaches the guest's page before the spawner only when the camera stops short of its
record. The route `cut1705` is `full_amazon` up to frame 1704, then no input from frame 1705
(2,400 frames): Scrooge stops with the camera at 1415, so the spawner's window ends at 1670 and
never reaches record 148 at 1704, while the walker's path (1660-1764) crosses the page's edge at
1670. aka had an owner session (a game) when the runs began, so the builds and runs went to unzen
(`nix develop --builders ''`, low-weight units, CPU pressure 0.00-0.43 at each start). Base:
604c2b3. Proof: `proof/2026-12-16-hor-plus-resident-handoff/` in the main checkout (ignored).

| Check | Result |
|---|---|
| Without `--wide-residents` (default) | RAM hash and `--wide-log` identical to 604c2b3 on `cut1705` (2,400 frames) and `full_amazon` (9,600); the `full_amazon` hashes also equal d03a103's |
| `--wide-residents-audit on` alone | RAM hash identical to 604c2b3 on both routes (and `--wide-log` on `cut1705`); 0 violations, 0 misses |
| Edge handoff at 2688x1216 | activation at frame 1633 (dx 396); at frame 1836 the walker reaches dx 255 and goes to the highest free slot, 15 (8 free); the RAM hash equals 604c2b3's to frame 1835 |
| After the edge handoff | the game's code turns it at the pillar (X 1660) and walks it right; its builder deletes it at dx 320 (frame 1908); the pool takes it back (demotion) at dx 319, walks it to the wall at 1764 and back, and hands it off at the edge again. 4 handoffs (slots 15, 15, 14, 14), 3 demotions in 2,400 frames |
| Owners | from a RAM dump, independent of the audit: record 148 is in the pool (511 frames) or in one slot (256 frames) on every frame from 1633 to 2399, never in both, never in two slots; audit: 0 violations, 0 steals, 0 misses |
| Native slots | every handoff slot was free the frame before; peak 8 live slots; the 9 native spawns of the base run in frames 1600-2399 (6 records, 3 timed kind `$0D`) all happen; one timed spawn goes to slot 14 (slot 15 held the walker) and one comes a frame later (2167, base 2166) |
| Deferral (harness, slots full in frames 1830-1860) | 18 deferrals at frames 1836-1853 (dx 255 to 245 and back), the machine written by nothing (RAM hash equal to 604c2b3's to frame 2010); the walker turns at the pillar and leaves the page at frame 1854 before the window ends, so the next handoff is the next pass, frame 2011 into slot 14 (7 free) |
| Deferral at the spawner (`full_amazon`, slots full in frames 1700-1730) | the spawner's handoff at frame 1727 into its slot 8 is unchanged: the RAM hash equals the run without the window on all 9,600 frames (the 28 steps in the borrowed isolation slot equal the steps in a free one) |
| `full_amazon` with the pool | equal to the first experiment (604c2b3) on all 9,600 frames: spawner handoff at 1727 into slot 8, 0 violations, 0 misses |
| Determinism | two runs of `cut1705`: RAM hash, RAM dump, `--wide-log` and resident log identical |
| 1920x1080 | activation at 1652 (dx 367), edge handoff at 1855 into slot 15 (dx 255), the same cycle 19 frames later |

What the edge handoff shows:

- **Guest-edge cut.** While the walker's X is at dx 256-263 and in the three frames around the
  handoff (1835-1837 at 2688x1216, 1854-1856 at 1920x1080), the part of its sprites inside the
  guest's columns is missing and only the margin part shows. The frame after the handoff (1837) is
  still cut: the guest shows the OAM the game built before the handoff. From 1838 the guest draws
  the whole walker. Natively nothing is drawn there.
- **Deferral is invisible.** With no free slot, a deferred resident on the page is neither in the
  game (no contact, no guest sprites) nor in the margins: the margin drawing puts residents in free
  slots of its RAM image, and there are none (31 undrawn frames, 1830-1860, 18 of them on the
  page). It costs the walker a whole pass here.
- **Gameplay change.** On this route the console never spawns the walker; with the pool it walks
  in and out of the page next to an idle Scrooge, and a timed spawn takes another slot and comes a
  frame later.

Defect found and fixed by these runs: after an edge handoff, the builder deleted the walker at dx
320 (inside the 2688x1216 picture), and the record stayed in the handed list, so the pool never
took it back and a later spawn of the record by the game would have been removed as a duplicate.
A removal off the page now demotes the object to the pool; a removal on the page keeps the old rule.

Not shown: a real 15-slot pressure (the deferral used the harness window; the routes peak at 8 and
12 live slots), a deferral while the spawner reaches the record, a beaten handed walker before the
spawner passes it (the demotion versus the duplicate rule), the left edge, and the window.

## Results: resident picture (2026-12-16, aka, ROMLESS headless build)

The picture draws the residents from their own bytes and over the guest's background. Base:
cb9d71d. aka had headroom and no owner session (CPU pressure 0.00 at the build and at each run's
start). Proof: `proof/2026-12-16-hor-plus-resident-visible/` in the main checkout (ignored).

| Check | Result |
|---|---|
| Without `--wide-residents` (default) | RAM hash, `--wide-log` and the 51 canvases (frames 1820-1870, 2688x1216) identical to cb9d71d on `cut1705`; RAM hash and `--wide-log` identical on `full_amazon` (9,600 frames) |
| `--wide-residents-audit on` alone | RAM hash and `--wide-log` identical to cb9d71d on `cut1705`, RAM hash on `full_amazon` |
| Machine with the pool | RAM hash and RAM dump identical to cb9d71d with `--wide-residents 02` on `cut1705` (both shapes), with the slot-full harness, and on `full_amazon` with and without its harness window; resident event log identical but for the new `show` lines; the guests' own pictures (`-native.png`, 12 frames) identical |
| Owners | record 148 in the pool 511 frames and in one slot 256 frames (1633-2399), never two owners (RAM dump); audit 0 violations, 0 misses, 0 steals; every handoff slot free the frame before |
| Edge handoff at 2688x1216 | walker pixels in the picture per frame, 1834-1838: cb9d71d 296, 277, 254, 225, 451 (guest columns 0 until 1838); now 439, 450, 452, 447, 451. Pixels drawn in the guest's columns from 1827 (5) to 1837 (222); from 1838 the guest's own OAM draws it (251) |
| Edge handoff at 1920x1080 | the same 19 frames later: 1853-1857 cb9d71d 296, 277, 254, 225, 451; now 439, 450, 452, 447, 451 |
| Guest pixels changed | only on frames with a listed resident, and at most the resident pixels drawn there (`over=`): 222 of 282 at frame 1837; 0 elsewhere |
| Slot-full harness (1830-1860) | cb9d71d draws nothing of the walker in frames 1831-1861; now it is drawn on every frame (384-466 pixels), 18 of them deferred on the guest's page |
| Determinism | two runs: RAM hash, RAM dump, `--wide-log`, resident log and canvases identical |

What it shows and does not show:

- **Continuity.** The walker is drawn whole on every frame from its activation through the edge
  handoff, and through a deferral with no free slot. A deferred walker is drawn but not in the
  game: it touches nothing and Scrooge cannot touch it.
- **Exit cut (not changed here).** After a handoff the walker is a game object, and when its X walks
  off the guest's page the game's builder stops drawing it while its sprites still reach into the
  guest's columns (frames 1855-1861 at 2688x1216: 0 guest pixels, 256 at 1855 in the harness run
  where it is still a resident). See "Results: resident exit".
- **Not shown.** A resident over a guest sprite (none overlapped in these frames; the unit test
  covers the rule), behind-background residents on a real route, the left edge, and the window
  (the window draws no actors).

## Results: resident exit (2026-12-16, aka, ROMLESS headless build)

The picture draws the part of a handed walker that the game's builder leaves out when the walker
walks off the guest's page. Base: cf7d11d. aka had headroom and no owner session (CPU pressure some
avg10 0.6-2.6 at the builds, 0.00-1.14 at each run's start). Proof:
`proof/2026-12-16-hor-plus-resident-exit/` in the main checkout (ignored).

Rule (presentation only): after each frame, an object the pool handed to the game is an **exit**
when the game still holds it (its record in its handoff slot, live, not beaten), its world X is off
the camera's page (dx outside 0-255, `$0600` bit 7 clear: the builder drew none of it), and its
sprites reach into the guest's columns. Its sprites come from that live slot's bytes after the frame,
the bytes the next picture's margins draw it from as a live object. They are drawn in the guest's
columns alone, on the pixels where the guest shows its background, in front of the residents; the
margins draw only the live object, as before. Each picture counts the exit sprites that the shown OAM
holds (`found=`). When the game culls the walker (dx 320), the pool owns it again and draws it as a
resident; no frame lacks an owner to draw from.

| Check | Result |
|---|---|
| Without `--wide-residents` (default) | RAM hash, `--wide-log` and 580 canvases (frames 1820-2399, 2688x1216) identical to cf7d11d on `cut1705`; RAM hash and `--wide-log` identical on `full_amazon` (9,600 frames); audit alone identical too |
| Machine with the pool | RAM hash, RAM dump and event log (without `show` lines) identical to cf7d11d on `cut1705` (both shapes, and the slot-full harness) and on `full_amazon`; `--wide-log` identical but for the residents' counts (`cut1705`, 2688x1216); the guests' own pictures (`-native.png`, 12 frames) identical |
| Exit at 2688x1216 | walker pixels in the guest's columns, 1855-1868: cf7d11d 0 on every frame; now 256, 232, 205, 175, 139, 116, 96, 77, 58, 29, 19, 9, 5, 2 (the part still on the guest's side of the edge). The later passes (from 2030, 2206 and 2380) gain 2-256 pixels in the guest's columns on each exit frame |
| Exit at 1920x1080 | the same 19 frames later (1874-1887) |
| Identity | 54 exit lines (`cut1705`) and 37 (slot-full harness): each from the RAM dump the record's only live slot (15 or 14), world coordinates, off the page by the logged dx, bit 7 clear, not in the pool |
| No second drawing | `found=0` on every one of the 129 pictures with exits (both shapes); new against cf7d11d differs in the margins on 0 of 429 compared frames, and in the guest's columns only on frames with exits |
| Owners | record 148 in the pool 511 frames, slot 15 144, slot 14 112 (1633-2399), never two owners (RAM dump) |
| Determinism | two runs: RAM hash, RAM dump, `--wide-log`, resident log and canvases identical |
| `full_amazon` | no exits: the spawner's handoff at 1727 and the record passed at 1728 |

What it shows and does not show:

- **Exit continuity.** The walker stays whole from its activation through the handoff and out of
  the guest's page; nothing of it is cut at the guest's right edge in either direction on this
  route.
- **The guest frame.** Changed only on the exit pixels that show the guest's background. A
  behind-background sprite and an exit over a guest sprite follow the unit-tested rule; neither
  happened on this route.
- **Not shown.** An exit at the left edge, an object the spawner placed (its record is passed at
  once, so it is the game's own and keeps the console's cut), a handler that frees its own slot
  off the page (kinds 6, 7, 8 and others: no state survives the removal, so no exit; the pool's
  demotion covers only its own kind), other kinds and routes, and the window.

## Resident kinds (survey)

Which object kinds can be residents? `--wide-residents-survey FILE` (`native_wide_survey.[ch]`,
offline, writes nothing) answers it from the game itself. After each frame in a land, every live
slot that holds a land record is stepped in isolated calls on that frame's end RAM, as a resident is
stepped, and compared with the game's slot after the next frame:

- **Real:** the real camera and the machine's collision. **Margin:** the camera moved so the slot is
  on its page and the level data's collision, as a resident runs; compared on frames the slot is on
  the page before and after. **Guarded:** the margin step with the contact guard, on those frames
  while Scrooge is not within 64 pixels (a contact there is the player code's). The screen X and
  `$0600` bit 7 are left out of every comparison (the builder's, from a camera the step does not
  know).
- **Player:** the margin step again with Scrooge 160 pixels away on his side (far), on the other
  side (side) and 256 pixels away at the slot's Y (alias); a changed result reads his distance, his
  side, or has a contact test that the 8-bit distance of `$F436` would pass. **Others:** the step
  again with every other slot not live.
- **Effects:** the handler's writes outside the slot (the stack aside), slots it makes live, its own
  removal; and the game's spawns and removals by side, with who removed the slot (the handler, the
  builder's `$40` cull, or neither).
- **Census:** the land's records by kind, from the spawn tables (`$60`-`$69`).

Five full routes, 2688x1216; frames are slot frames summed over the routes. `full_african_mines`
plays Transylvania (land 1: its census and its kinds are Transylvania's), so land 1's kinds count
twice. The real step's counts are in the proof's table, not here. In the decompiled handlers
(`src/decomp/objects/`), kinds `$14`, `$1E`, `$2F` and `$35` call `Obj_TouchScrooge` themselves:
the alias test changes the slot's own bytes for `$14` (revealed) and `$35` (a message), and for
`$1E` and `$2F` a contact writes only outside the slot (Scrooge's knock-back, a warp request; `$1E`
is beaten by it while the power-up runs). Kind 2 does not: its contact is the player code's.

| Kind | Census (land:records) | Frames | Margin equal (on page) | Mismatch near / far | Guarded equal | Writes outside the slot | Children | Scrooge far / side / alias | Others | Native removal off page: left, right (by) | Decision |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `$02` walker | 0:2 | 75 | 74 / 75 | 1 / 0 | 59 / 59 | `$10`, `$12`, `$40`-`$44` (probe scratch) | 0 | 0 / 1 / 0 | 0 | none (beaten on the page) | **resident** |
| `$14` hidden item | 0:26 1:25 3:26 4:22 | 25,636 | 25,572 / 25,595 | 23 / 0 | 19,624 / 19,624 | none | 0 | 0 / 0 / 9,691 | 0 | 28, 12 (handler) | **resident** (guard needed) |
| `$1E` ledge walker | 4:6 | 312 | 222 / 222 | 0 / 0 | 176 / 176 | `$10`, `$12`, `$40`-`$42` | 0 | 0 / 0 / 0 | 0 | none | **resident** (contact test in handler) |
| `$2F` door | 0:1 1:6 | 4,107 | 3,871 / 3,871 | 0 / 0 | 2,937 / 2,937 | none | 0 | 0 / 0 / 0 | 0 | 4, 0 (builder) | **resident** (contact test in handler; no sprites) |
| `$35` talker | 0:3 1:2 3:2 4:4 | 1,252 | 1,166 / 1,168 | 2 / 0 | 470 / 470 | none | 0 | 0 / 0 / 334 | 0 | 2, 0 (builder) | **resident** (guard needed) |
| `$05` watcher | 0:2 | 987 | 732 / 811 | 41 / 38 | 372 / 410 | random `$C2`, sound ring `$C6`-`$CB` | 0 | 0 / 589 / 0 | 0 | 1, 0 (builder) | native: unequal far from Scrooge, sound writes |
| `$07` snapper | 0:12 | 1,237 | 1,152 / 1,235 | 76 / 7 | 743 / 751 | random, sound ring, slot 13's bytes | 1 | 1 / 1 / 734 | 0 | 2, 0 (handler) | native: child slot, writes another slot |
| `$08` block | 0:82 1:68 3:56 4:120 | 54,252 | 54,109 / 54,117 | 5 / 3 | 37,669 / 37,672 | tile edit queue `$0440`-`$044D`, `$5B`-`$5C`, collision `$05A9` | 0 | 0 / 0 / 17 | 0 | 94, 26 (handler) | native: other objects test against it (`Obj_FindBlock`), tile edits, unequal |
| `$10` charger | 1:10 | 1,144 | 1,060 / 1,060 | 0 / 0 | 712 / 712 | sound, tile edit queue | 0 | 0 / 6 / 0 | 2 | 2, 0 (builder) | native: tile edits and sound, reads other slots |
| `$12` block dweller | 1:9 | 4,889 | 3,096 / 4,603 | 1,099 / 408 | 1,672 / 2,080 | other slots' bytes, sound | 738 | 0 / 2 / 0 | 736 | 4, 0 (builder) | native: children, unequal |
| `$15` chest | 0:5 1:21 | 9,896 | 9,148 / 9,884 | 372 / 364 | 5,415 / 5,779 | none | 0 | 0 / 0 / 469 | 0 | 12, 0 (handler) | native: hitbox unequal far from Scrooge |
| `$1C` leaper | 3:12 | 5,862 | 4,742 / 4,950 | 0 / 208 | 3,589 / 3,797 | other slots' bytes, sound, `$22`-`$23` | 36 | 0 / 0 / 336 | 2 | 5, 1 (builder, other) | native: children, unequal |
| `$20` bobber | 4:14 | 2,672 | 2,027 / 2,588 | 365 / 196 | 573 / 769 | none | 0 | 0 / 1 / 0 | 0 | 2, 0 (builder) | native: unequal far from Scrooge |
| `$26` Transylvania boss | 1:1 | 5,054 | 4,862 / 5,054 | 48 / 144 | 4,376 / 4,520 | other slots, sound, `$05EF` | 10 | 0 / 12 / 0 | 0 | 2, 0 (other) | native: boss, children |
| `$00`, `$09`, `$0B`, `$13` | none (a record's slot after a change of kind) | 16,444; 60; 360; 2,130 | | | | `$09`, `$13`: sound ring, other slots, the power-up `$74`-`$77`, `$0326` | | | | | native: not a record's kind; `$00` is moved by other code (93 far mismatches), `$13` reads Scrooge by alias (1,376) |
| `$06`, `$0A`, `$0C`, `$0E`, `$1F`, `$21`, `$23`, `$24`, `$29`, `$2A`, `$2C`, `$2E`, `$30`, `$39`, `$3C`, `$3D`, `$3E`, `$40`, `$41` | 0:5 3:7, 0:33 3:5, 0:1, 0:1, 4:5, 1:3, 3:1, 3:1, 4:1, 3:1, 4:1, 0:1, 1:1 3:1, 4:1, 1:2, 3:1, 4:1, 1:1, 4:1 | 0 | | | | | | | | | native: never live on the five routes, no evidence |

Rule for a resident kind: a record's kind with frames on the routes; margin and guarded steps equal
to the game on every on-page frame where Scrooge is not near (the near mismatches are his contacts,
which the player code makes); writes outside the slot only to the probe scratch; no child slots; no
read of other slots; no read of Scrooge's distance past contact. A read of his side only (kind 2's
`Obj_FaceScrooge` on its first step) is kept: the guard keeps his side. `--wide-residents` refuses
every other kind.

Left and right edges, natively (the survey) and with the pool (the runs below):

| Kind | Native spawns, left / right half of the page | Native removal off the page | Pool activations, left / right margin (five routes) | Visible |
|---|---|---|---|---|
| `$02` | 0 / 1 | none | 0 / 1 (no left case on the routes: the Amazon camera stops 15 pixels past record 148, and the walker's 1660-1764 never reaches the cull) | yes |
| `$14` | 16 / 57 | handler, 1-3 pixels past either edge | 23 / 59 | no (hidden until touched) |
| `$1E` | 1 / 1 | none | 0 / 1 (Moon, an edge handoff) | yes |
| `$2F` | 0 / 12 | builder, `$40` past the left edge | 2 / 8 | no (no sprites) |
| `$35` | 0 / 2 | builder, `$40` past the left edge | 0 / 2, and 1 left on the scripted left route | yes |

The kind's step is the same on both sides: the margin and guarded comparisons hold for slots
facing left and right (`$02`: 38 of 38 and 36 of 37; `$1E`: 127 of 127 and 95 of 95; the other
three face left only). The pool's left edge is the same code for every kind; it is exercised by
`$14`, `$2F` and `$35`.

Defects found by the survey and fixed before the numbers below:

- **8-bit contact.** `$F436` compares the low byte of the X distance. A resident has `$0600` bit 7
  set, so its handler's contact test passed for Scrooge 256 pixels away (the hidden item revealed
  itself 9,691 times in the alias test, the talker 334 times). The contact guard puts Scrooge 160
  pixels from the resident on his side for its step.
- **Demotion of a self-removing kind.** A hidden item handed to the game and removed off the page
  by its own handler came back to the pool with bit 7 clear and freed itself at its first resident
  step. A demotion now sets bit 7, as every resident step leaves it.
- **Slot displacement.** On `full_transylvania` the slots were full when the spawner passed record
  126 (a hidden item; the console misses it at frame 1330). The pool handed its resident 126 into
  the one slot that freed at frame 1331, and the game then missed block record 127 at frame 1341,
  which it spawns natively. An edge handoff now leaves one slot free for the spawner: 126 waits
  (31 deferrals) and 127 spawns as on the console.

## Results: resident kinds (2026-12-16, aka, ROMLESS headless build)

Base e5c3487. Code a66396e, 6f47de4 (the runs) and 64d46ce (the kind check: argument parsing only;
`02,14,1E,2F,35` gives the run's RAM hash at frame 1799, `05` and `02,08` are refused). aka had
headroom and no owner session (CPU pressure some avg10 0.00 at the build). Proof:
`proof/2026-12-16-hor-plus-resident-kinds/` in the main checkout (ignored). Both shapes (2688x1216
and 1920x1080) unless named.

| Check | Result |
|---|---|
| Without `--wide-residents` (default) | RAM hash and `--wide-log` identical to e5c3487 on all five full routes |
| `--wide-residents-audit on` alone | RAM hash and `--wide-log` identical to e5c3487 on all five; 0 violations; 1 miss on `full_transylvania` and `full_african_mines` (record 126 at frame 1330, no free slot: the console's own) |
| `--wide-residents-survey` alone | RAM hash identical to e5c3487 on all five (2688x1216); the kind table above, the same on two builds |
| `--wide-residents 02` against e5c3487 | RAM hash, RAM dump, `--wide-log` and event log identical on `cut1705`, `cut1705` with the slot-full harness (1830-1860) and `full_amazon`: the walker is unchanged by the generalisation and the guard |
| Pool `02,14,1E,2F,35`, five routes | audit 0 violations (two slots, pool and slot, steal), 0 duplicates, 0 misses on every route |
| Owners from the RAM dump (independent) | every route: 0 frames with a record in two slots, 0 in the pool and a slot, 0 steals; 64 handoffs (3 edge, 61 spawner) |
| Activations | `full_amazon` 24 (6 left), `full_transylvania` 24 (7 left), `full_african_mines` 24 (7 left), `full_himalayas` 11 (3 left), `full_moon` 13 (2 left) |
| Determinism | two runs of each route: RAM hash, RAM dump, `--wide-log` and event log identical |
| Left edge, scripted (`full_transylvania` to 1309, then Left held; 2,000 frames) | the talker (record 109, world X 648) activates in the left margin at frame 1310 (dx -64) and is drawn there from the next picture; the spawner reaches it at frame 1353 (dx 0) and the pool hands it into the spawner's slot 11; natively it appears at frame 1353. 0 violations, 0 misses; owners from the RAM dump: 0 two-slot, 0 pool-and-slot, 0 steals |

Media: `media/left-edge-talker-off-left-pool-right-2688x1216-f1310-1356.png` (canvas columns
0-199, rows 60-124, x3, red: the guest's left edge; frames 1310, 1320, 1330, 1340, 1350, 1353,
1354, 1356; left without the pool, right with it).

What it shows and does not show:

- **Shown.** Five kinds step as the game does on every compared frame of the routes, and the pool
  runs them at both edges with one owner per record; a non-walker (the talker) enters from the left
  margin, is drawn there for 42 frames before the console would show it (the canvases without the
  pool differ on frames 1311-1353 only, of 1300-1360), and becomes the game's object at the frame
  the spawner reaches it, with one identity.
- **Gameplay change.** A spawner handoff gives the game the resident's bytes, so the RAM hash
  differs from the run without the pool from the first one (Transylvania, Himalayas, Moon; the
  Amazon's runs equal the kind-2 run). It stays an offline experiment.
- **Not shown.** Kind 2 and kind `$1E` at the left edge (no case on the routes), the African Mines'
  own records (no route reaches the land), the 19 kinds never live on the routes, a kind whose
  handler reads Scrooge's side in a way the guard changes (none of the five), the reserve rule with
  two spawns in one frame, `--decomp replace`, and the window.

## Actors at the picture's edge

Status: spike in the window behind Widescreen actors (off by default), and offline with
`ducktales_native --wide-objects on`. It replaces the resident pool in the window: every object
kind enters and leaves at the edges of the picture the window shows, as the game's own object in a
game slot (contact, damage, children, sound). It changes the game: the game meets each object when
the picture reaches it, earlier than on the console, and a wider window meets it earlier still.

Measured first (this slice's offline runs, 2688x1216, the five full routes): the pool's resident
rule refused every kind with children, writes to other slots, sound or tile edits, and those kinds
cover most enemies. The game itself has three 256-column assumptions; widening them in the game's
own routines makes every kind a real object at once, with no per-kind replica:

- **Spawn window.** `Spawn_Update` (bank 6 `$AEA0`, `level/spawn.c`) spawns the land's records as
  they enter the picture's world columns L..R and passes them as they leave, instead of the
  camera's 256 columns. L and R are the last wide picture's margins at the camera now, cut at its
  room bounds. Each end moves on its own: an end that moved out spawns the records it reaches, an
  end that moved in passes them back, so a resize, a slide against a bound or the first wide frame
  of a land spawns what came into the picture. `$4C` stays the first record right of R and `$4D`
  the first at or right of L. The timed objects (`$B0AB`, kinds 1 and `$0D`) enter at the picture's
  edge on the side the camera moves (its offset from the picture's edge, not the camera's).
- **On-screen bit.** The builder (bank 5 `$80BE`, `sprites.c`) gives a world object off the camera's
  page but inside L..R `$0600` bit 7, as it does on the page: its handler keeps it (the 14 kinds
  that free their own slot off the page), it touches Scrooge and blocks, and its animation runs.
  It puts none of its sprites in the OAM (the 8-bit screen X would wrap); the window draws it. It
  deletes an object `$40` past L..R, as the original deletes one `$40` past the page.
- **8-bit distance.** The X distances of `Obj_TouchScrooge` (`$F436`), `Obj_DistanceX` (`$F7DA`),
  the block tests (`$F332`/`$F3B7`, `Obj_HitOthers`), Scrooge's contact tests (`$D202`/`$D291`)
  and the crawler's wait keep only the low byte: inside a 256-column window that is exact, in a
  wider one an object 256 + n pixels away tests as n (a contact or a hit across the picture). While
  the window is active they saturate at 255 (`Wide_DistanceX`).
- **Collision.** `$0580` holds two pages of collision (512 columns, page parity) and the picture at
  2688x1216 is 537 columns wide. A probe of a 32x32 block the game does not hold (the tile edit
  model's slot is bound to another screen or unknown, "Tile edits") reads the level data's class
  (`nw_world_collision`, `Bg_ClassAt` in `collision.c`). A block the game holds keeps its byte and
  its edits, and so does every block that overlaps the camera's 256 columns (`Wide_InGuest`): the
  console shows it, so `$0580` holds it whatever the model knows.
- **Native kinds.** A hidden block or dropper (kinds 8 and `$0A` with status bit 4) draws its tiles
  through the tile edit when it spawns. Spawned in a margin, the edit would land on a nametable
  slot that holds another page (512 columns away). The five bosses (`$26`, `$28`, `$29`, `$2A`,
  `$2E`) run their arena code from their first step (the Transylvania boss writes its arena's wall,
  `$05EF` = `$44`, at once) and their tiles stream in with the boss pan. These records wait until
  the guest's columns reach them, as on the console. The runs saw no wrapped tile edit (`wide edits:
  wrapped=0`).
- **Slots.** The game has 15 object slots and the routes need more at 2688x1216 (Amazon,
  Transylvania and the Moon reach 15 live slots on 365-927 frames). A record that finds no free slot
  takes the slot of a record object outside the guest's columns (32 columns of slack): a hidden one
  (it draws nothing) first, the farthest from Scrooge; else a visible one on the side the camera
  moves away from, farther from Scrooge than the record by 32 pixels. Its 32 slot bytes are parked
  unchanged and come back to a free slot when it is near the guest's columns (taking another
  parkable slot if none is free) or two slots are free; it leaves the list `$40` past L..R, as the
  builder would cull it. The window draws a parked object where it waits; it is not stepped
  meanwhile. Kinds that write other slots (`$07`, `$12`, `$1C`, `$26`) and the timed object are never
  parked. A record with no slot and no parkable slot waits (16 at most) and spawns when a slot
  frees. Parked and waiting records are never spawned twice.
- **Where it is native.** The window is active in a land with a wide picture's edges of the same
  land and map row (a frame that is not wide keeps the last wide picture's edges, so a one-frame
  seam fallback changes nothing), not in a boss fight (`$FB` bit 7) and not while a script moves the
  camera (`$78` bit 1). Boss fights stay native for the game (their pictures are wide since
  "Continuity", but they keep the last play picture's edges), so their minions stay native too. Out
  of the active window the spawner's ends go back to the camera's 256 columns once (the waiting
  records inside them spawn, the others and the parked records are dropped and passed back), and
  the original update runs. The window's sites stay on until that step has run, also when the
  picture's edges are gone (the boss pan changes `$F6`); when the game moved the ends itself (a row
  change or a respawn resets them) the original update runs that step instead.
- **Both code paths.** The routines above are decompiled C (`src/decomp/`), and Widescreen actors
  changes them there (`decomp/wide.h`). While the window holds a wide picture's edges, the sites of
  `Obj_UpdateAll` (bank 6 `$8000`: every handler), `Oam_Build` (bank 5 `$8000`), `Spawn_Update`
  (bank 6 `$AEA0`), `Player_Update` (`$E354`, his contact tests), `Bg_Probe` (`$D120`),
  `Obj_TouchScrooge` (`$F436`) and `Obj_DistanceX` (`$F7DA`) run their C whatever Decompiled code
  says (`Decomp_SetWideSites`, native runtime only): the original code and the decompiled code
  reach the same window through the `config/game.toml` sites the decompilation already declares.
  The C's events and mod hooks are raised there as in replace mode. With Decompiled code off and
  the console's slowdown (Original mode), these routines take no CPU time, so the lag frames differ
  from the console's while the option is on. Before a land's first wide frame and with the option
  off, no site is enabled for it and the original runs.
- **Picture.** The window draws the live objects in the margins from the RAM the shown OAM was
  built from (`--wide-actors`), the parts of objects off the camera's page that reach into the
  guest's 256 columns over the guest's background (`nw_objects_crossing`), and the parked objects
  where they wait (`nw_objects_parked`). The guest's own sprites and the machine frame stay as the
  game made them.
- **Save states.** While it is on, F8 writes a section `DTNWOBJ1` after the tile edit model: the
  edges, the spawner's ends, the waiting and the parked records. F9 restores it, or forgets them
  (a state without the section: the first wide picture after it spawns what is in the margins).
  With actors off the files are as before.
- **Measure.** `--wide-objects-log FILE` writes per frame the camera, the window, the parked and
  waiting records and every live slot with its sprites' world extent; `tools/wide_objects.py`
  reads it with `--ram-dump` and reports each kind's spawns and despawns against the picture's
  edges, the pops inside the picture with their cause, frames with one record in two owners, lost
  records and the slots per land. The window's harness writes the same log per window frame.

Gameplay changes while on (encounter differences, not failures): every object acts earlier and
farther from Scrooge; a hidden block Scrooge broke comes back only when the wider window has passed
it; a parked object pauses; where the console misses a record for want of a slot (Transylvania row
6, record 126 at frame 1330) the picture's extra objects can make it miss another one (record 127).

## Results: actors at the picture's edge (2026-12-16, unzen and aka, ROMLESS builds on Linux)

Code 540b031 (the behaviour; later commits change only the measure and the docs). Control fb59284.
aka had no owner session but other agents' Nix builds (CPU pressure some avg10 9-38), so most runs
went to unzen (no Jellyfin transcode, pressure 0.0-1.4 at the starts; the window matrix started at
0.0-20, see the flake below). Builds in low-weight units with `--builders ''`. Proof:
`proof/2026-12-16-actors-all/` in the main checkout (ignored). Offline: `ducktales_native`, the
route's input, `--lag faithful`, `--decomp off` unless named. "Pops" are tools/wide_objects.py's: a
record spawn or an unexplained despawn whose whole sprite extent is inside the picture.

| Check | Result |
|---|---|
| Option off, offline (`--wide-objects off`, the log only) | RAM hash identical to fb59284 on every frame: 5 full routes and 4 scripted left routes, at 2688x1216 and 1920x1080 (18 runs) |
| Option off, decompiled code (`--decomp replace --lag none`, a `--wide-window`) | RAM hash identical to fb59284 on 5 of 5 full routes |
| Option off, window (Widescreen off with WidescreenActors on; Widescreen on with actors off) | identical to fb59284 in pixels and RAM hash on 9 of 9 cases x 2 (240-400 frames each), but for one artefact below; F8 files byte for byte fb59284's (12,828 and 18,136 bytes) |
| Determinism | offline: two runs equal in RAM hash and objects log on 18 of 18; window: act-a = act-b in pixels, RAM hash and objects log on 9 of 9 cases |
| F8/F9, actors on (`amazon-f1600`, 2688x1216) | frames after F9 equal the run without it, 100 of 100 in pixels and RAM; the file holds `DTNWIDE1` (5,296 bytes) then `DTNWOBJ1` (296) |
| Decompiled code on against off (window) | pixels identical on 9 of 9 cases (240-400 frames); RAM hash differs (the modes are not RAM-identical on the native runtime) |
| Decompiled code on against off (offline, `--lag none`, the same buttons strobe by strobe) | the same spawns and despawns (slot, kind, record, X, sprite extent) in the same order on 4 of 4 routes (205, 241, 171 and 89 events; Himalayas' replace run has one event more at its end, inferred: its loads take fewer frames, so it gets further in the same frames); the place column differs on a few frames where the two modes' frames end differently (inferred: deaths) |
| Owners | 0 frames with one record in two slots or in a slot and the park list, in every run |
| Unit test | `wide_objects_test` ok; `wide_actors_test`, `wide_world_test`, `wide_edits_test`, `wide_plan_test`, `wide_hud_test` ok |
| Wrapped tile edits | 0 in every run (`wide edits: wrapped=0`) |

Pops inside the picture, option off (measured against the same picture) and on:

| Run | 2688x1216 off / on | 1920x1080 off / on |
|---|---|---|
| `full_amazon` | 62 / 1 | 62 / 1 |
| `full_transylvania` | 26 / 0 | 26 / 0 |
| `full_african_mines` (plays Transylvania) | 46 / 0 | 46 / 0 |
| `full_himalayas` | 28 / 0 | 28 / 0 |
| `full_moon` | 40 / 0 | 40 / 0 |
| `amazon_left` (`full_amazon` to 1700, then Left held) | 29 / 1 | 29 / 1 |
| `transylvania_left` (to 1310) | 9 / 0 | 9 / 0 |
| `himalayas_left` (to 3000) | 26 / 0 | 26 / 0 |
| `moon_left` (to 2500) | 10 / 0 | 10 / 0 |
| Window cases (9: walker, left edges, snake, bee, thrower) | | 0 on 8; 1 on `snake-f760` (the same snapper) |

The remaining pops, both for want of a slot: Amazon record 139 (a snapper, kind `$07`) waits 2
frames with 15 slots live and none parkable (the others are near Scrooge, on the side the camera
moves to, or of a kind that writes other slots) and appears with its sprites 1 pixel inside the
picture's right edge (2688x1216, frame 983); Amazon record 137 (a block) the same at 1920x1080,
10 pixels inside (frame 957). The left routes repeat the full route's frames before they turn.

Lost records (a record in the window that no slot held): 0 in every run but Transylvania row 6 at
2688x1216 (`full_transylvania`, and `full_african_mines`, which replays it): record 127 (a block),
frames 1221-1407, the slots all held by objects in or near the guest's columns. The console misses
record 126 there (frame 1330, measured with the option off against the guest's columns); with the
picture's extra objects the game spawns 126 and misses 127. In the window, `transylleft-f1300` at
2688x1216 reports record 123 never held after the state load (inferred: the state was saved by a run
whose slots were full there; the console's 256-column window leaves the record and comes back,
the picture's does not in 240 frames).

Slots, option on: 15 live on 372 (Amazon), 815 (Transylvania), 0 (Himalayas, peak 11) and 927 (Moon)
frames at 2688x1216; 295, 638, 0 (peak 10) and 801 at 1920x1080. Records that waited for a slot:
2-3 per route; parks 0-16 per route. Every kind seen on the routes enters at the edge or outside the
picture, or inside only at a land's start, a respawn or a parked object's return; the per-kind
counts are in the proof's `results-per-kind.md` (kinds `$00`-`$35`, both shapes, the left routes).

Media (window, 2688x1216, the right half, Widescreen actors off on top and on below, the same
input): `media/snake-f760-*`: the snake (kind `$05`) enters at the picture's right edge and waits on
its ledge in the margin, absent with actors off; `media/bee-f1120-*`: a bee (kind `$0D`, a timed
object) enters at the right edge and flies in the margin; with actors off a snapper pops in on its
ledge inside the picture; `media/thrower-f1580-*`: in Transylvania a mummy (kind `$12`) walks in at
the right edge and throws its ball in the margin, and with actors off the upper mummy vanishes in
the margin while its ball stays. Each has a 4-frame sheet (8 frames apart) and a half-speed MP4 of
frames 151-390.

Artefact: in the first window matrix, Widescreen off at 1920x1080 differed from fb59284 on 2 of 9
cases (a 896x17 grey strip at the window's top right in every frame, the same RAM hash), with CPU
pressure some avg10 near 20 at their start. The same case rerun twice per build: 240 of 240 frames
identical in pixels and RAM, both builds against each other and themselves. With Widescreen off
nothing of Widescreen actors runs.

Gameplay differences recorded (not failures): objects act earlier and farther from Scrooge (the
RAM hash leaves the option-off run at frame 362-540 of each route, the land's first wide steps);
in the Amazon the snake, the plants and the bees are on screen before the guest's columns reach
them; a hidden block Scrooge broke returns only after the picture's wider window has passed it
(Transylvania row 6: blocks 95-101); with the console's slowdown the C at the window's sites takes
no time.

Not verified: Windows (MSVC, D3D), the phone (the ARM64 target) and its shape by hand, the cycle
host's check and replace modes (`decomp_test.py`, `verify_routes.py`; the C changes are inert
there by construction: the window is never active and every changed routine takes the original's
path, and replace mode on the native runtime is RAM-identical on the five full routes), the cost of
the composed picture and of the forced C, a resize while objects are parked, the shape ladder past
the two shapes, the African Mines' own records, boss fights (native by design) and input by hand.

## Window actors

Status: spike in the window, off by default. Since "Actors at the picture's edge" the window runs
that (every kind, as game objects) instead of the resident pool; the setting, the edges and the
overrides below are as they were. The pool's bullets (what it changed, its records, its section
`DTNWRES2`, its exit line) describe the earlier slice and its results; the pool still runs offline
with `--wide-residents`.

- **Setting.** `[Game] WidescreenActors = off|on` (`src/ui/app_present.c`, next to `Widescreen`),
  the Widescreen actors switch under Widescreen in Settings, Graphics (native player only, greyed
  while Widescreen is off), and `--widescreen-actors on|off` for one run. It follows Widescreen's
  override rules: the option is not saved, and a change in the menu replaces it and is saved. It
  is in force only while Widescreen is in force; with Widescreen off nothing of it runs.
- **What it changes.** The game, not only the picture: objects of the five kinds start moving in
  the margins and enter the game before the guest's picture reaches them (an enhancement by the
  rules of AGENTS.md, hooked at its `config/game.toml` site, "Pool site"). The help text says so.
- **Edges.** After every machine frame, shown or not (the menu's frames and fast-forward too), the
  window composes that frame's picture for the drawable's size at that moment
  (`SDL_GetRendererOutputSize`, the same call the picture uses), and the pool's next step, at its
  site in the frame loop, runs on that picture's margins and bounds
  (`nw_window_actors_after_frame`). So activation follows the picture the window shows: a wider
  window activates earlier, and a resize moves the edges from the next frame.
  A drawable with no game pixel (minimised) has no edge, and the pool releases its residents as on
  a frame that is not wide.
- **Picture.** The live objects in the margins (as `--wide-actors on`, from the RAM after the frame
  before) and the pool's residents and exits, drawn on the next picture, as offline. Two lists, so
  that a picture composed again at a new size within its frame keeps the list it was drawn with.
- **Records.** The pool's records are the current land's and row's: when the land or the map row
  changes (another land, Land Select, the title, a row change), every resident and handed object
  is forgotten; a handed object stays in its slot as the game's own. Offline the same rule runs
  (it changed no RAM hash of the five full routes; see the results).
- **Save states.** F8 writes, after the machine and the tile edit model (`DTNWIDE1`), the pool's
  section `DTNWRES2` (704 bytes: its frame count, the land and row, the audit's spawner window, the
  edges its next step uses, the eight residents and the eight handed objects) only while
  Widescreen actors is in force. A state with the earlier `DTNWRES1` section is refused as saved by
  another version. F9
  restores it, and the next picture draws the list the pool made for the saved frame. A state
  without the section (saved with actors off, or by `ducktales_native` without
  `--wide-residents`), or F9 while actors are off, forgets the pool: residents vanish, objects
  already handed stay the game's, and a record in the margin can activate again by the trigger
  rule. With actors off the state files are as before (no section).
  `ducktales_native --save-state` writes the section with `--wide-residents`, and `--load-state`
  restores it (not run).
- **Turning it off** (the switch, or Widescreen) forgets the pool the same way.
- **Exit line.** At exit the window prints `[ducktales] Widescreen actors: frames= spawns=
  handoffs=<edge>+<spawner> defers= releases= demotes= lost= passes= duplicates= forgets=
  violations= misses= misses_full= failed= sites= c= twice= skipped=`: the pool's counts, the audit
  (violations are two slots, pool and slot, and steals) and its site ("Pool site").

## Results: window actors (2026-12-16, aka, Linux player in Xvfb)

aka had headroom and no owner session (CPU pressure some avg10 0.00-2.33 at each start). Control:
0ca95b0 (the window as it was). Candidate: 04aab5f (dd698cc changes only comments). Both ROMLESS
Release builds of the window player (GCC, SDL2, Xvfb, software rendering) with the frame harness's
test hooks outside the repository (`DUCKTALES_PROOF_HOOKS`: the state loaded before window frame
151, F8 and F9 at window frames, input from a route by window frame, `SDL_SetWindowSize` at window
frames, the RAM hash and the pool's counts after every frame). Every run: a fresh `config.ini`, a
`ducktales_native` state (no pool section, so the pool starts empty), 240 frames after the load (400
with F8/F9), a readback of every frame. Proof: `proof/2026-12-16-hor-plus-window-actors/` in the main
checkout (ignored).

States: `amazon-f1600` and `transyl-left-f1300` with the route's input from there (`full_amazon`
walking right toward the walker, record 148; `full_transylvania` then Left held from route frame
1310, toward the talker, record 109), and `amazon-f1900`, `transylvania-f2500`, `moon-f4000` with no
input.

| Check | Result |
|---|---|
| Widescreen off (`WidescreenActors = on` in the file) against the control, off | 10 of 10 cases (5 states, 1920x1080 and 2688x1216): 240 of 240 frames identical in pixels and RAM hash |
| Widescreen on, actors off, against the control, on | 10 of 10 cases: 240 of 240 identical; also under live resize (below) |
| Actors on, twice | 10 of 10 cases: 240 of 240 identical (pixels and RAM) |
| Audit, actors on | every run: 0 violations (two slots, pool and slot, steals), 0 duplicates, 0 misses, 0 failed calls |
| Pool at work | `amazon-f1600`: the walker activates at window frame 183 (route frame 1633, as offline at dx 396) at 2688x1216 and at 202 at 1920x1080 (as offline, 19 frames later); spawner handoffs at 277 and 288. `transyl-left-f1300`: the talker activates in the left margin at frame 160 (route frame 1310, as offline) and is handed at 203 (route 1353). The other three states: 4, 2 and 1 activations of hidden items and doors (no sprites), no handoff, so picture and RAM equal Widescreen on without actors |
| Edge entry (media) | at 2688x1216 the walker's first frame (184) shows it cut by the window's right edge; it walks in through the margin to Scrooge (frames 200-260). With actors off the margin is empty |
| F8/F9, actors on (`amazon-f1600`, 2688x1216) | F8 before frame 201 (the walker in the pool), F9 before frame 301: frames 301-400 equal frames 201-300 of the run without F8/F9, pixels and RAM, 100 of 100; frames 151-300 equal that run, 150 of 150. The file holds `DTNWIDE1` (5,296 bytes) then `DTNWRES1` (684) |
| F8, actors off | the files of Widescreen off and of Widescreen on without actors are byte for byte the control's (12,828 and 18,136 bytes) |
| Live resize, actors on | Xvfb 5120x1440, window 1920x1080, then at window frames 170, 200, 230, 260, 290, 320: 2688x1216, 1280x720, 5120x1440, 1240x1080, 1080x1920, 1920x1080. The readback follows on the next frame (171, 201, 231, 261, 291, 321). Two runs identical (240 of 240); the walker activates at 183, as at a fixed 2688x1216 (at a fixed 1920x1080: 202), so activation follows the window's size at the time. Audit 0. Without actors: candidate equals control, 240 of 240 |
| Overrides not saved | `--widescreen on --widescreen-actors on` with both keys off: the pool runs, `config.ini` after: `off`, `off`. `--widescreen-actors off` with both on: no pool, after: `on`, `on`. No key: `WidescreenActors = off` written |
| Menu (Xvfb, 1920x1080) | Settings, Graphics: Widescreen actors right under Widescreen; greyed with Widescreen off (its check kept), live with it on |
| Offline, the five full routes (`ducktales_native`, 2688x1216 and 1920x1080, actors on) | without `--wide-residents` and with `02,14,1E,2F,35`: the RAM hash equals the resident kinds slice's (6f47de4) on every route and frame; audit 0 violations, 0 misses. The land and row rule never changed a run there |
| Unit tests | `wide_actors_test`, `wide_world_test`, `wide_edits_test`, `wide_plan_test`, `wide_hud_test`: ok |

Media: `media/edge-walker-2688x1216-actors-off-top-on-bottom-f151-390-half-speed.mp4` and
`media/edge-walker-right-third-off-top-on-bottom-2688x1216.png` (window frames 184, 200, 230, 260),
`media/live-resize-actors-on-f151-390-half-speed.mp4` and `media/live-resize-actors-on-sheet.png`,
`media/menu-graphics-wide-*.png`.

Not verified: the Windows build (MSVC, D3D, DPI), full screen, a real 15-slot pressure in the
window, a death or a land change with residents or handed objects (the forget rule ran on no case
in the window), F9 of a state without the section while residents exist, `ducktales_native
--load-state` with the section, input by hand, frame rate and the cost of composing a picture after
every machine frame, the 8:7 pixel aspect with actors, and the African Mines.

## Results: pool site (2026-12-16, aka, ROMless and ROM builds on Linux)

Code 77d99c4 ("Step the Widescreen actors pool at a declared site in the frame loop"). Control
ebc84de (the pool after every machine frame). aka had headroom and no owner session at every start
(CPU pressure some avg10 0.00-1.72; another user's Nix build ran during the cost runs, CPU pressure
3-5 then). Builds: GCC Release on Linux, the window player and `ducktales_native` without the ROM
(as the earlier results), and the ROM build's headless cycle host and `ducktales_native` (the
recompiled 6502 code, `cyc_hook_stop(0xDBE4)` in it). Not Windows evidence. Proof:
`proof/2026-12-16-hor-plus-hook-site/` in the main checkout (ignored).

| Check | Result |
|---|---|
| Offline, no option (five full routes) | RAM hash identical to ebc84de on 5 of 5 |
| Offline, `--wide-residents-audit on` alone (the site enabled, writes nothing) | RAM hash identical to the run without it on 5 of 5; 0 violations; 1 miss on `full_transylvania` and `full_african_mines` (record 126 at frame 1330, the console's own, as before) |
| Offline pool, 2688x1216 and 1920x1080 edges, twice | RAM hash and pool log identical a to b on 10 of 10; audit 0 violations, 0 misses, 0 duplicates on all; `site steps` 5,581 (Amazon), 5,095 (Transylvania, and `full_african_mines`, which plays it), 5,264 (Himalayas), 3,241 (Moon) of 9,480 to 13,400 frames; `c=0 twice=0 skipped=0` |
| Offline pool against ebc84de's (2688x1216) | Amazon, Transylvania, African Mines: identical on every frame. Himalayas from frame 3341 and Moon from frame 1819: intended, below |
| Decompiled code, offline (`--lag none`, `--decomp off` then `replace` with the same buttons strobe by strobe) | the pool's events (spawn, handoff, defer, release, demote, lost, passed, duplicate) identical in order and values on 5 of 5 routes (58, 95, 95, 30, 30 events); `site steps` equal, `c=0` in both: on the native runtime the site fires in the original code at `$DBE4` |
| Recompiled code (ROM build `ducktales_native`) against the ROMless one, pool on | RAM hash identical on 5 of 5 full routes |
| Window, Widescreen off (actors key on) and Widescreen on with actors off, against ebc84de | 10 of 10 cases (5 states, 2 shapes), 240 of 240 frames identical in pixels and RAM hash; live resize (6 sizes) 240 of 240 |
| Window, actors on, twice | 10 of 10 cases identical (240 of 240); resize session identical (240 of 240); audit 0 violations, 0 duplicates, 0 misses in every run |
| Window, actors on, against ebc84de's actors on | 10 of 10 cases: 240 of 240 frames identical in pixels and RAM hash. Activation frames as before (the walker at window frame 183 at 2688x1216, 202 at 1920x1080, also under live resize; the talker at 160) |
| Window, actors on, Decompiled code off (the original code at the site) against on | the pool's counts identical on every frame in 10 of 10 cases and the F8/F9 case; pixels identical (240 of 240, 400 of 400); the RAM hash differs on every frame (the two modes are not RAM-identical on the native runtime, DECOMPILATION.md "On the native runtime"; which bytes differ here was not examined) |
| F8/F9, actors on (`amazon-f1600`, 2688x1216) | frames 301-400 after F9 equal frames 201-300, pixels and RAM, 100 of 100; 151-300 equal the run without F8/F9, 150 of 150. The file holds `DTNWIDE1` (5,296 bytes) then `DTNWRES2` (704). F8 with actors off: byte for byte ebc84de's (12,828 and 18,136 bytes) |
| Cycle runtime (ROM build, headless `ducktales`, `--align 0`, every route in `tests/routes`, 13) | candidate against ebc84de, `--ram-hash-out` and `--hash-out` (every field quick_verify keeps): identical on every frame of 13 of 13 routes; `--decomp replace`: identical on 13 of 13, and the routine statistics equal; `--decomp check`: exit 0 on 13 of 13 for both, RAM identical, statistics equal (391 routines; the C of `FrameLoop_AfterSpawn`, which now calls `Decomp_RaiseAfterSpawn`, compared on 55,931 calls) |
| ROM build `ducktales_native`, `--lag faithful`, every route | candidate against ebc84de: RAM hash identical on 13 of 13 |
| Unit tests | `wide_actors_test`, `wide_world_test`, `wide_edits_test`, `wide_plan_test`, `wide_hud_test`: ok |

Intended differences against ebc84de, both from the step now running only in steps of play:

- **No step outside play.** ebc84de ran the pool after every machine frame, also during the death
  and respawn sequence. On `full_himalayas` a life is lost at frame 2079 (`$0361` 2 to 1); ebc84de
  activated hidden items 1 and 2 at frame 2082 during that sequence and stepped them through it,
  the candidate at frame 2278, when play resumed. Both hand item 1 to slot 14 at frame 3341, with
  different resident bytes, so the RAM differs from there. On `full_moon` the same happens after
  the death at frame 2599 (the pool forgets the row at 2593 in ebc84de, at 2798 here).
- **The last picture's edges.** At the first step after a frame that was not wide, the candidate
  does not activate (the land's first wide frame, a state just loaded); ebc84de composed the frame
  first. Activation moves one step later at land entry (Himalayas 421 to 422, Moon 539 to 540 and
  1753 to 1754). The Moon's ledge walker (record 103, kind `$1E`) is then stepped one time less
  before its edge handoff (dx 253 instead of 255), at frame 1820 instead of 1819. In the window the
  same rule moved the first activation after the state load from window frame 151 to 152 (and on
  `moon-f4000` to 221, where no step of play ran in frames 151-220) on hidden items and doors, which
  draw nothing: pixels and RAM did not change.

Cost, timers around the code (`CLOCK_MONOTONIC`, test hooks outside the repository): window player,
`amazon-f1600` with `full_amazon`'s input for 4,000 window frames, Widescreen actors on, 3,607
steps. Microseconds per frame, median and max per 1,000 frames:

| Shape | Pool (its step, frames with a step) | Post-frame picture build (`nw_window_frame` in `nw_window_actors_after_frame`) |
|---|---|---|
| 1920x1080 | 22.4 / 70.8; 22.8 / 40.9; 26.8 / 45.4; 21.7 / 35.4 (all: 23.0 / 70.8) | 1,824 / 3,848; 1,515 / 2,533; 1,610 / 3,286; 1,522 / 7,306 (all: 1,554 / 7,306) |
| 2688x1216 | 21.4 / 73.4; 21.0 / 42.8; 22.1 / 45.4; 22.6 / 47.8 (all: 21.9 / 73.4) | 1,834 / 4,459; 1,818 / 3,020; 1,857 / 3,247; 1,854 / 3,988 (all: 1,841 / 4,459) |

The pool is about 0.13 % of a 16.7 ms frame. The picture build is the cost of composing the
picture after every machine frame (about 11 % of a frame at the median). A shown frame's picture
is the same composition (`nw_window_frame` keeps it per render generation and plan), so this is
not a second build for shown frames; frames that are not shown (fast-forward) pay it (inferred from
the code, not measured). Software rendering in Xvfb, another user's Nix build on the host: the
numbers are not a benchmark.

Not verified: Windows (MSVC, the generated code there), the C path of the pool itself (on the
native runtime the C never runs at `$DBE4`; `c=0` everywhere; the cycle host has no pool),
`tests/quick_verify.py` against golden files (none on Linux), a death or a land change with
residents in the window, real 15-slot pressure, `ducktales_native --load-state` with the section,
the 8:7 pixel aspect with actors, the African Mines' own records.

## HUD band coverage (measure, offline)

A measure for one question: if the HUD were removed, what would the band show? It is not a picture
mode. `ducktales_native --wide-band-log FILE` writes one line per frame and window size;
`--wide-band-out DIR` with `--wide-frames` writes a HUD-less picture beside the current one.
`tools/hud_band_coverage.py` sums the logs by land and by kind of frame. The player does not link it.

- **Rows.** No camera Y exists. A map row is one 240-line screen, and the playfield below the split
  shows nametable line L on screen line L (RENDERING.md). So world Y = row x 240 + screen line, and a
  row scroll (`$C976`) moves the picture by one whole screen. The HUD hides lines 0 to the split of
  the same screen; the ROM holds those lines for every screen (8 block rows, the last a half).
- **Mapping.** For each frame the measure takes the world Y of the guest's line 0 from the candidates
  the frame allows: row x 240 without a vertical scroll, the nametable line of the playfield's first
  line during a row scroll (rows `$F1` - 2 to + 1), and a boss arena screen from `$CF73` (LEVELS.md's
  map 5). It decodes each candidate (`nw_world_page`) and compares it with the guest's own background
  on the playfield lines. The best candidate counts as verified when at least 30,720 pixels were
  compared, under 2 % differ and under 5 % have no decode.
- **Classes.** A band pixel holds level data of the same row, of an adjacent row, or none: above the
  top of the map, a sealed or empty map cell (`$FF`), outside the bounds the picture uses (wide frames:
  the picture's own; others: the row's run of screens around the camera's page), or no verified data.
- **Checks.** On odd pages the game draws the top six tile rows into nametable 1 (the HUD guard
  `$C855` covers only nametable 0), so the measure compares them with the decode.
- **Media.** `hudless` draws the band and the split line from the level data, black where there is
  none, and keeps the guest's gameplay sprites (pattern table `$0000`, sprite 0 left out). It keeps the
  current picture's margins. For a frame that is not wide today, `hudless-data` also fills the
  margins from the level data.

## Results: HUD band coverage (2026-12-16, aka, ROMLESS headless build on Linux)

Five full routes at 1920x1080 and 2688x1216. `full_african_mines` repeats `full_transylvania` for
frames 0-6999 (identical RAM hashes: without the key the Mines send Scrooge to Transylvania), so its
frames before 7000 are counted once. No route reaches the African Mines. Gameplay frames: a land
(`$F6` < 5, or 5 during the boss pan below) with the HUD split on (`$EA`). Counts are per shape and
the same at both shapes unless shown.

| Check | Result |
|---|---|
| RAM hash and `--wide-log` with and without `--wide-band-log` | identical, 5 of 5 routes; RAM hashes equal deda354's |
| Split (the playfield's first line) | line 47 in 23,001 of 23,504 gameplay frames, 46 in 293, 49 in 18; no split in 184 (land starts; Moon frames 3039-3060); other lines in 8 transition frames. The HUD covers lines 0-46 and the first columns of line 47 |
| Wide frames: mapping row x 240 | verified on 20,414 of 20,414 |
| Game's nametable 1, tile rows 0-5, against the decode | 1,589,984 of 1,590,564 tiles equal (99.96 %) |
| Row scroll frames | 244 (Transylvania rows 6 to 5 and 5 to 4, Moon rows 4 to 3 and 3 to 2, all at odd pages); mapping verified on 233; the playfield then shows the screens' top lines, equal to the decode |
| Boss fight frames (Transylvania, 2,521) | the land's own map row 3, page 5, equals the guest's background on every frame (0 of 49,152 pixels differ); camera at 1280 on every frame |

| Kind (gameplay frames) | Frames | HUD band (guest columns and margins): same row / adjacent row / none | Margin columns today: data / black |
|---|---|---|---|
| Wide | 20,414 | 100 % / 0 / 0 | 100 % / 0 |
| Boss fight | 2,521 | 100 % / 0 / 0 (margins: the room's other pages, which the locked camera never shows) | 0 / 100 % |
| Row scroll | 244 | 84.6 % / 10.9 % / 4.5 % (none: 11 frames with no verified mapping) | 0 / 100 % |
| Boss pan (`$F6` = 5, camera moved 1397 to 1280) | 118 | none verified (the measure decodes only lands) | 0 / 100 % |
| No split, blanked, first frame after a scroll or respawn, other | 207 | no band, or 100 % same row on 12 blanked and post-scroll frames | 0 / 100 % |

Black margin columns of the current picture, of all gameplay margin columns: boss fight 10.7 %,
row scroll 1.0 %, no split 0.8 %, boss pan 0.5 %, the rest under 0.1 %. No wide frame has a black
margin column at either shape: no route enters a room narrower than the picture, and no wall clamp
leaves fewer columns than the picture (8,054 wide frames at 1920x1080 and 8,613 at 2688x1216 slid
against a room's edge, 0 black). The extra window rows (15 above and 15 below at 1920x1080) would
find a screen in the map row above for 36 % of columns and below for 59 %.

From the map grids (not reached by a route, inferred): 15 one-screen rooms (Amazon row 4 pages 5
and 7; Transylvania rows 0-2 page 7 and row 7 page 1; Mines rows 3-4 page 7; Himalayas row 1 pages 5
and 7, row 2 page 7, row 3 pages 1 and 7; Moon row 0 page 3) leave 224 black columns at 1920x1080
and 281 at 2688x1216, and Amazon row 0 (two screens) leaves 25 at 2688x1216.

Not verified: the African Mines, one-screen rooms and walls in reach by a route, the Amazon,
Himalayas and Moon bosses, even pages' top lines on screen (the game never shows them: the HUD guard
keeps them out of nametable 0 and row scrolls run only on odd pages), the Windows build.

## Band fill (offline)

Status: spike, offline only, off by default. `ducktales_native --wide-band-fill on` draws the world
in the HUD band instead of the HUD. It is the shared base of the planned HUD setting's Compact and
Hidden modes: a mode composes the picture with `NwFrame.band_fill` (and `band_ram`) and then draws
its own HUD, or none, over the result. The fill holds no HUD layout of its own. Without the option
nothing of it runs, and the picture is the docked HUD's, byte for byte (results below).

- **Band.** Lines 0 to the playfield's first line - 1 (the HUD segment), and on the lines from there
  to 47 the playfield pixels that show the HUD's own tiles. The game keeps tile rows 0-5 of
  nametable 0 for the HUD (the HUD guard, RENDERING.md), so when the split falls above line 48 the
  playfield shows the HUD's last tile row over even pages (a grey line under the boxes on line 46).
  On odd pages those lines are the world's and stay the guest's.
- **World Y.** A map row is one 240-line screen, so the band of a wide frame is the top of the screen
  the playfield shows: the room's strip that the picture already draws, tile edits included (the
  coverage measure verified row x 240 on 20,414 of 20,414 wide frames). During a row scroll (a frame
  that is not wide) the fill takes the world Y whose decode reproduces the guest's playfield
  background, by the coverage measure's rule (candidate rows `$F1` - 2 to + 1; at least 30,720
  pixels compared, under 2 % differ, under 5 % without a decode), and draws the guest's columns of
  the band from it, often from the adjacent row. A row-scroll frame with no verified candidate, and
  every other frame that is not wide (boss fights, deaths, transitions), keeps the guest frame with
  its HUD. Black only where no screen holds data.
- **Kept.** The guest's gameplay pixels in the band stay as the game drew them, by the HUD band's
  own layers (`nw_hud_layers`, the rule `nw_hud_band` parts the band with): Scrooge and objects whose
  `$0600` bit 4 lets them into the band in front of the background, and behind the background only
  where the world there is transparent. Nothing of the guest's playfield is painted over except the
  HUD guard's pixels above.
- **Band sprites.** The sprite builder deletes every sprite with an OAM Y under `$30` of every slot
  but Scrooge's, unless the slot's `$0600` bit 4 is set (`src/decomp/sprites.c` `draw_slot`). The
  fill lists those sprites (`nw_actors_build_band`) from the RAM the shown OAM was built from (the end
  of the frame before), for live world objects on the camera's page whose sprites pass the
  builder's carry tests, and draws them by the residents' rule: only on pixels that show
  background, the world's in the band and the guest's below it (a deleted sprite may reach under
  the band), never over a guest sprite, behind-background sprites under opaque background. The
  machine is not written. `--wide-band-sprites off` lists them without drawing, to compare.
- **Log.** With the option each `--wide-log` line ends with `fill=<none|row|scroll>:<world Y of line
  0> data= black= kept= split=<HUD guard pixels> scroll=<differ>/<checked>/<none> bandobj= bandspr=
  bandpx= found=<listed sprites in the shown OAM> peers=<the same objects' other sprites in the
  OAM>/<kept by the builder> slots=<slot:kind:record>`. `hud=filled` marks a filled wide frame.

## Results: band fill (2026-12-16, aka, ROMLESS headless build on Linux)

Five full routes at 1920x1080 and 2688x1216. Base 35d3ba8, code b43dd14 (the fill and the sprites)
and a68e1bd (`--wide-band-sprites`; its default run equals b43dd14's log on every compared line).
aka had headroom and no owner session (no `korri-game-*` unit; CPU pressure some avg10 0.00-0.58 at
each start); low-weight units, `nix develop --builders ''`. Not Windows evidence. Proof:
`proof/2026-12-16-hud-band-fill/` in the main checkout (ignored). `full_african_mines` repeats
`full_transylvania` for frames 0-6999, so those frames are counted once.

| Check | Result |
|---|---|
| No `--wide-*` option (Widescreen off, offline) | RAM hash identical to 35d3ba8 on 5 of 5 routes, every frame |
| `--wide-window`, no new option (the docked HUD) | RAM hash, `--wide-log` and the game-pixel picture of every frame (md5 of 46,840 canvases per shape) identical to 35d3ba8 on 5 of 5 routes at both shapes |
| `--wide-band-fill on` | RAM hash identical to 35d3ba8 (with and without a window) on 5 of 5 routes at both shapes: no machine change |
| Wide frames filled | 20,414 of 20,414 (`fill=row`); 0 black band pixels at either shape |
| Row-scroll frames filled | 237 from a verified world Y (Transylvania 120, Moon 117), 15 not verified (keep the HUD); 0 black pixels |
| HUD guard pixels replaced | 3,322,375 (both shapes the same: guest columns only) |
| Guest gameplay pixels kept in the band | 25,264 (the pixels `nw_hud_layers` marks as gameplay; at frame 1380 of the Amazon, Scrooge on the vine) |
| Unit tests | `wide_hud_test` (the fill's layers, black, kept, behind, the guard on even and odd pages), `wide_actors_test` (the band list), `wide_world_test`, `wide_plan_test`, `wide_edits_test`: ok |

Objects that lose sprites in the band (both shapes the same; counts per frame are object-frames):

| Route | Kind | Frames (slot) | Object-frames | In the shown OAM (`found`) | Other sprites in the OAM (`peers`) | Drawn |
|---|---|---|---|---|---|---|
| `full_transylvania` | `$11` (the ghost; no land record) | 2714-2788 (15), 2898-2928 (5) | 106 | 0 | 0 of 0: the whole object was in the band, so the game showed none of it | 106 frames, wide |
| `full_transylvania` | `$27` (no land record) | 8 runs in the boss fight, 3620-5635 (slots 9, 10) | 244 | 0 | 0 of 0 | no: boss-fight frames keep the guest frame |
| `full_himalayas` | `$1B` (the goat; no land record) | 1330-1352, 1370-1392 (13) | 46 | 0 | 223 of 223 | 46 frames, wide |
| `full_amazon`, `full_moon`, the Mines' own frames | none | | 0 | | | |

396 object-frames, 1,665 sprites; 152 frames drawn (45,317 pixels per shape). `found=0` on every
frame: the listed sprites are none of the game's. `peers` 274 of 274: where the game drew part of
the object, the list's other sprites are its OAM entries, so the list places the deleted sprites
where the builder would have put them.

Media (`media/`): `<shape>-<case>-<route>-<frame>.png` at window size, three pictures stacked:
Widescreen today (docked HUD), the fill with `--wide-band-sprites off`, the fill with the sprites;
`zoom-*-px-x3.png` the same three in game pixels. The goat (`full_himalayas` 1345, 1380): cut at
the band in the first two, whole in the third. The ghost (`full_transylvania` 2750, 2910): absent in
the first two, drawn in the band in the third. Also open world (Amazon 1215), Scrooge on the vine
(Amazon 1380: the guard's grey line gone), and row scrolls (Transylvania 1430, Moon 1720: the band
from the row above).

What it shows and does not show:

- **Shown.** The band can show the world at its own place on every wide frame of the routes and on
  the verified row-scroll frames, with Scrooge kept and the deleted enemy sprites back, with no
  change to the machine.
- **Visible change.** An enemy the console never shows (the ghost wholly in the band) now appears.
  That is presentation, not gameplay, but a player sees more than on the console.
- **Not built or not shown.** The window (offline only), boss fights and deaths (they keep the HUD;
  the boss fight's `$27` sprites stay deleted), the 15 unverified row-scroll frames (the HUD flashes
  there), band sprites of objects off the camera's page (the margins' actors do not draw their band
  part), the redraw's order against residents (a resident drawn later can cover a band sprite), a
  behind-background gameplay sprite under an opaque HUD pixel (it stays hidden), the African
  Mines, `--decomp replace`, and Windows.

## HUD modes

Status: spike, in the window and offline. One setting with three choices, in force only while
Widescreen is: `[Game] HudMode = original|compact|hidden` (default `original`), the HUD row under
Widescreen in Settings, Graphics (native player only, greyed while Widescreen is off), and
`--hud original|compact|hidden` for one run. The option is not saved; a change in the menu replaces
it and is saved. Offline, `ducktales_native --wide-hud original|compact|hidden` (`on` is
`original`). Design: the Compact HUD brief of 2026-12-16 (`proof/2026-12-16-hud-compact-brief/`,
outside the repository).

- **Original.** The docked HUD band of "HUD", unchanged: the window's code path is the one before
  this setting existed, and its pictures are byte for byte the same (results below).
- **Compact.** The band shows the world (the band fill of "Band fill", with its band sprites), and
  the game's HUD comes back as two plates docked to the window: the purse (top left: `$` and money,
  `HP` and its dots) and the clock (top right: `TIME` and the lives `P.n`).
- **Hidden.** The band shows the world and no plate at rest. A plate appears for an event of the
  game and goes away after a set number of frames of play, in one frame, with no fade.
- **Messages and pause.** While the game's HUD gate is shut (`$7F` bit 7 clear, a message, the
  ending, the frozen mode `$0F`) or the game is paused (`$E6`), the band does not hold the HUD: a
  message box ("HELP! HUEY ..." in Transylvania), the pause screen (an `ITEM` box and an item box;
  the money, HP, TOTAL and TIME boxes leave the nametable), or nothing yet at a land's start.
  Compact and Hidden then show that band exactly as Original does, docked, with no plate, so the
  game's messages and its pause screen stay readable. `TOTAL` is not shown on pause, as on the
  console. This replaces the Compact brief's pause rule (purse, clock and a TOTAL plate), which
  assumed the HUD stays during pause; the brief noted that it had not checked. Since 2026-12-17
  ("Continuity") the pause screen shows as two plates docked where the purse and the clock sit,
  over the world, a message box does the same ("Continuity", messages), and a land's entry (the
  gate shut by `$7F` alone, the band holding the HUD's empty boxes) shows the plates. The mode
  `$0F` the gate names "frozen" is Scrooge's message box mode (PLAYER.md).

**Plates** (`nw_plates_build`). Every pixel is a pixel of the game's own HUD render at the picture's
scale; nothing is redrawn or scaled. The source (`nw_hud_source`) is the band's own background and
the HUD's sprite records, lines 0-47: the OAM's records when it holds them, else the RAM's while the
gate is open, so the records show over Scrooge (the builder leaves them out of the OAM then). A
pixel the guest shows as HUD keeps the guest's colour (the sprite compositor, mods' palettes);
sprite 0 is left out. In the window a filled frame is composed from the guest picture before the
clean HUD split line (HudSplit) is drawn: that line marks a boundary the filled band no longer has,
and drawn over the world it is a black line across the guest's columns. A frame that keeps the
guest frame keeps the clean split line.

| Plate | Cut from | Size (game px) |
|---|---|---|
| Purse | the left box, columns 9-101, lines 8-23 and 32-47 (tile row 3, the notch row, dropped); the notch on its right edge (columns 89-101, lines 17-40) replaced by the straight edge of line 16, sprite records over it kept | 93 x 32 |
| Clock | the TIME box, columns 161-247, lines 8-15 and 24-47 (tile row 2 dropped), its left notch (columns 161-173) straightened the same way; the lives `P.n` (centre group, columns 104-159, lines 32-40) placed under TIME's `T` | 87 x 32 |

A plate line is opaque from the frame's first to its last pixel, so the rounded corners show the
world. The brief guessed widths of 98 and 90; the game's boxes are 93 and 87 wide, and six HP dots
(columns 48-95) fit inside the purse once the notch is gone, so the plates keep the boxes' widths.

**Layout** (`nw_plates_layout`, a pure function of the window's plan; `tests/wide_plates_test.c`
holds the ladder). The HUD field is the picture capped at 16:9 of the canvas's height (times 7/8 with
Pixel aspect 8:7), centred. The purse sits one tile (8 game px) in from the field's left edge, the
clock one tile in from its right edge. The row sits one tile below the canvas's top; when the black
rows above the picture hold a plate and a one-tile gap (40 rows or more), it sits on them. Height decides
the row, width the spread. The composed picture then holds the rows above its 240 lines that the
plates need (`pad_top`, at most 40), black but for the plates, and the window draws it that much
higher, on every frame of that window size, so the picture never moves.

| Window | Picture | Field | Purse | Clock | Rows above the picture |
|---|---|---|---|---|---|
| 640x480 | 320 | 0-319 | 8, 8 | 225, 8 | 0 |
| 1240x1080 | 310 | 0-309 | 8, -7 | 215, -7 | 7 |
| 1600x1200 | 320 | 0-319 | 8, 8 | 225, 8 | 0 |
| 1080x1920 | 270 | 0-269 | 8, -40 | 175, -40 | 40 |
| 1920x1080 | 480 | 0-479 | 8, -7 | 385, -7 | 7 |
| 2688x1216 | 537 | 52-483 | 60, 7 | 389, 7 | 0 |
| 2560x1080 | 640 | 80-559 | 88, -7 | 465, -7 | 7 |
| 3440x1440 | 573 | 73-498 | 81, 8 | 404, 8 | 0 |
| 5120x1440 | 853 | 213-638 | 221, 8 | 544, 8 | 0 |

Positions are picture columns and lines (a negative line lies on the black rows above). The purse
and the clock cover at most 7.5 % of the picture on the ladder (640x480), 0 % in portrait.

**In front, behind.** The guest's gameplay pixels the fill keeps in the band (Scrooge, objects whose
`$0600` bit 4 lets them into the band) stay in front of the plates. Every sprite the picture draws
in the band itself stays behind them: the band sprites the fill redraws in the guest's columns and
the band sprites in the margins (below). The console's HUD covers the band sprites the builder
deletes there, so the plates do too. **Split sprite.** Sprite 0, the split sprite, reaches under the split onto line 47: the
fill now takes its pixels there for the HUD's and draws the world (before, an 8-pixel dark dash
stayed at its place in the band; this changes `--wide-band-fill` too).

**Band sprites in the margins** (with Widescreen actors). The band fill redraws the band sprites of
the objects on the camera's page in the guest's columns. With actors the margins show objects too,
so a filled band also draws, from the same RAM and with the same rules (only on pixels that show
background, behind-background sprites under opaque background, never over a sprite another pass drew
there, behind the plates on the band's lines):

- in the margins, the sprites the builder deletes in the band of every live object, on the page or
  off it, and of every parked object (`nw_objects_parked_band`), in the builder's order with the
  object's other sprites (`nw_actors_build_all`, a `cut` mark per sprite), and every margin sprite
  on the band's lines (above the playfield's first line);
- in the guest's columns, over the band's background (the fill's own map, which now marks the
  pixels its band sprites took), the deleted sprites of the objects off the camera's page and of the
  parked objects, and the crossing sprites on the band's lines.

So an object in the margins shows whole above line 48, and an object that leaves the guest's columns
high up is no longer cut at the guest's edge. Original draws none of this (its band is the HUD), and
`--wide-band-sprites off` turns it off with the band fill's own sprites.

**The dangler's thread.** The dangler (kind 6, `Obj_Dangler`: the Amazon's spider) hangs from a
thread that its metasprite draws as a fixed column of 11 sprites of one tile above its body, from
OAM Y - 104 to Y - 17 (action `$10`, metasprites `$20` and `$21`, bank 5). Under its ceiling it rests
where the column runs past the screen's top (Y 80 in the Amazon's row 2: the builder's Y carry drops
the top three sprites and the HUD covers the rest). As it drops (3 pixels a frame, to Y `$B0` or
until it is within 24 pixels of Scrooge's Y) the whole column comes down with it, so its top end shows. On the console it
shows only on the lines from the HUD's bottom (line 48) to Y - 105, once Y passes 152: 7 lines at Y
158, 24 at `$B0`. With the band filled it shows from line 0, a thread that ends in the stone. While the
band shows the world, the band and whole lists (`nw_actors_build_band`, `nw_actors_build_all`)
continue the column upward, 8 lines at a time, until it covers line 0, with the art's own sprite there
that the Y carry dropped (`thread`, `cut`). They are drawn by the band sprites' rules: in the guest's
columns over the band's world and the guest's background, in the margins, and for objects off the
page or parked. The thread of a dangler at rest gains line 0. Original and Widescreen off draw none of
it, so the console's own gap stays in Original (results below).

**Hidden's reveals** (`native_wide_reveal.h`, stepped once after every machine frame from the RAM,
so they follow the run's frames, not the wall clock or which frames the window showed):

| Event | Plates | For |
|---|---|---|
| A land (`$F6` 0-4) entered from anything else | purse and clock | 120 frames of play |
| The HP records (`$0340`: dots shown, dots full) change: a dot lost, regained or added | purse | 120 frames of play, restarted by each change |
| The lives (`$0361`) change: a death, a 1-up | clock | 120 frames of play |
| TIME under 30 (hundreds 0, tens under 3: the game's own warning threshold), unless Infinite time is on | clock | while it holds |
| Money | nothing | |

A frame of play is a frame in a land with the HUD gate open and not paused, so a change during a
death or a transition shows for its whole time once play resumes.

**Infinite time** (the enhancement, `NwFrame.hud_time_off`, `nw_window_set_hud`'s `time_off`; offline
the run's `--infinite-time on`). The clock plate becomes the lives box, 57 x 32: the TIME box's
first and last 17 columns (its frame and the inset of TIME's `T`, so the lives sit as far from the
frame as TIME did), every text line (plate lines 8-23) a copy of the box's line 16, frame and
background only, and the lives `P.n` (columns 120-143, lines 32-40) centred in it: `P` at plate
column 16, the text on plate lines 11-19, 11 px from the inner frame left and right and 6 px above
and below (measured in the window pictures). It is drawn at the clock's right
edge (`nw_plates_draw` places a plate narrower than its place at that place's right edge), so the
row keeps one tile from the field's right edge. Hidden then never shows the clock for low time; a
death or a 1-up still shows it, with the lives. Original keeps the game's own TIME box, which shows
the stopped time. Media: `proof/2026-12-17-time-bonus-tunables/media/` (outside the repository;
before, the 87-wide box with `P.n` in its top left corner: `proof/2026-12-17-easy-pogo-time/`). The model's first step after a
state loads, or after the picture turns on, takes the values and shows nothing.

**Frames that keep the guest frame (closed 2026-12-17 by "Continuity"; the paragraph says how it
was).** The plates draw only on a frame whose band was
filled: every wide frame, and a row-scroll frame whose world Y verifies (the fill draws the band of
the guest's columns then). Every other frame is the guest frame centred on black, with the game's own
HUD band, exactly as Original shows it: boss fights, deaths and respawns, transitions, row-scroll
frames whose world Y does not verify. (The title and Land Select show no HUD; they are menus, "Menus".)
So in both modes the full NES HUD
(both boxes, TOTAL, lives) appears in the guest's columns on those frames, and in Hidden it appears
at every boss fight and every death even though nothing changed. Paused frames show Original's
docked pause band (above). Counts on the routes are in the results below. The plates' rows above the
picture stay black on those frames, so the picture keeps its place.

## Results: HUD modes (2026-12-16, aka, ROMLESS builds on Linux)

Code 186a042 (with ddb7ae5, 0d0104a, b13397a). Control fb59284 (the band fill; its offline build is
a68e1bd's, which differs only in documents). aka had no owner session (no `korri-game-*` unit) at
any start; other users' builds raised the CPU pressure (some avg10 up to 40-65) during part of the
runs, which the frame-indexed checks do not depend on. GCC Release, the window player in Xvfb
(software rendering) with the frame harness's test hooks outside the repository, plus
`DUCKTALES_PROOF_HUD` (the run-only override at window frames). Not Windows evidence. Proof:
`proof/2026-12-16-hud-modes/` in the main checkout (ignored). `full_african_mines` runs with `--lag
faithful`, the only lag with which its input reaches the Mines (with the default it plays
Transylvania and ends on the title); its frames before 7000 repeat `full_transylvania` and are not
counted below.

| Check | Result |
|---|---|
| Unit tests | `wide_plates_test` (the layout over 11 window shapes and one step either side of its thresholds, the share, the cut, the drawing), `wide_reveal_test`, `wide_hud_test` (with the split sprite), `wide_plan_test`, `wide_edits_test`, `wide_world_test`, `wide_actors_test`: ok |
| Offline RAM hash, five full routes | no option, `--wide-hud original` at each shape, `--wide-hud compact` and `--wide-hud hidden` at both shapes: identical to the control's on every frame of 5 of 5 routes |
| Offline Original | `--wide-log` and the md5 of every frame's game-pixel picture identical to the control's on 5 of 5 routes at 1920x1080 and 2688x1216 (46,840 frames per shape) |
| Window, Widescreen off (`HudMode = compact` in the file) against the control | 14 of 14 cases (seven states, at 1920x1080, 2688x1216 or both): the picture (the 256x240 at scale k) and the RAM hash identical on 240 of 240 frames. The whole readback differed outside the picture in 3 of them (below) |
| Window, Original against the control's Widescreen on | 14 of 14 cases and the live resize session: 240 of 240 frames identical in pixels and RAM hash |
| Window, Compact twice, Hidden twice | 14 of 14 cases and the resize session (eight window sizes): 240 of 240 identical in pixels and RAM hash |
| Window, RAM hash of Compact and Hidden against the control | identical on 390 of 390 window frames in 14 of 14 cases |
| Pause (`amazon-f1600` with the route's input, START at window frames 200 and 300) | paused frames 205-299 of Compact and of Hidden equal Original's, pixels and RAM, 95 of 95 at both shapes |
| Setting cycles (Original, Compact, Hidden, Original, Compact, Hidden, Original at window frames 151, 181, 211, 241, 271, 301, 331) | each stretch equals the run that keeps its mode all along, pixels and RAM, 240 of 240 frames; `config.ini` keeps `HudMode = original` |
| Overrides not saved | `--hud compact` with `HudMode = original`: plates on 243 of 394 shown frames; HUD split line changed in the menu during that run: `config.ini` after holds `HudSplit = original` and `HudMode = original`; the next launch from that file without `--hud` runs Original (plates on 0 of 401 frames) with the split line kept. Menu: the HUD row under Widescreen, greyed with Widescreen off (its choice kept), live with it on (photos). In the setting cycles, the run-only override at frame 0 leaves `HudMode = original` |
| Hidden's reveals in the window | `himalayas-f1500` with the route's input: an HP dot lost, the purse shown on 119 of 240 frames (120 frames of play, the change frame counted); `himalayas-f2050`: a death, purse and clock on 118 frames from the respawn |
| Live resize, Compact and Hidden | Xvfb 5120x1440, window 1920x1080, then 2688x1216, 1280x720, 5120x1440, 1240x1080, 1080x1920, 640x480, 1337x777, 1920x1080 at window frames 170-370: the readback follows on the next frame; the plates sit on the black rows in portrait and inside the 16:9 field at 5120x1440 |

Offline, by kind of frame (counts per shape; the two shapes are equal):

| Route | Frames | Band filled: wide / row scroll | Compact: plates drawn | Hidden: purse / both / none | Wide, gate shut or paused: Original's band | Guest frame with its HUD, in a land |
|---|---|---|---|---|---|---|
| `full_amazon` | 9,480 | 6,596 / 0 | 6,596 | 1,071 / 345 / 5,180 | 0 | 2,871 (title, Land Select, scenes: 2,824; other 47) |
| `full_transylvania` | 7,000 | 3,640 / 120 | 3,760 | 522 / 345 / 2,893 | 183 (a message, frames 958-1140) | 2,926 (boss fight 2,521; no split 346; other 55; row scroll 4) |
| `full_african_mines` (from 7000) | 6,400 | 2,832 / 123 | 2,955 | 0 / 310 / 2,645 | 396 (messages, frames 7746-7949 and 8688-8879) | 2,914 (boss fight 1,960; no split 905; other 47; row scroll 2) |
| `full_himalayas` | 6,080 | 5,650 / 0 | 5,650 | 547 / 229 / 4,874 | 0 | 417 (no split 386; other 31) |
| `full_moon` | 10,880 | 4,234 / 117 | 4,351 | 1,023 / 345 / 2,983 | 0 | 6,516 (no split 6,443; other 66; row scroll 7) |

No route reaches TIME under 30 or a 1-up, so Hidden never showed the clock alone; a death shows
both plates (the HP refills at the respawn). No route pauses; the pause rows come from the window
case and an offline run with START added (`full_amazon` to 1899, START at 1900).

Defects found by these runs and fixed before the numbers above:

- The plates were cut from the pause screen: the game rewrites the band on pause, so the brief's
  pause plates (purse, clock, TOTAL) were fragments of the `ITEM` box. Pause now shows Original's
  band (decision above).
- A message box (Transylvania "HELP! HUEY ...", two in the Mines) was hidden under the world: the
  band holds the message while the gate is shut. Gate shut now shows Original's band.
- In the window, the clean HUD split line (HudSplit = clean) drew a black line across the guest's
  columns under the plates. A filled frame is now composed from the picture before that clean-up.
- An 8-pixel dark dash stayed on line 47 at the split sprite's place (sprite 0 reaches under the
  split). The fill now draws the world there; `--wide-band-fill` changes the same way.

Widescreen off, the readback: with a logical size set (Widescreen off), `present_shot`
(`--present-out`) reads the renderer with `SDL_RenderReadPixels(NULL)`, which reads the viewport,
and writes the PNG from a buffer of the whole drawable, so the pixels outside the 256x240 picture are
whatever `malloc` left there. Control against control showed it too, on the Mines state at both
shapes (a 896x17 strip at 1920x1080 and 1408x13 at 2688x1216, in one of two runs; RAM equal). The
window shows black there; the comparison counts the picture.

Not verified: the Windows build (MSVC, D3D, DPI); full screen; TIME under 30, a 1-up and a dot
added (unit test only); Hidden's land-start reveal in the window (the model takes the values at a
state's load and shows nothing; offline it shows on every land start); palette mods over the
plates; the sprite compositor off; 8:7 pixel aspect in the window (the unit test covers the
layout); frame rate (the plates add a second render of the band's 48 lines per filled frame; not
timed).

## Results: HUD modes with Widescreen actors (2026-12-16, aka, ROMLESS builds on Linux)

The merge of the HUD modes (7534b19) and Widescreen actors at the picture's edge (403c1ac), both
from fb59284. aka had no owner session (no `korri-game-*` unit) at any start; other users' builds
held the CPU pressure at some avg10 15-75, which the frame-indexed checks do not depend on. GCC
Release; the window player in Xvfb (software rendering) with the frame harness's test hooks outside
the repository, and a draw counter (`--draw`, also outside the repository) that counts every sprite
pixel of the picture by pass: the margins (live objects and parked ones), the objects off the
camera's page over the guest's columns, and the band fill's sprites. Not Windows evidence. Proof:
`proof/2026-12-16-widescreen-merge/` in the main checkout (ignored).

| Check | Result |
|---|---|
| Unit tests | the eight wide tests (`wide_world`, `wide_actors`, `wide_edits`, `wide_plan`, `wide_hud`, `wide_plates`, `wide_reveal`, `wide_objects`): ok |
| clang-format 23.1.5 | the 49 C and C++ files that differ from fb59284: no change |
| Offline, the HUD modes' option sets, five full routes | no option, `--wide-hud original` at 1920x1080 and 2688x1216, `--wide-hud compact` and `hidden` at both: RAM hash identical to fb59284's recorded hash on every frame; Original's per-frame picture md5 and Compact's and Hidden's `--wide-log` identical to the HUD modes' recorded runs, 5 of 5 |
| Offline, the actors' option sets (`--lag faithful`), five full routes | `--wide-objects off`: RAM hash identical to fb59284's; `--wide-objects on` at each shape: RAM hash, objects log and counters identical to 403c1ac's build, whose counters equal the actors' recorded runs; with `--wide-hud original`, `compact` or `hidden` added: RAM hash and objects log unchanged, 5 of 5 |
| Window, 10 cases (five lands at 1920x1080 and 2688x1216) and 2 band cases | Widescreen off (actors on and Compact in the file) against fb59284: the picture and the RAM hash identical on every frame (240, or 400 in the F8/F9 case) in 12 of 12, the whole readback differing only outside the picture (the part of the buffer the readback leaves unwritten, as in "Results: HUD modes") in 10 of them; Original with actors off against fb59284's Widescreen on: pixels and RAM identical, 12 of 12; actors on with each HUD mode twice: pixels, RAM and objects log identical, 36 of 36; RAM and objects log of Compact and Hidden equal Original's with actors on, 12 of 12 |
| Window F8/F9 (Amazon 1600, 2688x1216, actors on, Compact) | the 100 frames after F9 equal the frames after F8 in pixels and RAM; the file holds `DTNWIDE1` (5,296 bytes) and `DTNWOBJ1` (296 bytes); F8 files of Widescreen off and of Original with actors off identical to fb59284's |
| No double draw | in every run with the counter (five routes and two state runs offline, every window case), no sprite and no pixel is drawn by the band fill and by the margins or the guest-column pass for the same sprite. Pictures with band-fill sprites and margin objects together: 42 on `full_himalayas` offline, 82 from Himalayas 1300 offline, 46 in the window (the goat in the band, `media/`) |

Observed, not changed: with actors on, `full_african_mines` stops matching the game at frame 7000
(the land after Transylvania never starts; 403c1ac does the same), so the Mines get no actors
coverage from that route. The band fill listed only objects on the camera's page, and the margin
passes left out every sprite the game deletes above line 48, so in Compact and Hidden an object in
the margins did not show above line 48. Measured and fixed in "Results: band sprites in the
margins".

## Results: band sprites in the margins (2026-12-16, unzen, ROMLESS builds on Linux)

Base cb4e116, fix 710868a ("Band sprites in the margins" under "HUD modes"). unzen had no owner
session (no `korri-game-*` unit, no Jellyfin transcode) at any start; aka had CPU pressure some
avg10 20-29 from other users' builds, so the runs went to unzen. GCC Release; offline renders in
low-weight units, the window player in Xvfb (software rendering) with the frame harness's test
hooks. A probe in the base build (outside the repository) draws into a scratch buffer, without
changing the picture, the band sprites no pass drew: (4) every live object's deleted sprites in the
margins, (5) margin sprites on the band's lines, (6) in the guest's columns the off-page objects'
deleted sprites and the crossing sprites on the band's lines. The fix's draw counter marks the
pixels of deleted sprites per pass. Not Windows evidence. Proof:
`proof/2026-12-16-margin-band-sprites/` in the main checkout (ignored).

Measured on the base (Widescreen actors on, Compact, `--lag faithful`, one window per run):

| Run | Pictures with margin band sprites left out | Pixels left out: margins (4) / band lines (5) / guest's columns (6) | Object | Fix draws (deleted-sprite pixels: margins / guest's columns) |
|---|---|---|---|---|
| `full_transylvania` 1920x1080 | 1,679 (frames 4627-6999, 7 spans) | 554,744 / 0 / 2,910 | slot 15, kind `$11` | 554,744 / 2,910 |
| `full_african_mines` 1920x1080 | 2,882 (frames 4627-8262) | 954,609 / 0 / 29,268 | slot 15, kind `$11` | 954,609 / 29,268 |
| `full_himalayas` 1920x1080 | 23 (frames 1578-1600) | 5,414 / 0 / 0 | slot 15, kind `$1B` | 5,414 / 0 |
| `full_himalayas` 2688x1216 | 18 (frames 1771-1788) | 3,910 / 0 / 0 | slot 12, kind `$1B` | 3,910 / 0 |
| Himalayas 1300 + 600 frames, 2688x1216 | 10 | 827 / 0 / 112 | the goat leaving the guest's left edge | 827 / 112 |
| `full_amazon`, `full_moon` (both shapes), `full_transylvania` and `full_african_mines` 2688x1216, Transylvania 2690 (both), Himalayas 1300 at 1920x1080 | 0 | 0 | | 0 |

`full_african_mines` repeats Transylvania with actors on (it stops matching the game at frame 7000,
above), so its count includes Transylvania's. No margin sprite fell on the band's lines (5) and no
parked object had band sprites on these runs: the fix's new pixels equal the probe's exactly.

| Check (fix against base) | Result |
|---|---|
| Unit tests | the eight wide tests ok; `wide_actors_test` adds the whole list (`nw_actors_build_all`) |
| clang-format 23.1.5 | the 13 changed C files: no change |
| RAM hash, objects log | five full routes x two shapes: base Compact = fix Compact = fix Hidden = fix without the counter = base and fix Original, 10 of 10; band states x two shapes, 4 of 4 |
| Original, offline | the picture's md5 on every frame equal, five routes x two shapes and the band states, 14 of 14 |
| Compact pictures that change | only where the probe counted: 10 of 599 from Himalayas 1300 at 2688x1216, 0 of 599 in the three other band runs |
| Double draw | no pixel drawn by two passes for the same sprite, and no pass draws over a pixel another pass drew, in every fix run (offline and window); 94 sprites of `full_transylvania` 1920x1080 are now split at the guest's edge between the margins and the band fill (0 pixels in common) |
| Window, 7 cases (Himalayas 1300 at both shapes, Transylvania 2690, Amazon 1600 and Himalayas 2500 at 2688x1216, Transylvania 2500 and the Moon 4000 at 1920x1080), 240 frames each from a state with the route's input | Widescreen off (actors on and Compact in the file), Original with actors and Original without actors: fix = base in pixels and RAM on every frame, 21 of 21; Compact and Hidden: RAM and objects log = base's and = Original's, 7 of 7; Compact pixels differ only on frames 360-369 of Himalayas 1300 at 2688x1216 (50 to 5,625 pixels, the goat) |

## Results: plates over band sprites (2026-12-16, aka, ROMLESS builds on Linux)

Base 1615cef, fix c074ed8 ("In front, behind" under "HUD modes": the band sprites the fill redraws
and the margins' band sprites no longer mark the plates' front mask). aka had no `korri-game-*`
unit and CPU pressure some avg10 under 2 at every start. GCC Release; offline renders in low-weight
units, the window player in Xvfb (software rendering) with the frame harness's test hooks and the
draw counter (outside the repository). Not Windows evidence. Proof:
`proof/2026-12-16-plates-on-top/` in the main checkout (ignored).

| Check (fix against base) | Result |
|---|---|
| Unit tests | the eight wide tests ok |
| clang-format 23.1.5 | the 3 changed C files: no change |
| RAM hash, objects log | five full routes x two shapes (Widescreen actors on, `--lag faithful`): base Compact = fix Compact = fix without the counter = base and fix Hidden = base and fix Original, 10 of 10; band states x two shapes, 4 of 4 |
| Original, offline | the picture's md5 on every frame equal, five routes x two shapes and the band states, 14 of 14 |
| Sprite passes | the draw counter's totals equal in Compact and Hidden on every run; no pixel drawn twice |
| `--wide-log` | every field equal but `platepx`, which only grows: Compact `full_transylvania` 1920x1080 on 1,547 pictures (282,364 plate pixels more), `full_african_mines` 1920x1080 on 2,507 (it repeats Transylvania, above), Transylvania 2690 at 1920x1080 on 66, Himalayas 1300 at 2688x1216 on 8; Hidden on none (no reveal fell on a band sprite on these runs); every other run on none |
| Compact pictures that change | exactly those pictures; on each, the differing pixels lie inside one plate's rectangle and number no more than the plate pixels added (201,677 pixels on `full_transylvania` 1920x1080: the ghost, slot 15, kind `$11`, under the TIME plate) |
| Window, 7 cases (as "Results: band sprites in the margins"), 240 frames each | Widescreen off (actors on and Compact in the file), Original with actors and Original without actors: fix = base in pixels and RAM on every frame, 21 of 21; Compact and Hidden: RAM and objects log = base's and = Original's, 7 of 7; Compact pixels differ only on frames 356-390 of Transylvania 2500 at 1920x1080 (up to 1,728 pixels: the ghost now under the TIME plate) and frames 357-364 of Himalayas 1300 at 2688x1216 (175 to 1,050 pixels: the goat under the purse) |

## Continuity

Status: spike, in the window and offline, under Widescreen itself (no setting of its own). Simon's
playtest of 2026-12-17 (phone, 2688x1216, Widescreen actors on, Compact) found the picture falling
back to the guest frame, 4:3 on black, in four places: a climb up the Amazon vine (a row scroll),
pause, a land's start, and boss fights. Each fallback is now a wide frame where the level data
reproduces the guest's background. `ducktales_native --wide-continuity off` composes the picture as
before, to compare; its `--wide-log` is byte for byte 1615cef's (results below).

- **A land's entry.** For 22 frames after a land loads (and on Moon frames 3039-3060, cause not identified) the game shows a
  frame of one segment: the split does not run yet, and the whole frame uses scroll (camera, 0).
  Line L shows nametable line L, as in a frame split at line 47, so the picture composes it as one
  (`NW_WIDE_ENTRY`). Its seam check applies as in play. The HUD gate is shut by `$7F` alone and the
  band holds the HUD's empty boxes, so Compact and Hidden draw their plates (empty until the boxes
  are drawn) instead of Original's band. Widescreen actors take these frames' edges, so the game's
  window is active from the land's first frame of play (before: from frame 361 of the Amazon, 22
  frames later).
- **Row scrolls** (`native_wide_rows.h`). A frame whose playfield is scrolled vertically, or whose
  row scroll `$E9` runs, shows two rows. Its world Y is the candidate (rows `$F1` - 2 to + 1 at the
  playfield's nametable offset) whose decode reproduces the guest's background: at least half of
  the playfield compared, under 5 % without a decode, and under 2 % differing once the one 8-line
  band that differs most is left out. During the scroll the game writes each new tile row in the
  frame it first shows, so on every second frame one tile row still shows the old screen; the band
  fill's rule counted it and refused 15 frames (Transylvania 1439-1440: 1,006 of 49,152 pixels,
  2.05 %). The first frame (`$F1` already changed, the playfield not yet moved) and the last ones
  (`$E9` clear, the playfield 4 lines off) verify the same way. Each row keeps its own room and
  walls from Scrooge's X (`nw_rows_bounds`); lines outside a row's bounds are black. The picture's
  world X is each row's slide weighted by the playfield lines the row shows, so the guest frame
  moves smoothly between the two rows' places. The HUD is Original's docked band, or the band
  filled from the same world Y. No object is drawn in the margins (their Y is the row's).
- **The boss pan and fights** (`NW_ROOM_BOSS`). The pan before a fight runs with `$F6` = 5 and `$F1`
  reused, but the grid, the tiles and the camera's screen `$2D` stay the land's: its row is `$2D` /
  `$2B`. A fight (`$FB` bit 7) is the land's own row. Both are rooms with the bounds and walls rule
  of play, and slide as play does: the Transylvania arena (camera 1280, row 3 pages 5-7) shows its
  page at the picture's left edge and pages 5-6 of the room in the right margin.
- **Pause.** While paused the band is the game's pause screen: an `ITEM` box (columns 9-69) and the
  item box (81-245). Original docks them as the HUD's groups dock (the cut at column 76: the `ITEM`
  box left, the item box right, every band sprite with its box), instead of keeping the band whole
  at the centre. Compact and Hidden fill the band with the world and draw the two boxes as plates
  cut from the guest's own band, the `ITEM` box's left edge on the purse's, the item box's right
  edge on the clock's (`nw_plates_pause_build`, `nw_plates_pause_place`).
- **Messages.** While a message box shows (Scrooge's mode `$39` = `$0F`, PLAYER.md; not the
  ending) the band is the message screen: a MESSAGE box (columns 9-77) and the text box (81-245),
  band lines 10-46, the pause screen's frame and corners. Original keeps the band as before (whole
  at the centre, on black). Compact and Hidden fill the band with the world and draw the two boxes
  as plates docked as the pause screen's: the MESSAGE box's left edge on the purse's, the text
  box's right edge on the clock's (`nw_plates_message_build`, `nw_plates_message_place`). A plate
  line is opaque inside the box's outline (the corners cut by two pixels on lines 10 and 46 and
  by one on lines 11 and 45), so the split sprite beside the MESSAGE box's corner is not cut with
  it. The text types into the plate as the game writes it. Before 2026-12-17 Compact and Hidden
  showed Original's band during a message (Simon's screenshot 03).
- **Screens being drawn.** The game erases the HUD and draws the pause screen tile row by tile row
  over about 10 frames, and back after the pause. Plates are cut only from a whole screen: its
  boxes' bottom edge (band line 43) drawn (`nw_plates_pause_ready`, `nw_plates_hud_ready`). In
  between, Compact and Hidden show the world band with no plate (10 frames each way on
  `amazon_pause`). Before, Compact cut plates from the half-drawn band after an unpause. A message
  screen is whole when both boxes' top (line 12) and bottom (line 43) edges are drawn and the gap
  between them is empty (`nw_plates_message_ready`): on `full_transylvania` the HUD is erased and
  the boxes drawn in route frames 958-969, which show the world band with no plate.
- **The menu.** The in-game menu draws the window's Hor+ picture behind it, in the HUD mode in
  force (`app_ui_set_menu_picture`), instead of the normal picture.
- **Actors' edges.** Widescreen actors' window takes the edges of play and entry frames
  (`nw_result_edges`); a row scroll, the pan and a fight keep the last ones, as before, so the
  game's RAM with actors on changes only at a land's entry.

Frames that stay the guest frame in play: blanked frames (`$E8`: black), frames whose guest picture
is one colour (the first frame after a blank, the fade-in's first frames: the picture is the same
wide or not), and the land's last frame, where the game turns rendering off at line 60 (three
segments: HUD, 13 playfield lines, black). `tools/wide_continuity.py` lists them by cause from a
`--wide-log` and a `--ram-dump`.

## Results: continuity (2026-12-17, unzen and aka, ROMLESS builds on Linux)

Base 1615cef; code cc138d9 and 8dee7ad. unzen first (no owner session; its `/home` filled at
00:33 UTC, the window runs moved to aka, no `korri-game-*` unit, CPU pressure under the shared
limit at each start). Not Windows evidence. Proof: `proof/2026-12-17-wide-continuity/` in the
main checkout (ignored). Offline: `ducktales_native`, 2688x1216, Compact, the route's input, default
lag. Routes: the five full routes, `amazon_vine` (`full_amazon` to frame 1560, then the vine at
world X 1408 up to row 4 at 1650 and down to row 5 at 1978) and `amazon_pause` (`full_amazon` to
1899, START at 1900 and 2100), both in the proof's harness.

Gameplay frames that are not wide (a land with the HUD split on, the boss pan, and blanked frames
between two such frames of one land):

| Route | Gameplay frames | Not wide before (visible) | After (visible) | Left after, all frames |
|---|---|---|---|---|
| `full_amazon` | 6,643 | 47 (21) | 22 (1) | blanked 16, one colour 5, the land's last frame 6978 |
| `full_transylvania` | 6,641 | 2,818 (2,774) | 32 (0) | blanked 29, one colour 3 |
| `full_african_mines` (plays Transylvania) | 6,756 | 2,822 (2,775) | 36 (1) | blanked 29, one colour 6, the land's last frame 7111 |
| `full_himalayas` | 5,681 | 31 (21) | 9 (0) | blanked 8, one colour 1 |
| `full_moon` | 4,424 | 190 (164) | 22 (1) | blanked 16, one colour 5, the land's last frame 4937 |
| `amazon_vine` | 1,761 | 146 (141) | 0 | |
| `amazon_pause` | 1,861 | 22 (17) | 0 | |

Before, by cause (frames, all routes counted once): boss fight 2,521 and boss pan 118
(Transylvania); row scroll 488 and its last frames 8 (Transylvania, Moon, the vine); a land's entry
22 per land (one segment) and 22 more one-segment frames on the Moon (3039-3060); blanked and one-colour frames. Deaths
were already wide up to the blank (the measure found no other death frame). The START pause was wide
in its playfield before; its band was Original's whole pause band at the centre, also in Compact,
which is what looked like the 4:3 picture.

| Check | Result |
|---|---|
| Unit tests | `wide_world_test` (boss rooms, the pan's row), `wide_hud_test` (pause groups), `wide_pause_test` (new: the pause plates, their places, the whole-screen checks), and the other six wide tests: ok |
| RAM hash, Widescreen on, actors off | identical to 1615cef on every frame of the seven routes (`--wide-window`, Compact) |
| `--wide-continuity off` | RAM hash and `--wide-log` identical to 1615cef on the seven routes |
| No `--wide-*` option | RAM hash identical to 1615cef on the five full routes |
| Actors on (`--wide-objects on --lag faithful`, Compact) | RAM differs from 1615cef from the land's entry: frame 355 (Amazon), 375 (Transylvania, Mines), 415 (Himalayas), 533 (Moon). The objects log shows the game's window active from frame 339 of the Amazon (before 361): the hookup above, intended |

## Results: the dangler's thread (2026-12-17, unzen, ROMLESS builds on Linux)

Base 1615cef, fix 4074f3d ("The dangler's thread" under "HUD modes"). unzen had no owner session (no
`korri-game-*` unit, no Jellyfin transcode) at any start. GCC Release; offline renders and the window
player in Xvfb (software rendering) with the frame harness's test hooks. Not Windows evidence. Proof:
`proof/2026-12-17-spider-string/` in the main checkout (ignored).

No route had a live dangler ("Resident kinds"), so the case comes from a state: the Amazon state of
frame 1600 with `$7E = $86` poked in (warp 6: row 2, Scrooge at world X 1120, the respawn table's own
entry), then a route that walks right, waits for the thrower to pass and stands under the first
spider (record 71, world X 1360). The spider rests at Y 80, drops from route frame 2174 and reaches Y
158 at 2198 (Scrooge at Y 180), then climbs back by 2237. The same input does this with Widescreen
actors off and on, at both shapes.

Where the thread ends at the bottom of the drop (window frame 199, route frame 2199, picture lines,
both shapes the same):

| Picture | Thread drawn | Gap above it |
|---|---|---|
| Widescreen off (the console) | lines 55-172 | lines 48-54 under the HUD (7 lines) |
| Original, actors off or on | lines 55-172 | lines 48-54 under the docked HUD |
| Compact or Hidden, before | lines 55-172 | lines 0-54 in the band's world (55 lines) |
| Compact or Hidden, after | lines 0-172 | none |

The thread is the metasprite's (11 sprites, ROM bank 5); neither the handler nor the band code writes
or culls background tiles for it, and the Widescreen actors logic loses none of its sprites: the
margins and the guest's columns draw the same column. The console's own gap is the column's fixed
length. Without the sprite compositor (No sprite flicker off, and every offline guest picture) the
console also loses the thread's top sprites on every other frame where two spiders are built: the
builder fills all 64 OAM entries, and the slot built last loses its last sprites, the top of the
thread (route frame 2199 offline: the thread from line 71). The window's compositor draws them.

| Check (fix against base) | Result |
|---|---|
| Unit tests | the eight wide tests ok; `wide_actors_test` adds the thread (`test_thread`) |
| clang-format 23.1.5 | the 3 changed C files: no change after the format pass |
| RAM hash, spider route (659 frames) | base = fix with no option, and with Widescreen in each HUD mode, actors off and on, at 1920x1080 and 2688x1216 (13 of 13); the HUD mode changes no RAM; actors off equals no option |
| Original's picture, spider route | identical on 659 of 659 frames, actors off and on, both shapes |
| Compact and Hidden pictures, spider route | differ on the frames with a live dangler only: 139 of 659 (actors off), 554 and 493 of 659 (actors on, 2688x1216 and 1920x1080, where the spiders are live in the margins earlier) |
| Five full routes, 2688x1216, Compact with actors (`--lag faithful`) and without | RAM hash and every frame's picture identical, 10 of 10 (9,480 to 13,400 frames each) |
| Window, 2 shapes x 6 settings, 120 frames from a state at route frame 2150 | Widescreen off (actors on and Compact in the file), Original actors off, Original actors on: fix = base in pixels and RAM on 120 of 120 frames, 6 of 6; Compact and Hidden: RAM = base's and = Original's, pixels differ on 120 of 120 frames (the thread's line 0 at rest, the thread to the top while it drops) |

Not verified: the Himalayas' kind-6 records (not reached), a dangler whose metasprite has no column,
a dangler parked by Widescreen actors (the band list covers it, no run had one), Windows and the
phone's build, live resize.

## Results: round merge (2026-12-17, aka and fuji, ROMLESS builds on Linux)

`local/widescreen` at 7d036cd (1615cef and the plates over band sprites) with three merges, in this
order: `local/wide-continuity` (b546e3f), `local/spider-string` (c5dd432), `local/easy-pogo-time`
(51e7afc). Each branch is checked against its own head, built on aka from the same tree. aka had no
`korri-game-*` unit; other users' builds held CPU pressure some avg10 at 50-75, so every run went in
low-weight units (results are frame-indexed). GCC Release; the window player in Xvfb (software
rendering) with the frame harness's test hooks. Not Windows evidence. Proof:
`proof/2026-12-17-round-merge/` in the main checkout (ignored).

Where the branches meet: with Infinite time on, the window's `NwFrame` carries both continuity's
`classic` and the lives box's `hud_time_off`; the dangler's thread is a band sprite, so it passes
behind the plates ("In front, behind"); the lives box's right-edge placement in `nw_plates_draw`
does not reach the pause plates, which `nw_plates_pause_draw` places.
`config/game.toml`: 120 `[[mod_function_hook]]` entries at 116 addresses (1615cef: 116 at 112).

| Check | Result |
|---|---|
| Builds | `ducktales_native`, the window player (`ducktales`, `ducktales_player`) and 11 unit tests: exit 0. `mods_catalogue_test` does not link on Linux (no `-lm` for `pow`, `floor`), at 1615cef too |
| Unit tests | `ducktales_state_test`, `app_rom_test` and the nine wide tests (with `wide_pause_test`): ok |
| clang-format 23.1.5 | the 45 C files that differ from 1615cef: no change |
| RAM hash, 2688x1216, 7 routes (five full routes, `amazon_vine`, `amazon_pause`) | no option = 1615cef; Widescreen on, Compact, actors off = b546e3f = 1615cef; actors on (`--lag faithful`) + Compact = b546e3f, objects log too (from the land's entry it differs from 1615cef, the continuity hookup: frames 355, 375, 415, 533); Easy pogo on, Infinite time on, Infinite time on + Compact = 51e7afc. 49 of 49 |
| The lives box | `--infinite-time on`, Compact and Hidden, 1920x1080 and 2688x1216, frames 400 and 1215 of `full_amazon`: pictures = 51e7afc's, 16 of 16 |
| Window, Widescreen off | = 1615cef in picture and RAM on every frame of the ghost, pause and spider cases |
| Window, the ghost (Transylvania 2500, 1920x1080, actors on, Compact) | the ghost passes behind the TIME plate as with 7d036cd (frames 356-390 = 7d036cd); merge = b546e3f except those frames; = 7d036cd except frames 322-351, where continuity shows no plate while the faded HUD is redrawn. Original with and without actors = 7d036cd. RAM and objects log equal |
| Window, pause (`amazon_pause` 1880, 2688x1216) | Original, Compact, Compact with actors: = b546e3f in pixels, RAM and objects log on every frame |
| Window, the spider (2688x1216) | Original with actors = c5dd432; Compact with and without actors: the thread to line 0 as c5dd432, but every differing pixel (86 and 119 frames) lies inside the clock plate: the thread passes behind it. RAM and objects log equal |
| aarch64 (fuji) | five full routes x no option, actors, actors + Compact: RAM hash, objects log and RAM dump = x86, 15 of 15; `ldd`: only the three store paths |

## Results: title merge (2026-12-17, aka and fuji, ROMLESS builds on Linux)

`local/wide-title-select` (22713b8 menus, 3b1e68d land fade-in, 9cffae9 docs) merged into
`local/widescreen` (8ae0840) as d1d6df9. Both branches composed a land's one-segment fade-in as the
split frame at line 47: continuity in `nw_compose` (`single_segment`, kind `NW_WIDE_ENTRY`, whose
edges `nw_result_edges` gives to Widescreen actors' window), 3b1e68d inside `compose`
(`entry_video`). The merge keeps one rule, continuity's, and drops `entry_video`: the picture is
wide from the first frame the level is visible, and the actors' window takes that picture's edges.
aka had no `korri-game-*` unit (CPU pressure some avg10 3 at the start); every step ran in
low-weight units. Not Windows evidence. Proof: `proof/2026-12-17-title-merge/` in the main checkout
(ignored).

| Check | Result |
|---|---|
| Builds | `ducktales_native`, the window player (`ducktales`, `ducktales_player`) and 12 unit tests: exit 0. `mods_catalogue_test` does not link on Linux (no `-lm`), at 1615cef too |
| Unit tests | `ducktales_state_test`, `app_rom_test` and the ten wide tests (with `wide_menu_test`): ok |
| clang-format 23.1.5 | the 48 C files that differ from 1615cef: no change |
| Land entry, which frames each rule covered (`--wide-log`, 2688x1216, Original and Compact with actors, 7 routes) | the same frames: 3b1e68d's wide frames that 1615cef did not show wide equal continuity's `kind=entry` frames on every route (`full_amazon` 339-360 and 2957-2959, `full_transylvania` and `full_african_mines` 359-380 and 929, `full_himalayas` 399-420, `full_moon` 517-538 and 3039-3060, `amazon_vine` and `amazon_pause` 339-360); 0 frames covered by one rule only. The merge's wide frames equal continuity's, and every frame either branch showed wide is wide in the merge |
| Title through Land Select into the land (7 routes, both option sets) | 0 visible frames that are neither wide nor a menu: the menus' frames are `menu=1` (the same frames as 9cffae9), the rest blanked or one colour, and the first wide frame is the land's first frame with the HUD split on (339, 359, 359, 399, 517). In the whole routes one visible frame per land end is left (rendering turned off at line 60, "Continuity") |
| RAM hash, 2688x1216, 7 routes | no option = 1615cef = 8ae0840; Compact, actors off = b546e3f = 1615cef = 8ae0840; actors + Compact = b546e3f = 8ae0840, objects log too; Original with `--wide-log` = 1615cef; Easy pogo, Infinite time, Infinite time + Compact = 51e7afc. 77 of 77 |
| Widescreen actors (information) | 9cffae9, b546e3f and the merge give the same RAM and objects log on all 7 routes: each rule opened the actors' window at the same frame. Against 1615cef the objects log differs from frame 339 (Amazon; Transylvania and Mines 359, Himalayas 399, Moon 517: the land's first entry frame) and the RAM from frame 355 (375, 375, 415, 533): the margins' objects are spawned from the fade-in, 22 frames before 1615cef's window opened |
| Window, Widescreen off, against 1615cef | the picture and the RAM hash identical on every frame: the title into the Amazon (410 frames), the LAND CLEAR tally (120) and the ending's three screens (60 each), at 2688x1216 and 1920x1080: 10 of 10 |
| Window, Widescreen on, Original | RAM = 1615cef; every whole window frame = 9cffae9's (10 of 10 cases) |
| Window, the title into the Amazon, 2688x1216, Compact with actors | 0 frames 4:3 (margins black while the guest's outermost 16 columns are not) of 410; 1615cef 274. 47 frames have black margins and black guest edges (fades whose border colours are black, and black frames). RAM and objects log = 9cffae9's. Pixels = 9cffae9's but window frames 455-465 (route 344-354): in Compact the fade-in now shows the world band as continuity does, where 9cffae9 showed the NES HUD band docked. Offline, the merge's Compact pictures of `full_amazon` 330-372 equal b546e3f's, 43 of 43 |
| aarch64 (fuji) | five full routes x no option, actors, actors + Compact: RAM hash, objects log and RAM dump = x86, 15 of 15; `ldd`: only the three store paths |

## Results: invisible blocks (2026-12-17, unzen, ROMLESS builds on Linux)

Simon's playtest of e0342af (phone, 2688x1216, Widescreen, Widescreen actors, Compact, Easy pogo,
Infinite time) showed Scrooge standing on and blocked by blocks that are not drawn, the 4:3 guest
frame with the full HUD in the same rooms, a garbled enemy and a place he could not enter. Code
feea8a4, 9d40a98 and 56d9325, base e0342af. unzen had no owner session and CPU pressure under 2 at
each start (aka: 13). GCC Release; offline `ducktales_native --lag faithful`, the window player in
Xvfb (software rendering, Decompiled code on) with the frame harness's test hooks outside the
repository. Not Windows or phone evidence. Proof: `proof/2026-12-17-invisible-blocks/` in the main
checkout (ignored).

The places (from the map grids, `tools/render_map.py`): his 04 is the Amazon's row 0 (pages 3-4, the
room `full_amazon` climbs into by the vine at world X 896 at frame 6060), his 08 and 09 Transylvania's
row 3, pages 1-3 (the stones at world X 448-511, Y 176-191 are level data; the room's only ways in are
the two ropes: no screen beside it, no warp or respawn entry), his 10 and 11 Transylvania's row 3,
page 5-6 (the boss arena and its right pillar, `full_transylvania` frames 3150-3330).

Causes:

| What Simon saw | Cause | Options it needs |
|---|---|---|
| 04, 09: the 4:3 picture with the full HUD | The tile edit model unbound every block the row scroll draws, and the game draws them only once, so every tile edit there after a climb was dropped. The picture overlaid the level data (the stones whole) on the guest's background (stones broken) and refused the seam: 311 frames on `full_amazon` 6467-6777 | Widescreen |
| 04, 08, 09: Scrooge stands on and bumps into blocks that are not drawn | Widescreen actors' collision read the level data for every block the model did not hold, also inside the camera's columns, where the game holds the block with its edits: the broken stones were solid again. 628 probes on the Amazon case; Scrooge stuck at the pile from frame 6282 | Widescreen actors |
| 10, 11: a white ghost with a trumpet, then a garbled enemy, at the top left | The window spawned the Transylvania boss (kind `$26`, record 27, world X 1320) when the picture's left margin reached it, 159 frames before the console, outside the fight: its tiles load with the boss pan, so the margin drew it with another object's | Widescreen actors |
| 11: "I couldn't enter" | The boss's first step walls its arena (`$05EF` = `$44`, page 5 X 1520-1535, Y 160-191): Scrooge stopped at X 1546, page 6, and the boss trigger (his X page, taken 8 pixels ahead, equal to 5) never fired: no pan | Widescreen actors |
| (found on the way) | With the boss kept waiting, the boss pan dropped the picture's edges and the window's sites went off before the spawner's next step; the original spawner took the wide ends as its own and never spawned the boss | Widescreen actors |

Easy pogo and Infinite time change no collision (their sites rewrite the pad byte and stop the
timer tick); the bisect below shows Scrooge's path equal to the console's with them.

Bisect, offline, from each build's own state (`full_amazon` frame 6150 and `full_transylvania` frame
2850, saved with `--wide-window 2688x1216`), the routes' input, against the console run of the same
build (Scrooge's row, camera, world X and Y on every frame):

| Case | Option set | e0342af | Fix |
|---|---|---|---|
| Amazon row 0 (749 frames) | console; Easy pogo + Infinite time | = console | = console |
| | Widescreen (Compact), with or without Easy pogo + Infinite time | = console; 311 frames 4:3 | = console; 0 frames 4:3 |
| | + Widescreen actors, with or without Easy pogo + Infinite time | differs from frame 131 (6282): 628 probes from the level data, no boss pan | = console; 0 probes from the level data; the Amazon boss pan runs as on the console |
| Transylvania arena (649 frames) | console; Easy pogo + Infinite time; Widescreen | = console; the boss spawns at frame 469 (3320) in the fight | the same |
| | + Widescreen actors, with or without Easy pogo + Infinite time | differs from frame 339: the boss at frame 310 (3161), not in the fight; no pan | = console; the boss at frame 469 in the fight |

The same at 1920x1080 (Simon's settings): Amazon 628 probes and stuck, fixed equal to the console;
the boss at frame 329, fixed at 469; `full_amazon` 311 frames 4:3, fixed 0.

| Check | Result |
|---|---|
| Unit tests | `wide_edits_test` (the row scroll binds the camera's screen and the halves beside it, an edit after it is kept, the wrong pointer or an even camera page unbinds), `wide_objects_test` (the camera's columns keep the game's byte, the level data outside them, the boss kinds wait) and the eight other wide tests: ok |
| `tests/wide_routes_test.py` (new) | the fix: 6 of 6 pass; e0342af: 5 of 6 fail (4:3 frames from 6467, 8 edits on unknown slots, Scrooge off the console's path from 6282, the boss at frame 310 outside the fight, no pan) |
| Offline RAM hash, fix against e0342af, 7 routes (five full routes, `amazon_vine`, `amazon_pause`) | identical on every frame with no option, Widescreen Compact, Original with `--wide-log`, Easy pogo, Infinite time, Infinite time + Compact: 42 of 42; `--wide-log` identical on the 14 Widescreen runs |
| The same with Widescreen actors (`--lag faithful`), with and without Easy pogo + Infinite time | Himalayas, `amazon_vine`, `amazon_pause`: identical. Amazon, Transylvania, the Mines, the Moon: the RAM differs only in the stack page (`$0100-$01FF`), never elsewhere (RAM dumps, every frame: actors alone Amazon 1,842, Transylvania 606, Moon 6,201 frames; with Easy pogo + Infinite time Amazon 2,083, Transylvania 509, Moon 6,201, Mines 6,756): the window's sites stay on through a row scroll until the spawner's step, so the C of those routines runs where the original did, and the two use the stack differently. The objects log differs on 2 lines (Transylvania 1468-1469: the stale park and wait lists the old code kept across the row change) |
| Window, Widescreen off (actors on, Compact in the file), against e0342af | the picture and the RAM hash identical on 600 of 600 frames (Amazon) and 500 of 500 (Transylvania) |
| Window, Widescreen Compact, actors off (Amazon, 2688x1216) | RAM identical on 600 of 600; wide frames 316 of 750 shown before, 600 after (the 284 others were 4:3) |
| Window, Simon's settings (Amazon) | probes from the level data 570 before, 0 after |
| Window, Simon's settings (Transylvania) | the boss before the pan and Scrooge held at the pillar before; the pan and the fight after (media) |
| clang-format 23.1.5, Black 26.10.1 | the 8 changed C files and the new test: no change |

Media (`proof/2026-12-17-invisible-blocks/media/`): `window/` holds the window player's own
2688x1216 readback, before on top and after below: `amazon-row0-o-*` (Widescreen Compact, actors off:
the 4:3 frame with the full HUD, then wide with the broken stones), `amazon-row0-sim-*` (Simon's
settings: Scrooge held by the broken stone he cannot see, then through the pile as on the console)
and `transylvania-boss-sim-*` (the boss drawn as a ghost in the margin and Scrooge held at the
pillar, then the pan and the fight). The offline renders of the same cases are beside them.

Not verified: Windows and the phone's build, Simon's own Transylvania room (no route reaches row 3,
pages 1-3: the cause is inferred from the same mechanism and the room's only ways in being row
scrolls), the other lands' bosses at the picture's edge (the rule covers all five kinds; only
Transylvania's was run), a state saved by e0342af in a room drawn by a row scroll (its model has
the scroll's blocks unknown: Widescreen falls back there until the game draws them again; Scrooge's
collision is right, as the camera's columns are the game's), `tests/quick_verify.py --runtime
cycle` and `decomp_test.py` (no route of the cycle host runs Widescreen; `spawn.c` changes only the
window's path).

## Results: edge fill and message plates (2026-12-17, aka, ROMLESS builds on Linux)

Base e0342af; code 459bbe2 (edge fill), 33b7e09 (message plates), 523e9d1 (its unit test). aka had
no `korri-game-*` unit; other users' builds held CPU pressure at some avg10 0.2-26 during the runs
(low-weight units; every check is frame-indexed). GCC Release; the window player in Xvfb (software
rendering) with the frame harness's test hooks outside the repository. Not Windows evidence. Proof:
`proof/2026-12-17-narrow-fill/` in the main checkout (ignored). Inputs: the five full routes
(`full_african_mines` with `--lag faithful`), `amazon_vine` and `amazon_pause` of the continuity
harness, and two states of the base build with Scrooge put on a climbable column (the frames after
it are the game's own): `rope` (Transylvania row 6 under the page-1 rope, `$0640` = `$20`, `$39` = 3,
Up held: rows 5 and 4, Simon's 06 and 07) and `vine01` (Amazon row 3 page 7, `$0720` = `$AD`,
`$0640` = `$D0`, `$39` = 3, Down: row 4 page 7, Simon's 01); in the window also the
`full_transylvania` message (a state at frame 900) and warp 0 (Transylvania row 7 page 1).

| Check | Result |
|---|---|
| Unit tests | `wide_edge_test` (new), `wide_pause_test` (the message plates: whole-screen check, cut, corners, sprite 0 left out, places over 10 window shapes, drawing) and the nine other wide tests, `ducktales_state_test`, `app_rom_test`: ok |
| clang-format 23.1.5 | the 12 changed C files: no change after the format pass |
| Offline RAM hash, 9 inputs | cand = base with no option, Original (both shapes), Compact (both shapes), Hidden, and Widescreen actors with Compact (`--lag faithful`, objects log too): 45 of 45 |
| Offline `--wide-log`, Original | cand = base line for line once ` edge=` is removed, 9 of 9; ` edge=` on 1,020 lines of `full_african_mines` (frames 8465-8970, 9791-9792, 10573-10574), 58 of `full_moon` (1947-2004), 772 of `amazon_vine` (1652-2037), 790 of `rope`, 302 of `vine01` |
| Offline `--wide-log`, Compact and Hidden | the lines that differ are the edge lines above and the message frames (`full_transylvania` 958-1140, `full_african_mines` also 7746-7949); 0 other lines, 9 of 9 each |
| Offline `--wide-edge off` | its Compact log = the base's but for the message frames, 9 of 9 |
| Window, Widescreen off | the picture (256x240 at k) and the RAM hash = base on every frame: rope 360, vine01 200, message 270, treasure room 150 frames, both shapes (8 of 8 cases) |
| Window, RAM | Original and Compact = Widescreen off's on every frame; actors with Compact: RAM and objects log = base's (8 of 8) |
| Window, black beside the room (a run of 8 or more black columns on every playfield line) | rope: base 297 of 360 frames (the longest run 104 columns at 1920x1080, 133 at 2688x1216), cand 0; vine01: base 134 and 136 of 200, cand 0; treasure room: base 85 of 150, cand 21 (the warp's black frames, the whole picture black in both builds) |
| Window, message | Original: every pixel = base on 270 of 270 frames (both shapes); Compact differs on window frames 208-390, route 958-1140, exactly the message box mode |

Media (`media/`): `wpairs/<case>-<shape>-w<frame>-<mode>.png` window shots, base on top, and
`pairs/offline-*` offline renders for the Amazon pillar room and the treasure room's message
(`full_african_mines` 8700, 8800: both changes at once); `videos/rope-*` the climb from row 5
through the row scroll into row 4, `videos/vine01-*` the vine down into row 4 page 7,
`videos/message-*` the message from its start to the HUD's return, each `-after-compact` and
`-before-top-after-bottom`; `mocks/` the design round (plain, shaded, the first rule's half-pillar
stripes).

Not verified: the Windows build, the phone (asama, not touched), Hidden in the window (offline only),
live resize, 8:7 pixel aspect, fps (the fill adds a copy of the margin columns per narrow frame and
the plan's collision decode of the room's pages; not timed), the Amazon, Himalayas and Moon shafts
other than these, and a fill whose source column holds a tile edit.

## Results: round 4 merge (2026-12-17, aka, ROM and ROMLESS builds on Linux)

`local/invisible-blocks` (d198bc1) and `local/narrow-fill` (d3738dd), both from e0342af, merged
into `local/widescreen` (0e9177c, the title) as fda04d4 and 687d095. Git merged the code without a
conflict; only VALIDATION.md and this file's file table and Results sections conflicted, and both
sides were kept. The two branches touch different code: invisible-blocks the tile edit model's row
scroll, Widescreen actors' collision and the spawner (`native_wide_edits.c`, `native_wide_objects.c`,
`src/decomp/wide.c`, `spawn.c`); narrow-fill the picture (`native_wide_edge.c`, `edge_fill` and
`rows_strip` in `native_wide.c`, the message plates). `NwFrame.edge_off` is the last field, so the
window's positional `NwFrame` leaves it false. aka had no `korri-game-*` unit (CPU pressure some
avg10 1-39 from other users' builds); every step ran in low-weight units. GCC Release. Not Windows
evidence. Proof: `proof/2026-12-17-round4-ship/` in the main checkout (ignored).

| Check | Result |
|---|---|
| Builds | `ducktales_native`, the window player (`ducktales`, `ducktales_player`), the ROM build's cycle host and 14 unit tests: exit 0. `mods_catalogue_test` does not link on Linux (no `-lm`), as before |
| Unit tests | `ducktales_state_test`, `app_rom_test` and the 12 wide tests (with `wide_edge_test` and `wide_title_test`): ok |
| `tests/wide_routes_test.py` | 6 of 6 pass |
| clang-format 23.1.5 | the 27 C/C++ files that differ from e0342af: no change |
| Offline RAM hash, 7 routes (five full routes, `amazon_vine`, `amazon_pause`) | = e0342af with no option, Compact, Original (`--wide-log`), Hidden, Easy pogo, Infinite time, Infinite time + Compact (49 of 49); with actors + Compact and with Simon's settings (actors, Compact, Easy pogo, Infinite time) = d198bc1, objects log too (14 of 14) |
| Actors + Compact against e0342af (information) | Himalayas, `amazon_vine`, `amazon_pause` identical; Amazon, Transylvania, the Mines and the Moon differ only in the stack page (RAM dumps: 1,842, 606, 6,853 and 6,201 frames differ there, 0 frames elsewhere), as "Results: invisible blocks" |
| Cycle runtime, the 13 routes of `tests/routes` (ROM builds, `ducktales --align 0`, frames + 120) | the default run and `--decomp replace` = e0342af's in the RAM and full hash files on every frame, the replace statistics identical (391 routines); `--decomp check`: exit 0, statistics identical. 13 of 13 |
| Window, Widescreen off, against e0342af | the picture and the RAM hash identical on every frame: the title into the Amazon (410 frames), the rope shaft (360, both shapes), the message (270), the Amazon's row 0 (600) and the Transylvania arena (500) |
| Window, the title into the Amazon, actors + Compact | every pixel, the RAM and the objects log = 0e9177c's (410 frames) |
| Window, the rope shaft (Simon's 06 and 07), 2688x1216 and 1920x1080 | Compact: every pixel = d3738dd's, no black beside the room (0 of 360 frames); RAM = Widescreen off. Actors + Compact: RAM and objects log = d198bc1's; against d3738dd they differ in the row scroll (window frames 371-372: the spawner's ends, "Results: invisible blocks") |
| Window, the message | Compact: every pixel = d3738dd's (the plates), RAM = Widescreen off |
| Window, Simon's settings, the Amazon's row 0 (both shapes) | RAM and objects log = d198bc1's; probes from the level data 0 (e0342af 570); the pixels differ from d198bc1's on every frame by the edge fill beside the room: d198bc1 shows black columns there on 600 of 600 frames, the merge on 0, and on the 12 kept frames (both shapes) every pixel that differs is black in d198bc1's. Compact with actors off: RAM = d198bc1's, the same picture difference |
| Window, Simon's settings, the Transylvania arena (both shapes) | every pixel, the RAM and the objects log = d198bc1's: the boss spawns in the fight and the pan runs |

## 2x art

Status: spike (2026-12-17). A mod pack with `tiles@2x/` or `sprites@2x/` (MODS.md "2x art") makes
the window present the picture at two art pixels per game pixel. Nothing in the layout changes:
the solver, the room, the picture, the HUD modes and the actors still work in game pixels, and
the art pass runs on the finished picture. With no 2x file loaded none of this runs.

- **Solver.** `NwPlanInput.art` (4 with 2x art): the scale k is twice the largest whole
  number of window pixels per art pixel that fits, floor(min(width / (512 x aspect), height /
  480)). 2688x1216: k 4 (2 per art pixel), canvas 672x304, 208 + 208 columns (k 5 and 537 columns
  without). 1920x1080: k 4, 480 columns, as without. When not one whole window pixel per art pixel
  fits, the plain k. `nw_window_frame` asks `app_mods_art_density` for the picture's plan.
  Widescreen actors' edges no longer follow it ("Denser art").
- **What the composition keeps** (`NwFrame.art`, `nw_compose_art`). The level data's picture before
  any sprite, with each pixel's tile (`nv_render_source` on every page; the edge fill copies its
  source's), nothing where a margin actor was drawn (the actors go through the overlay canvas, so
  their pixels are known), and a cover mask: the residents and band sprites drawn over the guest's
  columns, the guest's gameplay pixels kept in a filled band, and the plates (drawn a second time on
  an empty picture to know their pixels).
- **Art pass** (`compose_art` in `native_wide_window.c`, `app_mods_art_compose`). The picture
  doubled with nearest neighbour, the rows above it and the plates included. Then, where a game
  pixel still shows what its table entry expects and is not covered: the level data's 2x tiles in
  the margins, the edge fill and a filled band; the guest's 2x tiles from the split down; the
  guest's 2x sprites on every line (their game pixel carries alpha `0xFE` from the compositor, so
  they are found wherever the guest frame was placed). A sprite's transparent art pixel shows what
  is behind it at 2x: in a filled band the level data's picture, else the next sprite or the
  guest's background with its 2x tile.
- **Shown.** `NwShown.pixels` is then twice as wide and high (`columns` keeps the picture's width in
  game pixels) and is drawn to the same rectangle, so the texture has exactly k / 2 window pixels
  per art pixel. A frame that is not wide (a menu, a centred guest frame) gets the guest's art
  alone. Without Widescreen the plain 256x240 picture gets the same pass and a 512x480 logical size.

Limits found (2026-12-17):

- **Row scrolls.** `compose_rows` samples the level data without a tile source: the margins show
  plain tiles while the rows scroll; the guest's columns keep their art.
- **Margin actors and residents** are the game's 8x8 sprites: no sprite replacement there (1x or 2x).
- **A sprite in front of a plate** (Scrooge jumping into a plate): its transparent art pixels show
  the world behind the plate, not the plate.
- **Original HUD.** The band's HUD tiles are never replaced in a wide frame (the groups move).
- **672 columns at 2688x1216** (537 before): every room narrower than 672 pixels now gets the edge
  fill. Widescreen actors held more objects at once in this spike ("Results: 2x art" has the
  counts); since "Denser art" their edges are the 537 columns' again.
- **Extra rows.** 64 game rows stay black at 2688x1216 (128 window rows above the picture, where
  Compact puts its plates, and 128 below), 30 at 1920x1080.
- **Cost.** Not optimised: every picture clears the art tables and the cover mask whole, and every
  page of the level data is rendered twice ("Results: 2x art").

## Results: 2x art (2026-12-17, aka, ROMLESS builds on Linux)

Branch `local/hires-art` on 1d3e50c. aka had no `korri-game-*` unit; every step ran in low-weight
units (CPU pressure some avg10 0-8 during the timed runs). GCC Release. Not Windows evidence, and
not the phone. The window cases load a state of `full_amazon` at route frame 420 (the Amazon's
first room) and run 500 frames of the route's input, each frame's window read back. The control is
round 4's build of 687d095 (the code of 1d3e50c). The test pack is a placeholder made from a
`--mods-dump`: every background tile doubled with a hatch one art pixel wide, and Scrooge's frames
scaled with Scale2x with a white outline one art pixel wide. Proof:
`proof/2026-12-17-hires-spike/engine/` in the main checkout (ignored).

| Check | Result |
|---|---|
| Builds | `ducktales_native`, the window player and 14 unit tests: exit 0 |
| Unit tests | `ducktales_state_test`, `app_rom_test` and the 12 wide tests: ok; `wide_plan_test` holds the 2x plans (2688x1216: k 4, 672x304, 208 + 208; 1920x1080: k 4, 480; 3840x2160: k 8; 300x250: k 1) |
| `tests/wide_routes_test.py` | 6 of 6 pass |
| clang-format 23.1.5 | the 17 C/C++ files that differ from 1d3e50c: no change |
| Window, no pack, against the control (2688x1216 and 1920x1080) | Widescreen off: every pixel and the RAM hash identical on 500 of 500 frames; Widescreen + actors + Compact: every pixel, the RAM hash and the objects log identical on 500 of 500 frames. One earlier run of the same check at 1920x1080 with Widescreen off differed in rows 0-17 right of the picture only (15,284 grey pixels in this branch's run), where the player draws nothing in this harness; the next two runs were identical |
| Window, the pack, Widescreen + actors + Compact, 1920x1080 | 500 of 500 frames wide; the RAM hash and the objects log equal the run without the pack (the picture has the same 480 columns) |
| Window, the pack, 2688x1216 | 500 of 500 frames wide, 672 columns; the RAM and the objects log differ from the run without the pack, because Widescreen actors' window is 672 columns instead of 537: objects kept 3,488 (2,441), table full 3 (0), parked objects dropped 3 (0) |
| Window, the pack, Widescreen off (both shapes) | the RAM hash equals the run without the pack; the picture is 512x480 art pixels at 2 window pixels each |
| Window, the pack, 2,400 frames from the same state, 2688x1216 | 2,400 of 2,400 frames wide (the first room, then the room below it, map row 6); no frame with 8 or more black columns beside the room; the object table was full 4 times |
| Window, a 1x pack (1,782 tiles in `tiles/`, 28 frames of Scrooge in `sprites/`), against 1d3e50c with the Linux path fix alone, 2688x1216 | Widescreen off and Widescreen + actors + Compact: every pixel, the RAM hash and the objects log identical on 500 of 500 frames |
| Window, the art pack of the spike (14 frames of Scrooge in `sprites@2x/`, 8 ground tiles in `tiles@2x/`), both shapes | loaded and shown; 500 of 500 frames wide; at 1920x1080 the RAM equals the run without a pack |
| Picture build per frame (the sprite compositor, the Hor+ picture and the art pass; Ryzen 5 7600X, one thread; mean, median, 95th percentile of 500 frames) | 1920x1080: 2.86, 2.85, 3.40 ms without the pack; 5.36, 5.41, 6.12 ms with it. 2688x1216: 3.60, 3.18, 5.03 ms without (537 columns); 7.61, 7.28, 10.38 ms with (672 columns). An earlier quiet run at 2688x1216 gave 3.08 and 6.83 ms (means) |

Not verified: the Windows build, the phone, the cycle host's window, 8:7 pixels, Hidden and
Original with a pack (Original's rule is from the code), row scrolls with a pack (from the code), a
1x pack next to a 2x pack, fades and blinks of a 2x sprite (the rule is the 1x one's, from the
code), and No sprite flicker off.

## Not built (follow-ups)

- **Actors (candidate blocker).** With Widescreen actors off the window shows no sprites in the
  margins. With it on, every object kind enters and leaves at the picture's edges as the game's
  own object ("Actors at the picture's edge"). Boss fights stay native (not wide).
- **Tile edits after a state without the model.** Turning Widescreen on in a room, or loading a
  state saved with it off, shows the level data for blocks edited before, until the game draws them
  again.
- **Vertical expansion (candidate blocker).** The extra rows (30 at 1920x1080, 3 at 2688x1216) are black. The
  neighbouring map row could fill them, but row changes are whole-screen scrolls.
- **Window follow-ups.** Pixels Sharp and Smooth for the wide
  picture, palette mods in the margins (the margins use the machine's palette), and the window
  size at launch (it stays a multiple of the NES picture).
- Scripted cameras (`$78` bit 1) keep the guest frame; no route reached one. The land's last frame
  (rendering turned off mid-frame, "Continuity") keeps it too.
- **Widescreen actors in a row scroll, the boss pan and boss fights.** The margins draw no object
  in a row scroll, and the game's window keeps the last play picture's edges in all three.
- **Scenes and the vertical axis of the menus.** The scenes of `$78` (the helicopter ride, the sky)
  have the HUD split on and keep the guest frame on black. The menus are wide on one axis only: the
  rows above and below the 240 stay black.
- **TOTAL in Compact and Hidden.** It shows only on frames that keep the guest's HUD (and in
  Original); the game itself shows no TOTAL on its pause screen.

## Denser art

Status: spike (2026-12-17). "2x art" generalised to a density given as art pixels per two game
pixels (`APP_ART_1X` 2, `APP_ART_1_5X` 3, `APP_ART_2X` 4; MODS.md "Denser art" has the pack
format, `sprites@1.5x/` and `tiles@1.5x/`). With no denser file loaded none of this runs.

- **Units.** A game pixel is `APP_ART_GAME` units wide and an art pixel `APP_ART_PIXEL`: 2 and 1 at
  2x, 3 and 2 at 1.5x. Every edge of a game pixel and of an art pixel lies on a unit, so a sprite
  replacement is placed exactly, whatever its anchor: the compositor (`host/ducktales_sprites.c`)
  keeps `left` and `top` of a replacement in units (game x position less pixel x anchor), a game
  pixel belongs to the picture where an art pixel lying in any of its units is opaque, and its
  table entry (`AppModsArt`) names the art picture and the unit of it under the game pixel's top
  left corner (`lx`, `ly`, `dir` -1 mirrored). At 1.5x an art pixel can lie across two game
  pixels, so the entry cannot be a fixed block of art pixels as the 2x spike's was.
- **Grid** (`AppModsArtFrame.num`, `den`, `skip_y`; `app_mods_art_compose`). The picture is drawn
  on a grid of num / den output pixels per game pixel: output pixel o shows the game pixel
  floor(o x den / num) and, where that pixel has art, the art pixel under o's edge. 2/1 is the 2x
  spike's picture (the fan 2x pack's pictures and RAM equal e44c6f3's, "Results: 1.5x art"). 3/1
  is thirds of a game pixel, where a 1.5x art pixel is two output pixels. 9/2 is the window's own
  pixels at 1920x1080 and 2688x1216: an art pixel is exactly three of them, a game pixel five and
  four in turn. `skip_y` lets the rows above the picture (Compact's plates) be any number without
  moving the picture's first row off a whole output row.
- **Solver** (`nw_plan`, `NwPlanInput.art`, `art_fit`; `NwPlan.scale2`, `grid_num`, `grid_den`,
  `grid_zoom`). An art pixel is the largest whole number z of window pixels that fits, never
  stretched. 2x: k = 2z. 1.5x: a game pixel is 1.5 z, so `scale2` (window pixels per two game
  pixels) is 3z, and the plates' layout and the padded plan use it in place of 2 x `scale`. z even
  (720, 1440 and 2160 rows): the grid is 3/1 with zoom z / 2 and every pixel is even. z odd:
  `NW_ART_FILL` (default; `[Game] ArtFit`, `--art-fit`) keeps z on the window's grid (3z / 2, zoom
  1); `NW_ART_WHOLE` takes z - 1; `NW_ART_NEAREST` keeps z on the art's own grid (3/2, zoom z),
  where a game pixel is two art pixels or one. Pixel aspect 8:7 takes whole.

  | Window | No pack | 2x | 1.5x fill (default) | 1.5x whole | 1.5x nearest |
  |---|---|---|---|---|---|
  | 1920x1080: window pixels per game pixel | 4 | 4 | 4 and 5 (4.5) | 3 | 6 and 3 (4.5) |
  | per art pixel | - | 2 | 3 | 2 | 3 |
  | rows used, black rows | 960, 120 | 960, 120 | 1080, 0 | 720, 360 | 1080, 0 |
  | game columns across | 480 | 480 | 426 | 640 | 426 |
  | 2688x1216: window pixels per game pixel | 5 | 4 | 4 and 5 (4.5) | 3 | 6 and 3 (4.5) |
  | per art pixel | - | 2 | 3 | 2 | 3 |
  | rows used, black rows | 1200, 16 | 960, 256 | 1080, 136 | 720, 496 | 1080, 136 |
  | game columns across | 537 | 672 | 597 | 896 | 597 |

- **The actors' edges do not follow the art** (`plain_edges` in `native_wide_window_actors.c`).
  The 2x spike found that a pack changed the machine at 2688x1216: the picture was 672 columns,
  and Widescreen actors' edges were the picture's. Cause: the edges came from the plan of the
  shown picture, and the art's density changes that plan. Now the edges are computed for the plan
  the window has without denser art (`nw_plan` with no art, then `nw_slide` for the view the
  picture was composed for), whatever is loaded. Columns the picture shows past that span are
  drawn, with the objects that are live there, but no record spawns in them until the span
  reaches it; where the picture is narrower (fill at 1920x1080: 426 of 480), objects live 27
  columns past each side. The run with a pack is then the run without it at that window.
  `--actor-edges shown` (not a setting) gives the old behaviour, to measure.
  Cost: with a pack that widens the picture, an object first appears inside the picture, at the
  edge of the window's own span (67 columns in from each side with 2x at 2688x1216, 30 with 1.5x
  fill, 180 with 1.5x whole), not at the picture's edge. Not chosen: a fixed cap on the columns
  (it would change runs without a pack on wide windows, and the object table has no clean limit,
  below).
- **The object table by picture width** (no pack; a property of Widescreen actors, not of art).
  `full_amazon` from route frame 420 for 2,400 frames, window 4c x 960 for c columns
  ("Results: 1.5x art"). A record that found no free slot and nothing to park (`full`) happens at
  every width, 480 included. An object near the guest's columns that could get no slot
  (`park_none`) does not happen up to 597 columns and does from 640; it is rare to 768 and
  frequent from 832. So a cap, if one is wanted for windows wider than 21:9, belongs at about 600
  columns. None is built: it would change today's runs at 2560x1080 (640 columns) and wider.

Limits found (2026-12-17), beside those of "2x art":

- **Fill's uneven game pixels stay in place on the window.** A plain pixel of the world is 4 or 5
  window pixels by its window column, so it changes width as the world scrolls. Seen in stills
  only as grass blades of two widths at 400 %; not judged in motion.
- **Whole is small on both proof shapes**: 720 of 1080 and of 1216 rows, and 896 columns at
  2688x1216, where most rooms get the edge fill.
- **Cost.** Fill composes at the window's size (1917x1080 output pixels at 1920x1080, where 2x
  composes 960x480): "Results: 1.5x art".
- **Without Widescreen** 1.5x is the 768x720 picture (3 window pixels per game pixel at both
  shapes, where no pack gets 4 and 5).
- **Feet with fill.** The picture's rows fall on half window pixels when a game row is odd, so
  Scrooge's lowest row is drawn half a window pixel (0.11 game pixels) below the game's own.

## Results: 1.5x art (2026-12-17, aka, ROMLESS builds on Linux)

Window runs in Xvfb with the frame harness of "Results: 2x art", Widescreen, Widescreen actors and
HudMode compact, the Amazon's first room from route frame 550 for 780 frames with the route's
input, every frame read back. Packs: Scrooge cut from a fan sprite sheet at 1x, 2x and 1.5x (21
frames, not in Git). Control: e44c6f3's build. Proof:
`~/code/sandbox/ducat/proof/2026-12-17-hires-spike/x15/`.

| Check | Result |
|---|---|
| Builds (GCC Release): `ducktales_native`, the window player, the 14 unit tests | exit 0; 14 of 14 ok. `wide_plan_test` holds the 1.5x plans of the table above and 2560x1440, 3840x2160, 1280x720, 640x480, 8:7 and 300x250 |
| `tests/wide_routes_test.py` | 6 of 6 pass |
| clang-format 23.1.5, the 20 changed C files | no change |
| No pack against e44c6f3, both shapes | pictures, RAM hash and objects log identical on 780 of 780 frames |
| The 1x pack against e44c6f3, both shapes | the same |
| The 2x pack with `--actor-edges shown` against e44c6f3, both shapes | the same: the generalised compositor and grid draw the 2x spike's picture |
| RAM with a pack against no pack at the same window, both shapes: 2x, 1.5x fill, whole, nearest, 1x, and the packs whose frames are empty | RAM hash and objects log identical on 930 of 930 frames, every run |
| RAM with a pack and `--actor-edges shown` against no pack in a window with the same columns: 1.5x fill 426 (1704x960) and 597 (2388x960), whole 640 (2560x960) and 896 (3584x960), 2x 672 (2688x960) | identical, 5 of 5: the density alone changes nothing; the picture's width does (597 against 537 columns differs from the first frame) |
| One transparent 1.5x file (and one 2x file) against the pack, shown edges, 2688x1216 | identical RAM: the pictures change nothing |
| A pack with a 1.5x and a 2x file | refused: *The mod has art at 1.5x and at 2x; a mod holds one density above 1x* |
| Widescreen off, 1.5x and 2x packs, both shapes | RAM equals the run without a pack (350 frames); the 1.5x picture is 768x720 window pixels |

Scrooge standing (window pixels; game pixels in brackets), measured as the pixels that differ from
a run whose pack holds empty frames:

| | No pack | 2x pack | 1.5x pack, fill | 1.5x pack, whole |
|---|---|---|---|---|
| 1920x1080 | 92x116 (23x29) | 68x94 (17x23.5), 81 % of the game's height | 102x141 (22.67x31.33), 108 % | 68x94 (22.67x31.33), 108 % |
| 2688x1216 | 115x145 (23x29) | 68x94, 81 % | 102x141, 108 % | 68x94, 108 % |

His lowest row is the game's own on every ground frame kept (stand, walk, push, duck, landed,
swing, hurt, both facings) with whole, and half a window pixel below it with fill; the pogo's
squashed frame, whose bottom is an odd number of game pixels below its anchor, ends a third of a
game pixel above.

Object table by picture width, no pack (`full_amazon` from route frame 420, 2,400 frames):

| Columns | 480 | 537 | 597 | 640 | 672 | 704 | 736 | 768 | 832 | 896 | 1024 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `full` | 2 | 2 | 2 | 2 | 4 | 2 | 2 | 2 | 4 | 5 | 9 |
| `parks` | 9 | 6 | 8 | 12 | 13 | 16 | 16 | 17 | 19 | 19 | 16 |
| `park_drops` | 2 | 1 | 1 | 0 | 3 | 4 | 6 | 6 | 7 | 7 | 6 |
| `park_none` | 0 | 0 | 0 | 5 | 3 | 5 | 0 | 3 | 81 | 114 | 280 |

Picture build per frame (the harness's timer around `nw_window_frame` after each frame; Ryzen 5
7600X, one thread, 779 frames, mean / median / 95th percentile, no readback; the texture upload is
not in it):

| Window | No pack | 2x pack | 1.5x fill | 1.5x whole | 1.5x nearest |
|---|---|---|---|---|---|
| 1920x1080 | 2.91 / 2.84 / 4.00 ms | 4.68 / 4.77 / 5.86 | 5.11 / 5.13 / 6.26 | 5.91 / 5.71 / 7.52 | 4.40 / 4.37 / 5.20 |
| 2688x1216 | 3.19 / 3.09 / 3.76 ms | 6.14 / 5.66 / 8.78 | 6.41 / 6.05 / 8.43 | 7.22 / 7.14 / 7.60 | 5.48 / 5.23 / 6.84 |

Not run: 1.5x tiles in a pack (the loader and the tile entries are written and built; no 12x12
tile was drawn in a run), an odd 2x anchor, two packs of different densities in one list, the
Windows builds and their tests, the ARM64 build, the phone, Hidden and Original HUD with 1.5x art,
row scrolls, fades and blinks of a 1.5x sprite, No sprite flicker off, live resize between an odd
and an even art pixel.
