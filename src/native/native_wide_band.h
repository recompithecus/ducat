/*
 * native_wide_band.h - ducktales_native's HUD band coverage measure
 * (native/native_wide_band.c, docs/WIDESCREEN.md "HUD band coverage"):
 * offline only, never in the player. For each frame and window size it asks
 * what the level data holds where the HUD band and the margins are, if the
 * HUD were removed, and writes one log line; for listed frames it writes a
 * HUD-less picture from that data beside the current one.
 *
 *   rows      a map row is 240 lines: world Y = row * 240 + screen line,
 *             the whole-screen step of the row scroll ($C976)
 *   mapping   the world Y of the guest's line 0 (W0): row * 240 when the
 *             playfield is not scrolled vertically; during a row scroll the
 *             candidate W0 that the playfield's nametable line allows; in a
 *             boss fight the arena screen of map 5's grid ($CF73 + land,
 *             hypothesis of docs/LEVELS.md). Each candidate is checked: its
 *             decode is compared with the guest's own background on the
 *             playfield lines, and the best one is kept with its count
 *   band      lines 0 to the playfield's first line - 1. A band pixel has
 *             level data when its world cell is a screen inside the bounds
 *             the picture uses (wide frames: the picture's own; others: the
 *             run of the row around the camera's page, or the arena)
 *   media     --wide-band-out DIR with --wide-frames: <W>x<H>-<frame>-
 *             hudless.png and -docked.png (window size), and -hudless-px.png
 *             and -docked-px.png (game pixels). hudless keeps the current
 *             picture's margins; for a frame that is not wide today,
 *             hudless-data also fills its margins from the level data
 *
 * It reads the machine and writes files only.
 */
#pragma once
#include "native/native_wide.h"

#include <stdbool.h>
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

/* One frame and window size: log a line (log may be NULL) and, when out_dir
 * is set, write the media. picture: the composed picture of r. */
bool nw_band_frame(const NwFrame *f, const NwPlan *plan, int w, int h, const NwResult *r, const uint32_t *picture,
                   long frame, FILE *log, const char *out_dir);

#ifdef __cplusplus
}
#endif
