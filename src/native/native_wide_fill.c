/*
 * native_wide_fill.c - the HUD band filled with the world
 * (native/native_wide_fill.h). Read-only on the machine: it takes the
 * frame's video state, its picture and its RAM, and changes none of them.
 * Owns no setting.
 */
#include "native/native_wide_fill.h"

#include "game/ducktales_symbols.h"
#include "native/native_wide_hud.h"

#include <string.h>

#define BLACK         0xFF000000u
#define ROW_LINES     NV_HEIGHT
#define MAP_PAGES     8
#define LANDS         5
#define PAGE_CACHE    12
#define OK_PERMILLE   20               /* a row scroll's world Y verifies under 2 % differing pixels, */
#define NONE_PERMILLE 50               /* under 5 % of the playfield without a decode, */
#define MIN_CHECKED   (NV_WIDTH * 120) /* and half of the picture compared (the coverage measure's rule) */

typedef struct {
    int row, page;
    bool ok;
    uint16_t index[NV_WIDTH * NV_HEIGHT];
    uint8_t opaque[NV_WIDTH * NV_HEIGHT];
} Page;

static uint8_t s_kind[NV_WIDTH * NV_HEIGHT];
static Page s_pages[PAGE_CACHE];
static int s_page_count;
static NvVideo s_page_video;
static uint8_t s_nametable[0x400];

/* Guest pixel (gx, y) on a line from top to the guard's end: does the
 * playfield show the HUD's tiles there (an even page's nametable 0, the
 * playfield not scrolled vertically) and no sprite (under: the guest shows
 * its background)? */
static bool guard_pixel(const NwFillBand *b, const uint8_t *under, int gx, int y)
{
    int wx = b->view_x + gx;
    return b->guard && y < NW_FILL_GUARD_LINES && ((wx >> 8) & 1) == 0 && under[y * NV_WIDTH + gx] != 0;
}

/* Guest pixel (gx, y) on a line from top to the guard's end inside sprite
 * 0's box (the split sprite, a part of the HUD), where the guest shows no
 * background (under 0). */
static bool split_sprite_pixel(const NwFillBand *b, const uint8_t *under, int gx, int y)
{
    const uint8_t *s0 = b->video->oam;
    int tall = (b->video->segment[0].ctrl & NV_CTRL_SPRITE_8X16) ? 16 : 8;
    return y < NW_FILL_GUARD_LINES && gx >= s0[3] && gx < s0[3] + 8 && y > s0[0] && y <= s0[0] + tall &&
           under[y * NV_WIDTH + gx] == 0;
}

void nw_fill_band(const NwFillBand *b, uint32_t *picture, uint8_t *under, NwFillResult *r)
{
    int top = b->top;
    if (top <= 0 || top >= NV_HEIGHT) {
        return;
    }
    NwHudBand hud = { b->video, b->guest, b->ram, b->hud_records, top, b->guest_x, b->width, b->pause_screen };
    if (nw_hud_layers(&hud, s_kind) < 0) {
        return;
    }
    int last = top > NW_FILL_GUARD_LINES ? top : NW_FILL_GUARD_LINES;
    for (int y = 0; y < last; y++) {
        for (int x = b->x0 < 0 ? 0 : b->x0; x < b->x1 && x < b->width; x++) {
            int i = y * b->width + x, gx = x - b->guest_x;
            bool guest = gx >= 0 && gx < NV_WIDTH;
            int kind = NW_HUD_PIXEL_HUD;
            if (y >= top && !(guest && (guard_pixel(b, under, gx, y) || split_sprite_pixel(b, under, gx, y)))) {
                continue;
            }
            if (guest && y < top) {
                kind = s_kind[y * NV_WIDTH + gx];
            }
            r->split_hud += y >= top;
            bool opaque = b->world_data[i] && b->world_opaque[i];
            if (kind == NW_HUD_PIXEL_WORLD) {
                continue;
            }
            if (kind == NW_HUD_PIXEL_FRONT || (kind == NW_HUD_PIXEL_BEHIND && !opaque)) {
                r->kept++;
                under[y * NV_WIDTH + gx] = 0;
                if (b->front) {
                    b->front[i] = 1;
                }
                continue;
            }
            picture[i] = b->world_data[i] ? b->world[i] : BLACK;
            r->data += b->world_data[i] != 0;
            r->black += b->world_data[i] == 0;
            if (guest) {
                under[y * NV_WIDTH + gx] = (uint8_t)(1 + opaque);
            }
        }
    }
}

/* Page (row, page) of the land's map with its tile edits, drawn like
 * native_wide.c's draw_page. NULL: no screen there. */
