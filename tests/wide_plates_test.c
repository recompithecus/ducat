/* Unit test of src/native/native_wide_plates.c: the HUD setting's plates with
 * no game and no ROM. The layout over the window ladder of the Compact
 * brief (docs/WIDESCREEN.md "HUD modes") and one step either side of its
 * thresholds, the share of the picture the plates cover, the plates cut
 * from a made-up HUD render (rows dropped, notches straightened, P.n
 * placed), and their drawing: rows above the picture, the window's edges,
 * gameplay pixels in front. */
#include "native/native_wide_plates.h"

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

static NwPlan plan(int w, int h, int num, int den)
{
    NwPlanInput in = { w, h, num, den };
    NwPlan p;
    CHECK(nw_plan(&in, &p));
    return p;
}

typedef struct {
    int w, h;
    int picture_w, field_x, field_w;
    int purse_x, clock_x, y, pad;
} Shape;

/* The brief's ladder and the off-ladder sizes. The brief guessed plate
 * widths of 98 and 90; the game's own boxes are 93 and 87 wide, so its clock
 * columns are 3 more here. */
static const Shape LADDER[] = {
    { 640, 480, 320, 0, 320, 8, 225, 8, 0 },       { 1240, 1080, 310, 0, 310, 8, 215, -7, 7 },
    { 1600, 1200, 320, 0, 320, 8, 225, 8, 0 },     { 1080, 1920, 270, 0, 270, 8, 175, -40, 40 },
    { 1920, 1080, 480, 0, 480, 8, 385, -7, 7 },    { 2688, 1216, 537, 52, 432, 60, 389, 7, 0 },
    { 2560, 1080, 640, 80, 480, 88, 465, -7, 7 },  { 3440, 1440, 573, 73, 426, 81, 404, 8, 0 },
    { 5120, 1440, 853, 213, 426, 221, 544, 8, 0 }, { 3840, 2160, 426, 0, 426, 8, 331, 8, 0 },
    { 1337, 777, 445, 0, 445, 8, 350, -1, 1 },
};

static void test_ladder(void)
{
    for (size_t i = 0; i < sizeof LADDER / sizeof LADDER[0]; i++) {
        const Shape *s = &LADDER[i];
        NwPlan p = plan(s->w, s->h, 1, 1);
        NwPlatesLayout l;
        nw_plates_layout(&p, &l);
        const NwPlateRect *a = &l.plate[NW_PLATE_PURSE], *b = &l.plate[NW_PLATE_CLOCK];
        bool ok = p.picture_w == s->picture_w && l.field_x == s->field_x && l.field_w == s->field_w &&
                  a->x == s->purse_x && b->x == s->clock_x && a->y == s->y && b->y == s->y && l.pad_top == s->pad;
        if (!ok) {
            printf("  %dx%d: picture %d field %d+%d purse %d clock %d y %d pad %d\n", s->w, s->h, p.picture_w,
                   l.field_x, l.field_w, a->x, b->x, a->y, l.pad_top);
        }
        CHECK(ok);
        unsigned both = NW_PLATE_BIT(NW_PLATE_PURSE) | NW_PLATE_BIT(NW_PLATE_CLOCK);
        CHECK(nw_plates_cover_permille(&l, &p, both) <= 100);
        CHECK(a->x + a->w + NW_PLATE_INSET <= b->x);
        CHECK(a->x >= 0 && b->x + b->w <= p.picture_w && a->y >= -l.pad_top && l.pad_top <= NW_PLATES_PAD_MAX);
    }
}

/* Height decides the row: on black from 40 black canvas rows, with the full
 * gap from 48 (a window 1100 wide keeps k 4); width decides the spread: the field is the picture up to
 * 16:9 of the canvas's height. */
