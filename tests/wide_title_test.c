/* Unit test of src/native/native_wide_title.c: the title's Widescreen
 * picture on made-up data, no game and no ROM: the layout over the window
 * ladder of the brief (piles and clouds by guest column), its rules over
 * every picture width (whole piles in the picture and clear of each other,
 * nothing over the logo or the menu, clouds in the upper margins), the
 * piles' tiles, the tiles read through made-up CHR lists (the last record
 * wins, a missing page or list refuses, a made-up ROM does not verify), the
 * title's palette gate, the fade rule and level, and the drawing: the
 * guest's rows 0-151 never written, rows 152-239 and every margin pixel
 * drawn, the wall, the fade, emphasis, the guest's own colour for an index
 * (a palette mod), no margin and a blank screen refused. */
#include "native/native_wide_title.h"

#include "native/native_wide_plan.h"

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

#define MAX_W     1280
#define SENTINEL  0x12345678u
#define PRG_SIZE  0x20000
#define PRG_FIXED (PRG_SIZE - 0x4000)

static NvVideo s_v;
static uint8_t s_ram[0x800];
static uint8_t s_prg[PRG_SIZE];
static uint16_t s_index[NV_WIDTH * NV_HEIGHT];
static uint32_t s_guest[NV_WIDTH * NV_HEIGHT];
static uint32_t s_pic[MAX_W * NV_HEIGHT];
static NwTitleArt s_art;

static NwPlan plan_of(int w, int h)
{
    NwPlanInput in = { w, h, 1, 1 };
    NwPlan p;
    nw_plan(&in, &p);
    return p;
}

static bool has_pile(const NwTitleLayout *l, int column, int kind)
{
    for (int i = 0; i < l->pile_count; i++) {
        if (l->pile[i].column == column && l->pile[i].kind == kind) {
            return true;
        }
    }
    return false;
}

static void test_ladder(void)
{
    static const struct {
        int w, h, piles, clouds;
        int column[10], kind[10];
    } CASES[] = {
        { 1240, 1080, 2, 0, { -3, 27 }, { NW_TITLE_TINY, NW_TITLE_SMALL } },
        { 1440, 1080, 2, 0, { -3, 27 }, { NW_TITLE_TINY, NW_TITLE_SMALL } },
        { 1920, 1080, 3, 3, { -13, 28, 41 }, { NW_TITLE_BIG, NW_TITLE_MED, NW_TITLE_TINY } },
        { 2688, 1216, 3, 4, { -13, 28, 41 }, { NW_TITLE_BIG, NW_TITLE_MED, NW_TITLE_TINY } },
        { 3440, 1440, 3, 4, { -13, 28, 41 }, { NW_TITLE_BIG, NW_TITLE_MED, NW_TITLE_TINY } },
        { 2560,
          1080,
          5,
          6,
          { -13, -23, 28, 41, 47 },
          { NW_TITLE_BIG, NW_TITLE_SMALL, NW_TITLE_MED, NW_TITLE_TINY, NW_TITLE_SMALL } },
        { 5120,
          1440,
          6,
          8,
          { -13, -23, -36, 28, 41, 47 },
          { NW_TITLE_BIG, NW_TITLE_SMALL, NW_TITLE_MED, NW_TITLE_MED, NW_TITLE_TINY, NW_TITLE_SMALL } },
        { 3840,
          1080,
          8,
          10,
          { -13, -23, -36, -41, 28, 41, 47, 58 },
          { NW_TITLE_BIG, NW_TITLE_SMALL, NW_TITLE_MED, NW_TITLE_TINY, NW_TITLE_MED, NW_TITLE_TINY, NW_TITLE_SMALL,
            NW_TITLE_BIG } },
        { 7680, 1080, 10, 14, { -13, -60, 78, 58 }, { NW_TITLE_BIG, NW_TITLE_BIG, NW_TITLE_MED, NW_TITLE_BIG } },
        { 1024, 960, 0, 0, { 0 }, { 0 } },
    };

    for (size_t i = 0; i < sizeof CASES / sizeof CASES[0]; i++) {
        NwPlan p = plan_of(CASES[i].w, CASES[i].h);
        NwTitleLayout l;
        nw_title_layout(p.picture_w, p.budget_left, &l);
        CHECK(l.pile_count == CASES[i].piles);
        CHECK(l.cloud_count == CASES[i].clouds);
        for (int k = 0; k < CASES[i].piles && k < 10 && (k < 4 || CASES[i].w != 7680); k++) {
            CHECK(has_pile(&l, CASES[i].column[k], CASES[i].kind[k]));
        }
    }
    NwPlanInput tall = { 1920, 1080, 8, 7 };
    NwPlan p;
    nw_plan(&tall, &p);
    NwTitleLayout l;
    nw_title_layout(p.picture_w, p.budget_left, &l);
    CHECK(p.picture_w > NV_WIDTH && l.pile_count > 0);
    nw_title_layout(NV_WIDTH, 0, &l);
    CHECK(l.pile_count == 0 && l.cloud_count == 0);
}

