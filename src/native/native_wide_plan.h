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
 *   art    with art at a pixels per game pixel (2x art: a = 2) k is a times
 *          the largest whole number of window pixels per art pixel that
 *          fits, floor(min(width / (256 * a * aspect), height / (240 * a))),
 *          so an art pixel is never an uneven size; when not even one fits,
 *          the plain k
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
    int art_scale;              /* art pixels per game pixel (2x art, mods/app_mods.h); 0 or 1: none */
} NwPlanInput;

typedef struct {
    int scale;                /* window pixels per game pixel row */
    int canvas_w, canvas_h;   /* game pixels the drawable holds */
    int picture_w, picture_h; /* game pixels drawn: the guest's 256 columns and the budgets, its 240 rows */
    int origin_x, origin_y;   /* window pixel of the picture's top left: the remainder centred (negative:
                                  a drawable smaller than the guest frame crops it) */
    int budget_left, budget_right;
    int aspect_num, aspect_den; /* as given: a game pixel is scale * num / den window pixels wide */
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
