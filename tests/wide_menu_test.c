/* Unit test of src/native/native_wide_menu.c: the menus' margins on a
 * made-up screen, no game and no ROM: the source column of every picture
 * column over the window ladder (a pure function of the guest's place, the
 * seam continuous on both sides), the menu gate (the HUD split, the scroll of
 * each segment that shows the background, a hidden layer, a mid-line split),
 * and the drawing: the guest's border repeated, the guest's columns never
 * written, no sprite repeated, the left 8 columns shown when the guest hides
 * them, the guest's own colour for a palette index (a palette mod), a second
 * segment on another nametable. */
#include "native/native_wide_menu.h"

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

#define MAX_W    1280
#define SENTINEL 0x12345678u
#define T_LEFT   1 /* border tile, columns 0-1: pixel colour = its column % 4 */
#define T_MID    2 /* the screen's middle: colour 3 */
#define T_RIGHT  3 /* border tile, columns 30-31: colour = 3 - column % 4 */
#define T_SPRITE 4
#define T_OTHER  5 /* the second nametable: colour 2 */

static NvVideo s_v;
static uint8_t s_ram[0x800];
static uint16_t s_index[NV_WIDTH * NV_HEIGHT];
static uint32_t s_guest[NV_WIDTH * NV_HEIGHT];
static uint32_t s_bg[NV_WIDTH * NV_HEIGHT];
static uint32_t s_pic[MAX_W * NV_HEIGHT];

/* Tile `tile` of table $1000: every row the same, pixel colour f(column). */
static void tile_by_column(int tile, int (*colour)(int))
{
    for (int row = 0; row < 8; row++) {
        uint8_t lo = 0, hi = 0;
        for (int c = 0; c < 8; c++) {
            int v = colour(c);
            lo = (uint8_t)(lo | (v & 1) << (7 - c));
            hi = (uint8_t)(hi | ((v >> 1) & 1) << (7 - c));
        }
        s_v.chr[0x1000 + tile * 16 + row] = lo;
        s_v.chr[0x1000 + tile * 16 + row + 8] = hi;
    }
}

static int left_colour(int c)
{
    return c % 4;
}

static int right_colour(int c)
{
    return 3 - c % 4;
}

static int three(int c)
{
    (void)c;
    return 3;
}

static int two(int c)
{
    (void)c;
    return 2;
}

/* One segment on nametable 0 at scroll 0: the border tiles at the edges, the
 * middle elsewhere; background from $1000, a sprite tile in $0000. */
static void setup(void)
{
    memset(&s_v, 0, sizeof s_v);
    memset(s_ram, 0, sizeof s_ram);
    tile_by_column(T_LEFT, left_colour);
    tile_by_column(T_MID, three);
    tile_by_column(T_RIGHT, right_colour);
    tile_by_column(T_OTHER, two);
    memset(&s_v.chr[T_SPRITE * 16], 0xFF, 16);
    s_v.mirroring = NV_MIRROR_VERTICAL;
    static const uint8_t pal[16] = { 0x11, 0x16, 0x26, 0x05, 0x11, 0x29, 0x19, 0x09 };
    memcpy(s_v.palette, pal, sizeof pal);
    s_v.palette[0x11] = 0x30;
    s_v.palette[0x12] = 0x30;
    s_v.palette[0x13] = 0x30;
    for (int y = 0; y < 30; y++) {
        for (int x = 0; x < 32; x++) {
            s_v.ciram[0][y * 32 + x] = (uint8_t)(x < 2 ? T_LEFT : x >= 30 ? T_RIGHT : T_MID);
            s_v.ciram[1][y * 32 + x] = T_OTHER;
        }
    }
    memset(&s_v.ciram[1][0x3C0], 0x55, 64);
    memset(s_v.oam, 0xF8, sizeof s_v.oam);
    s_v.segment_count = 1;
    s_v.segment[0] = (NvSegment){
        0, NV_CTRL_BG_1000, NV_MASK_BG | NV_MASK_BG_LEFT | NV_MASK_SPRITES | NV_MASK_SPRITE_LEFT, 0, 0, NV_NO_SPLIT, 0,
        0
    };
}

