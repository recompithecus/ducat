/*
 * native_wide_window_actors.c - Widescreen actors in the player's window
 * (native/native_wide_window_actors.h). Two lists, so that a picture composed
 * again at a new size within its frame keeps the list it was first drawn
 * with; a frame in which the pool's step did not run (no step of play) keeps
 * the list. Owns no setting.
 */
#include "native/native_wide_window_actors.h"

#include "native/native_runtime.h"
#include "native/native_wide_residents.h"
#include "native/native_wide_window.h"

#include <stdio.h>
#include <string.h>

static bool s_on;
static uint8_t s_before[0x800];
static NwActorSprite s_list[2][NW_ACTOR_SPRITES_MAX];
static int s_count[2], s_exits[2], s_cur;
static long s_frames;

void nw_window_actors_enable(bool on)
{
    if (on == s_on) {
        return;
    }
    s_on = on;
    nw_residents_enable(on);
    memset(s_count, 0, sizeof s_count);
    memset(s_exits, 0, sizeof s_exits);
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
        nw_residents_before_frame(nw_residents_last_frame() + 1);
    }
}

void nw_window_actors_after_frame(int drawable_w, int drawable_h, int aspect_num, int aspect_den, const uint32_t *guest,
                                  bool hud_records)
{
    if (!s_on) {
        return;
    }
    NwWindowActors now = { s_before, s_list[s_cur], s_count[s_cur], s_exits[s_cur] };
    nw_window_set_actors(&now);
    NwShown shown;
    NwResidentsEdge edge = { false, 0, 0, 0, 0 };
    if (nw_window_frame(drawable_w, drawable_h, aspect_num, aspect_den, guest, hud_records, &shown)) {
        const NwResult *r = &shown.result;
        edge = (NwResidentsEdge){ r->wide, shown.w - r->span.guest_x - NW_GUEST_WIDTH, r->bound_right, r->span.guest_x,
                                  r->bound_left };
    }
    nw_residents_set_edge(&edge);
    int next = !s_cur;
    if (nw_residents_after_frame(s_list[next], NW_ACTOR_SPRITES_MAX, &s_count[next], &s_exits[next])) {
        s_cur = next;
    }
    s_frames++;
}

void nw_window_actors_loaded(void)
{
    if (s_on) {
        s_count[s_cur] = nw_residents_shown(s_list[s_cur], NW_ACTOR_SPRITES_MAX, &s_exits[s_cur]);
    }
}

void nw_window_actors_report(void)
{
    if (s_frames) {
        char prefix[96];
        snprintf(prefix, sizeof prefix, "[ducktales] Widescreen actors: frames=%ld ", s_frames);
        nw_residents_report(stdout, prefix);
        fflush(stdout);
    }
}
