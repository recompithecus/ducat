/*
 * native_wide_menu.h - the margins of the game's full-screen menus in the
 * Hor+ picture (native/native_wide_menu.c, docs/WIDESCREEN.md "Menus"): the
 * title, Land Select with its LAND CLEAR tally, and the ending's screens.
 * None of them holds more picture than the guest's 256 columns (nametable 1
 * is blank, a land's stale screens or the next screen), so their margins
 * repeat the screen's own border: the guest's outermost 16 columns of
 * background, one attribute quadrant, outward from each seam. Owns no
 * setting; it runs while [Game] Widescreen does (native_wide.h).
 *
 *   frame    a menu frame is not a wide frame, the game's HUD split is off
 *            ($EA = 0), and every segment that shows the background starts
 *            at a nametable's column 0 (no horizontal scroll): a screen
 *            drawn in place, not a scene that moves
 *   margins  background only, never a sprite: the native renderer's
 *            background pass of the frame (its CHR, palette, scroll, split,
 *            emphasis and fades), the left 8 columns shown, in the colour
 *            the guest picture shows for each palette index (so a palette
 *            mod stays continuous at the seam). The guest's columns stay the
 *            guest picture, pixel for pixel
 *   layout   a pure function of the picture's columns and the guest's place
 *            in them (nw_menu_source_column)
 */
#pragma once
#include "native/native_render.h"

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Columns of the guest's border the margins repeat: two tiles, one attribute
 * quadrant, so a palette area is never cut. */
#define NW_MENU_PERIOD 16

/* The guest column a picture column shows, from its offset gx to the guest's
 * column 0: itself inside the guest (0-255), the guest's left 16 columns
 * repeated leftward from the seam (gx < 0), its right 16 columns repeated
 * rightward (gx >= 256). */
int nw_menu_source_column(int gx);

/* The frame is a menu frame (see above). ram: CPU RAM $0000-$07FF. */
bool nw_menu_frame(const NvVideo *video, const uint8_t *ram);

/* Draw the margins of a picture (width columns, 240 rows, ARGB) whose guest
 * frame (guest_argb, 256x240) sits at column guest_x. The guest's columns are
 * not written. */
void nw_menu_margins(const NvVideo *video, const uint32_t *guest_argb, int guest_x, int width, uint32_t *picture);

/* Take the colour the guest picture (256x240 ARGB) shows for each palette
 * index (colour | emphasis << 6) on its background pixels, for
 * nw_menu_colour. */
void nw_menu_colours(const NvVideo *video, const uint32_t *guest_argb);

/* The colour of a palette index: the guest's (nw_menu_colours), or the
 * native palette's where the guest does not show the index. */
uint32_t nw_menu_colour(uint16_t index);

#ifdef __cplusplus
}
#endif
