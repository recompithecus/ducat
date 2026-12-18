/* Unit test of src/native/native_wide_actors.c: the Hor+ actor list and its
 * margin drawing on made-up sprite tables, no game and no ROM: signed world
 * X where the builder's 8-bit screen X would wrap, the builder's Y carry,
 * HUD band, hidden, skipped, screen and blinking slots, slot order, margin
 * columns only, sprite priority and the OAM check; the band list: only the
 * sprites the builder deletes in the HUD band; the whole list: both, the
 * deleted ones marked cut wherever the slot's X; a dangler's thread
 * continued to the top line of the screen in both. */
#include "native/native_wide_actors.h"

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

#define BANKS   8
#define ACTION  1
#define META_ID 2
#define TABLE   4
#define SCRIPT  0x9000
#define META    0x9100
#define PLAIN   0x9200
#define FLIPPED 0x9210
#define TILE    0x10

static uint8_t s_prg[BANKS * 0x4000];
static uint8_t s_ram[0x800];
static const NwGame G = { s_ram, s_prg, sizeof s_prg };
static NwActorSprite s_list[NW_ACTOR_SPRITES_MAX];

static void poke5(uint16_t addr, uint8_t v)
{
    s_prg[DT_SPR_BANK * 0x4000 + (addr - 0x8000)] = v;
}

static void pointer(uint16_t lo, uint16_t hi, uint8_t i, uint16_t to)
{
    poke5((uint16_t)(lo + i), (uint8_t)to);
    poke5((uint16_t)(hi + i), (uint8_t)(to >> 8));
}

/* One metasprite of two sprites: (dy 0, dx -8) and (dy 8, dx +8); flipped,
 * the X offsets swap. */
static void setup(int camera)
{
    memset(s_prg, 0, sizeof s_prg);
    memset(s_ram, 0, sizeof s_ram);
    pointer(DT_SPR_SCRIPT_LO, DT_SPR_SCRIPT_HI, ACTION, SCRIPT);
    poke5(SCRIPT + 2, META_ID);
    pointer(DT_SPR_META_LO, DT_SPR_META_HI, META_ID, META);
    const uint8_t meta[6] = { 1, TABLE, TILE, 0x01, TILE + 1, 0x02 };
    for (int i = 0; i < 6; i++) {
        poke5((uint16_t)(META + i), meta[i]);
    }
    pointer(DT_SPR_OFFSET_LO, DT_SPR_OFFSET_HI, TABLE, PLAIN);
    pointer(DT_SPR_OFFSET_LO, DT_SPR_OFFSET_HI, TABLE + 1, FLIPPED);
    const uint8_t plain[4] = { 0x00, 0xF8, 0x08, 0x08 }, flipped[4] = { 0x00, 0x08, 0x08, 0xF8 };
    for (int i = 0; i < 4; i++) {
        poke5((uint16_t)(PLAIN + i), plain[i]);
        poke5((uint16_t)(FLIPPED + i), flipped[i]);
    }
    s_ram[DT_ADDR_CAMERA_X] = (uint8_t)camera;
    s_ram[DT_ADDR_CAMERA_PAGE] = (uint8_t)(camera >> 8);
}

static void slot(int n, uint8_t status, uint8_t flags, int world, uint8_t y)
{
    s_ram[DT_ROW_STATUS + n] = status;
    s_ram[DT_ROW_FLAGS + n] = flags;
    s_ram[DT_ROW_ACTION + n] = ACTION;
    s_ram[DT_ROW_POS_X + n] = (uint8_t)world;
    s_ram[DT_ROW_POS_PAGE + n] = (uint8_t)(world >> 8);
    s_ram[DT_ROW_Y + n] = y;
}

static void test_signed_x(void)
{
    setup(0x200);
    slot(3, 0xA0, 0x00, 0x110, 0x80);
    int n = nw_actors_build(&G, s_list, NW_ACTOR_SPRITES_MAX);
    CHECK(n == 2);
    CHECK(s_list[0].x == 0x110 - 8 && s_list[0].y == 0x80 && s_list[0].tile == TILE && s_list[0].attr == 0x01);
    CHECK(s_list[1].x == 0x110 + 8 && s_list[1].y == 0x88 && s_list[1].tile == TILE + 1);
    CHECK(!s_list[0].anchor_on && s_list[0].slot == 3);
    slot(3, 0xA0, 0x40 | 0x04, 0x110, 0x80);
    n = nw_actors_build(&G, s_list, NW_ACTOR_SPRITES_MAX);
    CHECK(n == 2 && s_list[0].x == 0x110 + 8 && s_list[1].x == 0x110 - 8);
    CHECK(s_list[0].attr == ((0x01 ^ 0x40) | 0x20));
}

