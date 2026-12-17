/* Unit test of src/decomp/wide.c: the Widescreen actors window on made-up
 * RAM (no game, no ROM): when it is active, its ends at the camera and the
 * room bounds, the builder's keep and cull rule, the saturated distance, the
 * collision in and out of the camera's columns, the kinds that wait for the
 * guest's columns and the save-state bytes. */
#include "decomp/wide.h"

#include "ducktales/game.h"

#include <stdio.h>
#include <string.h>

uint8_t *gRam;

static uint8_t s_ram[GAME_RAM_SIZE];
static int failures;
#define CHECK(c)                                               \
    do {                                                       \
        if (!(c)) {                                            \
            printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); \
            failures++;                                        \
        }                                                      \
    } while (0)

static void camera(int x)
{
    gRam[DT_ADDR_CAMERA_PAGE] = (uint8_t)(x >> 8);
    gRam[DT_ADDR_CAMERA_X] = (uint8_t)x;
}

static WideEdges edges(int left, int right, int bound_left, int bound_right)
{
    return (WideEdges){ true, left, right, bound_left, bound_right, 0, 3 };
}

static void check_active(void)
{
    WideEdges e = edges(140, 141, 0, 0x800);
    Wide_Enable(false);
    Wide_SetEdges(&e);
    CHECK(!Wide_Active());
    CHECK(Wide_DistanceX(0x300, 0x100) == 0x00);
    Wide_Enable(true);
    Wide_SetEdges(&e);
    CHECK(Wide_Active());
    gRam[DT_ADDR_BOSS_FIGHT] = 0x80;
    CHECK(!Wide_Active());
    gRam[DT_ADDR_BOSS_FIGHT] = 0;
    gRam[DT_ADDR_SCENE] = 0x02;
    CHECK(!Wide_Active());
    gRam[DT_ADDR_SCENE] = 0;
    gRam[DT_ADDR_MAP_ROW] = 4;
    CHECK(!Wide_Active());
    WideEdges narrow = { false, 0, 0, 0, 0, 0, 4 };
    Wide_SetEdges(&narrow);
    CHECK(!Wide_EdgesHeld());
    gRam[DT_ADDR_MAP_ROW] = 3;
    Wide_SetEdges(&e);
    WideEdges same_row = { false, 0, 0, 0, 0, 0, 3 };
    Wide_SetEdges(&same_row);
    CHECK(Wide_EdgesHeld() && Wide_Active());
}

static void check_window(void)
{
    WideEdges e = edges(140, 141, 0, 0x800);
    Wide_SetEdges(&e);
    uint16_t l, r;
    camera(0x300);
    Wide_Window(&l, &r);
    CHECK(l == 0x300 - 140 && r == 0x300 + 255 + 141);
    WideEdges bounded = edges(140, 141, 0x2C0, 0x480);
    Wide_SetEdges(&bounded);
    Wide_Window(&l, &r);
    CHECK(l == 0x2C0 && r == 0x47F);
    camera(0x2B0);
    Wide_Window(&l, &r);
    CHECK(l == 0x2B0);
    camera(0x40);
    Wide_SetEdges(&e);
    Wide_Window(&l, &r);
    CHECK(l == 0);
}

static void check_builder(void)
{
    WideEdges e = edges(140, 141, 0, 0x800);
    Wide_SetEdges(&e);
    camera(0x300);
    CHECK(Wide_OffPage(0x300 - 140) == 1);
    CHECK(Wide_OffPage(0x300 + 255 + 141) == 1);
    CHECK(Wide_OffPage(0x300 - 141) == -2);
    CHECK(Wide_OffPage(0x300 - 140 - 0x40) == -1);
    CHECK(Wide_OffPage(0x300 + 255 + 141 + 0x3F) == -2);
    CHECK(Wide_OffPage(0x300 + 255 + 141 + 0x40) == -1);
    Wide_Enable(false);
    CHECK(Wide_OffPage(0x300 - 1) == 0);
    Wide_Enable(true);
}

