/*
 * native_wide_plan.h - the Hor+ window solver (native/native_wide_plan.c):
 * from the window's drawable size and the pixel aspect to a whole-number
 * scale and a canvas of game pixels, and from the guest's view and the
 * room's bounds to the world span the canvas shows. Pure functions of their
 * inputs: no game, no runtime, no setting. docs/WIDESCREEN.md describes it.
 *
 *   plan   scale k = floor(min(drawable width / (256 * aspect), drawable
 *          height / 240)), at least 1; the canvas is floor(drawable / k)
 *          game pixels on each axis, the sub-k remainder black and centred.
 *          The horizontal budget is the canvas width less the guest's 256
 *          columns, split evenly, each side capped at NW_MAX_MARGIN.
 *   art    with denser art (NwPlanInput.art, mods/app_mods.h) an art pixel
 *          is a whole number z of window pixels, never an uneven size: the
 *          largest that fits, z = floor(min(width / (256 * aspect), height
 *          / 240) * 2 / art). The picture is then drawn on the plan's grid
 *          (grid_num / grid_den grid pixels per game pixel, grid_zoom
 *          window pixels each).
 *            2x    k = 2z; the grid is the art's (2/1, zoom z)
 *            1.5x  a game pixel is 1.5 z window pixels. z even: k = 1.5 z,
 *                  whole, on a grid of thirds of a game pixel (3/1, zoom
 *                  z / 2), so game pixels and art pixels are both even.
 *                  z odd, by art_fit:
 *                    NW_ART_FILL     keeps z: the grid is the window's
 *                                    (3z/2, zoom 1) and game pixels are
 *                                    floor(1.5 z) and ceil(1.5 z) window
 *                                    pixels in turn (4 and 5 for z = 3)
 *                    NW_ART_WHOLE    z - 1 (z = 1 stays): smaller, every
 *                                    pixel even
 *                    NW_ART_NEAREST  keeps z on the art's own grid (3/2,
 *                                    zoom z): game pixels are 2z and z in
 *                                    turn. To compare; the worst of the three
 *                  Pixels that are not square use NW_ART_WHOLE.
 *          When not even z = 1 fits, the plain k.
 *   slide  the canvas follows the guest's view in open world, and slides
 *          against a bound so every column shows world; black only where the
 *          room is narrower than the canvas, with the room centred.
 */
#pragma once
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

#define NW_GUEST_WIDTH  256
#define NW_GUEST_HEIGHT 240
/* Columns of world each side may show: two screens, past the widest shape
 * of the ladder (32:9 at 5120x1440 asks for 299) and within one map row. */
#define NW_MAX_MARGIN 512

typedef struct {
    int drawable_w, drawable_h; /* window pixels */
    int aspect_num, aspect_den; /* pixel aspect: 1:1 square, 8:7 NTSC */
    int art;                    /* the art's density (mods/app_mods.h: 3 is 1.5x, 4 is 2x); 0 or 2: none */
    int art_fit;                /* NwArtFit: what 1.5x art does when its window pixels are an odd number */
} NwPlanInput;

typedef enum {
    NW_ART_FILL,
    NW_ART_WHOLE,
    NW_ART_NEAREST,
    NW_ART_FIT_COUNT
} NwArtFit;

typedef struct {
    int scale;                /* window pixels per game pixel row (scale2 odd: rounded down) */
    int scale2;               /* window pixels per two game pixel rows: 2 * scale, or odd for 1.5x art whose
                                 art pixel is an odd number of window pixels */
    int grid_num, grid_den;   /* the grid a picture with denser art is drawn on: grid pixels per game pixel */
    int grid_zoom;            /* window pixels per grid pixel (no denser art: 1/1 and scale) */
    int canvas_w, canvas_h;   /* game pixels the drawable holds */
    int picture_w, picture_h; /* game pixels drawn: the guest's 256 columns and the budgets, its 240 rows */
    int origin_x, origin_y;   /* window pixel of the picture's top left: the remainder centred (negative:
                                  a drawable smaller than the guest frame crops it) */
    int budget_left, budget_right;
    int aspect_num, aspect_den; /* as given: a game pixel is scale2 / 2 * num / den window pixels wide */
} NwPlan;

/* False for a drawable that cannot hold one game pixel (minimised): the
 * caller keeps its previous plan. */
bool nw_plan(const NwPlanInput *in, NwPlan *out);

typedef struct {
    int world_x; /* world X of the picture's column 0 (may lie outside the room when the room is narrow) */
    int guest_x; /* picture column of the guest's column 0 */
    int room_x0; /* picture columns that show the room: [room_x0, room_x1) */
    int room_x1;
} NwSpan;

/* view_x: world X of the guest's column 0. [bound_left, bound_right): the
 * room's world columns. width: the picture's columns. */
NwSpan nw_slide(int view_x, int bound_left, int bound_right, int width, int budget_left);

#ifdef __cplusplus
}
#endif
