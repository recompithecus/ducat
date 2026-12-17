/* Unit test of src/native/native_wide_hud.c: the Hor+ HUD band on a made-up
 * frame, no game and no ROM: the plan's shifts and their independence from
 * the guest's place, the group table, a HUD that stays in place while the
 * guest frame slides, gameplay sprites kept with the guest (in front and
 * behind the background), the HUD under them drawn from its own render, the
 * HUD's sprite records in the OAM and drawn over Scrooge, the split line's
 * playfield, and a frame whose HUD cannot part; the band filled with the
 * world (native_wide_fill.c) over the same layers, the split sprite under
 * the split included. */
#include "native/native_wide_fill.h"
#include "native/native_wide_hud.h"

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

#define TOP     48
#define WIDTH   480
#define BUDGET  112
#define SOLID   1 /* background tile: every pixel colour 1 */
#define SPRITE  2 /* sprite tile in $0000: every pixel colour 1 */
#define RECORD  3 /* sprite tile in $1000: every pixel colour 1 */
#define C_BACK  0x0F
#define C_HUD   0x10
#define C_SPR   0x16
#define C_REC   0x2A
#define C_FIELD 0x21

static NvVideo s_v;
static uint8_t s_ram[0x800];
static uint16_t s_index[NV_WIDTH * NV_HEIGHT];
static uint32_t s_guest[NV_WIDTH * NV_HEIGHT];
static uint32_t s_pic[WIDTH * NV_HEIGHT];

static void solid(uint16_t table, int tile)
{
    memset(&s_v.chr[table + tile * 16], 0xFF, 8);
}

static void park(void)
{
    memset(s_v.oam, 0xF8, sizeof s_v.oam);
    s_v.oam[0] = 0xF8;
}

static void oam(int i, int y, int tile, int attr, int x)
{
    uint8_t *e = &s_v.oam[i * 4];
    e[0] = (uint8_t)y;
    e[1] = (uint8_t)tile;
    e[2] = (uint8_t)attr;
    e[3] = (uint8_t)x;
}

/* HUD tiles on nametable 0 (tile rows 0-5), the playfield's on nametable 1;
 * sprites from $0000, the background from $1000. */
static void setup(void)
{
    memset(&s_v, 0, sizeof s_v);
    memset(s_ram, 0, sizeof s_ram);
    solid(0x1000, SOLID);
    solid(0x0000, SPRITE);
    solid(0x1000, RECORD);
    s_v.mirroring = NV_MIRROR_VERTICAL;
    s_v.palette[0] = C_BACK;
    s_v.palette[1] = C_HUD;
    s_v.palette[0x11] = C_SPR;
    s_v.palette[0x15] = C_REC;
    for (int x = 0; x < 32; x++) {
        for (int y = 6; y < 30; y++) {
            s_v.ciram[1][y * 32 + x] = SOLID;
        }
    }
    s_v.palette[5] = C_FIELD;
    memset(&s_v.ciram[1][0x3C0], 0x55, 64);
    s_v.segment_count = 2;
    s_v.segment[0] = (NvSegment){ 0, NV_CTRL_BG_1000, 0x1E, 0, 0, NV_NO_SPLIT, 0, 0 };
    s_v.segment[1] = (NvSegment){ TOP, NV_CTRL_BG_1000, 0x1E, 0x100, TOP, NV_NO_SPLIT, 0, 0 };
    park();
    s_ram[DT_ADDR_HUD_GROUP_HP] = DT_HUD_RECORD_END_Y;
    s_ram[DT_ADDR_HUD_GROUP_LIVES] = DT_HUD_RECORD_END_Y;
    s_ram[DT_ADDR_HUD_GROUP_TIME] = DT_HUD_RECORD_END_Y;
}

static void hud_tile(int column, int row)
{
    s_v.ciram[0][row * 32 + column] = SOLID;
}

/* The guest's picture: the OAM, or (the sprite compositor) this list. */
static const NvSprite *s_list;
static int s_list_n;

