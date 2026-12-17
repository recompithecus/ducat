/* Unit test of the edge fill's sources and repeat in
 * src/native/native_wide_edge.c (docs/WIDESCREEN.md "Edge fill"), with no
 * game and no ROM: made-up collision classes of one map row, the wall column
 * nearest each edge (a whole block or one column), the per-row rule with a
 * row that borrows its neighbour's, the outermost column when nothing is
 * solid, the side's half, bounds off the column grid, and the world column
 * each margin column repeats. */
#include "native/native_wide_edge.h"

#include <stdio.h>
#include <string.h>

static int failures;
#define CHECK(c)                                               \
    do {                                                       \
        if (!(c)) {                                            \
            printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); \
            failures++;                                        \
        }                                                      \
    } while (0)

static uint8_t s_classes[NW_EDGE_COLUMNS * NW_EDGE_ROWS];

static void solid(int column, int row0, int row1)
{
    for (int r = row0; r <= row1; r++) {
        s_classes[column * NW_EDGE_ROWS + r] = 1;
    }
}

/* A one-screen shaft at page 5 (world 1280-1535): walls at room columns 2-3
 * on the left (a whole block) and 14 on the right (one column: 15 is open,
 * and a climbable column 13 does not count). */
static void test_walls(void)
{
    memset(s_classes, 0, sizeof s_classes);
    solid(80 + 2, 0, 14);
    solid(80 + 3, 0, 14);
    solid(80 + 14, 0, 14);
    for (int r = 0; r < NW_EDGE_ROWS; r++) {
        s_classes[(80 + 13) * NW_EDGE_ROWS + r] = 2;
    }
    NwEdge e;
    nw_edge_choose(s_classes, 1280, 1536, &e);
    CHECK(e.side[NW_EDGE_LEFT].rule == NW_EDGE_WALL);
    CHECK(e.side[NW_EDGE_RIGHT].rule == NW_EDGE_WALL);
    for (int r = 0; r < NW_EDGE_ROWS; r++) {
        CHECK(e.side[NW_EDGE_LEFT].x[r] == 1312 && e.side[NW_EDGE_LEFT].period[r] == 32);
        CHECK(e.side[NW_EDGE_RIGHT].x[r] == 1504 && e.side[NW_EDGE_RIGHT].period[r] == 16);
    }
    CHECK(nw_edge_source(&e, 1279, 0) == 1343);
    CHECK(nw_edge_source(&e, 1248, 100) == 1312);
    CHECK(nw_edge_source(&e, 1140, 239) == 1312 + ((1140 - 1312) % 32 + 32) % 32);
    CHECK(nw_edge_source(&e, 1536, 50) == 1504);
    CHECK(nw_edge_source(&e, 1551, 50) == 1519);
    CHECK(nw_edge_source(&e, 1552, 50) == 1504);
    CHECK(nw_edge_source(&e, 1280, 50) == -1);
    CHECK(nw_edge_source(&e, 1535, 50) == -1);
    for (int wx = 1000; wx < 1280; wx++) {
        int s = nw_edge_source(&e, wx, wx % 240);
        CHECK(s >= 1312 && s < 1344 && (s - wx) % 32 == 0);
    }
}

/* No wall column: per row, the solid metatile nearest the edge; row 7 has
 * none in the left half and borrows row 6's. */