static void render_guest(void)
{
    nv_render(&s_v, NULL, s_index, NULL);
    nv_to_argb(s_index, s_guest, NV_WIDTH * NV_HEIGHT);
}

/* The guest's background alone, with its left 8 columns shown. */
static void render_bg(void)
{
    static NvVideo v;
    v = s_v;
    for (int i = 0; i < v.segment_count; i++) {
        v.segment[i].mask = (uint8_t)((v.segment[i].mask | NV_MASK_BG_LEFT) & ~NV_MASK_SPRITES);
    }
    nv_render(&v, NULL, s_index, NULL);
    nv_to_argb(s_index, s_bg, NV_WIDTH * NV_HEIGHT);
}

static void draw(int width, int guest_x)
{
    for (int i = 0; i < width * NV_HEIGHT; i++) {
        s_pic[i] = SENTINEL;
    }
    nw_menu_margins(&s_v, s_guest, guest_x, width, s_pic);
}

static void test_source_column(void)
{
    CHECK(nw_menu_source_column(-1) == 15);
    CHECK(nw_menu_source_column(-16) == 0);
    CHECK(nw_menu_source_column(-17) == 15);
    CHECK(nw_menu_source_column(-512) == 0);
    CHECK(nw_menu_source_column(0) == 0);
    CHECK(nw_menu_source_column(255) == 255);
    CHECK(nw_menu_source_column(256) == 240);
    CHECK(nw_menu_source_column(271) == 255);
    CHECK(nw_menu_source_column(272) == 240);
    CHECK(nw_menu_source_column(767) == 255);
    for (int gx = -600; gx < 900; gx++) {
        int c = nw_menu_source_column(gx);
        if (gx < 0) {
            CHECK(c == (gx % NW_MENU_PERIOD + NW_MENU_PERIOD) % NW_MENU_PERIOD);
        } else if (gx >= NV_WIDTH) {
            CHECK(c == NV_WIDTH - NW_MENU_PERIOD + (gx - NV_WIDTH) % NW_MENU_PERIOD);
        } else {
            CHECK(c == gx);
        }
    }
}

/* The window ladder's pictures (width, left budget: native_wide_plan.c):
 * the column left of the seam is the guest's column 15, the one right of it
 * its column 240, so the period runs on from the guest's own edge. */
static void test_ladder(void)
{
    static const int LADDER[][2] = { { 480, 112 }, { 537, 140 }, { 320, 32 }, { 310, 27 }, { 640, 192 },  { 853, 298 },
                                     { 426, 85 },  { 270, 7 },   { 445, 94 }, { 420, 82 }, { 1280, 512 }, { 256, 0 } };
    setup();
    render_guest();
    render_bg();
    for (size_t k = 0; k < sizeof LADDER / sizeof LADDER[0]; k++) {
        int width = LADDER[k][0], guest_x = LADDER[k][1];
        draw(width, guest_x);
        int written = 0, wrong = 0, touched = 0;
        for (int y = 0; y < NV_HEIGHT; y++) {
            for (int x = 0; x < width; x++) {
                int gx = x - guest_x;
                uint32_t p = s_pic[y * width + x];
                if (gx >= 0 && gx < NV_WIDTH) {
                    touched += p != SENTINEL;
                    continue;
                }
                written++;
                wrong += p != s_bg[y * NV_WIDTH + nw_menu_source_column(gx)];
            }
        }
        CHECK(written == (width - NV_WIDTH) * NV_HEIGHT);
        CHECK(wrong == 0);
        CHECK(touched == 0);
        if (guest_x > 0) {
            CHECK(s_pic[10 * width + guest_x - 1] == s_guest[10 * NV_WIDTH + 15]);
        }
        if (width - guest_x - NV_WIDTH > 0) {
            CHECK(s_pic[10 * width + guest_x + NV_WIDTH] == s_guest[10 * NV_WIDTH + 240]);
        }
    }
}

