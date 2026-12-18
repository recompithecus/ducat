/* Unit test of the walls and the camera's reach in
 * src/native/native_wide_world.c, on a made-up map, no game and no ROM:
 * full-height solid columns, the half block row, a walk-through (class 3)
 * metatile, the Himalayas passage, the reach from Scrooge's X, the
 * collision bytes of a page ($0580's layout), and the rooms a boss fight and
 * its pan count as with NW_ROOM_BOSS. */
#include "native/native_wide_world.h"

#include "game/ducktales_symbols.h"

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

#define BANKS    8
#define TILESET  2
#define GRID     0xE000 /* in the fixed bank */
#define ROW      5      /* screen index 5 * 8 + 0 = $28, the Himalayas passage's */
#define ID_WALLS 3
#define ID_OPEN  4
#define LAND     1

#define MT_EMPTY 0 /* metatiles of class 0, 1 and 3 */
#define MT_SOLID 1
#define MT_WALK  2
#define B_SOLID  1 /* blocks; block 0 is all MT_EMPTY */
#define B_LEFT   2
#define B_TOP    3
#define B_WALK   4

static uint8_t s_prg[BANKS * 0x4000];
static uint8_t s_ram[0x800];
static const NwGame G = { s_ram, s_prg, sizeof s_prg };

static uint8_t *at(unsigned bank, uint16_t addr)
{
    if (addr >= 0xC000) {
        return s_prg + (BANKS - 1) * 0x4000 + (addr - 0xC000);
    }
    return s_prg + bank * 0x4000 + (addr - 0x8000);
}

static void block(int b, int q0, int q1, int q2, int q3)
{
    uint8_t *e = at(TILESET, (uint16_t)(DT_BLOCK_BASE + b * 4));
    e[0] = (uint8_t)q0;
    e[1] = (uint8_t)q1;
    e[2] = (uint8_t)q2;
    e[3] = (uint8_t)q3;
}

static void put(int id, int r, int c, int b)
{
    *at(DT_SCREEN_BANK, (uint16_t)(DT_SCREEN_BASE + id * 72 + r * 8 + c)) = (uint8_t)b;
}

/* Screen ID_WALLS: block column 2 solid (wall columns 4, 5); column 1 solid
 * (2, 3: the Himalayas passage's cell $21 is block row 4 there); column 5
 * solid but the half block row 7 solid on the left only (10 a wall, 11
 * not); column 6 solid over a half row whose lower quadrants, never drawn,
 * are empty (12, 13); column 7 solid but for a walk-through metatile. */
static void setup(void)
{
    memset(s_prg, 0, sizeof s_prg);
    memset(s_ram, 0, sizeof s_ram);
    *at(TILESET, (uint16_t)(DT_METATILE_ATTR + MT_SOLID)) = 0x10;
    *at(TILESET, (uint16_t)(DT_METATILE_ATTR + MT_WALK)) = 0x30;
    block(B_SOLID, MT_SOLID, MT_SOLID, MT_SOLID, MT_SOLID);
    block(B_LEFT, MT_SOLID, MT_EMPTY, MT_SOLID, MT_EMPTY);
    block(B_TOP, MT_SOLID, MT_SOLID, MT_EMPTY, MT_EMPTY);
    block(B_WALK, MT_SOLID, MT_SOLID, MT_WALK, MT_WALK);
    for (int r = 0; r < 8; r++) {
        put(ID_WALLS, r, 1, B_SOLID);
        put(ID_WALLS, r, 2, B_SOLID);
        put(ID_WALLS, r, 5, r == 7 ? B_LEFT : B_SOLID);
        put(ID_WALLS, r, 6, r == 7 ? B_TOP : B_SOLID);
        put(ID_WALLS, r, 7, r == 3 ? B_WALK : B_SOLID);
    }
    memset(at(0, GRID), 0xFF, 64);
    *at(0, (uint16_t)(GRID + ROW * 8 + 0)) = ID_WALLS;
    *at(0, (uint16_t)(GRID + ROW * 8 + 1)) = ID_OPEN;
    s_ram[DT_ADDR_MAP_GRID] = GRID & 0xFF;
    s_ram[DT_ADDR_MAP_GRID + 1] = GRID >> 8;
    s_ram[DT_ADDR_MAP_STRIDE] = 8;
    s_ram[DT_ADDR_MAP_ROWS] = 6;
    s_ram[DT_ADDR_MAP_ROW] = ROW;
    s_ram[DT_ADDR_LAND] = LAND;
    s_ram[DT_ADDR_TILESET_BANK] = TILESET;
}

static void check_walls(void)
{
    setup();
    const uint16_t want = 1u << 2 | 1u << 3 | 1u << 4 | 1u << 5 | 1u << 10 | 1u << 12 | 1u << 13;
    CHECK(nw_world_walls(&G, ROW, 0) == want);
    CHECK(nw_world_walls(&G, ROW, 1) == 0);
    CHECK(nw_world_walls(&G, ROW, 2) == 0);
    CHECK(nw_world_walls(&G, ROW - 1, 0) == 0);

    *at(0, DT_CODE_NINTH_BIT_MASK + 1) = 1u << 1;
    *at(DT_SCREEN_BANK, (uint16_t)(DT_SCREEN_BASE + ID_WALLS * 72 + DT_SCREEN_NINTH_BITS + 0)) = 0xFF;
    CHECK(nw_world_walls(&G, ROW, 0) == (uint16_t)(want & ~(1u << 2 | 1u << 3)));

    setup();
    s_ram[DT_ADDR_LAND] = 3;
    CHECK(nw_world_walls(&G, ROW, 0) == want);
    s_ram[DT_ADDR_HIMALAYAS_OPEN] = 1;
    CHECK(nw_world_walls(&G, ROW, 0) == (uint16_t)(want & ~(1u << 2 | 1u << 3)));
}

