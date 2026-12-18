/*
 * native_wide_window.h - the Hor+ picture in the player's window
 * (native/native_wide_window.c, docs/WIDESCREEN.md "Window"): for the
 * window's drawable size and pixel aspect, the solver's plan
 * (native_wide_plan.h) and the composed picture (native_wide.h) of the last
 * machine frame, with the rectangle it is drawn to. The window
 * (native_window.c) calls it each shown frame while [Game] Widescreen is in
 * force (ui/app_present.h), so a change of the drawable's width applies on
 * the next frame. Owns no setting.
 *
 *   scale      whole game pixels: the plan's scale k on both axes (times the
 *              pixel aspect across), the remainder black and centred; no
 *              crop and no stretch of the guest frame
 *   frames     every frame has the picture's width: a gameplay frame with
 *              the room's level data in the margins, a menu (title, Land
 *              Select, the ending's screens) with its own border repeated in
 *              them (native_wide_menu.h), any other frame (a blanked frame,
 *              a transition, a refused seam) the guest frame unchanged in the
 *              middle on black, at the same scale, so the guest frame never
 *              changes size
 *   actors     by default none outside the guest's 256 columns. With
 *              nw_window_set_actors (WidescreenActors,
 *              native_wide_window_actors.h) the live objects in the margins
 *              from the RAM the shown OAM was built from, and the resident
 *              pool's sprites (native_wide.h "actors", "residents", "exits")
 *   HUD        placed by the picture's width, its groups docked to the
 *              edges (native_wide_hud.h); hud_records says the guest draws
 *              the HUD's sprite records over Scrooge (the sprite compositor).
 *              With nw_window_set_hud Compact or Hidden, the band shows the
 *              world and the HUD's plates are drawn over it
 *              (native_wide_plates.h), from the RAM after the frame before
 *              (nw_window_before_frame) and, for Hidden, the reveal model
 *              stepped after every machine frame (nw_window_after_frame,
 *              native_wide_reveal.h). The picture then holds the layout's
 *              rows above its 240 lines, and the rectangle covers them
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "native/native_wide.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    const uint32_t *pixels; /* w x h ARGB game pixels (with denser art loaded: the pixels of the plan's grid) */
    int w, h;
    int columns;                    /* the picture's width in game pixels */
    int dst_x, dst_y, dst_w, dst_h; /* drawable pixels it is drawn to */
    NwResult result;                /* the composition's result (wide or why not) */
} NwShown;

typedef struct {
    const uint8_t *before;          /* the RAM after the frame before ($0000-$07FF); NULL: no actors */
    const NwActorSprite *residents; /* the pool's list for this picture (nw_residents_after_frame) */
    int resident_count, exit_count;
    int band_count; /* after the residents: their sprites deleted in the HUD band (NwFrame.band_count) */
} NwWindowActors;

/* What the next composition draws besides the guest and the level data
 * (NULL: nothing). The pointers must stay valid until the next call. */
void nw_window_set_actors(const NwWindowActors *actors);

/* The HUD setting in force (NwHudMode), and whether the time is off
 * (Infinite time: NwFrame.hud_time_off); a change composes the picture
 * again. */
void nw_window_set_hud(int hud_mode, bool time_off);

/* What 1.5x art does in a window where its pixels are an odd number of
 * window pixels (NwArtFit, native_wide_plan.h; NW_ART_FILL until set). */
void nw_window_set_art_fit(int fit);

/* Around each machine frame while the picture is in force: the RAM before it
 * (the frame before's, which the shown OAM was built from) and the reveal
 * model's step after it. */
void nw_window_before_frame(void);
void nw_window_after_frame(void);

/* Forget the RAM before and the reveal model (a state loaded, the picture
 * turned on). */
void nw_window_hud_reset(void);

/* False for a drawable that holds no game pixel (minimised): the window shows
 * its normal picture. guest: the 256x240 frame to place (app_present_guest). */
bool nw_window_frame(int drawable_w, int drawable_h, int aspect_num, int aspect_den, const uint32_t *guest,
                     bool hud_records, NwShown *out);

#ifdef __cplusplus
}
#endif