static void test_gate(void)
{
    setup();
    CHECK(nw_menu_frame(&s_v, s_ram));
    s_ram[DT_ADDR_HUD_SPLIT] = 0x40;
    CHECK(!nw_menu_frame(&s_v, s_ram));
    s_ram[DT_ADDR_HUD_SPLIT] = 0;
    s_v.segment[0].x = 0x100;
    CHECK(nw_menu_frame(&s_v, s_ram));
    s_v.segment[0].x = 0x008;
    CHECK(!nw_menu_frame(&s_v, s_ram));
    s_v.segment[0].x = 0x003;
    CHECK(!nw_menu_frame(&s_v, s_ram));
    s_v.segment[0].mask = 0;
    CHECK(nw_menu_frame(&s_v, s_ram));
    setup();
    s_v.segment_count = 2;
    s_v.segment[1] = s_v.segment[0];
    s_v.segment[1].first_line = 120;
    s_v.segment[1].x = 0x100;
    s_v.segment[1].y = 120;
    CHECK(nw_menu_frame(&s_v, s_ram));
    s_v.segment[1].x = 0x176;
    CHECK(!nw_menu_frame(&s_v, s_ram));
    s_v.segment[1].x = 0x100;
    s_v.segment[1].split_column = 100;
    s_v.segment[1].split_x = 0x105;
    CHECK(!nw_menu_frame(&s_v, s_ram));
    s_v.segment_count = 0;
    CHECK(!nw_menu_frame(&s_v, s_ram));
}

/* A sprite on the guest's edge columns stays in the guest: the margins
 * repeat the background under it. */
static void test_no_sprite(void)
{
    setup();
    s_v.oam[0] = 99;
    s_v.oam[1] = T_SPRITE;
    s_v.oam[2] = 0;
    s_v.oam[3] = 2;
    render_guest();
    render_bg();
    CHECK(s_guest[103 * NV_WIDTH + 5] != s_bg[103 * NV_WIDTH + 5]);
    draw(480, 112);
    CHECK(s_pic[103 * 480 + 112 - 16 + 5] == s_bg[103 * NV_WIDTH + 5]);
    CHECK(s_pic[103 * 480 + 112 - 32 + 5] == s_bg[103 * NV_WIDTH + 5]);
}

/* The guest hides its left 8 columns ($2001 bit 1): the margins still show
 * the border's tiles there. */
static void test_left_columns(void)
{
    setup();
    s_v.segment[0].mask = (uint8_t)(s_v.segment[0].mask & ~NV_MASK_BG_LEFT);
    render_guest();
    render_bg();
    CHECK(s_guest[50 * NV_WIDTH + 1] != s_bg[50 * NV_WIDTH + 1]);
    draw(480, 112);
    CHECK(s_pic[50 * 480 + 112 - 16 + 1] == s_bg[50 * NV_WIDTH + 1]);
}

/* The guest's colour for a palette index wins over the native palette (a
 * palette mod), so the seam stays continuous. */
static void test_guest_colour(void)
{
    setup();
    render_guest();
    uint32_t native = s_guest[30 * NV_WIDTH + 241];
    for (int i = 0; i < NV_WIDTH * NV_HEIGHT; i++) {
        if (s_guest[i] == native) {
            s_guest[i] = 0xFF00FF00u;
        }
    }
    draw(480, 112);
    CHECK(s_pic[30 * 480 + 112 + 256 + 1] == 0xFF00FF00u);
    CHECK(s_pic[30 * 480 + 112 + 256 + 17] == 0xFF00FF00u);
}

/* Two segments: the lower one on nametable 1 (the ending's reveal); each
 * line repeats its own segment's border. */
static void test_segments(void)
{
    setup();
    s_v.segment_count = 2;
    s_v.segment[1] = s_v.segment[0];
    s_v.segment[1].first_line = 120;
    s_v.segment[1].x = 0x100;
    s_v.segment[1].y = 120;
    render_guest();
    render_bg();
    draw(537, 140);
    CHECK(s_pic[60 * 537 + 139] == s_bg[60 * NV_WIDTH + 15]);
    CHECK(s_pic[200 * 537 + 139] == s_bg[200 * NV_WIDTH + 15]);
    CHECK(s_pic[60 * 537 + 139] != s_pic[200 * 537 + 139]);
}

int main(void)
{
    test_source_column();
    test_ladder();
    test_gate();
    test_no_sprite();
    test_left_columns();
    test_guest_colour();
    test_segments();
    if (failures) {
        printf("wide_menu_test: %d failure(s)\n", failures);
        return 1;
    }
    printf("wide_menu_test: ok\n");
    return 0;
}
