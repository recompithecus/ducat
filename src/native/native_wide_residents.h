/*
 * native_wide_residents.h - spike: a resident pool for the object kinds the
 * kind survey proved, at the Hor+ picture's edges
 * (native/native_wide_residents.c, docs/WIDESCREEN.md "Actors: resident pool
 * experiment", "Resident kinds" and "Window actors"). Offline with
 * ducktales_native --wide-residents KIND[,KIND...], and in the player's
 * window with every proven kind while [Game] WidescreenActors is in force
 * (nw_residents_enable, native_wide_window_actors.h). Owns no setting.
 *
 *   site      everything below runs inside the machine frame, at the
 *             site config/game.toml declares after the object spawner
 *             ($DBE4, "ducktales.widescreen.actors"; the decompiled
 *             FrameLoop_AfterSpawn makes the same call where its C runs),
 *             once per step of play: not while paused, on the title or in
 *             a lag frame. It uses the edges of the last picture composed
 *             (nw_residents_set_edge) and is enabled only while the pool
 *             runs
 *   trigger   a land record of a taken kind whose X enters the picture's
 *             margin on the side the camera moved, outside the game's spawn
 *             window (right of camera + 255 from $4C on, or left of the
 *             camera below $4D), is spawned by the game's own $AF2B in an
 *             isolated call and kept here, outside the 15 object slots
 *   step      each step of play, in an isolated call (native_isolate_begin), the
 *             resident is put in a slot of a copy of the machine, its kind's
 *             handler (bank 6) and the builder's slot routine $80BE (bank 5)
 *             run on it, and its 32 slot bytes are kept. The builder runs
 *             with the camera moved so the slot is on its page, so the
 *             animation runs; the copy's $0580 gets the level data's
 *             collision for the resident's pages. Scrooge is put 160 pixels
 *             from it on his side (the contact guard, nw_step_guard_x), so
 *             a handler's contact test cannot pass by the 8-bit distance.
 *             Nothing else of the copy is kept
 *   handoff   when its X is on the camera's page, or when the game's own
 *             spawner took the record, its bytes go into a real slot (the
 *             highest free one while another stays free for the game's
 *             spawner, or the one the spawner chose). From then on
 *             the game's code alone runs it. If the game removes it off
 *             its page (the builder's cull), it goes back to the pool with
 *             its last bytes; if it is removed on its page (beaten, taken),
 *             a second spawn of its record is removed until the spawner
 *             passes the record (one identity). The spawner passes it when
 *             its window's end on the record's side reaches it ($4C past
 *             it on the right, $4D at or below it on the left)
 *   shadow    canary (--wide-residents-shadow RECORD): a copy of the record's
 *             live slot is stepped the same way next to the game and
 *             compared with it field by field, frame by frame
 *   audit     at every step: no record held by two live slots or by the
 *             pool and a slot, no handoff into a slot that is not the
 *             record's or free, and each record the spawner passed at
 *             either end with no slot holding it (a miss, with the free
 *             slots and the slots the pool handed off).
 *             --wide-residents-audit on runs it alone
 *   full      harness (--wide-residents-full A:B): in frames A to B the pool's
 *             slot chooser sees no free slot, so a resident on the page
 *             defers; the machine is not written
 *   picture   at each step, the builder's sprites ($80BE's lists,
 *             native_wide_actors.h) of each resident's own bytes, made in an
 *             image of the RAM where it is the only live object: a deferred
 *             resident is drawn without a slot. An object handed off at the
 *             edge in this step is listed too: the OAM of the next picture
 *             was built before the handoff. The next picture draws them in
 *             the margins and over the guest's background (native_wide.h).
 *             An object handed to the game whose slot is off the camera's
 *             page (the builder drew none of it) but whose sprites reach
 *             into the guest's columns is listed first, as an exit, from
 *             its live slot's bytes: the picture draws it in the guest's
 *             columns alone (the margins draw the live slot already)
 *
 *   records   the pool's records are the current land's and row's: when
 *             the land or the row changes, every resident and handed object
 *             is forgotten (a handed object stays the game's)
 *   states    while the pool runs, a save state carries its residents,
 *             handed objects, frame count, the audit's spawner window and
 *             the edges the next step uses in
 *             a section (NW_RESIDENTS_MAGIC, a 32-bit size, the bytes) after
 *             the tile edit model's (native_wide_sections.h). Loading a state
 *             without it, or while the pool does not run, forgets them
 *
 * The handoff writes object slots: it changes the run (RAM hash) from the
 * first handoff on. Without --wide-residents (or WidescreenActors) nothing
 * here runs; the audit and the survey (--wide-residents-survey) write
 * nothing.
 */
