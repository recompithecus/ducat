/*
 * native_wide_actors.h - the game's live objects in the Hor+ margins
 * (native/native_wide_actors.c, docs/WIDESCREEN.md "Actors"). Spike, offline
 * only (ducktales_native --wide-actors on): the window does not draw them.
 * Read-only on the machine. Owns no setting.
 *
 *   list     the sprites the builder (bank 5 $8000) makes of each live
 *            object slot, from the RAM its OAM was built from (the end of
 *            the frame before the shown one), in the builder's slot order,
 *            with the slot's world X (page:low, $0730/$0720) as a signed
 *            int: no 8-bit screen X and no carry test across X. The builder
 *            draws no slot whose X is not on the camera's page; the list
 *            keeps them. Y keeps the builder's carry test and HUD band.
 *            Slots with screen coordinates (status bit 5 clear), hidden
 *            (bit 4), skipped ($0600 = $FF) or blinked out are left out
 *   draw     the list into the margin columns of the picture, front first,
 *            behind-background sprites under opaque background, with the
 *            frame's pattern tables, sprite size, palette and mask. The
 *            guest's own columns stay the guest's, except for a canvas
 *            with guest_bg: it draws into the guest's columns alone, and
 *            only on pixels that show the guest's background (the
 *            resident pool's objects, which the guest's OAM does not
 *            hold: native_wide.h)
 *   check    the list's sprites that the builder put in the guest's
 *            columns, matched against the shown frame's OAM: evidence that
 *            the list and its world X are the ones the guest drew
 *
 *   found    the list's sprites, wherever their anchor, that are an entry
 *            of the shown OAM: evidence that the guest drew none of the
 *            sprites the resident pool lists for an object off its page
 *
 * Only objects the game keeps alive are drawn. It activates nothing: an
 * object spawns at the guest's edge and most kinds remove themselves the
 * frame they leave the guest's page (docs/WIDESCREEN.md "Actors").
 */
#pragma once
#include "native/native_render.h"
#include "native/native_wide_world.h"

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define NW_ACTOR_SLOTS       16
#define NW_ACTOR_SPRITES_MAX (NW_ACTOR_SLOTS * 64)

typedef struct {
    int x;          /* world X of the sprite's left column */
    int y;          /* OAM Y: the sprite's top line is y + 1 */
    uint8_t tile;   /* OAM tile */
    uint8_t attr;   /* OAM attributes */
    uint8_t slot;   /* object slot 0-15 */
    bool anchor_on; /* the slot's X is on the camera's page: the builder drew it */
    bool x_fits;    /* the builder's carry test across X passes (it kept this sprite) */
    bool cut;       /* the builder deletes it in the HUD band (nw_actors_build_all only) */
    bool thread;    /* a dangler's thread continued past its art, also cut (band and whole lists only) */
} NwActorSprite;

/* The sprites of the live world objects in game->ram, front first. */
int nw_actors_build(const NwGame *game, NwActorSprite *out, int cap);

/* The sprites the builder deletes in the HUD band (an OAM Y under $30, for
 * every slot but Scrooge's and those whose $0600 bit 4 lets them in): of
 * the live world objects on the camera's page, those both of the builder's
 * carry tests keep, front first. The machine draws none of them. A dangler
 * (kind 6) also gets its thread continued upward to the top of the screen,
 * where it reaches at rest (marked thread): its art is a fixed column of 11
 * tiles that the HUD hides the top of, and the band shows the world. */
int nw_actors_build_band(const NwGame *game, NwActorSprite *out, int cap);

/* Every sprite of the live world objects, those the builder deletes in the
 * HUD band too (marked cut, wherever the slot's X), in the builder's order,
 * and the danglers' threads continued (marked cut and thread, as
 * nw_actors_build_band): the band's sprites while the band shows the world
 * (native_wide.h). */
int nw_actors_build_all(const NwGame *game, NwActorSprite *out, int cap);

typedef struct {
    const NvVideo *video; /* CHR and palette */
    uint8_t ctrl, mask;   /* the playfield's $2000/$2001 */
    int world_x;          /* world X of picture column 0 */
    int guest_x;          /* picture column of the guest's column 0 */
    int room_x0, room_x1; /* picture columns that show the room */
    int top;              /* first playfield line */
    int width;            /* picture columns */
    /* NULL: draw in the margins. Otherwise 256x240, per guest pixel: 0 the
     * guest shows a sprite there (not drawn over), 1 it shows transparent
     * background, 2 opaque background; the canvas then draws in the
     * guest's columns alone. */
    const uint8_t *guest_bg;
} NwActorCanvas;

/* Draw the list into index (width x 240 colour indices, color | emphasis << 6)
 * outside the guest's columns (or inside them, c->guest_bg); bg_opaque (same
 * size) marks the margins' opaque background. Returns the sprite pixels
 * drawn. */
long nw_actors_draw(const NwActorSprite *list, int n, const NwActorCanvas *c, uint16_t *index,
                    const uint8_t *bg_opaque);

/* Of the sprites the builder kept (anchor_on and x_fits, not cut) at view_x, how many
 * are an entry of oam (Y, tile, attribute and X equal); *checked counts them. */
int nw_actors_check(const NwActorSprite *list, int n, int view_x, const uint8_t oam[256], int *checked);

/* How many of the list's sprites are an entry of oam at view_x, whatever
 * their anchor. */
int nw_actors_found(const NwActorSprite *list, int n, int view_x, const uint8_t oam[256]);

#ifdef __cplusplus
}
#endif