/* The rules over every picture width the solver can give. */
static void test_rules(void)
{
    int bad_fit = 0, bad_gap = 0, bad_menu = 0, bad_cloud = 0;
    for (int width = NV_WIDTH + 1; width <= NV_WIDTH + 2 * NW_MAX_MARGIN; width++) {
        int extra = width - NV_WIDTH, guest_x = extra / 2;
        NwTitleLayout l;
        nw_title_layout(width, guest_x, &l);
        for (int i = 0; i < l.pile_count; i++) {
            int a = l.pile[i].column, w = nw_title_pile_width(l.pile[i].kind), h = nw_title_pile_height(l.pile[i].kind);
            bad_fit += guest_x + 8 * a < 0 || guest_x + 8 * (a + w) > width;
            for (int j = 0; j < l.pile_count; j++) {
                int b = l.pile[j].column, v = nw_title_pile_width(l.pile[j].kind);
                bad_gap += j != i && a < b + v + 1 && b < a + w + 1;
            }
            for (int r = 0; r < h; r++) {
                for (int c = 0; c < w; c++) {
                    int row = NW_TITLE_WALL_ROW - h + r, col = a + c;
                    bool tile = nw_title_pile_tile(l.pile[i].kind, c, r) != 0;
                    bad_menu += tile && row * 8 < NW_TITLE_KEEP_ROWS && col >= 0 && col < 32;
                }
            }
        }
        for (int i = 0; i < l.cloud_count; i++) {
            const NwTitleCloud *c = &l.cloud[i];
            int w = 2 * c->pairs;
            bool beside = c->column + w <= -3 || c->column >= 35;
            bool whole = guest_x + 8 * c->column >= 0 && guest_x + 8 * (c->column + w) <= width;
            bad_cloud += !beside || !whole || c->row < 3 || c->row + 3 > 15;
        }
    }
    CHECK(bad_fit == 0);
    CHECK(bad_gap == 0);
    CHECK(bad_menu == 0);
    CHECK(bad_cloud == 0);
}

