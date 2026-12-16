/*
 * native_wide_window.c - the Hor+ picture in the player's window
 * (native/native_wide_window.h). Read-only on the machine: the last frame's
 * video state (nv_cycle_fill over native_present.c), its RAM and the PRG.
 * A picture is composed once per machine frame and plan, with the actors
 * nw_window_set_actors gave (native_wide_window_actors.c). Owns no setting.
 */
#include "native/native_wide_window.h"

#include "native/native_cycle.h"
#include "native/native_runtime.h"
#include "native/native_wide_watch.h"

#include "cyc_render.h"

#include <string.h>

#define BLACK 0xFF000000u

static NvVideo s_video;
static uint32_t s_picture[(NW_GUEST_WIDTH + 2 * NW_MAX_MARGIN) * NW_GUEST_HEIGHT];
static NwPlan s_plan;
static NwResult s_result;
static NwPlanInput s_input;
static uint64_t s_generation;
static bool s_valid;
static NwWindowActors s_actors;

static void centred(const NwPlan *plan, const uint32_t *guest)
{
    for (int i = 0; i < plan->picture_w * plan->picture_h; i++) {
        s_picture[i] = BLACK;
    }
    for (int y = 0; y < NW_GUEST_HEIGHT; y++) {
        memcpy(s_picture + (size_t)y * plan->picture_w + plan->budget_left, guest + (size_t)y * NW_GUEST_WIDTH,
               NW_GUEST_WIDTH * sizeof *guest);
    }
}

static void compose(const uint32_t *guest, bool hud_records)
{
    memset(&s_result, 0, sizeof s_result);
    if (!nv_cycle_fill(&s_video)) {
        s_result.why = "not vertical mirroring";
        centred(&s_plan, guest);
        return;
    }
    size_t prg_size = 0;
    const uint8_t *prg = native_prg(&prg_size);
    NwGame before = { s_actors.before, prg, prg_size };
    NwFrame f = { &s_video,
                  guest,
                  { native_cpu_ram(), prg, prg_size },
                  nw_watch_edits(),
                  s_actors.before ? &before : NULL,
                  hud_records,
                  false,
                  s_actors.residents,
                  s_actors.before ? s_actors.resident_count : 0,
                  s_actors.before ? s_actors.exit_count : 0 };
    nw_compose(&f, &s_plan, s_picture, &s_result);
}

void nw_window_set_actors(const NwWindowActors *actors)
{
    static const NwWindowActors NONE;
    s_actors = actors ? *actors : NONE;
}

bool nw_window_frame(int drawable_w, int drawable_h, int aspect_num, int aspect_den, const uint32_t *guest,
                     bool hud_records, NwShown *out)
{
    NwPlanInput in = { drawable_w, drawable_h, aspect_num, aspect_den };
    if (!guest) {
        return false;
    }
    bool same_plan = s_valid && !memcmp(&in, &s_input, sizeof in);
    if (!same_plan) {
        NwPlan plan;
        if (!nw_plan(&in, &plan)) {
            return false;
        }
        s_plan = plan;
        s_input = in;
    }
    uint64_t generation = cyc_render_generation();
    if (!same_plan || generation != s_generation) {
        compose(guest, hud_records);
        s_generation = generation;
        s_valid = true;
    }
    out->pixels = s_picture;
    out->w = s_plan.picture_w;
    out->h = s_plan.picture_h;
    out->dst_x = s_plan.origin_x;
    out->dst_y = s_plan.origin_y;
    out->dst_w = (int)((long long)s_plan.picture_w * s_plan.scale * s_plan.aspect_num / s_plan.aspect_den);
    out->dst_h = s_plan.picture_h * s_plan.scale;
    out->result = s_result;
    return true;
}