static void test_thresholds(void)
{
    NwPlatesLayout l;
    NwPlan p = plan(1100, 960 + 2 * 4 * 39, 1, 1);
    nw_plates_layout(&p, &l);
    CHECK(p.scale == 4 && l.plate[NW_PLATE_PURSE].y == 8 - 39 && l.plate[NW_PLATE_PURSE].y + NW_PLATE_H == 1);
    p = plan(1100, 960 + 2 * 4 * 40, 1, 1);
    nw_plates_layout(&p, &l);
    CHECK(l.plate[NW_PLATE_PURSE].y + NW_PLATE_H == 0);
    CHECK(nw_plates_cover_permille(&l, &p, NW_PLATE_BIT(NW_PLATE_PURSE) | NW_PLATE_BIT(NW_PLATE_CLOCK)) == 0);
    p = plan(1100, 960 + 2 * 4 * 48, 1, 1);
    nw_plates_layout(&p, &l);
    CHECK(l.plate[NW_PLATE_PURSE].y == -40 && l.pad_top == 40);
    p = plan(1100, 960 + 2 * 4 * 49, 1, 1);
    nw_plates_layout(&p, &l);
    CHECK(l.plate[NW_PLATE_PURSE].y == -40 && l.pad_top == 40);
    p = plan(4 * 480, 4 * 270, 1, 1);
    nw_plates_layout(&p, &l);
    CHECK(l.field_w == 480 && l.field_x == 0);
    p = plan(4 * 481, 4 * 270, 1, 1);
    nw_plates_layout(&p, &l);
    CHECK(p.picture_w == 481 && l.field_w == 480 && l.field_x == 0);
    p = plan(4 * 482, 4 * 270, 1, 1);
    nw_plates_layout(&p, &l);
    CHECK(p.picture_w == 482 && l.field_w == 480 && l.field_x == 1);
    p = plan(1920, 1080, 8, 7);
    nw_plates_layout(&p, &l);
    CHECK(p.picture_w == 420 && l.field_w == 420 && l.plate[NW_PLATE_CLOCK].x == 420 - 8 - NW_PLATE_CLOCK_W);
    p = plan(300, 100, 1, 1);
    nw_plates_layout(&p, &l);
    CHECK(l.field_w == 3 * NW_PLATE_INSET + NW_PLATE_PURSE_W + NW_PLATE_CLOCK_W && l.plate[NW_PLATE_PURSE].y == 8);
}

static NwHudSource s_src;

static void ink(int x, int y, NwHudInk k, uint32_t c)
{
    s_src.ink[y * NV_WIDTH + x] = (uint8_t)k;
    s_src.argb[y * NV_WIDTH + x] = c;
}

#define FRAME 0xFF666666u
#define TEXT  0xFFAEAEAEu
#define DOT   0xFFC63500u
#define WHITE 0xFFFFFFFFu
#define BACK  0xFF000000u
#define WORLD 0xFF66A1FFu

/* Two boxes as the game draws them: a frame on lines 10-45 from column x0
 * to x1, each box's notch (columns n0-n1, lines 17-40) drawn as frame ink. */
static void box(int x0, int x1, int n0, int n1)
{
    for (int y = 10; y <= 45; y++) {
        ink(x0 + (y == 10 || y == 45), y, NW_HUD_INK_BACKGROUND, FRAME);
        ink(x1 - (y == 10 || y == 45), y, NW_HUD_INK_BACKGROUND, FRAME);
    }
    for (int x = x0 + 1; x < x1; x++) {
        ink(x, 10, NW_HUD_INK_BACKGROUND, FRAME);
        ink(x, 45, NW_HUD_INK_BACKGROUND, FRAME);
    }
    for (int y = 17; y <= 40; y++) {
        for (int x = n0; x <= n1; x++) {
            ink(x, y, NW_HUD_INK_BACKGROUND, FRAME);
        }
    }
}

static void source(void)
{
    memset(&s_src, 0, sizeof s_src);
    for (int i = 0; i < NW_HUD_SOURCE_LINES * NV_WIDTH; i++) {
        s_src.argb[i] = BACK;
    }
    s_src.open = true;
    box(9, 101, 89, 95);
    box(161, 247, 167, 173);
    ink(24, 16, NW_HUD_INK_BACKGROUND, TEXT);  /* $ */
    ink(24, 33, NW_HUD_INK_BACKGROUND, TEXT);  /* HP */
    ink(48, 34, NW_HUD_INK_SPRITE, DOT);       /* the first dot */
    ink(90, 34, NW_HUD_INK_SPRITE, DOT);       /* the sixth dot, over the notch */
    ink(48, 40, NW_HUD_INK_SPRITE, DOT);       /* the dots' last line */
    ink(30, 28, NW_HUD_INK_BACKGROUND, TEXT);  /* on the dropped row */
    ink(178, 26, NW_HUD_INK_SPRITE, WHITE);    /* TIME's T */
    ink(210, 32, NW_HUD_INK_BACKGROUND, TEXT); /* the bottom line of TIME's digits */
    ink(200, 18, NW_HUD_INK_SPRITE, WHITE);    /* on the clock's dropped row */
    ink(120, 34, NW_HUD_INK_SPRITE, WHITE);    /* P of P.n */
    ink(112, 17, NW_HUD_INK_BACKGROUND, TEXT); /* TOTAL: on no plate */
}