static void test_piles(void)
{
    static const uint8_t BIG_ROW5[16] = { 0xB4, 0xB6, 0xB5, 0xB6, 0xB8, 0xB9, 0xB8, 0xB9,
                                          0xB5, 0xB6, 0xB8, 0xB9, 0xB5, 0xB6, 0xB5, 0xB7 };
    static const uint8_t BIG_ROW0[16] = { 0, 0, 0, 0, 0, 0xA5, 0xA6, 0xB4, 0xB6, 0xB7, 0, 0, 0, 0, 0, 0 };
    for (int c = 0; c < 16; c++) {
        CHECK(nw_title_pile_tile(NW_TITLE_BIG, c, 5) == BIG_ROW5[c]);
        CHECK(nw_title_pile_tile(NW_TITLE_BIG, c, 0) == BIG_ROW0[c]);
    }
    CHECK(nw_title_pile_tile(NW_TITLE_BIG, 13, 3) == 0xA7);
    CHECK(nw_title_pile_width(NW_TITLE_MED) == 12 && nw_title_pile_height(NW_TITLE_MED) == 5);
    CHECK(nw_title_pile_width(NW_TITLE_SMALL) == 8 && nw_title_pile_height(NW_TITLE_SMALL) == 4);
    CHECK(nw_title_pile_width(NW_TITLE_TINY) == 4 && nw_title_pile_height(NW_TITLE_TINY) == 2);
    for (int k = 0; k < NW_TITLE_PILE_KINDS; k++) {
        int h = nw_title_pile_height(k), w = nw_title_pile_width(k);
        CHECK(nw_title_pile_tile(k, 0, h - 1) == 0xB4);
        CHECK(nw_title_pile_tile(k, w - 1, h - 1) == 0xB7);
        for (int r = 0; r < h; r++) {
            for (int c = 0; c < w; c++) {
                uint8_t t = nw_title_pile_tile(k, c, r);
                CHECK(t == 0 || nw_title_tile_index(t) >= 0);
            }
        }
    }
    CHECK(nw_title_tile_index(0xD6) >= 0 && nw_title_tile_index(0x25) >= 0 && nw_title_tile_index(0x24) < 0);
}

static void put_fixed(unsigned addr, uint8_t v)
{
    s_prg[PRG_FIXED + (addr - 0xC000u)] = v;
}

/* A made-up PRG: list 9 (the ending, through $E121) and list 8 (the sky),
 * records of bank 2 whose tiles hold their own number. */
static void make_prg(void)
{
    memset(s_prg, 0, sizeof s_prg);
    put_fixed(DT_DATA_ENDING_CHR, 9);
    put_fixed(DT_TABLE_CHR_LIST_LO + 9, 0x00);
    put_fixed(DT_TABLE_CHR_LIST_HI + 9, 0xF0);
    put_fixed(DT_TABLE_CHR_LIST_LO + 8, 0x20);
    put_fixed(DT_TABLE_CHR_LIST_HI + 8, 0xF0);
    static const uint8_t END_LIST[] = { 0x2F, 0x80, 0x10, 0x20, 0x90, 0x1A, 0xFF };
    static const uint8_t SKY_LIST[] = { 0x2F, 0x80, 0x10, 0xFF };
    memcpy(&s_prg[PRG_FIXED + 0x3000], END_LIST, sizeof END_LIST);
    memcpy(&s_prg[PRG_FIXED + 0x3020], SKY_LIST, sizeof SKY_LIST);
    for (int t = 0; t < 256; t++) {
        memset(&s_prg[2 * 0x4000 + 0x0000 + t * 16], t, 16);
    }
    memset(&s_prg[2 * 0x4000 + 0x1000], 0xEE, 0x100);
}

static void test_read(void)
{
    make_prg();
    CHECK(nw_title_art_read(s_prg, sizeof s_prg, &s_art));
    CHECK(s_art.pattern[nw_title_tile_index(0xD6)][0] == 0xD6);
    CHECK(s_art.pattern[nw_title_tile_index(0x25)][15] == 0x25);
    CHECK(s_art.pattern[nw_title_tile_index(0xA5)][3] == 0xEE);
    CHECK(s_art.pattern[nw_title_tile_index(0xAE)][3] == 0xAE);
    CHECK(!nw_title_art_verify(&s_art));
    CHECK(nw_title_art(s_prg, sizeof s_prg) == NULL);
    put_fixed(0xF020, 0x20);
    CHECK(!nw_title_art_read(s_prg, sizeof s_prg, &s_art));
    make_prg();
    put_fixed(DT_TABLE_CHR_LIST_HI + 9, 0x90);
    CHECK(!nw_title_art_read(s_prg, sizeof s_prg, &s_art));
    make_prg();
    put_fixed(DT_DATA_ENDING_CHR, 40);
    CHECK(!nw_title_art_read(s_prg, sizeof s_prg, &s_art));
    make_prg();
    put_fixed(0xF000, 0xEF);
    CHECK(!nw_title_art_read(s_prg, sizeof s_prg, &s_art));
    CHECK(!nw_title_art_read(s_prg, 0x3FFF, &s_art));
}

