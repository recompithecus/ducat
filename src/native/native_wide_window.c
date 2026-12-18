/*
 * native_wide_window.c - the Hor+ picture in the player's window
 * (native/native_wide_window.h). Read-only on the machine: the last frame's
 * video state (nv_cycle_fill over native_present.c), its RAM and the PRG.
 * A picture is composed once per machine frame and plan, with the actors
 * nw_window_set_actors gave (native_wide_window_actors.c). Owns no setting.
 *
 *   denser   while 2x or 1.5x art is loaded (mods/app_mods.h
 *   art      app_mods_art_density) the plan gives an art pixel a whole
 *            number of window pixels (native_wide_plan.h, with the fit
 *            nw_window_set_art_fit gave), and the picture shown is the
 *            composed one on the plan's grid (app_mods_art_compose): the
 *            level data's tiles from nw_compose_art, the guest's tiles and
 *            sprites from the mods
 */
#include "native/native_wide_window.h"

#include "mods/app_mods.h"
#include "native/native_cycle.h"
#include "native/native_runtime.h"
#include "native/native_wide_reveal.h"
#include "native/native_wide_watch.h"

#include "cyc_render.h"

#include <stdlib.h>
#include <string.h>

#define BLACK 0xFF000000u

static NvVideo s_video;
static uint32_t s_picture[(NW_GUEST_WIDTH + 2 * NW_MAX_MARGIN) * (NW_GUEST_HEIGHT + NW_PLATES_PAD_MAX)];
static uint32_t *s_art; /* the picture on the plan's grid, s_art_w x s_art_h (NULL: none) */
static size_t s_art_cap;
static int s_art_w, s_art_h, s_art_fit;
static AppModsArt s_world[(NW_GUEST_WIDTH + 2 * NW_MAX_MARGIN) * NW_GUEST_HEIGHT];
static NwPlan s_plan;
static NwResult s_result;
static NwPlanInput s_input;
static uint64_t s_generation;
static bool s_valid;
static NwWindowActors s_actors;
static int s_hud_mode, s_composed_mode;
static bool s_time_off, s_composed_time_off;
static uint8_t s_before[0x800];
static bool s_before_valid;
static NwReveal s_reveal;

static void centred(const NwPlan *plan, const uint32_t *guest)
{
    int rows = nw_compose_rows(s_hud_mode, plan), pad = rows - plan->picture_h;
    for (int i = 0; i < plan->picture_w * rows; i++) {
        s_picture[i] = BLACK;
    }
    for (int y = 0; y < NW_GUEST_HEIGHT; y++) {
        memcpy(s_picture + (size_t)(y + pad) * plan->picture_w + plan->budget_left, guest + (size_t)y * NW_GUEST_WIDTH,
               NW_GUEST_WIDTH * sizeof *guest);
    }
    s_result.pad_top = pad;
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
    NwGame band = { s_before, prg, prg_size };
    bool modes = s_hud_mode != NW_HUD_MODE_ORIGINAL;
    NwFrame f = { &s_video,
                  guest,
                  { native_cpu_ram(), prg, prg_size },
                  nw_watch_edits(),
                  s_actors.before ? &before : NULL,
                  hud_records,
                  false,
                  s_actors.residents,
                  s_actors.before ? s_actors.resident_count : 0,
                  s_actors.before ? s_actors.exit_count : 0,
                  modes,
                  modes && s_before_valid ? &band : NULL,
                  false,
                  s_hud_mode,
                  modes ? nw_reveal_plates(&s_reveal, native_cpu_ram(), !s_time_off) : 0,
                  NULL,
                  s_actors.before ? s_actors.band_count : 0,
                  false,
                  s_time_off };
    f.art = app_mods_art_density() != APP_ART_1X;
    int raw_w = 0, raw_h = 0;
    const uint32_t *raw = modes ? cyc_render_present(&raw_w, &raw_h) : NULL;
    f.argb_raw = raw && raw_w == NW_GUEST_WIDTH && raw_h == NW_GUEST_HEIGHT ? raw : NULL;
    nw_compose(&f, &s_plan, s_picture, &s_result);
}