#pragma once
#include "native/native_wide_actors.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

#define NW_RESIDENT_KINDS 0x43 /* kinds with a handler ($802C/$806F) */

typedef struct {
    bool kinds[NW_RESIDENT_KINDS]; /* object kinds ($0710) the pool takes */
    bool any_kind;
    int shadow_record; /* land record to shadow (canary); -1: none */
    const char *log_path;
    const char *survey_path;    /* --wide-residents-survey FILE: the kind survey (native_wide_survey.h) */
    bool audit;                 /* --wide-residents-audit on: the checks alone, no pool */
    long full_first, full_last; /* --wide-residents-full A:B: the slot chooser sees no free slot; -1: none */
} NwResidentsOptions;

typedef struct {
    bool wide;        /* the composed frame was wide */
    int margin_right; /* picture columns right of the guest's 256 */
    int bound_right;  /* world column the picture ends at (exclusive) */
    int margin_left;  /* picture columns left of the guest's */
    int bound_left;   /* world column the picture starts at */
} NwResidentsEdge;

/* argv[*i] is a --wide-residents* option: take it and its value. */
bool nw_residents_arg(NwResidentsOptions *o, int argc, char **argv, int *i);
bool nw_residents_open(const NwResidentsOptions *o);
bool nw_residents_on(void);
/* The window's pool: every proven kind, no log, no harness; a change forgets
 * the pool. */
void nw_residents_enable(bool on);
/* Forget every resident and handed object (power-on, a state without the
 * section, a change of the setting). */
void nw_residents_forget(void);
/* The frame number the step last ran in (-1: none). */
long nw_residents_last_frame(void);
/* The list the step made in that frame, from the pool as it is now (after a
 * state was loaded). */
int nw_residents_shown(NwActorSprite *shown, int cap, int *exits);
/* One line of the pool's counts and the audit's results. */
void nw_residents_report(FILE *f, const char *prefix);

#define NW_RESIDENTS_MAGIC "DTNWRES2"
/* The section for a save state: the size needed (0 while the pool does not
 * run); written when out holds it. */
size_t nw_residents_save_section(uint8_t *out, size_t cap);
/* Whether size bytes are one whole section. */
bool nw_residents_section_fits(const uint8_t *in, size_t size);
/* After the machine was loaded: restore the pool from the section (size 0:
 * none), or forget it. */
void nw_residents_load_section(const uint8_t *in, size_t size);
/* The edges of the picture just composed: the next step uses them (a state's
 * section carries them). */
void nw_residents_set_edge(const NwResidentsEdge *edge);
/* Before a machine frame: its number, for the step at the site in it. */
void nw_residents_before_frame(long frame);
/* After it: false when the step did not run in it (no step of play: a pause,
 * the title, a lag frame). True with the list the step made: shown (up to
 * cap, front first) gets the sprites the next picture draws for the
 * residents, *count their number, and the first *exits of them are the
 * exits. */
bool nw_residents_after_frame(NwActorSprite *shown, int cap, int *count, int *exits);
void nw_residents_close(void);

#ifdef __cplusplus
}
#endif