static const uint8_t TITLE_BG[16] = { 0x0F, 0x10, 0x20, 0x0F, 0x0F, 0x16, 0x26, 0x0F,
                                      0x0F, 0x27, 0x26, 0x0F, 0x0F, 0x0F, 0x29, 0x0F };

static void title_ram(void)
{
    memset(s_ram, 0, sizeof s_ram);
    memcpy(&s_ram[DT_ADDR_PALETTE], TITLE_BG, sizeof TITLE_BG);
    s_ram[DT_ADDR_PALETTE + 0x10] = 0x11;
    s_ram[DT_ADDR_PALETTE + 0x1A] = 0x2C;
    s_ram[DT_ADDR_PALETTE + 0x1E] = 0x20;
    s_ram[DT_ADDR_PALETTE + 0x1F] = 0x2C;
}

static void test_screen(void)
{
    make_prg();
    for (int i = 0; i < 16; i++) {
        put_fixed((unsigned)(DT_DATA_PALETTES + 0x60 + i), TITLE_BG[i]);
    }
    title_ram();
    CHECK(nw_title_screen(s_ram, s_prg, sizeof s_prg));
    s_ram[DT_ADDR_PALETTE + 5] = 0x17;
    CHECK(!nw_title_screen(s_ram, s_prg, sizeof s_prg));
    title_ram();
    s_ram[DT_ADDR_PALETTE + 0x1E] = 0x30;
    CHECK(!nw_title_screen(s_ram, s_prg, sizeof s_prg));
    title_ram();
    CHECK(!nw_title_screen(s_ram, s_prg, 0));
}

/* The title's palette shown at fade level `level`. */
static void video_at(int level)
{
    memset(&s_v, 0, sizeof s_v);
    s_v.mirroring = NV_MIRROR_VERTICAL;
    for (int i = 0; i < 16; i++) {
        s_v.palette[i] = nw_title_faded(TITLE_BG[i], level);
    }
    s_v.palette[0] = nw_title_faded(0x11, level);
    s_v.segment_count = 1;
    s_v.segment[0] = (NvSegment){ 0, NV_CTRL_BG_1000, NV_MASK_BG | NV_MASK_BG_LEFT, 0, 0, NV_NO_SPLIT, 0, 0 };
}

static void test_fade(void)
{
    CHECK(nw_title_faded(0x11, 0x10) == 0x01);
    CHECK(nw_title_faded(0x11, 0x20) == 0x0F);
    CHECK(nw_title_faded(0x27, 0x20) == 0x07);
    CHECK(nw_title_faded(0x20, 0x20) == 0x00);
    CHECK(nw_title_faded(0x16, 0x00) == 0x16);
    title_ram();
    for (int level = 0; level <= 0x30; level += 0x10) {
        video_at(level);
        CHECK(nw_title_fade(&s_v, s_ram) == level);
    }
    video_at(0x40);
    CHECK(nw_title_fade(&s_v, s_ram) == 0x30);
    video_at(0x10);
    s_v.palette[9] = 0x30;
    CHECK(nw_title_fade(&s_v, s_ram) == 0x10);
}

/* Made-up art: pile and cloud tiles colour 1 with a colour-0 column 0,
 * the wall colour 2. */
static void make_art(void)
{
    memset(&s_art, 0, sizeof s_art);
    for (int i = 0; i < NW_TITLE_TILES; i++) {
        bool wall = i == nw_title_tile_index(0xD6) || i == nw_title_tile_index(0xD7);
        for (int r = 0; r < 8; r++) {
            s_art.pattern[i][r] = wall ? 0x00 : 0x7F;
            s_art.pattern[i][r + 8] = wall ? 0xFF : 0x00;
        }
    }
}