static void test_builder_rules(void)
{
    setup(0x200);
    slot(4, 0xA0, 0x00, 0x200 + 250, 0x80);
    int n = nw_actors_build(&G, s_list, NW_ACTOR_SPRITES_MAX);
    CHECK(n == 2 && s_list[0].anchor_on && s_list[0].x_fits && !s_list[1].x_fits);
    CHECK(s_list[1].x == 0x200 + 258);
    setup(0x200);
    slot(5, 0xB0, 0x00, 0x220, 0x80);
    slot(6, 0xA0, 0xFF, 0x220, 0x80);
    slot(7, 0x80, 0x00, 0x20, 0x80);
    slot(8, 0xA0, 0x02, 0x220, 0x80);
    CHECK(nw_actors_build(&G, s_list, NW_ACTOR_SPRITES_MAX) == 0);
    s_ram[DT_ADDR_SPR_PHASE] = 0x02;
    CHECK(nw_actors_build(&G, s_list, NW_ACTOR_SPRITES_MAX) == 2 && s_list[0].slot == 8);
    setup(0x200);
    slot(9, 0xA0, 0x00, 0x220, 0xFC);
    n = nw_actors_build(&G, s_list, NW_ACTOR_SPRITES_MAX);
    CHECK(n == 1 && s_list[0].y == 0xFC);
    slot(9, 0xA0, 0x00, 0x220, 0x28);
    CHECK(nw_actors_build(&G, s_list, NW_ACTOR_SPRITES_MAX) == 1 && s_list[0].y == 0x30);
    slot(9, 0xA0, 0x10, 0x220, 0x28);
    CHECK(nw_actors_build(&G, s_list, NW_ACTOR_SPRITES_MAX) == 2);
    slot(0, 0xA0, 0x00, 0x240, 0x28);
    s_ram[DT_ADDR_SPR_PHASE] = 0;
    CHECK(nw_actors_build(&G, s_list, NW_ACTOR_SPRITES_MAX) == 4 && s_list[0].slot == 0 && s_list[2].slot == 9);
    s_ram[DT_ADDR_SPR_PHASE] = 1;
    CHECK(nw_actors_build(&G, s_list, NW_ACTOR_SPRITES_MAX) == 4 && s_list[0].slot == 9 && s_list[2].slot == 0);
}

/* nw_actors_build_band: the sprites with an OAM Y under $30 of slots other
 * than Scrooge's and without $0600 bit 4, on the page and kept by the X
 * carry; exactly those nw_actors_build leaves out for the band. */
static void test_band(void)
{
    setup(0x200);
    slot(9, 0xA0, 0x00, 0x220, 0x28);
    int n = nw_actors_build_band(&G, s_list, NW_ACTOR_SPRITES_MAX);
    CHECK(n == 1 && s_list[0].y == 0x28 && s_list[0].x == 0x220 - 8 && s_list[0].slot == 9 && s_list[0].anchor_on);
    CHECK(nw_actors_build(&G, s_list, NW_ACTOR_SPRITES_MAX) == 1 && s_list[0].y == 0x30);
    slot(9, 0xA0, 0x10, 0x220, 0x28);
    CHECK(nw_actors_build_band(&G, s_list, NW_ACTOR_SPRITES_MAX) == 0);
    slot(9, 0xA0, 0x00, 0x220, 0x10);
    CHECK(nw_actors_build_band(&G, s_list, NW_ACTOR_SPRITES_MAX) == 2);
    setup(0x200);
    slot(0, 0xA0, 0x00, 0x240, 0x28);
    CHECK(nw_actors_build_band(&G, s_list, NW_ACTOR_SPRITES_MAX) == 0);
    slot(4, 0xA0, 0x00, 0x110, 0x28);
    CHECK(nw_actors_build_band(&G, s_list, NW_ACTOR_SPRITES_MAX) == 0);
    slot(4, 0xA0, 0x00, 0x200 + 250, 0x10);
    n = nw_actors_build_band(&G, s_list, NW_ACTOR_SPRITES_MAX);
    CHECK(n == 1 && s_list[0].x == 0x200 + 242 && s_list[0].x_fits);
    slot(4, 0xA0, 0x02, 0x200 + 250, 0x10);
    CHECK(nw_actors_build_band(&G, s_list, NW_ACTOR_SPRITES_MAX) == 0);
}

