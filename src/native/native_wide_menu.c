/*
 * native_wide_menu.c - the margins of the game's full-screen menus
 * (native/native_wide_menu.h). Read-only on the machine: the frame's video
 * state, its RAM and its picture. Owns no setting.
 */
#include "native/native_wide_menu.h"

#include "game/ducktales_symbols.h"

#include <string.h>

#define INDEX_COUNT 512
#define COARSE_FINE 0xFF

static NvVideo s_video;
static uint16_t s_bg[NV_WIDTH * NV_HEIGHT];
static uint16_t s_index[NV_WIDTH * NV_HEIGHT];
static NvSource s_source[NV_WIDTH * NV_HEIGHT];
static uint32_t s_colour[INDEX_COUNT];
static uint8_t s_known[INDEX_COUNT];

int nw_menu_source_column(int gx)
{
    if (gx < 0) {
        return ((gx % NW_MENU_PERIOD) + NW_MENU_PERIOD) % NW_MENU_PERIOD;
    }
    if (gx >= NV_WIDTH) {
        return NV_WIDTH - NW_MENU_PERIOD + (gx - NV_WIDTH) % NW_MENU_PERIOD;
    }
    return gx;
}

static bool scrolled(const NvSegment *s)
{
    if (!(s->mask & NV_MASK_BG)) {
        return false;
    }
    return (s->x & COARSE_FINE) || (s->split_column != NV_NO_SPLIT && (s->split_x & COARSE_FINE));
}

bool nw_menu_frame(const NvVideo *v, const uint8_t *ram)
{
    if (ram[DT_ADDR_HUD_SPLIT] || v->segment_count < 1) {
        return false;
    }
    for (int i = 0; i < v->segment_count; i++) {
        if (scrolled(&v->segment[i])) {
            return false;
        }
    }
    return true;
}

/* The colour the guest picture shows for each palette index on its
 * background pixels (s_known); the native palette for the others. */
static void colours(const NvVideo *v, const uint32_t *guest)
{
    memset(s_known, 0, sizeof s_known);
    nv_render_source(v, NULL, s_index, s_source);
    for (int i = 0; i < NV_WIDTH * NV_HEIGHT; i++) {
        NvSource src = s_source[i];
        uint16_t index = (uint16_t)(s_index[i] & (INDEX_COUNT - 1));
        if ((src == NV_SOURCE_NONE || NV_SOURCE_PALETTE(src) < 4) && !s_known[index]) {
            s_colour[index] = guest[i];
            s_known[index] = 1;
        }
    }
}

void nw_menu_margins(const NvVideo *v, const uint32_t *guest, int guest_x, int width, uint32_t *picture)
{
    s_video = *v;
    for (int i = 0; i < s_video.segment_count; i++) {
        s_video.segment[i].mask = (uint8_t)(s_video.segment[i].mask | NV_MASK_BG_LEFT);
    }
    static const NvSprite none[1];
    NvRenderOptions bg_only = { 0, none, 0 };
    nv_render(&s_video, &bg_only, s_bg, NULL);
    colours(v, guest);
    const uint32_t *native = nv_palette_argb();
    for (int x = 0; x < width; x++) {
        int gx = x - guest_x;
        if (gx >= 0 && gx < NV_WIDTH) {
            continue;
        }
        int column = nw_menu_source_column(gx);
        for (int y = 0; y < NV_HEIGHT; y++) {
            uint16_t index = (uint16_t)(s_bg[y * NV_WIDTH + column] & (INDEX_COUNT - 1));
            picture[y * width + x] = s_known[index] ? s_colour[index] : native[index];
        }
    }
}
