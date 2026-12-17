/* Unit test of the pause screen's plates and the whole-screen checks in
 * src/native/native_wide_plates.c (docs/WIDESCREEN.md "Continuity"), with no
 * game and no ROM: a made-up pause screen in a guest picture, the check that
 * it is whole, the two plates cut from it with their rounded corners, their
 * places at the purse's and the clock's, their drawing, and the HUD's
 * whole-screen check on a made-up HUD render. */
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

#define FRAME 0xFF666666u
#define TEXT  0xFFAEAEAEu
#define BACK  0xFF000000u
#define WORLD 0xFF66A1FFu

static uint32_t s_guest[NV_WIDTH * NV_HEIGHT];

static void put(int x, int y, uint32_t c)
{
    s_guest[y * NV_WIDTH + x] = c;
}

/* A box as the pause screen draws it: frame rows 10-14 and 42-46 with the
 * corners cut on the outer rows, side columns of 5 pixels. */
static void box(int x0, int x1)
{
    for (int y = 10; y <= 46; y++) {
        bool rows = y <= 14 || y >= 42;
        int cut = y == 10 || y == 46 ? 2 : y == 11 || y == 45 ? 1 : 0;
        for (int x = x0 + cut; x <= x1 - cut; x++) {
            if (rows || x < x0 + 5 || x > x1 - 5) {
                put(x, y, FRAME);
            }
        }
    }
}

static void pause_screen(void)
{
    for (int i = 0; i < NV_WIDTH * NV_HEIGHT; i++) {
        s_guest[i] = BACK;
    }
    box(9, 69);
    box(81, 245);
    put(30, 28, TEXT);
}

static void test_ready(void)
{
    pause_screen();
    CHECK(nw_plates_pause_ready(s_guest));
    put(200, NW_PLATES_EDGE_LINE, BACK);
    CHECK(!nw_plates_pause_ready(s_guest));
    pause_screen();
    put(75, NW_PLATES_EDGE_LINE, FRAME);
    CHECK(!nw_plates_pause_ready(s_guest));
    pause_screen();
    for (int x = 0; x < NV_WIDTH; x++) {
        put(x, NW_PLATES_EDGE_LINE, BACK);
    }
    CHECK(!nw_plates_pause_ready(s_guest));
}

static uint32_t px(const NwPausePlate *p, int x, int y)
{
    return p->opaque[y * NW_PAUSE_MAX_W + x] ? p->argb[y * NW_PAUSE_MAX_W + x] : 0;
}

static void test_build(void)
{
    pause_screen();
    static NwPausePlate pl[NW_PAUSE_PLATES];
    nw_plates_pause_build(s_guest, pl);
    const NwPausePlate *item = &pl[0], *items = &pl[1];
    CHECK(item->w == 64 && items->w == 168);
    CHECK(px(item, 0, 0) == 0 && px(item, 3, 1) == 0);
    CHECK(px(item, 2, 2) == 0 && px(item, 3, 2) == FRAME && px(item, 59, 2) == FRAME && px(item, 60, 2) == 0);
    CHECK(px(item, 1, 10) == FRAME && px(item, 0, 10) == 0 && px(item, 22, 20) == TEXT && px(item, 30, 20) == BACK);
    CHECK(px(items, 1, 10) == FRAME && px(items, 165, 10) == FRAME && px(items, 166, 10) == 0);
    CHECK(px(items, 80, 20) == BACK);
    CHECK(px(item, 10, NW_PAUSE_H - 1) == 0 || px(item, 10, NW_PAUSE_H - 1) == FRAME);
}

#define WIDE 537
static uint32_t s_pic[WIDE * (NW_GUEST_HEIGHT + NW_PLATES_PAD_MAX)];
static uint8_t s_front[WIDE * NW_GUEST_HEIGHT];

static void test_place_draw(void)
{
    NwPlanInput in = { 2688, 1216, 1, 1 };
    NwPlan p;
    CHECK(nw_plan(&in, &p) && p.picture_w == WIDE);
    NwPlatesLayout l;
    nw_plates_layout(&p, &l);
    int x[NW_PAUSE_PLATES], y[NW_PAUSE_PLATES];
    nw_plates_pause_place(&l, x, y);
    CHECK(x[0] == l.plate[NW_PLATE_PURSE].x - 1 && x[0] == 59);
    CHECK(x[1] == l.plate[NW_PLATE_CLOCK].x - 80 && x[1] == 309);
    CHECK(y[0] == 7 && y[1] == 7 && l.pad_top == 0);
    pause_screen();
    static NwPausePlate pl[NW_PAUSE_PLATES];
    nw_plates_pause_build(s_guest, pl);
    for (size_t i = 0; i < sizeof s_pic / sizeof s_pic[0]; i++) {
        s_pic[i] = WORLD;
    }
    memset(s_front, 0, sizeof s_front);
    s_front[(7 + 20) * WIDE + 59 + 22] = 1;
    CHECK(nw_plates_pause_draw(&l, pl, s_pic, WIDE, s_front) > 0);
    CHECK(s_pic[(7 + 2) * WIDE + 59 + 3] == FRAME && s_pic[(7 + 2) * WIDE + 59 + 2] == WORLD);
    CHECK(s_pic[(7 + 20) * WIDE + 59 + 22] == WORLD && s_pic[(7 + 20) * WIDE + 59 + 30] == BACK);
    CHECK(s_pic[(7 + 10) * WIDE + 309 + 165] == FRAME && s_pic[(7 + 10) * WIDE + 309 + 166] == WORLD);
    CHECK(s_pic[(7 + 10) * WIDE + 200] == WORLD);
}

static void test_hud_ready(void)
{
    static NwHudSource s;
    memset(&s, 0, sizeof s);
    for (int x = 9; x <= 101; x++) {
        s.ink[NW_PLATES_EDGE_LINE * NV_WIDTH + x] = NW_HUD_INK_BACKGROUND;
    }
    for (int x = 161; x <= 245; x++) {
        s.ink[NW_PLATES_EDGE_LINE * NV_WIDTH + x] = NW_HUD_INK_BACKGROUND;
    }
    CHECK(nw_plates_hud_ready(&s));
    s.ink[NW_PLATES_EDGE_LINE * NV_WIDTH + 75] = NW_HUD_INK_NONE;
    CHECK(!nw_plates_hud_ready(&s));
    s.ink[NW_PLATES_EDGE_LINE * NV_WIDTH + 75] = NW_HUD_INK_SPRITE;
    CHECK(!nw_plates_hud_ready(&s));
}

int main(void)
{
    test_ready();
    test_build();
    test_place_draw();
    test_hud_ready();
    if (failures) {
        printf("wide_pause_test: %d failure(s)\n", failures);
        return 1;
    }
    printf("wide_pause_test: ok\n");
    return 0;
}