static uint32_t px(const NwPlate *p, int x, int y)
{
    return p->opaque[y * NW_PLATE_MAX_W + x] ? p->argb[y * NW_PLATE_MAX_W + x] : 0;
}

static void test_build(void)
{
    source();
    static NwPlate pl[NW_PLATES];
    nw_plates_build(&s_src, pl, true);
    const NwPlate *purse = &pl[NW_PLATE_PURSE], *clock = &pl[NW_PLATE_CLOCK];
    CHECK(purse->w == 93 && clock->w == 87);
    CHECK(px(purse, 0, 0) == 0 && px(purse, 0, 1) == 0);
    CHECK(px(purse, 1, 2) == FRAME && px(purse, 0, 2) == 0 && px(purse, 92, 2) == 0);
    CHECK(px(purse, 15, 8) == TEXT && px(purse, 15, 17) == TEXT);
    CHECK(px(purse, 39, 18) == DOT && px(purse, 39, 24) == DOT && px(purse, 81, 18) == DOT);
    CHECK(px(purse, 82, 18) == BACK && px(purse, 82, 12) == BACK && px(purse, 92, 12) == FRAME);
    for (int py = 0; py < NW_PLATE_H; py++) {
        CHECK(px(purse, 21, py) != TEXT);
    }
    CHECK(px(purse, 1, 29) == FRAME && px(purse, 0, 29) == 0 && px(purse, 1, 30) == 0 && px(purse, 1, 31) == 0);
    CHECK(px(clock, 17, 10) == WHITE && px(clock, 17, 18) == WHITE);
    CHECK(px(clock, 6, 10) == BACK && px(clock, 0, 10) == FRAME);
    for (int py = 0; py < NW_PLATE_H; py++) {
        CHECK(px(clock, 39, py) != WHITE);
    }
    for (int py = 0; py < NW_PLATE_H; py++) {
        for (int x = 0; x < NW_PLATE_MAX_W; x++) {
            CHECK(px(purse, x, py) != TEXT || (x == 15 && (py == 8 || py == 17)));
        }
    }
}

/* The time off: the clock is the lives box, 57 wide: the TIME box's first
 * and last 17 columns, its text rows the box's line 16 (no T, no digits,
 * nothing of row 2), P.n centred in it (P at plate column 16, line 13 from
 * column 120, line 34);
 * the purse is unchanged. */
static void test_build_time_off(void)
{
    source();
    static NwPlate on[NW_PLATES], off[NW_PLATES];
    nw_plates_build(&s_src, on, true);
    nw_plates_build(&s_src, off, false);
    const NwPlate *clock = &off[NW_PLATE_CLOCK], *full = &on[NW_PLATE_CLOCK];
    CHECK(!memcmp(&on[NW_PLATE_PURSE], &off[NW_PLATE_PURSE], sizeof on[0]));
    CHECK(clock->w == NW_PLATE_LIVES_W && NW_PLATE_LIVES_W == 57);
    CHECK(px(clock, 16, 13) == WHITE);
    for (int py = 0; py < NW_PLATE_H; py++) {
        for (int x = 0; x < NW_PLATE_MAX_W; x++) {
            CHECK(px(clock, x, py) != WHITE || (x == 16 && py == 13));
            CHECK(px(clock, x, py) != TEXT);
            CHECK(x < clock->w || !clock->opaque[py * NW_PLATE_MAX_W + x]);
        }
    }
    for (int py = 8; py < 24; py++) {
        CHECK(px(clock, 0, py) == FRAME && px(clock, 56, py) == FRAME && px(clock, 55, py) == BACK);
        CHECK(px(clock, 6, py) == BACK && px(clock, 39, py) == BACK);
    }
    for (int py = 0; py < NW_PLATE_H; py++) {
        if (py >= 8 && py < 24) {
            continue;
        }
        for (int x = 0; x < clock->w; x++) {
            int from = x < 40 ? x : x + NW_PLATE_CLOCK_W - NW_PLATE_LIVES_W;
            CHECK(px(clock, x, py) == px(full, from, py));
        }
    }
}