static void guest(void)
{
    NvRenderOptions o = { 0, s_list, s_list_n };
    nv_render(&s_v, &o, s_index, NULL);
    nv_to_argb(s_index, s_guest, NV_WIDTH * NV_HEIGHT);
}

static uint32_t argb(uint8_t c)
{
    return nv_palette_argb()[c];
}

static uint32_t at(int x, int y)
{
    return s_pic[y * WIDTH + x];
}

static bool s_pause_groups;

static NwHudResult run(int guest_x, bool records)
{
    guest();
    for (int i = 0; i < WIDTH * NV_HEIGHT; i++) {
        s_pic[i] = 0;
    }
    NwHudBand b = { &s_v, s_guest, s_ram, records, TOP, guest_x, WIDTH, s_pause_groups };
    NwHudPlan p = nw_hud_plan(WIDTH, BUDGET);
    NwHudResult r;
    nw_hud_band(&b, &p, s_pic, &r);
    return r;
}

static void test_plan(void)
{
    NwHudPlan p = nw_hud_plan(480, 112);
    CHECK(p.dx[NW_HUD_LEFT] == 0 && p.dx[NW_HUD_CENTRE] == 112 && p.dx[NW_HUD_RIGHT] == 224);
    p = nw_hud_plan(537, 140);
    CHECK(p.dx[NW_HUD_LEFT] == 0 && p.dx[NW_HUD_CENTRE] == 140 && p.dx[NW_HUD_RIGHT] == 281);
    p = nw_hud_plan(256, 0);
    CHECK(p.dx[NW_HUD_LEFT] == 0 && p.dx[NW_HUD_CENTRE] == 0 && p.dx[NW_HUD_RIGHT] == 0);
    p = nw_hud_plan(200, 0);
    CHECK(p.dx[NW_HUD_LEFT] == 0 && p.dx[NW_HUD_CENTRE] == 0 && p.dx[NW_HUD_RIGHT] == 0);
    p = nw_hud_plan(320, 99);
    CHECK(p.dx[NW_HUD_CENTRE] == 64);
}

static void test_groups(void)
{
    CHECK(nw_hud_group(103, 20) == NW_HUD_LEFT);
    CHECK(nw_hud_group(104, 20) == NW_HUD_CENTRE);
    CHECK(nw_hud_group(96, 20) == NW_HUD_LEFT);
    CHECK(nw_hud_group(95, 26) == NW_HUD_LEFT);
    CHECK(nw_hud_group(96, 26) == NW_HUD_CENTRE);
    CHECK(nw_hud_group(159, 20) == NW_HUD_CENTRE);
    CHECK(nw_hud_group(160, 20) == NW_HUD_RIGHT);
    CHECK(nw_hud_group(167, 26) == NW_HUD_CENTRE);
    CHECK(nw_hud_group(168, 26) == NW_HUD_RIGHT);
    CHECK(nw_hud_group(0, 0) == NW_HUD_LEFT && nw_hud_group(255, 47) == NW_HUD_RIGHT);
}

/* One tile per group on tile row 2; the HUD keeps its places whatever the
 * guest's column. */
static void test_slide(void)
{
    setup();
    hud_tile(2, 2);
    hud_tile(16, 2);
    hud_tile(28, 2);
    for (int g = 0; g <= 224; g += 56) {
        NwHudResult r = run(g, false);
        CHECK(r.state == NW_HUD_DOCKED);
        CHECK(at(16, 20) == argb(C_HUD) && at(15, 20) == argb(C_BACK));
        CHECK(at(128 + 112, 20) == argb(C_HUD) && at(136 + 112, 20) == argb(C_BACK));
        CHECK(at(224 + 224, 20) == argb(C_HUD) && at(232 + 224, 20) == argb(C_BACK));
        CHECK(at(16, 10) == argb(C_BACK));
        CHECK(r.gameplay == 0 && r.covered == 0);
    }
}

/* Scrooge's sprite over the left box: it stays with the guest, the box is
 * whole at its place, and a behind sprite hides under a HUD tile. */
