/*
 * native_wide_fill.h - the HUD band filled with the world (native/native_wide_fill.c,
 * docs/WIDESCREEN.md "Band fill"): the shared base of a picture without the
 * game's HUD or with a redesigned one. Spike, offline only (ducktales_native
 * --wide-band-fill on); off by default. Read-only on the machine. Owns no
 * setting.
 *
 *   band     lines 0 to the playfield's first line (top) - 1, and on the
 *            lines from top to 47 the playfield's pixels that show the
 *            HUD's own tiles: the game keeps tile rows 0-5 of nametable 0
 *            for the HUD (the HUD guard, RENDERING.md), so where the split
 *            falls above line 48 the playfield shows the HUD's last tile row
 *            over even pages, and sprite 0 (the split sprite) may reach
 *            under the split. Every pixel the HUD shows becomes the world's
 *   world    the level data's picture at the band's own world Y: a map row
 *            is one 240-line screen, so in a wide frame the band is the top
 *            of the same screen the playfield shows (the room's strip the
 *            picture already drew, tile edits included). During a row
 *            scroll (a frame that is not wide) the band's world Y is the
 *            candidate whose decode reproduces the guest's own playfield
 *            background, as the coverage measure checks it, and may lie in
 *            the adjacent row. Black only where no screen holds data
 *   kept     the guest's gameplay pixels in the band stay as the game drew
 *            them: Scrooge and objects whose $0600 bit 4 lets them into the
 *            band (nw_hud_layers: in front; behind the background only where
 *            the world there is transparent), and the split line's
 *            playfield. Nothing of the guest's playfield is painted over
 *   under    per guest pixel, what a sprite drawn there would lie on
 *            (NwActorCanvas.guest_bg): in: the guest's (0 the guest shows a
 *            sprite); out: in the band 0 a kept guest pixel, 1 the world's
 *            transparent background, 2 its opaque background, and the
 *            guest's elsewhere
 */
#pragma once
#include "native/native_render.h"
#include "native/native_wide_edits.h"
#include "native/native_wide_world.h"

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Lines of nametable 0 the HUD keeps (tile rows 0-5, the HUD guard $C855). */
#define NW_FILL_GUARD_LINES 48

typedef enum {
    NW_FILL_NONE,   /* not filled */
    NW_FILL_ROW,    /* a wide frame: the band is the top of the playfield's screen */
    NW_FILL_SCROLL, /* a row scroll: the candidate world Y the playfield verified */
} NwFillMap;

typedef struct {
    NwFillMap map;
    int w0;              /* world Y of the guest's line 0 */
    long data, black;    /* band pixels from the level data, and black (no data) */
    long kept;           /* guest band pixels kept: gameplay */
    int split_hud;       /* playfield pixels (lines top to 47) that showed the HUD's tiles */
    long scroll_checked; /* row scroll: playfield pixels compared with the decode */
    long scroll_differ, scroll_none;
    int band_objects;    /* objects whose band sprites the picture redraws */
    int band_sprites;    /* their sprites (nw_actors_build_band) */
    long band_pixels;    /* pixels drawn of them */
    int band_found;      /* of them, in the shown OAM: 0, the game drew none */
    uint16_t band_slots; /* bit n: slot n */
    int peers_checked;   /* the band objects' other sprites the builder kept */
    int peers_matched;   /* of them, in the shown OAM: the list draws where the game does */
} NwFillResult;

typedef struct {
    const NvVideo *video;
    const uint32_t *guest;       /* the guest's picture, 256x240 */
    const uint8_t *ram;          /* 2 KiB after the frame: the HUD's sprite records */
    bool hud_records;            /* as NwHudBand.hud_records */
    int top;                     /* the playfield's first line */
    int guest_x;                 /* picture column of the guest's column 0 */
    int width;                   /* picture columns */
    int x0, x1;                  /* the picture columns filled: [x0, x1) */
    int view_x;                  /* world X of the guest's column 0 */
    bool guard;                  /* the playfield is not scrolled vertically: line L is nametable line L */
    const uint32_t *world;       /* width x 240 ARGB: the level data's picture */
    const uint8_t *world_opaque; /* width x 240: 1 where its background is opaque */
    const uint8_t *world_data;   /* width x 240: 1 where it holds level data */
    uint8_t *front;              /* width x 240 or NULL: set to 1 where a guest gameplay pixel is kept */
    bool pause_screen;           /* while paused every band sprite is the pause screen's (NwHudBand.pause_groups):
                                    none is kept */
} NwFillBand;

/* Fill the band of picture (width x 240 ARGB) and under (256 x 240). */
void nw_fill_band(const NwFillBand *b, uint32_t *picture, uint8_t *under, NwFillResult *r);

typedef struct {
    const NvVideo *video;
    const NwGame *game;
    const NwEdits *edits;     /* NULL: the level data alone */
    const uint16_t *guest_bg; /* the guest's background alone, 256x240 colour indices */
    int top;
} NwFillScroll;

/* A row-scroll frame (a land, the playfield scrolled vertically): the
 * world of the guest's columns, lines 0 to top, into world, world_opaque and
 * world_data (width x 240, from picture column guest_x). False when no
 * candidate world Y verifies (r keeps the best candidate's counts). */
bool nw_fill_scroll(const NwFillScroll *s, int guest_x, int width, uint32_t *world, uint8_t *world_opaque,
                    uint8_t *world_data, NwFillResult *r);

#ifdef __cplusplus
}
#endif