static void test_rows(void)
{
    memset(s_classes, 0, sizeof s_classes);
    for (int r = 0; r < NW_EDGE_ROWS; r++) {
        if (r == 7) {
            continue;
        }
        solid(r < 5 ? 1 : 4, r, r);
        solid(r < 5 ? 0 : 5, r, r);
    }
    solid(15, 3, 3);
    NwEdge e;
    nw_edge_choose(s_classes, 0, 256, &e);
    const NwEdgeSide *l = &e.side[NW_EDGE_LEFT], *rt = &e.side[NW_EDGE_RIGHT];
    CHECK(l->rule == NW_EDGE_ROWS_SOLID);
    CHECK(l->x[0] == 0 && l->period[0] == 32);
    CHECK(l->x[6] == 64 && l->period[6] == 32);
    CHECK(l->x[7] == 64 && l->period[7] == 32);
    CHECK(l->x[8] == 64);
    CHECK(rt->rule == NW_EDGE_ROWS_SOLID);
    for (int r = 0; r < NW_EDGE_ROWS; r++) {
        CHECK(rt->x[r] == 240 && rt->period[r] == 16);
    }
    CHECK(nw_edge_source(&e, -1, 0) == 31);
    CHECK(nw_edge_source(&e, -1, 7 * 16 + 3) == 95);
    CHECK(nw_edge_source(&e, 300, 0) == 252);
}

/* Nothing solid: the room's outermost column on each side. */
static void test_outer(void)
{
    memset(s_classes, 0, sizeof s_classes);
    NwEdge e;
    nw_edge_choose(s_classes, 256, 512, &e);
    CHECK(e.side[NW_EDGE_LEFT].rule == NW_EDGE_OUTER && e.side[NW_EDGE_LEFT].x[3] == 256);
    CHECK(e.side[NW_EDGE_RIGHT].rule == NW_EDGE_OUTER && e.side[NW_EDGE_RIGHT].x[3] == 496);
    CHECK(nw_edge_source(&e, 200, 10) == 256 + 8);
    CHECK(nw_edge_source(&e, 520, 10) == 496 + 8);
}

/* A wall only in the right half is not the left side's source; bounds off
 * the 16-pixel grid use the whole columns inside them. */
static void test_half_and_grid(void)
{
    memset(s_classes, 0, sizeof s_classes);
    solid(20, 0, 14);
    solid(16, 2, 2);
    NwEdge e;
    nw_edge_choose(s_classes, 256, 352, &e);
    CHECK(e.side[NW_EDGE_RIGHT].rule == NW_EDGE_WALL && e.side[NW_EDGE_RIGHT].x[0] == 320);
    CHECK(e.side[NW_EDGE_RIGHT].period[0] == 16);
    CHECK(e.side[NW_EDGE_LEFT].rule == NW_EDGE_ROWS_SOLID && e.side[NW_EDGE_LEFT].x[0] == 256);
    memset(s_classes, 0, sizeof s_classes);
    solid(16, 0, 14);
    solid(17, 0, 14);
    nw_edge_choose(s_classes, 258, 600, &e);
    CHECK(e.side[NW_EDGE_LEFT].rule == NW_EDGE_WALL);
    CHECK(e.side[NW_EDGE_LEFT].x[0] == 272 && e.side[NW_EDGE_LEFT].period[0] == 16);
    CHECK(nw_edge_source(&e, 257, 0) == 272 + ((257 - 272) % 16 + 16) % 16);
    memset(s_classes, 0, sizeof s_classes);
    for (int c = 16; c <= 32; c++) {
        if (c < 23 || c > 24) {
            solid(c, 0, 14);
        }
    }
    nw_edge_choose(s_classes, 256, 528, &e);
    CHECK(e.side[NW_EDGE_RIGHT].rule == NW_EDGE_WALL);
    CHECK(e.side[NW_EDGE_RIGHT].x[0] == 480 && e.side[NW_EDGE_RIGHT].period[0] == 32);
    CHECK(e.side[NW_EDGE_LEFT].x[0] == 256 && e.side[NW_EDGE_LEFT].period[0] == 32);
    nw_edge_choose(s_classes, 260, 270, &e);
    CHECK(e.side[NW_EDGE_LEFT].rule == NW_EDGE_NONE && e.side[NW_EDGE_RIGHT].rule == NW_EDGE_NONE);
    CHECK(nw_edge_source(&e, 250, 0) == -1);
}

int main(void)
{
    test_walls();
    test_rows();
    test_outer();
    test_half_and_grid();
    if (failures) {
        printf("wide_edge_test: %d failures\n", failures);
        return 1;
    }
    printf("wide_edge_test: ok\n");
    return 0;
}