static void test_gameplay(void)
{
    setup();
    hud_tile(2, 2);
    oam(1, 15, SPRITE, 0, 16);
    NwHudResult r = run(40, false);
    CHECK(r.state == NW_HUD_DOCKED);
    CHECK(at(40 + 16, 20) == argb(C_SPR));
    CHECK(at(16, 20) == argb(C_HUD) && at(23, 20) == argb(C_HUD));
    CHECK(r.gameplay == 8 * 8 && r.covered == 8 * 8);
    setup();
    hud_tile(7, 2);
    oam(1, 15, SPRITE, 0x20, 16);
    r = run(40, false);
    CHECK(at(40 + 16, 20) == argb(C_HUD) && at(56, 18) == argb(C_HUD));
    CHECK(at(16, 20) == argb(C_BACK));
    CHECK(r.gameplay > 0 && r.covered == 0);
    setup();
    hud_tile(2, 2);
    oam(1, 15, SPRITE, 0x20, 16);
    r = run(40, false);
    CHECK(r.gameplay == 0 && at(16, 20) == argb(C_HUD) && at(56, 20) == argb(C_BACK));
}

/* The HUD's records: found in the OAM they move with their group; drawn
 * over Scrooge (not in the OAM) they come from the RAM. */
static void test_records(void)
{
    setup();
    uint8_t rec[4] = { 33, RECORD, 1, 200 };
    memcpy(&s_ram[DT_ADDR_HUD_GROUP_TIME], rec, 4);
    s_ram[DT_ADDR_HUD_GROUP_TIME + 4] = DT_HUD_RECORD_END_Y;
    s_ram[DT_ADDR_HUD_GATE] = 0x80;
    oam(1, rec[0], rec[1], rec[2], rec[3]);
    s_v.segment[0].ctrl |= NV_CTRL_SPRITE_1000;
    NwHudResult r = run(10, false);
    CHECK(r.state == NW_HUD_DOCKED && r.gameplay == 0);
    CHECK(at(200 + 224, 36) == argb(C_REC) && at(210, 36) == argb(C_BACK));
    const uint8_t added[4] = { 33, RECORD, 1, 50 };
    memcpy(&s_ram[DT_ADDR_HUD_GROUP_HP], added, 4);
    s_ram[DT_ADDR_HUD_GROUP_HP + 4] = DT_HUD_RECORD_END_Y;
    r = run(10, false);
    CHECK(r.state == NW_HUD_DOCKED && r.gameplay == 0 && at(200 + 224, 36) == argb(C_REC));
    s_ram[DT_ADDR_HUD_GROUP_TIME + 3] = 120;
    r = run(10, false);
    CHECK(r.state == NW_HUD_DOCKED && r.gameplay == 0 && at(200 + 224, 36) == argb(C_REC));
    setup();
    memcpy(&s_ram[DT_ADDR_HUD_GROUP_TIME], rec, 4);
    s_ram[DT_ADDR_HUD_GROUP_TIME + 4] = DT_HUD_RECORD_END_Y;
    s_ram[DT_ADDR_HUD_GATE] = 0x80;
    oam(1, 30, SPRITE, 0, 200);
    const NvSprite shown[2] = { { 30, SPRITE, 0, 200, 0x0000 }, { 33, RECORD, 1, 200, 0x1000 } };
    s_list = shown;
    s_list_n = 2;
    r = run(10, true);
    s_list = NULL;
    s_list_n = 0;
    CHECK(at(210, 36) == argb(C_SPR));
    CHECK(at(200 + 224, 36) == argb(C_REC) && at(200 + 224, 40) == argb(C_REC));
    CHECK(r.covered == 8 * 5 && r.gameplay == 8 * 8);
}

/* The split line shows the playfield from its split column on: it stays
 * with the guest. */
static void test_split_line(void)
{
    setup();
    s_v.segment[0].split_column = 96;
    s_v.segment[0].split_x = 0x100;
    s_v.segment[0].split_y = TOP;
    NwHudResult r = run(30, false);
    CHECK(r.gameplay == NV_WIDTH - 96);
    CHECK(at(30 + 96, TOP - 1) == argb(C_FIELD) && at(30 + 95, TOP - 1) == argb(C_BACK));
    CHECK(at(WIDTH - 1, TOP - 1) == argb(C_FIELD));
    CHECK(at(0, TOP - 1) == argb(C_BACK));
}

