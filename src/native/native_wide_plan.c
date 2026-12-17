/*
 * native_wide_plan.c - the Hor+ window solver (native/native_wide_plan.h).
 * Owns no setting: the pixel aspect and the drawable come from the caller.
 */
#include "native/native_wide_plan.h"

static int min_int(int a, int b)
{
    return a < b ? a : b;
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
    long long k = by_width < by_height ? by_width : by_height, a = in->art_scale > 1 ? in->art_scale : 1;
    if (k / a >= 1) {
        k = k / a * a;
    }
    if (k < 1) {
        k = 1;
    }
    long long columns = w * den / (k * num);
    if (columns < 1 || h / k < 1) {
        return false;
    }
    out->scale = (int)k;
    out->aspect_num = num;
    out->aspect_den = den;
    out->canvas_w = (int)columns;
    out->canvas_h = (int)(h / k);
    int extra = out->canvas_w > NW_GUEST_WIDTH ? out->canvas_w - NW_GUEST_WIDTH : 0;
    out->budget_left = min_int(extra / 2, NW_MAX_MARGIN);
    out->budget_right = min_int(extra - extra / 2, NW_MAX_MARGIN);
    out->picture_w = NW_GUEST_WIDTH + out->budget_left + out->budget_right;
    out->picture_h = NW_GUEST_HEIGHT;
    long long shown_w = (long long)out->picture_w * k * num / den;
    out->origin_x = (int)((w - shown_w) / 2);
    out->origin_y = (int)((h - (long long)out->picture_h * k) / 2);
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