#define WIDE 480
static uint32_t s_pic[WIDE * (NW_GUEST_HEIGHT + NW_PLATES_PAD_MAX)];
static uint8_t s_front[WIDE * NW_GUEST_HEIGHT];

static void test_draw(void)
{
    source();
    static NwPlate pl[NW_PLATES];
    nw_plates_build(&s_src, pl, true);
    NwPlan p = plan(1920, 1080, 1, 1);
    NwPlatesLayout l;
    nw_plates_layout(&p, &l);
    for (size_t i = 0; i < sizeof s_pic / sizeof s_pic[0]; i++) {
        s_pic[i] = WORLD;
    }
    memset(s_front, 0, sizeof s_front);
    s_front[0 * WIDE + 8 + 15] = 1;
    unsigned shown = NW_PLATE_BIT(NW_PLATE_PURSE) | NW_PLATE_BIT(NW_PLATE_CLOCK);
    long n = nw_plates_draw(&l, pl, shown, s_pic, WIDE, s_front);
    CHECK(n > 0);
    int pad = l.pad_top;
    CHECK(pad == 7);
    CHECK(s_pic[(-7 + 2 + pad) * WIDE + 9] == FRAME && s_pic[(-7 + 2 + pad) * WIDE + 8] == WORLD);
    CHECK(s_pic[(1 + pad) * WIDE + 8 + 15] == TEXT);
    CHECK(s_pic[(0 + pad) * WIDE + 8 + 15] == WORLD);
    CHECK(s_pic[(3 + pad) * WIDE + 385 + 17] == WHITE);
    CHECK(s_pic[(10 + pad) * WIDE + 240] == WORLD);
    l.plate[NW_PLATE_CLOCK].x = WIDE - 10;
    for (size_t i = 0; i < sizeof s_pic / sizeof s_pic[0]; i++) {
        s_pic[i] = WORLD;
    }
    nw_plates_draw(&l, pl, NW_PLATE_BIT(NW_PLATE_CLOCK), s_pic, WIDE, NULL);
    CHECK(s_pic[(-4 + pad) * WIDE + WIDE - 10] == FRAME && s_pic[(-4 + pad) * WIDE + WIDE - 11] == WORLD);
    for (size_t i = 0; i < sizeof s_pic / sizeof s_pic[0]; i++) {
        s_pic[i] = WORLD;
    }
    l.plate[NW_PLATE_CLOCK].y = -40;
    CHECK(nw_plates_draw(&l, pl, NW_PLATE_BIT(NW_PLATE_CLOCK), s_pic, WIDE, NULL) == 0);
    l.plate[NW_PLATE_CLOCK].y = NW_GUEST_HEIGHT;
    CHECK(nw_plates_draw(&l, pl, NW_PLATE_BIT(NW_PLATE_CLOCK), s_pic, WIDE, NULL) == 0);
}

/* The lives box draws at the clock's right edge. */
static void test_draw_time_off(void)
{
    source();
    static NwPlate pl[NW_PLATES];
    nw_plates_build(&s_src, pl, false);
    NwPlan p = plan(1920, 1080, 1, 1);
    NwPlatesLayout l;
    nw_plates_layout(&p, &l);
    for (size_t i = 0; i < sizeof s_pic / sizeof s_pic[0]; i++) {
        s_pic[i] = WORLD;
    }
    nw_plates_draw(&l, pl, NW_PLATE_BIT(NW_PLATE_CLOCK), s_pic, WIDE, NULL);
    int pad = l.pad_top, x0 = 385 + NW_PLATE_CLOCK_W - NW_PLATE_LIVES_W;
    CHECK(s_pic[(-7 + 13 + pad) * WIDE + x0 + 16] == WHITE);
    CHECK(s_pic[(-7 + 14 + pad) * WIDE + x0] == FRAME && s_pic[(-7 + 14 + pad) * WIDE + x0 - 1] == WORLD);
    CHECK(s_pic[(-7 + 14 + pad) * WIDE + 385 + 86] == FRAME && s_pic[(-7 + 14 + pad) * WIDE + 385 + 87] == WORLD);
}

int main(void)
{
    test_ladder();
    test_thresholds();
    test_build();
    test_build_time_off();
    test_draw();
    test_draw_time_off();
    if (failures) {
        printf("wide_plates_test: %d failure(s)\n", failures);
        return 1;
    }
    printf("wide_plates_test: ok\n");
    return 0;
}
