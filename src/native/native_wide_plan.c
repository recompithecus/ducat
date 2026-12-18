/*
 * native_wide_plan.c - the Hor+ window solver (native/native_wide_plan.h).
 * Owns no setting: the pixel aspect and the drawable come from the caller.
 */
#include "native/native_wide_plan.h"

static int min_int(int a, int b)
{
    return a < b ? a : b;
}

/* 1.5x art with z window pixels per art pixel: the plan's scale and grid. */
static void plan_thirds(long long z, int fit, bool square, NwPlan *out)
{
    if (z > 1 && z % 2 && (fit == NW_ART_WHOLE || !square)) {
        z--;
    }
    out->scale2 = (int)(3 * z);
    if (z % 2 == 0) {
        out->grid_num = 3, out->grid_den = 1, out->grid_zoom = (int)(z / 2);
    } else if (fit == NW_ART_NEAREST || !square) {
        out->grid_num = 3, out->grid_den = 2, out->grid_zoom = (int)z;
    } else {
        out->grid_num = (int)(3 * z), out->grid_den = 2, out->grid_zoom = 1;
    }
}

bool nw_plan(const NwPlanInput *in, NwPlan *out)
{
    int num = in->aspect_num > 0 ? in->aspect_num : 1;
    int den = in->aspect_den > 0 ? in->aspect_den : 1;
    long long w = in->drawable_w, h = in->drawable_h;
    if (w <= 0 || h <= 0) {
        return false;
    }
    long long by_width = w * den / ((long long)NW_GUEST_WIDTH * num);
    long long by_height = h / NW_GUEST_HEIGHT;
    long long k = by_width < by_height ? by_width : by_height;
    long long by_width2 = 2 * w * den / ((long long)NW_GUEST_WIDTH * num), by_height2 = 2 * h / NW_GUEST_HEIGHT;
    long long z = in->art > 2 ? (by_width2 < by_height2 ? by_width2 : by_height2) / in->art : 0;
    if (k < 1) {
        k = 1;
    }
    out->scale2 = (int)(2 * k);
    out->grid_num = out->grid_den = 1;
    out->grid_zoom = (int)k;
    if (z >= 1 && in->art == 4) {
        out->scale2 = (int)(4 * z);
        out->grid_num = 2, out->grid_zoom = (int)z;
    } else if (z >= 1 && in->art == 3) {
        plan_thirds(z, in->art_fit, num == den, out);
    } else if (in->art > 2) {
        out->grid_num = in->art, out->grid_den = 2, out->grid_zoom = 0;
    }
    long long k2 = out->scale2;
    k = k2 / 2;
    long long columns = 2 * w * den / (k2 * num);
    if (columns < 1 || 2 * h / k2 < 1) {
        return false;
    }
    out->scale = (int)k;
    out->aspect_num = num;
    out->aspect_den = den;
    out->canvas_w = (int)columns;
    out->canvas_h = (int)(2 * h / k2);
    int extra = out->canvas_w > NW_GUEST_WIDTH ? out->canvas_w - NW_GUEST_WIDTH : 0;
    out->budget_left = min_int(extra / 2, NW_MAX_MARGIN);
    out->budget_right = min_int(extra - extra / 2, NW_MAX_MARGIN);
    out->picture_w = NW_GUEST_WIDTH + out->budget_left + out->budget_right;
    out->picture_h = NW_GUEST_HEIGHT;
    long long shown_w = ((long long)out->picture_w * k2 + 1) / 2 * num / den;
    out->origin_x = (int)((w - shown_w) / 2);
    out->origin_y = (int)((h - (long long)out->picture_h * k2 / 2) / 2);
    return true;
}

NwSpan nw_slide(int view_x, int bound_left, int bound_right, int width, int budget_left)
{
    NwSpan s;
    int room = bound_right - bound_left;
    if (room <= width) {
        int pad = (width - room) / 2;
        s.world_x = bound_left - pad;
        s.room_x0 = pad;
        s.room_x1 = pad + room;
    } else {
        int start = view_x - budget_left;
        if (start > bound_right - width) {
            start = bound_right - width;
        }
        if (start < bound_left) {
            start = bound_left;
        }
        s.world_x = start;
        s.room_x0 = 0;
        s.room_x1 = width;
    }
    s.guest_x = view_x - s.world_x;
    return s;
}
