/*
 * native_wide_objects.h - Widescreen actors as the game's own objects
 * (native/native_wide_objects.c, docs/WIDESCREEN.md "Actors at the picture's
 * edge"): every object kind enters and leaves at the edges of the Hor+
 * picture the window shows, because the game's spawner, builder and
 * distance tests use the picture's window (decomp/wide.h). The window
 * (native_wide_window_actors.h) and ducktales_native --wide-objects on run
 * it. Owns no setting.
 *
 *   on       Wide_Enable and the decompiled code at the sites of the
 *            routines it changes, in either Decompiled code mode
 *            (Decomp_SetWideSites). Off, nothing of it runs and no site
 *            is enabled for it
 *   edges    nw_objects_set_edge after each composed picture: its margins
 *            and room bounds, with the land and row they belong to
 *   collision a probe of a 32x32 block the game's $0580 does not hold (the
 *            tile edit model's slot is not bound to that page's screen,
 *            native_wide_edits.h) reads the level data's class
 *   picture  the live objects off the camera's page are drawn in the
 *            margins from the RAM the shown OAM was built from
 *            (native_wide_actors.h); the parts of them that reach into the
 *            guest's 256 columns are listed for the guest's background
 *            pixels (nw_objects_crossing). Parked objects are drawn as they
 *            were parked (nw_objects_parked). While the band shows the world
 *            (the HUD's Compact and Hidden modes) the sprites the builder
 *            deletes in the band are drawn too: the live objects' from the
 *            same RAM, the parked ones' from nw_objects_parked_band
 *   log      --wide-objects-log FILE: per frame the camera, the window and
 *            every live object slot with its sprites' world extent, for
 *            tools/wide_objects.py
 *   states   while on, a save state carries the window's state in a section
 *            (NW_OBJECTS_MAGIC, a 32-bit size, the bytes) after the tile
 *            edit model's (native_wide_sections.h)
 */
#pragma once
#include "native/native_wide_actors.h"
#include "native/native_wide_residents.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

void nw_objects_enable(bool on);
bool nw_objects_on(void);
/* Forget the edges and the spawner's state (power-on). */
void nw_objects_forget(void);
/* The picture just composed (edge->wide false: not wide), for the next step. */
void nw_objects_set_edge(const NwResidentsEdge *edge);
/* The sprites of the live world objects off the camera's page in ram (the RAM
 * the shown OAM was built from), for the guest's columns. */
int nw_objects_crossing(const uint8_t *ram, NwActorSprite *out, int cap);
/* The sprites of the parked objects (decomp/wide.h "parking") as they were
 * parked, at the camera of ram: the margins draw them where they wait, so a
 * parked object does not vanish (it is not stepped). */
int nw_objects_parked(const uint8_t *ram, NwActorSprite *out, int cap);
/* The sprites of the parked objects that the builder would delete in the
 * HUD band (cut): drawn only while the band shows the world. */
int nw_objects_parked_band(const uint8_t *ram, NwActorSprite *out, int cap);
/* The list a picture draws over the guest's background and in the margins:
 * the crossing sprites of ram, then the parked ones; *crossing gets the
 * crossing sprites' number. Returns the number of both; after them, *band
 * more: nw_objects_parked_band. */
int nw_objects_list(const uint8_t *ram, NwActorSprite *out, int cap, int *crossing, int *band);

bool nw_objects_open_log(const char *path);
/* After machine frame `frame`, the RAM after it. */
void nw_objects_log_frame(long frame);
void nw_objects_close_log(void);
void nw_objects_report(FILE *f, const char *prefix);

#define NW_OBJECTS_MAGIC "DTNWOBJ1"
size_t nw_objects_save_section(uint8_t *out, size_t cap);
bool nw_objects_section_fits(const uint8_t *in, size_t size);
void nw_objects_load_section(const uint8_t *in, size_t size);

#ifdef __cplusplus
}
#endif