/* nw_actors_build_all: nw_actors_build's sprites and nw_actors_build_band's
 * in the builder's order, the band's marked cut, also off the page and
 * across the X carry; the OAM check skips the cut ones. */
static void test_all(void)
{
    setup(0x200);
    slot(9, 0xA0, 0x00, 0x220, 0x28);
    int n = nw_actors_build_all(&G, s_list, NW_ACTOR_SPRITES_MAX);
    CHECK(n == 2 && s_list[0].cut && s_list[0].y == 0x28 && !s_list[1].cut && s_list[1].y == 0x30);
    slot(9, 0xA0, 0x10, 0x220, 0x28);
    n = nw_actors_build_all(&G, s_list, NW_ACTOR_SPRITES_MAX);
    CHECK(n == 2 && !s_list[0].cut && !s_list[1].cut);
    setup(0x200);
    slot(0, 0xA0, 0x00, 0x240, 0x28);
    n = nw_actors_build_all(&G, s_list, NW_ACTOR_SPRITES_MAX);
    CHECK(n == 2 && !s_list[0].cut && !s_list[1].cut);
    setup(0x200);
    slot(4, 0xA0, 0x00, 0x110, 0x10);
    n = nw_actors_build_all(&G, s_list, NW_ACTOR_SPRITES_MAX);
    CHECK(n == 2 && s_list[0].cut && s_list[1].cut && !s_list[0].anchor_on && s_list[0].x == 0x110 - 8);
    CHECK(nw_actors_build(&G, s_list, NW_ACTOR_SPRITES_MAX) == 0);
    slot(4, 0xA0, 0x00, 0x200 + 250, 0x10);
    n = nw_actors_build_all(&G, s_list, NW_ACTOR_SPRITES_MAX);
    CHECK(n == 2 && s_list[0].cut && s_list[1].cut && s_list[0].x_fits && !s_list[1].x_fits);
    uint8_t oam[256];
    memset(oam, 0xF8, sizeof oam);
    const uint8_t entry[4] = { 0x10, TILE, 0x01, 242 };
    memcpy(&oam[0], entry, 4);
    int checked = 0;
    CHECK(nw_actors_check(s_list, n, 0x200, oam, &checked) == 0 && checked == 0);
}

#define DANGLER      0x06
#define THREAD_META  3
#define THREAD_TABLE 6
#define THREAD_TILE  0x20
#define DMETA        0x9300
#define DOFFSETS     0x9400

/* A dangler's metasprite: its body (dy 0, dx -8) and a column of three
 * thread tiles above it (dy -8, -16, -24, dx -4); with column false the top
 * tile differs, so there is no column. */
static void setup_dangler(int camera, bool column)
{
    setup(camera);
    poke5(SCRIPT + 2, THREAD_META);
    pointer(DT_SPR_META_LO, DT_SPR_META_HI, THREAD_META, DMETA);
    const uint8_t top = column ? THREAD_TILE : THREAD_TILE + 1;
    const uint8_t meta[10] = { 3, THREAD_TABLE, TILE, 0x01, THREAD_TILE, 0x01, THREAD_TILE, 0x01, top, 0x01 };
    const uint8_t offsets[8] = { 0x00, 0xF8, 0xF8, 0xFC, 0xF0, 0xFC, 0xE8, 0xFC };
    for (int i = 0; i < 10; i++) {
        poke5((uint16_t)(DMETA + i), meta[i]);
    }
    pointer(DT_SPR_OFFSET_LO, DT_SPR_OFFSET_HI, THREAD_TABLE, DOFFSETS);
    for (int i = 0; i < 8; i++) {
        poke5((uint16_t)(DOFFSETS + i), offsets[i]);
    }
}

static int threads(int n)
{
    int k = 0;
    for (int i = 0; i < n; i++) {
        k += s_list[i].thread;
    }
    return k;
}

