/*
 * native_wide_watch.h - the run's tile edit model for the Hor+ picture
 * (native/native_wide_watch.c, docs/WIDESCREEN.md "Tile edits"): one
 * NwEdits (native_wide_edits.h) told by the game's block decoder and tile
 * edit as they run, in either code: the original 6502 routines at their
 * widescreen watch sites (config/game.toml), the decompiled C through
 * Level_Watch (decomp/level.h). Read-only on the machine. Owns no setting.
 *
 *   on/off   nw_watch_enable(true) while the Hor+ picture is in force: the
 *            sites and Level_Watch are on only then, so with Widescreen off
 *            nothing is watched and the game runs as before. Turning it on
 *            starts from every slot unknown
 *   frames   nw_watch_frame_end after every machine frame (shown or not)
 *   states   a save state carries the model in a section after the machine
 *            (NW_WATCH_MAGIC, a 32-bit size, nw_edits_save's bytes), written
 *            only while the watch is on; loading a state without it, or
 *            while the watch is off, leaves every slot unknown.
 *            nw_watch_forget after power-on
 */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "native/native_wide_edits.h"

#ifdef __cplusplus
extern "C" {
#endif

void nw_watch_enable(bool on);
bool nw_watch_enabled(void);
void nw_watch_forget(void);
void nw_watch_frame_end(void);
/* The model the picture uses; NULL while the watch is off. */
const NwEdits *nw_watch_edits(void);
#define NW_WATCH_MAGIC "DTNWIDE1"

/* The section for a save state: the size needed (0 while the watch is off);
 * written when out holds it. */
size_t nw_watch_save_section(uint8_t *out, size_t cap);
/* Whether the bytes after a state's machine are nothing or one section. */
bool nw_watch_section_fits(const uint8_t *in, size_t size);
/* After the machine was loaded: restore the model from the section, or
 * forget it (no section, or the watch is off). */
void nw_watch_load_section(const uint8_t *in, size_t size);

#ifdef __cplusplus
}
#endif
