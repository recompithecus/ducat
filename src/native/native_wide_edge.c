/*
 * native_wide_edge.c - the edge fill of the Hor+ picture
 * (native/native_wide_edge.h). Reads the level data's collision classes
 * (nw_world_collision) and nothing of the machine. Owns no setting.
 */
#include "native/native_wide_edge.h"

#include <string.h>

#define CLASS_SOLID 1
#define BLOCK       (2 * NW_WALL_PIXELS)
#define MAP_PAGES   8

static int class_at(const uint8_t *classes, int column, int row)
{
    return classes[column * NW_EDGE_ROWS + row];
}

static bool wall_column(const uint8_t *classes, int column)
{
    for (int row = 0; row < NW_EDGE_ROWS; row++) {
        if (class_at(classes, column, row) != CLASS_SOLID) {
            return false;
        }
    }
    return true;
}

typedef struct {
    const uint8_t *classes;
    int first, last;        /* the room's whole columns, inclusive */
    int start, step, count; /* the side's half, from its edge inward */
} Scan;

/* Whether column c qualifies: a wall column (row < 0), or solid in row. */
static bool qualifies(const Scan *s, int column, int row)
{
    if (column < s->first || column > s->last) {
        return false;
    }
    return row < 0 ? wall_column(s->classes, column) : class_at(s->classes, column, row) == CLASS_SOLID;
}

/* The first qualifying column of the side's half whose whole block
 * qualifies, else the first qualifying column; -1 for none. */
static int nearest(const Scan *s, int row)
{
    int single = -1;
    for (int k = 0; k < s->count; k++) {
        int column = s->start + k * s->step;
        if (!qualifies(s, column, row)) {
            continue;
        }
        if (qualifies(s, column ^ 1, row)) {
            return column;
        }
        single = single < 0 ? column : single;
    }
    return single;
}

/* Source row `r` of side out from column c: its whole block when the
 * block's other column qualifies too. */
static void place(const Scan *s, NwEdgeSide *out, int r, int column, int row)
{
    if (qualifies(s, column ^ 1, row)) {
        out->x[r] = (column & ~1) * NW_WALL_PIXELS;
        out->period[r] = BLOCK;
    } else {
        out->x[r] = column * NW_WALL_PIXELS;
        out->period[r] = NW_WALL_PIXELS;
    }
}

static bool rows_solid(const Scan *s, NwEdgeSide *out)
{
    int found[NW_EDGE_ROWS];
    bool any = false;
    for (int r = 0; r < NW_EDGE_ROWS; r++) {
        found[r] = nearest(s, r);
        any = any || found[r] >= 0;
    }
    if (!any) {
        return false;
    }
    for (int r = 0; r < NW_EDGE_ROWS; r++) {
        int from = r;
        for (int d = 1; found[from] < 0; d++) {
            if (r - d >= 0 && found[r - d] >= 0) {
                from = r - d;
            } else if (r + d < NW_EDGE_ROWS && found[r + d] >= 0) {
                from = r + d;
            }
        }
        place(s, out, r, found[from], from);
    }
    return true;
}

static void choose_side(const Scan *s, NwEdgeSide *out)
{
    memset(out, 0, sizeof *out);
    if (s->count <= 0) {
        out->rule = NW_EDGE_NONE;
        return;
    }
    int wall = nearest(s, -1);
    if (wall >= 0) {
        out->rule = NW_EDGE_WALL;
        for (int r = 0; r < NW_EDGE_ROWS; r++) {
            place(s, out, r, wall, -1);
        }
        return;
    }
    if (rows_solid(s, out)) {
        out->rule = NW_EDGE_ROWS_SOLID;
        return;
    }
    out->rule = NW_EDGE_OUTER;
    for (int r = 0; r < NW_EDGE_ROWS; r++) {
        out->x[r] = s->start * NW_WALL_PIXELS;
        out->period[r] = NW_WALL_PIXELS;
    }
}

void nw_edge_choose(const uint8_t *classes, int left, int right, NwEdge *out)
{
    out->left = left;
    out->right = right;
    int first = (left + NW_WALL_PIXELS - 1) / NW_WALL_PIXELS, last = right / NW_WALL_PIXELS - 1;
    first = first < 0 ? 0 : first;
    last = last >= NW_EDGE_COLUMNS ? NW_EDGE_COLUMNS - 1 : last;
    int half = (last - first + 2) / 2;
    Scan l = { classes, first, last, first, 1, half };
    Scan r = { classes, first, last, last, -1, half };
    choose_side(&l, &out->side[NW_EDGE_LEFT]);
    choose_side(&r, &out->side[NW_EDGE_RIGHT]);
}

void nw_edge_plan(const NwGame *game, int row, int left, int right, NwEdge *out)
{
    static uint8_t classes[NW_EDGE_COLUMNS * NW_EDGE_ROWS];
    memset(classes, 0, sizeof classes);
    int first = left / NW_PAGE_PIXELS, last = (right - 1) / NW_PAGE_PIXELS;
    for (int page = first < 0 ? 0 : first; page <= last && page < MAP_PAGES; page++) {
        uint8_t blocks[64];
        if (!nw_world_collision(game, row, page, blocks)) {
            continue;
        }
        for (int c = 0; c < NW_WALL_COLUMNS; c++) {
            for (int r = 0; r < NW_EDGE_ROWS; r++) {
                int byte = blocks[(r / 2) * 8 + c / 2], q = (r & 1) * 2 + (c & 1);
                classes[(page * NW_WALL_COLUMNS + c) * NW_EDGE_ROWS + r] = (uint8_t)(byte >> (2 * q) & 3);
            }
        }
    }
    nw_edge_choose(classes, left, right, out);
}

int nw_edge_source(const NwEdge *e, int wx, int line)
{
    if (wx >= e->left && wx < e->right) {
        return -1;
    }
    const NwEdgeSide *s = &e->side[wx < e->left ? NW_EDGE_LEFT : NW_EDGE_RIGHT];
    if (s->rule == NW_EDGE_NONE) {
        return -1;
    }
    int r = line / NW_WALL_PIXELS;
    r = r < 0 ? 0 : r >= NW_EDGE_ROWS ? NW_EDGE_ROWS - 1 : r;
    int x = s->x[r], p = s->period[r];
    return x + ((wx - x) % p + p) % p;
}
