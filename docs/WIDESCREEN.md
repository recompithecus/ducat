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
| `src/native/native_wide_edits.[ch]` | The tile edit model: what the nametables hold beyond the level data, by world block |
| `src/native/native_wide_watch.[ch]` | The run's model, told by the game's block decoder and tile edit (6502 sites and decompiled C), and its save-state section |
| `tests/wide_plan_test.c` | Unit test of the solver (no ROM) |
| `tests/wide_edits_test.c` | Unit test of the tile edit model on a made-up map (no ROM) |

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
- Each decoded page then gets the tile edits its nametable blocks still hold (see "Tile edits").
- The guest frame is copied unchanged into its columns, so it keeps its HUD, sprites and split
  line. Above the playfield, the margins repeat the HUD's edge column (black in every land seen).
- The seam check: inside the guest's columns the decoded background is drawn too, and is compared
  with the guest's own background on each playfield line below the first one. When more than 2 %
  (`NW_SEAM_LIMIT_PERMILLE`) of those pixels differ, the frame falls back to the guest frame.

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
  points at the screen of map cell (`$24` - `$2C`) / stride, page `$2C`; a decode of the row
  scroll (`$E9`) unbinds its slot.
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

## Not built (follow-ups)

- **Actors (candidate blocker).** The margins show no sprites. Objects spawn and despawn at the guest's edges (bank 6
  `$AEA0`, LEVELS.md "Object placement"), and the sprite builder draws only objects on the camera's
  page. Enemies, items and Scrooge's cane sprites appear only inside the 256 guest columns and are
  cut at its edges. The spawn window has to be staged at the visible picture's edges, and the
  object-slot pressure has to be measured. No actor coverage is claimed.
- **Tile edits after a state without the model.** Turning Widescreen on in a room, or loading a
  state saved with it off, shows the level data for blocks edited before, until the game draws them
  again.
- **Vertical expansion (candidate blocker).** The extra rows (30 at 1920x1080, 3 at 2688x1216) are black. The
  neighbouring map row could fill them, but row changes are whole-screen scrolls.
- **Responsive HUD (candidate blocker).** The HUD stays with the guest frame, so it slides off centre near a bound.
- **Window follow-ups.** The menu's background picture, Pixels Sharp and Smooth for the wide
  picture, palette mods in the margins (the margins use the machine's palette), and the window
  size at launch (it stays a multiple of the NES picture).
- Row-scroll frames, boss arenas (map 5) and scripted cameras keep the guest frame.
