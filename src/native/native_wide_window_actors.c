/*
 * native_wide_window_actors.c - Widescreen actors in the player's window
 * (native/native_wide_window_actors.h): the game's own objects at the
 * picture's edges (native_wide_objects.h). The live objects are drawn in the
 * margins from the RAM the shown OAM was built from, and the parts of those
 * off the camera's page that reach into the guest's columns over the
 * guest's background; parked objects where they wait. The list is made
 * before the frame, with the RAM and the park list the shown OAM goes with.
 * Owns no setting.
 */
#include "native/native_wide_window_actors.h"

#include "native/native_runtime.h"
#include "native/native_wide_objects.h"
#include "native/native_wide_window.h"

#include <stdio.h>
#include <string.h>

static bool s_on;
static uint8_t s_before[0x800];
static NwActorSprite s_list[NW_ACTOR_SPRITES_MAX];
static int s_count, s_crossing, s_band;
static long s_frames;

void nw_window_actors_enable(bool on)
{
    if (on == s_on) {
        return;
    }
    s_on = on;
    nw_objects_enable(on);
    s_count = 0;
    nw_window_set_actors(NULL);
}

bool nw_window_actors_on(void)
{
    return s_on;
}

void nw_window_actors_before_frame(void)
{
    if (s_on) {
        memcpy(s_before, native_cpu_ram(), sizeof s_before);
        s_count = nw_objects_list(s_before, s_list, NW_ACTOR_SPRITES_MAX, &s_crossing, &s_band);
    }
}

void nw_window_actors_after_frame(int drawable_w, int drawable_h, int aspect_num, int aspect_den, const uint32_t *guest,
                                  bool hud_records)
{
    if (!s_on) {
        return;
    }
    NwWindowActors now = { s_before, s_list, s_count, s_crossing, s_band };
    nw_window_set_actors(&now);
    NwShown shown;
    NwResidentsEdge edge = { false, 0, 0, 0, 0 };
    if (nw_window_frame(drawable_w, drawable_h, aspect_num, aspect_den, guest, hud_records, &shown)) {
        const NwResult *r = &shown.result;
        edge = (NwResidentsEdge){ nw_result_edges(r), shown.columns - r->span.guest_x - NW_GUEST_WIDTH, r->bound_right,
                                  r->span.guest_x, r->bound_left };
    }
    nw_objects_set_edge(&edge);
    nw_objects_log_frame(s_frames);
    s_frames++;
}

void nw_window_actors_loaded(void)
{
    if (s_on) {
        memcpy(s_before, native_cpu_ram(), sizeof s_before);
        s_count = nw_objects_list(s_before, s_list, NW_ACTOR_SPRITES_MAX, &s_crossing, &s_band);
    }
}

void nw_window_actors_report(void)
{
    if (s_frames) {
        char prefix[96];
        snprintf(prefix, sizeof prefix, "[ducktales] Widescreen actors: frames=%ld ", s_frames);
        nw_objects_report(stdout, prefix);
        fflush(stdout);
    }
}