/* A dangler's thread continued upward, 8 lines at a time, until it covers
 * line 0 (OAM Y -8 or more), with the art's own sprite there that the Y
 * carry dropped: in the band and whole lists only, marked cut and thread,
 * after the slot's own sprites; not for another kind or a top tile that is
 * no column. */
static void test_thread(void)
{
    setup_dangler(0x200, true);
    slot(5, 0xA0, 0x00, 0x220, 0x60);
    s_ram[DT_ROW_KIND + 5] = DANGLER;
    CHECK(nw_actors_build(&G, s_list, NW_ACTOR_SPRITES_MAX) == 4 && threads(4) == 0);
    int n = nw_actors_build_all(&G, s_list, NW_ACTOR_SPRITES_MAX);
    CHECK(n == 4 + 10 && threads(n) == 10 && !s_list[3].thread);
    CHECK(s_list[4].y == 0x40 && s_list[13].y == -8 && s_list[4].x == 0x220 - 4 && s_list[4].tile == THREAD_TILE);
    CHECK(s_list[4].cut && s_list[13].cut && s_list[4].anchor_on && s_list[4].x_fits && s_list[4].attr == 0x01);
    n = nw_actors_build_band(&G, s_list, NW_ACTOR_SPRITES_MAX);
    CHECK(n == 10 && threads(n) == 10);
    slot(5, 0xA0, 0x00, 0x220, 0x64);
    n = nw_actors_build_all(&G, s_list, NW_ACTOR_SPRITES_MAX);
    CHECK(n == 4 + 10 && s_list[13].y == -4);
    slot(5, 0xA0, 0x00, 0x220, 0x18);
    n = nw_actors_build_all(&G, s_list, NW_ACTOR_SPRITES_MAX);
    CHECK(n == 4 + 1 && threads(n) == 1 && s_list[4].y == -8);
    slot(5, 0xA0, 0x00, 0x220, 0x10);
    n = nw_actors_build_all(&G, s_list, NW_ACTOR_SPRITES_MAX);
    CHECK(n == 3 + 1 && threads(n) == 1 && s_list[3].y == -8 && s_list[3].thread);
    slot(5, 0xA0, 0x00, 0x220, 0x04);
    n = nw_actors_build_all(&G, s_list, NW_ACTOR_SPRITES_MAX);
    CHECK(n == 1 + 1 && threads(n) == 1 && s_list[1].y == -4);
    slot(5, 0xA0, 0x00, 0x110, 0x60);
    CHECK(nw_actors_build_band(&G, s_list, NW_ACTOR_SPRITES_MAX) == 0);
    n = nw_actors_build_all(&G, s_list, NW_ACTOR_SPRITES_MAX);
    CHECK(n == 4 + 10 && threads(n) == 10 && !s_list[4].anchor_on);
    s_ram[DT_ROW_KIND + 5] = DANGLER + 1;
    CHECK(nw_actors_build_all(&G, s_list, NW_ACTOR_SPRITES_MAX) == 4);
    setup_dangler(0x200, false);
    slot(5, 0xA0, 0x00, 0x220, 0x60);
    s_ram[DT_ROW_KIND + 5] = DANGLER;
    CHECK(nw_actors_build_all(&G, s_list, NW_ACTOR_SPRITES_MAX) == 4);
}

static NvVideo s_video;
static uint16_t s_index[300 * NV_HEIGHT];
static uint8_t s_opaque[300 * NV_HEIGHT];

static long count(uint16_t v)
{
    long k = 0;
    for (size_t i = 0; i < sizeof s_index / sizeof s_index[0]; i++) {
        k += s_index[i] == v;
    }
    return k;
}

