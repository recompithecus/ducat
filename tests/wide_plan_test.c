/* Unit test of src/native/native_wide_plan.c: the Hor+ window solver across
 * the shape ladder and the slide against a room's bounds. No game, no ROM. */
#include "native/native_wide_plan.h"

#include <stdio.h>

static int failures;
#define CHECK(c)                                               \
    do {                                                       \
        if (!(c)) {                                            \
            printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); \
            failures++;                                        \
        }                                                      \
    } while (0)

typedef struct {
    int w, h, num, den;
    int scale, canvas_w, canvas_h, left, right, origin_x, origin_y;
} PlanCase;

static const PlanCase PLANS[] = {
    /* the native frame's own shapes: identity, no margin */
    { 256, 240, 1, 1, 1, 256, 240, 0, 0, 0, 0 },
    { 1024, 960, 1, 1, 4, 256, 240, 0, 0, 0, 0 },
    /* the shape ladder (recomp proof.md) */
    { 1920, 1080, 1, 1, 4, 480, 270, 112, 112, 0, 60 },
    { 2688, 1216, 1, 1, 5, 537, 243, 140, 141, 1, 8 },
    { 1600, 1200, 1, 1, 5, 320, 240, 32, 32, 0, 0 },
    { 1240, 1080, 1, 1, 4, 310, 270, 27, 27, 0, 60 },
    { 2560, 1080, 1, 1, 4, 640, 270, 192, 192, 0, 60 },
    { 5120, 1440, 1, 1, 6, 853, 240, 298, 299, 1, 0 },
    { 640, 480, 1, 1, 2, 320, 240, 32, 32, 0, 0 },
    /* off the ladder */
    { 3840, 2160, 1, 1, 9, 426, 240, 85, 85, 3, 0 },
    { 1080, 1920, 1, 1, 4, 270, 480, 7, 7, 0, 480 },
    { 1337, 777, 1, 1, 3, 445, 259, 94, 95, 1, 28 },
    /* 8:7 pixels: fewer, wider columns */
    { 1920, 1080, 8, 7, 4, 420, 270, 82, 82, 0, 60 },
    /* past the cap: each side stops at NW_MAX_MARGIN, the rest is black */
    { 15360, 1080, 1, 1, 4, 3840, 270, NW_MAX_MARGIN, NW_MAX_MARGIN, 5120, 60 },
};

static void check_plans(void)
{
    for (size_t i = 0; i < sizeof PLANS / sizeof PLANS[0]; i++) {
        const PlanCase *c = &PLANS[i];
        NwPlan p;
        NwPlanInput in = { c->w, c->h, c->num, c->den };
        bool ok = nw_plan(&in, &p);
        CHECK(ok);
        if (!ok) {
            continue;
        }
        if (p.scale != c->scale || p.canvas_w != c->canvas_w || p.canvas_h != c->canvas_h || p.budget_left != c->left ||
            p.budget_right != c->right || p.origin_x != c->origin_x || p.origin_y != c->origin_y) {
            printf("FAIL %dx%d %d:%d: scale %d canvas %dx%d budget %d/%d origin %d,%d\n", c->w, c->h, c->num, c->den,
                   p.scale, p.canvas_w, p.canvas_h, p.budget_left, p.budget_right, p.origin_x, p.origin_y);
            failures++;
        }
        CHECK(p.picture_w == NW_GUEST_WIDTH + p.budget_left + p.budget_right);
        CHECK(p.picture_h == NW_GUEST_HEIGHT);
        CHECK(p.picture_w <= p.canvas_w);
        CHECK(p.origin_x >= 0 && p.origin_y >= 0);
    }
    NwPlan p = { 0 };
    CHECK(!nw_plan(&(NwPlanInput){ 0, 0, 1, 1 }, &p));
    CHECK(!nw_plan(&(NwPlanInput){ 1920, 0, 1, 1 }, &p));
    CHECK(nw_plan(&(NwPlanInput){ 200, 100, 1, 1 }, &p) && p.scale == 1 && p.picture_w == NW_GUEST_WIDTH &&
          p.origin_x < 0);
    /* 2x art: a whole number of window pixels per art pixel */
    CHECK(nw_plan(&(NwPlanInput){ 2688, 1216, 1, 1, 2 }, &p) && p.scale == 4 && p.canvas_w == 672 &&
          p.canvas_h == 304 && p.budget_left == 208 && p.budget_right == 208 && p.origin_y == 128);
    CHECK(nw_plan(&(NwPlanInput){ 1920, 1080, 1, 1, 2 }, &p) && p.scale == 4 && p.canvas_w == 480);
    CHECK(nw_plan(&(NwPlanInput){ 3840, 2160, 1, 1, 2 }, &p) && p.scale == 8 && p.canvas_w == 480);
    CHECK(nw_plan(&(NwPlanInput){ 300, 250, 1, 1, 2 }, &p) && p.scale == 1);
}

static void check_slide(void)
{
    /* open world: the margins split evenly around the guest's view */
    NwSpan s = nw_slide(1000, 0, 2048, 480, 112);
    CHECK(s.world_x == 888 && s.guest_x == 112 && s.room_x0 == 0 && s.room_x1 == 480);
    /* at the left bound every margin goes right */
    s = nw_slide(0, 0, 2048, 480, 112);
    CHECK(s.world_x == 0 && s.guest_x == 0);
    /* near it the canvas stops at the bound and the view moves inside it */
    s = nw_slide(50, 0, 2048, 480, 112);
    CHECK(s.world_x == 0 && s.guest_x == 50);
    /* at the right bound */
    s = nw_slide(1792, 0, 2048, 480, 112);
    CHECK(s.world_x == 1568 && s.guest_x == 224 && s.world_x + 480 == 2048);
    /* a room not starting at page 0 */
    s = nw_slide(1300, 1280, 2048, 537, 140);
    CHECK(s.world_x == 1280 && s.guest_x == 20);
    /* a one-screen room: centred, black either side */
    s = nw_slide(1024, 1024, 1280, 480, 112);
    CHECK(s.world_x == 912 && s.guest_x == 112 && s.room_x0 == 112 && s.room_x1 == 368);
    /* a room exactly the canvas' width */
    s = nw_slide(100, 0, 480, 480, 112);
    CHECK(s.world_x == 0 && s.guest_x == 100 && s.room_x0 == 0 && s.room_x1 == 480);
    /* no margin: the guest frame is the picture */
    s = nw_slide(777, 0, 2048, 256, 0);
    CHECK(s.world_x == 777 && s.guest_x == 0);
    /* every view of a room keeps the guest frame whole inside the picture */
    for (int view = 0; view <= 2048 - 256; view++) {
        s = nw_slide(view, 0, 2048, 537, 140);
        if (s.guest_x < 0 || s.guest_x + 256 > 537 || s.world_x < 0 || s.world_x + 537 > 2048) {
            printf("FAIL slide view %d: world %d guest %d\n", view, s.world_x, s.guest_x);
            failures++;
            break;
        }
    }
}

int main(void)
{
    check_plans();
    check_slide();
    if (failures) {
        printf("wide_plan_test: %d failures\n", failures);
        return 1;
    }
    printf("wide_plan_test: ok\n");
    return 0;
}
