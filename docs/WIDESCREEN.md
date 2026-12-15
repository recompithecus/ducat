# Widescreen (Hor+ spike)

A wider window shows more of the room at the same pixel size, from the level data, around the
guest's unchanged 256x240 frame. Status: spike, not a release candidate. It runs as an offline
render of `ducktales_native` (headless builds) and in the native player's window behind
`[Game] Widescreen` (off by default) or `--widescreen on|off` for one run. The normal picture
stays the default. Status words as in [MEMORY-MAP.md](MEMORY-MAP.md).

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
| `src/native/native_wide_window.[ch]` | The player's window: the plan for this frame's drawable, the picture of the last machine frame, the rectangle it is drawn to |
| `tests/wide_plan_test.c` | Unit test of the solver (no ROM) |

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
- Every frame has the picture's width at that scale. A frame that is not wide (title, Land Select,
  boss fights, deaths, transitions, a refused seam) is the guest frame unchanged in the middle on
  black, so the guest frame never changes size or position between kinds of frames.
- The in-game menu draws the normal picture behind it (`app_ui_picture`), not the wide one.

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

## Not built (follow-ups)

- **Actors (candidate blocker).** The margins show no sprites. Objects spawn and despawn at the guest's edges (bank 6
  `$AEA0`, LEVELS.md "Object placement"), and the sprite builder draws only objects on the camera's
  page. Enemies, items and Scrooge's cane sprites appear only inside the 256 guest columns and are
  cut at its edges. The spawn window has to be staged at the visible picture's edges, and the
  object-slot pressure has to be measured. No actor coverage is claimed.
- **Tile edits outside the guest frame (candidate blocker).** Keep a per-room cache of the edits the guest frame
  showed, as Mario's widescreen does.
- **Vertical expansion (candidate blocker).** The extra rows (30 at 1920x1080, 3 at 2688x1216) are black. The
  neighbouring map row could fill them, but row changes are whole-screen scrolls.
- **Responsive HUD (candidate blocker).** The HUD stays with the guest frame, so it slides off centre near a bound.
- **Window follow-ups.** The menu's background picture, Pixels Sharp and Smooth for the wide
  picture, palette mods in the margins (the margins use the machine's palette), and the window
  size at launch (it stays a multiple of the NES picture).
- Row-scroll frames, boss arenas (map 5) and scripted cameras keep the guest frame.