static void test_draw(void)
{
    memset(&s_video, 0, sizeof s_video);
    memset(s_index, 0, sizeof s_index);
    memset(s_opaque, 0, sizeof s_opaque);
    for (int r = 0; r < 8; r++) {
        s_video.chr[TILE * 16 + r] = 0xFF;
        s_video.chr[(TILE + 1) * 16 + r] = 0xF0;
    }
    s_video.palette[16 + 4 + 1] = 0x16;
    s_video.palette[16 + 8 + 1] = 0x2A;
    NwActorCanvas c = { &s_video, 0, NV_MASK_SPRITES | NV_MASK_BG, 1000, 20, 0, 300, 40, 300 };
    NwActorSprite list[3] = {
        { 1010, 99, TILE, 0x01, 1, false, false },
        { 1016, 109, TILE, 0x01, 1, false, false },
        { 1100, 119, TILE + 1, 0x02, 2, true, true },
    };
    CHECK(nw_actors_draw(list, 3, &c, s_index, s_opaque) == 64 + 32);
    CHECK(count(0x16) == 96 && count(0x2A) == 0);
    CHECK(s_index[100 * 300 + 10] == 0x16 && s_index[100 * 300 + 17] == 0x16 && s_index[99 * 300 + 10] == 0);
    CHECK(s_index[110 * 300 + 19] == 0x16 && s_index[110 * 300 + 20] == 0);
    memset(s_index, 0, sizeof s_index);
    list[2] = (NwActorSprite){ 1010, 99, TILE + 1, 0x02 | 0x40, 2, false, false };
    s_opaque[100 * 300 + 13] = 1;
    list[0].attr = 0x01 | 0x20;
    CHECK(nw_actors_draw(list, 3, &c, s_index, s_opaque) == 63 + 32 + 0);
    CHECK(s_index[100 * 300 + 13] == 0 && count(0x2A) == 0);
    memset(s_index, 0, sizeof s_index);
    CHECK(nw_actors_draw(list + 2, 1, &c, s_index, s_opaque) == 32);
    CHECK(s_index[100 * 300 + 14] == 0x2A && s_index[100 * 300 + 10] == 0);
    c.mask = NV_MASK_BG;
    CHECK(nw_actors_draw(list, 3, &c, s_index, s_opaque) == 0);
}

static uint8_t s_guest_bg[NV_WIDTH * NV_HEIGHT];

static void test_draw_over_guest(void)
{
    memset(s_index, 0, sizeof s_index);
    memset(s_guest_bg, 1, sizeof s_guest_bg);
    s_guest_bg[100 * NV_WIDTH + 10] = 0;
    s_guest_bg[101 * NV_WIDTH + 11] = 2;
    NwActorCanvas c = { &s_video, 0, NV_MASK_SPRITES | NV_MASK_BG, 1000, 20, 0, 300, 40, 300, s_guest_bg };
    NwActorSprite list[2] = {
        { 1030, 99, TILE, 0x01 | 0x20, 1, false, false },
        { 1015, 119, TILE, 0x01, 1, false, false },
    };
    CHECK(nw_actors_draw(list, 2, &c, s_index, NULL) == 62 + 24);
    CHECK(s_index[100 * 300 + 30] == 0 && s_index[101 * 300 + 31] == 0 && s_index[100 * 300 + 31] == 0x16);
    CHECK(s_index[120 * 300 + 19] == 0 && s_index[120 * 300 + 20] == 0x16 && s_index[120 * 300 + 22] == 0x16);
}

static void test_check(void)
{
    uint8_t oam[256];
    memset(oam, 0xF8, sizeof oam);
    NwActorSprite list[3] = {
        { 0x200 + 30, 0x80, TILE, 0x01, 1, true, true },
        { 0x200 + 40, 0x80, TILE, 0x01, 1, true, true },
        { 0x200 - 8, 0x80, TILE, 0x01, 2, false, true },
    };
    const uint8_t entry[4] = { 0x80, TILE, 0x01, 30 };
    memcpy(&oam[12], entry, 4);
    int checked = 0;
    CHECK(nw_actors_check(list, 3, 0x200, oam, &checked) == 1 && checked == 2);
    CHECK(nw_actors_found(list + 2, 1, 0x200, oam) == 0);
    const uint8_t off_page[4] = { 0x80, TILE, 0x01, 0xF8 };
    memcpy(&oam[20], off_page, 4);
    CHECK(nw_actors_found(list + 2, 1, 0x100, oam) == 1 && nw_actors_found(list, 3, 0x200, oam) == 1);
}

int main(void)
{
    test_signed_x();
    test_builder_rules();
    test_band();
    test_all();
    test_thread();
    test_draw();
    test_draw_over_guest();
    test_check();
    if (failures) {
        printf("wide_actors_test: %d failure(s)\n", failures);
        return 1;
    }
    printf("wide_actors_test: ok\n");
    return 0;
}