/* s_art: the composed picture on the plan's grid. */
static void compose_art(void)
{
    NwArt a;
    bool world = nw_compose_art(&a) && s_result.wide && a.width == s_plan.picture_w;
    int w = s_plan.picture_w, pad = s_result.pad_top;
    if (world) {
        app_mods_art_world(&s_video, a.source, a.index, w * NW_GUEST_HEIGHT, s_world);
    }
    AppModsArtFrame f = { s_picture,
                          w,
                          s_plan.picture_h + pad,
                          s_result.wide ? s_result.span.guest_x : s_plan.budget_left,
                          pad,
                          s_result.wide ? s_result.playfield_top : 0,
                          world ? s_world : NULL,
                          world && a.band,
                          world ? a.cover : NULL,
                          s_plan.grid_num,
                          s_plan.grid_den,
                          pad * s_plan.grid_num % s_plan.grid_den };
    app_mods_art_size(&f, &s_art_w, &s_art_h);
    size_t need = (size_t)s_art_w * (size_t)s_art_h;
    if (need > s_art_cap) {
        free(s_art);
        s_art = malloc(need * sizeof *s_art);
        s_art_cap = s_art ? need : 0;
    }
    if (!s_art || !app_mods_art_compose(&f, s_art)) {
        s_art_w = s_art_h = 0;
    }
}

void nw_window_set_art_fit(int fit)
{
    s_art_fit = fit >= 0 && fit < NW_ART_FIT_COUNT ? fit : NW_ART_FILL;
}

void nw_window_set_hud(int hud_mode, bool time_off)
{
    s_hud_mode = hud_mode >= 0 && hud_mode < NW_HUD_MODE_COUNT ? hud_mode : NW_HUD_MODE_ORIGINAL;
    s_time_off = time_off;
}

void nw_window_before_frame(void)
{
    memcpy(s_before, native_cpu_ram(), sizeof s_before);
    s_before_valid = true;
}

void nw_window_after_frame(void)
{
    nw_reveal_step(&s_reveal, native_cpu_ram());
}

void nw_window_hud_reset(void)
{
    s_before_valid = false;
    nw_reveal_reset(&s_reveal);
    s_valid = false;
}

void nw_window_set_actors(const NwWindowActors *actors)
{
    static const NwWindowActors NONE;
    s_actors = actors ? *actors : NONE;
}

bool nw_window_frame(int drawable_w, int drawable_h, int aspect_num, int aspect_den, const uint32_t *guest,
                     bool hud_records, NwShown *out)
{
    int art = app_mods_art_density();
    NwPlanInput in = { drawable_w, drawable_h, aspect_num, aspect_den, art, art == APP_ART_1_5X ? s_art_fit : 0 };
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
    if (!same_plan || generation != s_generation || s_hud_mode != s_composed_mode ||
        s_time_off != s_composed_time_off) {
        compose(guest, hud_records);
        if (art != APP_ART_1X) {
            compose_art();
        }
        s_generation = generation;
        s_composed_mode = s_hud_mode;
        s_composed_time_off = s_time_off;
        s_valid = true;
    }
    NwPlan shown = nw_plan_padded(&s_plan, s_result.pad_top);
    bool dense = art != APP_ART_1X && s_art && s_art_w > 0;
    out->pixels = dense ? s_art : s_picture;
    out->w = dense ? s_art_w : shown.picture_w;
    out->h = dense ? s_art_h : shown.picture_h;
    out->columns = shown.picture_w;
    out->dst_x = shown.origin_x;
    out->dst_y = shown.origin_y;
    out->dst_w = (int)((long long)shown.picture_w * shown.scale * shown.aspect_num / shown.aspect_den);
    out->dst_h = shown.picture_h * shown.scale;
    if (dense && shown.grid_zoom > 0) {
        /* grid pixels are whole window pixels: the rows above the picture's 240 lines too */
        int zoom = shown.grid_zoom;
        out->dst_y = s_plan.origin_y - zoom * (s_result.pad_top * shown.grid_num / shown.grid_den);
        out->dst_w = (int)((long long)s_art_w * zoom * shown.aspect_num / shown.aspect_den);
        out->dst_h = s_art_h * zoom;
    }
    out->result = s_result;
    return true;
}
