/*
 * native_wide_reveal.h - when the HUD setting's Hidden mode shows a plate
 * (native/native_wide_reveal.c, docs/WIDESCREEN.md "HUD modes"). A model
 * of the game's own HUD values, stepped once after every machine frame from
 * the RAM, so what it shows depends on the run's frames and never on the
 * wall clock or on which frames the window showed. Read-only on the machine.
 * Owns no setting.
 *
 *   land start  a land ($F6 0-4) entered from anything else: both plates
 *   HP          the HP records ($0340: dots shown, dots full) changed: purse
 *   lives       $0361 changed (a death, a 1-up): clock
 *   for         NW_REVEAL_FRAMES frames of play from the change, restarted by
 *               each change. A frame of play is a frame in a land with the
 *               HUD gate open and not paused, so a change during a death or a
 *               transition shows for its whole time when play resumes
 *   low time    while TIME is under 30 (hundreds 0, tens under 3, the game's
 *               own warning threshold): clock. Not while the time is off
 *               (Infinite time: nw_reveal_plates's time_shown false)
 *
 * While paused the game shows its pause screen in the band, and the modes
 * show that band with no plate (native_wide.h "HUD modes").
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define NW_REVEAL_FRAMES 120 /* two seconds of play */

typedef struct {
    bool known; /* false: the next step takes the values and shows nothing */
    uint8_t land, hp_shown, hp_full, lives;
    int purse, clock; /* frames of play left */
} NwReveal;

/* Forget the values (a state loaded, the picture turned on). */
void nw_reveal_reset(NwReveal *m);

/* After a machine frame: ram is the CPU RAM ($0000-$07FF) at its end. */
void nw_reveal_step(NwReveal *m, const uint8_t *ram);

/* The plates shown with this RAM (NW_PLATE_BIT of native_wide_plates.h);
 * time_shown false: the low time reveals nothing. */
unsigned nw_reveal_plates(const NwReveal *m, const uint8_t *ram, bool time_shown);

#ifdef __cplusplus
}
#endif