static void guest_native(void)
{
    nv_render(&s_v, NULL, s_index, NULL);
    nv_to_argb(s_index, s_guest, NV_WIDTH * NV_HEIGHT);
}

static bool draw(int width, int guest_x)
{
    for (int i = 0; i < width * NV_HEIGHT; i++) {
        s_pic[i] = SENTINEL;
    }
    return nw_title_draw(&s_v, s_ram, &s_art, s_guest, guest_x, width, s_pic);
}

static void test_draw(void)
{
    const uint32_t *native = nv_palette_argb();
    make_art();
    title_ram();
    video_at(0);
    guest_native();
    NwPlan p = plan_of(1920, 1080);
    int width = p.picture_w, gx = p.budget_left;
    CHECK(draw(width, gx));
    int kept = 0, unset = 0;
    for (int y = 0; y < NV_HEIGHT; y++) {
        for (int x = 0; x < width; x++) {
            bool guest = x >= gx && x < gx + NV_WIDTH && y < NW_TITLE_KEEP_ROWS;
            kept += guest && s_pic[y * width + x] != SENTINEL;
            unset += !guest && s_pic[y * width + x] == SENTINEL;
        }
    }
    CHECK(kept == 0);
    CHECK(unset == 0);
    CHECK(s_pic[200 * width + 0] == native[0x27]);
    CHECK(s_pic[200 * width + gx + 128] == native[0x27]);
    CHECK(s_pic[239 * width + width - 1] == native[0x27]);
    CHECK(s_pic[160 * width + gx + 128] == native[0x11]);
    CHECK(s_pic[10 * width + 0] == native[0x11]);
    CHECK(s_pic[23 * 8 * width + gx - 13 * 8 + 1] == native[0x27]);
    CHECK(s_pic[23 * 8 * width + gx - 13 * 8] == native[0x11]);
    CHECK(s_pic[(6 * 8 + 2) * width + gx - 8 * 8 + 3] == native[0x21]);

    video_at(0x10);
    guest_native();
    CHECK(draw(width, gx));
    CHECK(s_pic[10 * width + 0] == native[0x01]);
    CHECK(s_pic[200 * width + 0] == native[0x17]);
    video_at(0x40);
    guest_native();
    CHECK(draw(width, gx));
    CHECK(s_pic[10 * width + 0] == native[0x0F]);
    CHECK(s_pic[200 * width + gx + 10] == native[0x0F]);

    video_at(0);
    s_v.segment[0].mask = (uint8_t)(s_v.segment[0].mask | 0x20);
    guest_native();
    CHECK(draw(width, gx));
    CHECK(s_pic[10 * width + 0] == native[0x11 | 1 << 6]);

    video_at(0);
    guest_native();
    for (int i = 0; i < NV_WIDTH * NV_HEIGHT; i++) {
        s_guest[i] = 0xFF010203u;
    }
    CHECK(draw(width, gx));
    CHECK(s_pic[10 * width + 0] == 0xFF010203u);
    CHECK(s_pic[200 * width + 0] == native[0x27]);

    video_at(0);
    guest_native();
    CHECK(!draw(NV_WIDTH, 0));
    CHECK(s_pic[200 * NV_WIDTH + 10] == SENTINEL);
    s_v.segment_count = 2;
    s_v.segment[1] = s_v.segment[0];
    s_v.segment[1].first_line = 100;
    s_v.segment[1].mask = 0;
    CHECK(!draw(width, gx));
    CHECK(s_pic[10 * width + 0] == SENTINEL);
}

int main(void)
{
    test_ladder();
    test_rules();
    test_piles();
    test_read();
    test_screen();
    test_fade();
    test_draw();
    if (failures) {
        printf("wide_title_test: %d failure(s)\n", failures);
        return 1;
    }
    printf("wide_title_test: ok\n");
    return 0;
}