/* A HUD line across the centre cut: the HUD stays whole at the centre. */
static void test_unsafe(void)
{
    setup();
    hud_tile(12, 2);
    hud_tile(13, 2);
    NwHudResult r = run(0, false);
    CHECK(r.state == NW_HUD_WHOLE && r.why);
    CHECK(r.dx[NW_HUD_LEFT] == BUDGET && r.dx[NW_HUD_RIGHT] == BUDGET);
    CHECK(at(96 + BUDGET, 20) == argb(C_HUD) && at(104 + BUDGET, 20) == argb(C_HUD));
    setup();
    uint8_t rec[4] = { 33, RECORD, 1, 156 };
    memcpy(&s_ram[DT_ADDR_HUD_GROUP_HP], rec, 4);
    s_ram[DT_ADDR_HUD_GROUP_HP + 4] = DT_HUD_RECORD_END_Y;
    s_ram[DT_ADDR_HUD_GATE] = 0x80;
    oam(1, rec[0], rec[1], rec[2], rec[3]);
    r = run(0, false);
    CHECK(r.state == NW_HUD_WHOLE);
}

/* While paused with pause_groups, the band is the pause screen: its ITEM box
 * (left of column 76) docks left and its item box right, a sprite in it moves
 * with its box, and a tile across column 76 keeps it whole. Without
 * pause_groups, or not paused, the HUD's cuts apply. */
static void test_pause(void)
{
    setup();
    hud_tile(2, 2);
    hud_tile(11, 2);
    hud_tile(12, 2);
    oam(1, 20, SPRITE, 0, 120);
    s_ram[DT_ADDR_PAUSE] = 1;
    s_pause_groups = true;
    NwHudResult r = run(BUDGET, false);
    int spare = WIDTH - NV_WIDTH;
    CHECK(r.state == NW_HUD_DOCKED && r.dx[NW_HUD_LEFT] == 0 && r.dx[NW_HUD_RIGHT] == spare);
    CHECK(at(16, 20) == argb(C_HUD) && at(88 + spare, 20) == argb(C_HUD) && at(96 + spare, 20) == argb(C_HUD));
    CHECK(at(120 + spare, 22) == argb(C_SPR) && at(120 + BUDGET, 22) != argb(C_SPR));
    hud_tile(9, 3);
    hud_tile(10, 3);
    r = run(BUDGET, false);
    CHECK(r.state == NW_HUD_WHOLE);
    s_ram[DT_ADDR_PAUSE] = 0;
    r = run(BUDGET, false);
    CHECK(r.state == NW_HUD_DOCKED && at(88, 20) == argb(C_HUD));
    s_pause_groups = false;
    s_ram[DT_ADDR_PAUSE] = 1;
    r = run(BUDGET, false);
    CHECK(r.state == NW_HUD_DOCKED && at(88, 20) == argb(C_HUD) && at(120 + spare, 22) != argb(C_SPR));
}

static uint32_t s_world[WIDTH * NV_HEIGHT];
static uint8_t s_world_opaque[WIDTH * NV_HEIGHT];
static uint8_t s_world_data[WIDTH * NV_HEIGHT];
static uint8_t s_under[NV_WIDTH * NV_HEIGHT];

#define PRESET 0xFF123456u

static NwFillResult fill(int top, int view_x)
{
    guest();
    for (int i = 0; i < WIDTH * NV_HEIGHT; i++) {
        int x = i % WIDTH;
        s_pic[i] = PRESET;
        s_world[i] = argb(C_FIELD);
        s_world_data[i] = x < 400;
        s_world_opaque[i] = x < 200;
    }
    memset(s_under, 1, sizeof s_under);
    s_under[46 * NV_WIDTH + 5] = 0;
    NwFillBand b = { &s_v,   s_guest, s_ram,   false,          top,         40, WIDTH, 0, WIDTH,
                     view_x, true,    s_world, s_world_opaque, s_world_data };
    NwFillResult r = { 0 };
    nw_fill_band(&b, s_pic, s_under, &r);
    return r;
}