static void check_distance(void)
{
    WideEdges e = edges(140, 141, 0, 0x800);
    Wide_SetEdges(&e);
    CHECK(Wide_DistanceX(0x300, 0x2F0) == 0x10);
    CHECK(Wide_DistanceX(0x2F0, 0x300) == 0x10);
    CHECK(Wide_DistanceX(0x300, 0x200) == 0xFF);
    CHECK(Wide_DistanceX(0x100, 0x300) == 0xFF);
    CHECK(Wide_DistanceX(0x300, 0x201) == 0xFF);
}

static bool level_byte(uint8_t page, uint8_t cell, uint8_t *byte)
{
    (void)page;
    (void)cell;
    *byte = 0x55;
    return true;
}

/* The level data stands in only for blocks outside the camera's columns: a
 * block the console shows is the game's, edits included (Scrooge's broken
 * stones stayed solid when the tile edit model did not know the block). */
static void check_collision(void)
{
    WideEdges e = edges(140, 141, 0, 0x800);
    Wide_SetEdges(&e);
    Wide_SetCollision(level_byte);
    camera(0x300);
    CHECK(Wide_InGuest(3, 0) && Wide_InGuest(3, 7) && Wide_InGuest(3, 0x3F));
    CHECK(!Wide_InGuest(2, 7) && !Wide_InGuest(4, 0));
    CHECK(Wide_Collision(3, 0x2B, 0x11) == 0x11);
    CHECK(Wide_Collision(4, 0x40, 0x11) == 0x55);
    CHECK(Wide_Collision(2, 0x47, 0x11) == 0x55);
    camera(0x310);
    CHECK(Wide_InGuest(4, 0) && !Wide_InGuest(4, 1) && !Wide_InGuest(2, 7));
    CHECK(Wide_Collision(4, 0x40, 0x11) == 0x11);
    camera(0x2E0);
    CHECK(Wide_InGuest(2, 7) && Wide_InGuest(3, 6) && !Wide_InGuest(3, 7));
    Wide_Enable(false);
    CHECK(Wide_Collision(4, 0x40, 0x11) == 0x11);
    Wide_Enable(true);
    Wide_SetCollision(NULL);
}

/* Records that wait for the guest's columns: hidden blocks and droppers (their
 * spawn edits the nametables) and the bosses (the Transylvania boss walls its
 * arena at $05EF from its first step). */
static void check_native_kinds(void)
{
    CHECK(Wide_KindNative(0x08, 0x10) && Wide_KindNative(0x0A, 0x10));
    CHECK(!Wide_KindNative(0x08, 0x00) && !Wide_KindNative(0x02, 0x10));
    const uint8_t bosses[] = { 0x26, 0x28, 0x29, 0x2A, 0x2E };
    for (size_t i = 0; i < sizeof bosses; i++) {
        CHECK(Wide_KindBoss(bosses[i]) && Wide_KindNative(bosses[i], 0x00));
    }
    CHECK(!Wide_KindBoss(0x27) && !Wide_KindBoss(0x33) && !Wide_KindNative(0x27, 0x00));
}

static void check_state(void)
{
    WideEdges e = edges(112, 112, 0x40, 0x600);
    Wide_SetEdges(&e);
    Wide_Spawner()->parks = 2;
    Wide_Spawner()->park[1][3] = 0x5A;
    uint8_t buf[2048];
    size_t n = Wide_Save(buf, sizeof buf);
    CHECK(n == Wide_Save(NULL, 0));
    Wide_Forget();
    CHECK(!Wide_EdgesHeld() && Wide_Spawner()->parks == 0);
    CHECK(Wide_Load(buf, n));
    CHECK(Wide_EdgesHeld() && Wide_Spawner()->parks == 2 && Wide_Spawner()->park[1][3] == 0x5A);
    uint16_t l, r;
    camera(0x300);
    Wide_Window(&l, &r);
    CHECK(l == 0x300 - 112 && r == 0x300 + 255 + 112);
    CHECK(!Wide_Load(buf, n - 1));
}

int main(void)
{
    gRam = s_ram;
    memset(s_ram, 0, sizeof s_ram);
    gRam[DT_ADDR_MAP_ROW] = 3;
    check_active();
    check_window();
    check_builder();
    check_distance();
    check_collision();
    check_native_kinds();
    check_state();
    if (failures) {
        printf("wide_objects_test: %d failures\n", failures);
        return 1;
    }
    printf("wide_objects_test: ok\n");
    return 0;
}