static const Page *page_of(const NwFillScroll *s, const NvSegment *pf, int row, int page)
{
    for (int i = 0; i < s_page_count; i++) {
        if (s_pages[i].row == row && s_pages[i].page == page) {
            return s_pages[i].ok ? &s_pages[i] : NULL;
        }
    }
    if (s_page_count == PAGE_CACHE) {
        return NULL;
    }
    Page *p = &s_pages[s_page_count++];
    p->row = row;
    p->page = page;
    p->ok = nw_world_page(s->game, row, page, s_nametable);
    if (!p->ok) {
        return NULL;
    }
    if (s->edits) {
        nw_edits_overlay(s->edits, s->game, row, page, s_nametable);
    }
    NvVideo *v = &s_page_video;
    memcpy(v->chr, s->video->chr, sizeof v->chr);
    memcpy(v->palette, s->video->palette, sizeof v->palette);
    memcpy(v->ciram[0], s_nametable, sizeof s_nametable);
    memcpy(v->ciram[1], s_nametable, sizeof s_nametable);
    v->mirroring = NV_MIRROR_VERTICAL;
    v->segment_count = 1;
    v->segment[0] = (NvSegment){ 0, pf->ctrl, (uint8_t)(pf->mask | NV_MASK_BG_LEFT), 0, 0, NV_NO_SPLIT, 0, 0 };
    static const NvSprite none[1];
    NvRenderOptions bg_only = { 0, none, 0 };
    nv_render(v, &bg_only, p->index, p->opaque);
    return p;
}

static bool sample(const NwFillScroll *s, const NvSegment *pf, int wx, int wy, uint16_t *index, uint8_t *opaque)
{
    if (wx < 0 || wy < 0 || wx >= MAP_PAGES * NW_PAGE_PIXELS || wy / ROW_LINES >= s->game->ram[DT_ADDR_MAP_ROWS]) {
        return false;
    }
    const Page *p = page_of(s, pf, wy / ROW_LINES, wx / NW_PAGE_PIXELS);
    if (!p) {
        return false;
    }
    int at = (wy % ROW_LINES) * NV_WIDTH + wx % NW_PAGE_PIXELS;
    *index = p->index[at];
    *opaque = p->opaque[at];
    return true;
}

static void score(const NwFillScroll *s, const NvSegment *pf, int view_x, int w0, long n[3])
{
    n[0] = n[1] = n[2] = 0; /* checked, differ, none */
    for (int y = s->top + 1; y < NV_HEIGHT; y++) {
        for (int x = 0; x < NV_WIDTH; x++) {
            uint16_t index;
            uint8_t opaque;
            if (!sample(s, pf, view_x + x, w0 + y, &index, &opaque)) {
                n[2]++;
                continue;
            }
            n[0]++;
            n[1] += index != s->guest_bg[y * NV_WIDTH + x];
        }
    }
}

static int mod(int a, int b)
{
    return (a % b + b) % b;
}

/* The playfield segment of a land's frame scrolled vertically, NULL else. */
static const NvSegment *scrolled(const NwFillScroll *s)
{
    const NvVideo *v = s->video;
    const uint8_t *ram = s->game->ram;
    if (ram[DT_ADDR_LAND] >= LANDS || !ram[DT_ADDR_HUD_SPLIT] || ram[DT_ADDR_PPU_OFF] || v->segment_count < 2 ||
        v->segment[0].first_line != 0 || v->segment[1].first_line != s->top) {
        return NULL;
    }
    const NvSegment *pf = &v->segment[1];
    int coarse = (pf->y >> 3) & 31;
    return pf->y != pf->first_line && coarse < 30 ? pf : NULL;
}

bool nw_fill_scroll(const NwFillScroll *s, int guest_x, int width, uint32_t *world, uint8_t *world_opaque,
                    uint8_t *world_data, NwFillResult *r)
{
    s_page_count = 0;
    const NvSegment *pf = scrolled(s);
    if (!pf) {
        return false;
    }
    const uint8_t *ram = s->game->ram;
    int camera = (ram[DT_ADDR_CAMERA_PAGE] & 7) * NW_PAGE_PIXELS + ram[DT_ADDR_CAMERA_X];
    int view_x = camera + ((((pf->x & 0x1FF) - camera) % 512 + 512 + 256) % 512 - 256);
    int line = ((pf->y >> 3) & 31) * 8 + (pf->y & 7), m = mod(line - s->top, ROW_LINES);
    int row = ram[DT_ADDR_MAP_ROW], best = -1;
    long n[3], kept[3] = { 0, 0, 0 };
    for (int j = row - 2; j <= row + 1; j++) {
        score(s, pf, view_x, j * ROW_LINES + m, n);
        if (n[0] > 0 && (best < 0 || n[0] - n[1] > kept[0] - kept[1])) {
            best = j * ROW_LINES + m;
            memcpy(kept, n, sizeof kept);
        }
    }
    r->scroll_checked = kept[0];
    r->scroll_differ = kept[1];
    r->scroll_none = kept[2];
    bool verified = best >= 0 && kept[0] >= MIN_CHECKED && kept[1] * 1000 <= kept[0] * OK_PERMILLE &&
                    kept[2] * 1000 <= (kept[0] + kept[2]) * NONE_PERMILLE;
    if (!verified) {
        return false;
    }
    r->map = NW_FILL_SCROLL;
    r->w0 = best;
    for (int y = 0; y <= s->top; y++) {
        for (int x = 0; x < NV_WIDTH; x++) {
            int px = guest_x + x;
            if (px < 0 || px >= width) {
                continue;
            }
            uint16_t index;
            uint8_t opaque = 0;
            size_t at = (size_t)y * width + px;
            world_data[at] = sample(s, pf, view_x + x, best + y, &index, &opaque);
            world_opaque[at] = opaque;
            if (world_data[at]) {
                nv_to_argb(&index, &world[at], 1);
            }
        }
    }
    return true;
}