/* The band shows the world: the HUD's tiles and the margins become it
 * (black where it has no data), a gameplay sprite in front stays (the
 * picture keeps what it held: the guest frame), one
 * behind stays only where the world is transparent; from top to line 47 an
 * even page's playfield pixels get the world, an odd page's stay; below,
 * nothing changes. */
static void test_fill(void)
{
    setup();
    hud_tile(4, 2);
    oam(1, 15, SPRITE, 0, 16);
    oam(2, 15, SPRITE, 0x20, 100);
    oam(3, 15, SPRITE, 0x20, 220);
    NwFillResult r = fill(46, 0);
    CHECK(at(40 + 16, 20) == PRESET && s_under[20 * NV_WIDTH + 16] == 0);
    CHECK(at(40 + 32, 20) == argb(C_FIELD) && s_under[20 * NV_WIDTH + 32] == 2);
    CHECK(at(40 + 100, 20) == argb(C_FIELD) && s_under[20 * NV_WIDTH + 100] == 2);
    CHECK(at(40 + 220, 20) == PRESET && s_under[20 * NV_WIDTH + 220] == 0);
    CHECK(at(10, 20) == argb(C_FIELD) && at(450, 20) == 0xFF000000u && at(450, 45) == 0xFF000000u);
    CHECK(at(40 + 250, 30) == argb(C_FIELD) && s_under[30 * NV_WIDTH + 250] == 1);
    CHECK(at(40, 47) == argb(C_FIELD) && at(40 + 5, 46) == PRESET && at(10, 46) == PRESET);
    CHECK(at(40, 48) == PRESET && s_under[48 * NV_WIDTH] == 1);
    CHECK(r.kept == 8 * 8 * 2 && r.split_hud == 2 * NV_WIDTH - 1);
    CHECK(r.black == 46 * (WIDTH - 400) && r.data == 46 * 400 - r.kept + r.split_hud);
    r = fill(46, 256);
    CHECK(at(40, 47) == PRESET && r.split_hud == 0);
}

/* Sprite 0 (the split sprite) reaching under the split: its pixels from top
 * to line 47 are the HUD's and become the world, on odd pages too; a sprite
 * pixel beside its box stays. */
static void test_fill_split_sprite(void)
{
    setup();
    oam(0, 40, SPRITE, 0x20, 16);
    guest();
    for (int i = 0; i < WIDTH * NV_HEIGHT; i++) {
        s_pic[i] = PRESET;
        s_world[i] = argb(C_FIELD);
        s_world_data[i] = 1;
        s_world_opaque[i] = 0;
    }
    memset(s_under, 1, sizeof s_under);
    for (int x = 16; x < 26; x++) {
        s_under[46 * NV_WIDTH + x] = 0;
        s_under[47 * NV_WIDTH + x] = 0;
    }
    NwFillBand b = { &s_v, s_guest, s_ram,   false,          46,          40, WIDTH, 0, WIDTH,
                     256,  true,    s_world, s_world_opaque, s_world_data };
    NwFillResult r = { 0 };
    nw_fill_band(&b, s_pic, s_under, &r);
    CHECK(at(40 + 16, 46) == argb(C_FIELD) && at(40 + 23, 47) == argb(C_FIELD));
    CHECK(at(40 + 24, 46) == PRESET && at(40 + 25, 47) == PRESET && at(40 + 30, 47) == PRESET);
    CHECK(r.split_hud == 2 * 8);
}

int main(void)
{
    test_plan();
    test_groups();
    test_slide();
    test_gameplay();
    test_records();
    test_split_line();
    test_unsafe();
    test_pause();
    test_fill();
    test_fill_split_sprite();
    if (failures) {
        printf("wide_hud_test: %d failure(s)\n", failures);
        return 1;
    }
    printf("wide_hud_test: ok\n");
    return 0;
}
