/*
 * native_wide_edge.h - the edge fill of the Hor+ picture
 * (native/native_wide_edge.c, docs/WIDESCREEN.md "Edge fill"): where a room
 * is narrower than the picture (a one-screen shaft, or a room whose walls
 * narrow the picture's bounds), the columns beside it show the room's own
 * wall material repeated outward, instead of black. Nothing is stretched
 * or scaled: every pixel is a pixel of the room's level data at its own
 * world Y, so the fill scrolls with the room. The room's own columns are
 * never drawn over. Pure functions of the level data. Owns no setting.
 *
 *   source  per side, the wall column nearest the room's edge in that
 *           side's half of the room: a 16-pixel column whose 15 metatiles
 *           are all solid (collision class 1). Failing one, per 16-pixel
 *           metatile row, the solid metatile nearest the edge in that half;
 *           a row with none takes the nearest row's. Failing every row, the
 *           room's outermost column. A source is a whole 32x32 block (two
 *           columns) when both of its columns qualify, else one column; the
 *           nearest whole block is taken before a nearer lone column (half
 *           a pillar at a bound would repeat as stripes)
 *   repeat  margin world column x shows the source's column at x modulo
 *           the source's width (the source starts on a multiple of it), so
 *           the margin continues the block grid of the room: tiled, never
 *           mirrored (the NES background cannot flip a tile)
 */
#pragma once
#include "native/native_wide_world.h"

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define NW_EDGE_ROWS    15 /* 16-pixel metatile rows of a 240-line screen */
#define NW_EDGE_COLUMNS (8 * NW_WALL_COLUMNS)

typedef enum {
    NW_EDGE_LEFT,
    NW_EDGE_RIGHT,
    NW_EDGE_SIDES
} NwEdgeSideId;

typedef enum {
    NW_EDGE_NONE,       /* no column of the room to repeat */
    NW_EDGE_WALL,       /* a wall column, every row */
    NW_EDGE_ROWS_SOLID, /* per row, the nearest solid metatile */
    NW_EDGE_OUTER,      /* the room's outermost column */
} NwEdgeRule;

typedef struct {
    int rule;                 /* NwEdgeRule */
    int x[NW_EDGE_ROWS];      /* world X of the source's first column per metatile row */
    int period[NW_EDGE_ROWS]; /* its width: 32 (a block) or 16 (a column) */
} NwEdgeSide;

typedef struct {
    int left, right; /* the room's world columns [left, right) */
    NwEdgeSide side[NW_EDGE_SIDES];
} NwEdge;

/* The sources for a room of world columns [left, right). classes holds the
 * collision class of every metatile of the map row, column c (world X / 16,
 * 0 to NW_EDGE_COLUMNS - 1) and row r at classes[c * NW_EDGE_ROWS + r]. */
void nw_edge_choose(const uint8_t *classes, int left, int right, NwEdge *out);

/* The same from the level data of map row `row` (nw_world_collision). */
void nw_edge_plan(const NwGame *game, int row, int left, int right, NwEdge *out);

/* World X of the room pixel that world column wx (outside [left, right)) of
 * screen line `line` (0-239) shows; -1 for none. */
int nw_edge_source(const NwEdge *edge, int wx, int line);

#ifdef __cplusplus
}
#endif
