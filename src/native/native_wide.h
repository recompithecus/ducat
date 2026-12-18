/*
 * native_wide.h - the Hor+ picture (native/native_wide.c): the guest's
 * 256x240 frame, unchanged, placed in a wider picture whose other columns
 * show the room from its level data (native_wide_world.h), drawn by the
 * native renderer (native_render.h) with the frame's own pattern tables,
 * palette, control and mask, at the frame's own playfield scroll. Outside
 * gameplay, or when the level data does not reproduce the guest's own
 * background, the picture is the guest frame centred on black.
 * docs/WIDESCREEN.md.
 *
 *   HUD band   the lines above the playfield: the HUD placed by the
 *              picture's width, its groups docked to the edges, and the
 *              gameplay drawn over it kept with the guest frame
 *              (native_wide_hud.h). With NwFrame.hud_guest the HUD stays in
 *              the guest's columns and the margins repeat its edge column
 *   seam       inside the guest's columns the decoded background is drawn
 *              too and compared with the guest's own background, pixel by
 *              pixel, on every playfield line below the split line: the
 *              count is the frame's evidence that the margins continue the
 *              guest's world
 *   tile edits the decoded pages carry the background the game changed
 *              over the level data and the nametables still hold (a broken
 *              block, an opened passage of the tile edit), from the run's
 *              model (native_wide_edits.h), by world block
 *   actors     by default none: sprites stay the guest's, clipped to its 256
 *              columns. With NwFrame.actors (the offline render's
 *              --wide-actors on, and the window's Widescreen actors) the
 *              live objects the game keeps are drawn in the margins at their
 *              world X (native_wide_actors.h)
 *   residents  with NwFrame.residents (the resident pool,
 *              native_wide_residents.h) the sprites of objects the machine's
 *              OAM does not show are drawn too: behind the live objects in
 *              the margins, and in the guest's columns on the pixels where
 *              the guest shows its background (behind-background sprites:
 *              where that background is transparent). The guest's own
 *              sprites and the machine frame are never changed
 *   exits      the first NwFrame.exit_count of the residents are a live
 *              slot the pool handed to the game, off the camera's page:
 *              the builder drew none of it, and the margins already draw
 *              it as a live object. They are drawn in the guest's columns
 *              alone, by the same background rule, in front of the
 *              residents
 *   band fill  with NwFrame.band_fill (the offline render's --wide-band-fill
 *              on) the HUD band shows the world instead of the HUD
 *              (native_wide_fill.h): in a wide frame from the room's strip,
 *              in a row-scroll frame from the verified world Y, in the
 *              guest's columns. With NwFrame.band_ram the object sprites the
 *              builder deletes in the band are drawn from those slots, by
 *              the residents' background rule
 */
#pragma once
#include "native/native_render.h"
#include "native/native_wide_actors.h"
#include "native/native_wide_edits.h"
#include "native/native_wide_fill.h"
#include "native/native_wide_hud.h"
#include "native/native_wide_plan.h"
#include "native/native_wide_world.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Above this share of differing pixels the picture falls back to the guest
 * frame: one 16x16 tile edit is 0.5 % of the compared area. */
#define NW_SEAM_LIMIT_PERMILLE 20

typedef struct {
    const NvVideo *video; /* the guest frame's video state */
    const uint32_t *argb; /* the guest's picture, 256x240 */
    NwGame game;
    const NwEdits *edits; /* the run's tile edits; NULL: the level data alone */
    const NwGame *actors; /* the RAM the shown OAM was built from (the frame before); NULL: no actors */
    bool hud_records;     /* argb draws the HUD's sprite records whatever Scrooge's Y (the sprite compositor) */
    bool hud_guest;       /* the HUD stays with the guest frame (--wide-hud off) */
    const NwActorSprite *residents; /* sprites the shown OAM does not hold, front first; NULL: none */
    int resident_count;             /* including the exits */
    int exit_count;                 /* the first residents: live slots off the page, guest's columns only */
    bool band_fill;                 /* the band shows the world, not the HUD (native_wide_fill.h) */
    const NwGame *band_ram;         /* the RAM the shown OAM was built from: the band's object sprites; NULL: none */
    bool band_sprites_hidden;       /* list the band's object sprites but draw none (a comparison) */
} NwFrame;

typedef struct {
    bool wide;       /* false: the guest frame centred on black */
    const char *why; /* why not wide */
    NwRoom room;
    int bound_left, bound_right; /* the picture's world columns: the room's, narrowed by its walls (nw_world_reach)
                                    but never inside the guest's view */
    NwSpan span;
    int view_x;        /* world X of the guest's column 0 */
    int playfield_top; /* first line drawn from the level data */
    long seam_checked; /* guest pixels compared with the decode */
    long seam_differ;
    int edits_drawn;                  /* edited 16x16 quadrants drawn from the model */
    long actor_pixels;                /* sprite pixels drawn in the margins */
    int actor_checked, actor_matched; /* the guest's sprites in the list, and those its OAM holds */
    long resident_pixels;             /* residents' pixels drawn in the guest's columns */
    int exit_found;                   /* exit sprites that the shown OAM holds (0: no second drawing) */
    NwHudResult hud;                  /* where the HUD went */
    NwFillResult fill;                /* the band's world (NwFrame.band_fill) */
} NwResult;

/* Compose the picture (plan->picture_w x plan->picture_h ARGB). */
void nw_compose(const NwFrame *frame, const NwPlan *plan, uint32_t *picture, NwResult *result);

/* The window's pixels (drawable_w x drawable_h): the picture scaled by
 * plan->scale with nearest neighbour at plan->origin, black around it. */
void nw_window(const NwPlan *plan, int drawable_w, int drawable_h, const uint32_t *picture, uint32_t *window);

/* The guest frame alone at the same scale, centred: the normal picture to
 * compare with (a picture with no margin). */
void nw_window_native(const NwPlan *plan, int drawable_w, int drawable_h, const uint32_t *guest, uint32_t *window);

#ifdef __cplusplus
}
#endif