/* Quadrant q's class in bits 2q-2q+1 of the block's byte; the half block
 * row 7 has no lower quadrants; the Himalayas passage is class 0. */
static void check_collision(void)
{
    setup();
    uint8_t c[64];
    CHECK(nw_world_collision(&G, ROW, 0, c));
    CHECK(c[0 * 8 + 0] == 0);
    CHECK(c[0 * 8 + 1] == 0x55);
    CHECK(c[3 * 8 + 7] == (1 | 1 << 2 | 3 << 4 | 3 << 6));
    CHECK(c[7 * 8 + 5] == 1);
    CHECK(c[7 * 8 + 6] == (1 | 1 << 2));
    CHECK(c[4 * 8 + 1] == 0x55);
    CHECK(!nw_world_collision(&G, ROW, 2, c) && c[0] == 0);
    s_ram[DT_ADDR_LAND] = 3;
    s_ram[DT_ADDR_HIMALAYAS_OPEN] = 1;
    CHECK(nw_world_collision(&G, ROW, 0, c));
    CHECK(c[4 * 8 + 1] == 0);
    CHECK(c[5 * 8 + 1] == 0);
    CHECK(c[6 * 8 + 1] == 0x55);
}

static void check_reach(void)
{
    uint16_t walls[8] = { 0 };
    NwReach r = nw_world_reach(walls, 0, 4, 500);
    CHECK(r.left == 0 && r.right == 5 * 256);

    walls[1] = 1u << 4;
    walls[3] = 1u << 0;
    r = nw_world_reach(walls, 0, 4, 500);
    CHECK(r.left == 256 + 5 * 16 - 128 && r.right == 3 * 256 + 128);
    r = nw_world_reach(walls, 0, 4, 256 + 4 * 16 + 8);
    CHECK(r.left == 0 && r.right == 5 * 256);
    r = nw_world_reach(walls, 0, 4, 5 * 256);
    CHECK(r.left == 0 && r.right == 5 * 256);
    r = nw_world_reach(walls, 0, 4, 256 + 4 * 16 - 1);
    CHECK(r.left == 0 && r.right == 256 + 4 * 16 + 128);

    r = nw_world_reach(walls, 2, 4, 2 * 256 + 10);
    CHECK(r.left == 2 * 256 && r.right == 3 * 256 + 128);
    r = nw_world_reach(walls, 0, 2, 500);
    CHECK(r.left == 256 + 5 * 16 - 128 && r.right == 3 * 256);

    memset(walls, 0, sizeof walls);
    walls[0] = 1u << 1;
    walls[4] = 1u << 15;
    r = nw_world_reach(walls, 0, 4, 100);
    CHECK(r.left == 0 && r.right == 5 * 256);
    walls[4] = 1u << 14;
    r = nw_world_reach(walls, 0, 4, 1000);
    CHECK(r.left == 0 && r.right == 5 * 256);
    walls[4] = 1u << 2;
    r = nw_world_reach(walls, 0, 4, 1000);
    CHECK(r.left == 0 && r.right == 4 * 256 + 2 * 16 + 128);
}

/* The room in play, in a boss fight and in the boss pan ($F6 = 5, $F1
 * reused, the row from the camera's screen $2D). */
static void check_rooms(void)
{
    setup();
    NwRoom room;
    const char *why = NULL;
    s_ram[DT_ADDR_HUD_SPLIT] = 0x40;
    s_ram[DT_ADDR_CAMERA_PAGE] = 1;
    s_ram[DT_ADDR_CAMERA_X] = 0x20;
    s_ram[DT_ADDR_CAMERA_SCREEN] = ROW * 8 + 1;
    CHECK(nw_world_room(&G, &room, &why) && room.row == ROW && room.page_first == 0 && room.page_last == 1);
    CHECK(room.bound_left == 0 && room.bound_right == 512 && room.camera_x == 256 + 0x20);
    s_ram[DT_ADDR_BOSS_FIGHT] = 0xFF;
    CHECK(!nw_world_room(&G, &room, &why) && !strcmp(why, "boss fight"));
    CHECK(nw_world_room_wide(&G, NW_ROOM_BOSS, &room, &why) && room.row == ROW && room.page_last == 1);
    s_ram[DT_ADDR_BOSS_FIGHT] = 0;
    s_ram[DT_ADDR_LAND] = 5;
    s_ram[DT_ADDR_MAP_ROW] = 1;
    CHECK(!nw_world_room(&G, &room, &why) && !strcmp(why, "not a land"));
    CHECK(nw_world_room_wide(&G, NW_ROOM_BOSS, &room, &why) && room.row == ROW && room.page_first == 0);
    s_ram[DT_ADDR_HUD_SPLIT] = 0;
    CHECK(!nw_world_room_wide(&G, NW_ROOM_BOSS, &room, &why) && !strcmp(why, "not a land"));
    s_ram[DT_ADDR_HUD_SPLIT] = 0x40;
    s_ram[DT_ADDR_CAMERA_SCREEN] = 6 * 8 + 1;
    CHECK(!nw_world_room_wide(&G, NW_ROOM_BOSS, &room, &why));
}

int main(void)
{
    check_walls();
    check_rooms();
    check_collision();
    check_reach();
    if (failures) {
        printf("wide_world_test: %d failures\n", failures);
        return 1;
    }
    printf("wide_world_test: ok\n");
    return 0;
}
