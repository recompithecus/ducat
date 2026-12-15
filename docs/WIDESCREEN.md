# Widescreen (Hor+ spike)

A wider window shows more of the room at the same pixel size, from the level data, around the
guest's unchanged 256x240 frame. Status: spike. It exists only as an offline render of
`ducktales_native` (headless builds). The window build does not use it, and no setting or
`config.ini` key exists yet. The normal picture stays the default. Status words as in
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
| `src/native/native_wide_dump.[ch]` | `ducktales_native --wide-*`: window PNGs, game-pixel PNGs for a video, a per-frame log |
| `tests/wide_plan_test.c` | Unit test of the solver (no ROM) |

## Window solver

- Scale k = floor(min(drawable width / (256 x pixel aspect), drawable height / 240)), at least 1.
  The canvas is floor(drawable / k) game pixels on each axis. The sub-k remainder is black and
  centred, so the pixel size is the one the normal picture has at that window size.
- The horizontal budget is the canvas width minus 256, split evenly, and each side is capped at
  `NW_MAX_MARGIN` (512). The picture is 240 rows high, so the extra rows stay black (see "Not built").
- 1920x1080: k 4, 480x240, 112 + 112 columns. 2688x1216: k 5, 537x240, 140 + 141 columns.
  `tests/wide_plan_test.c` holds the whole ladder.

## Room and bounds

- Wide only in gameplay. All of these must be true: a land (`$F6` < 5), the HUD split on (`$EA`),
  not blanked (`$E8`), no row scroll (`$E9`), background on below the split (`$F8`), no boss fight
  (`$FB` bit 7), no camera moved by a script (`$78` bit 1), and two segments with no vertical
  playfield scroll. Every other frame (title, Land Select, messages that blank, scenes, deaths, row
  changes) is the guest frame, centred on black.
- The room is the run of map cells in row `$F1` around the camera page whose cells hold a screen.
  `$FF` ends the run, as it stops the game's camera (`$EFE2`). The bounds are that run's pages.
- Slide: the picture follows the guest's view. Near a bound it stops at the bound, and the margin
  goes to the other side. When the room is narrower than the picture (a one-screen shaft), the
  room is centred on black.
- Boss fights keep the guest frame. The boss arena's columns come from map 5 (LEVELS.md), so the
  room's own map does not describe them. This decision is recorded here.

## Picture

- Each page of the room is decoded from the level data: screen (bank 4) -> 32x32 blocks with their
  9th bit -> 16x16 metatiles -> tiles and the attribute byte (tileset bank `$F7`), with the two
  opened-passage substitutions of `$CD24`. It is then drawn by `nv_render` with the frame's CHR,
  palette, control and mask, and with no sprites. Palette fades and emphasis follow the guest.
- The guest frame is copied unchanged into its columns, so it keeps its HUD, sprites and split
  line. Above the playfield, the margins repeat the HUD's edge column (black in every land seen).
- The seam check: inside the guest's columns the decoded background is drawn too, and is compared
  with the guest's own background on each playfield line below the first one. When more than 2 %
  (`NW_SEAM_LIMIT_PERMILLE`) of those pixels differ, the frame falls back to the guest frame.

## Results (2026-12-15, `full_amazon`, 9,600 frames, unzen, ROMLESS headless build on Linux)

| Check | Result |
|---|---|
| `wide_plan_test` | ok (14 shapes, slide cases, every view of a 2,048-pixel room) |
| RAM hash with and without `--wide-*` | identical, 9,600 lines (the render only reads the machine) |
| Same run twice | identical `--wide-log` |
| Wide frames | 6,596 of 9,600 at each shape. The rest are the title, Land Select, deaths and transitions |
| Seam: decoded background = guest background | 6,061 of 6,596 wide frames with 0 differing pixels. The other 535 differ by 18 to 412 of about 49,200 pixels (under 0.9 %), and no frame passed the 2 % limit |

The differing frames come in runs while the view stands still or moves slowly, for example frames
1749-1849 at view 1481 (206 pixels) and 6627-6977 around view 406 (206 to 412). They are probably
tile edits (`$0440` queue: an opened chest or a broken block) that the room's map does not hold
(hypothesis). Outside the guest columns, such an edit shows the original tile.

## Not built (follow-ups)

- **Actors.** The margins show no sprites. Objects spawn and despawn at the guest's edges (bank 6
  `$AEA0`, LEVELS.md "Object placement"), and the sprite builder draws only objects on the camera's
  page. Enemies, items and Scrooge's cane sprites appear only inside the 256 guest columns and are
  cut at its edges. The spawn window has to be staged at the visible picture's edges, and the
  object-slot pressure has to be measured. No actor coverage is claimed.
- **Tile edits outside the guest frame.** Keep a per-room cache of the edits the guest frame
  showed, as Mario's widescreen does.
- **Vertical expansion.** The extra rows (30 at 1920x1080, 3 at 2688x1216) are black. The
  neighbouring map row could fill them, but row changes are whole-screen scrolls.
- **HUD docking.** The HUD stays with the guest frame, so it slides off centre near a bound.
- **Window integration.** The window build (`native_window.c`, `app_present.c`), a setting off by
  default, live resize and the 8:7 pixel aspect in the picture. The solver already takes the
  aspect.
- Row-scroll frames, boss arenas (map 5) and scripted cameras keep the guest frame.
