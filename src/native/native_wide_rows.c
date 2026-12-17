/*
 * native_wide_rows.c - the world across map rows for the Hor+ picture
 * (native/native_wide_rows.h). Read-only on the machine: it takes the frame's
 * video state, its background and its RAM, and changes none of them. Owns no
 * setting.
 */
#include "native/native_wide_rows.h"

#include "game/ducktales_symbols.h"

#include <string.h>

#define ROW_LINES     NV_HEIGHT
#define MAP_PAGES     8
#define LANDS         5
#define PAGE_CACHE    40
#define BAND_LINES    8                /* one tile row: the row the game writes in the frame it first shows */
#define OK_PERMILLE   20               /* under 2 % differing pixels once that band is left out, */
#define NONE_PERMILLE 50               /* under 5 % of the playfield without a decode, */
#define MIN_CHECKED   (NV_WIDTH * 120) /* and half of the picture compared */

typedef struct {
    int row, page;
    bool ok;
    uint16_t index[NV_WIDTH * NV_HEIGHT];
    uint8_t opaque[NV_WIDTH * NV_HEIGHT];
} Page;

static Page s_pages[PAGE_CACHE];
static int s_page_count;
static NvVideo s_page_video;
static uint8_t s_nametable[0x400];

/* Page (row, page) of the land's map with its tile edits, drawn by the
 * native renderer with the playfield's pattern tables, palette, control and
 * mask, no sprites. NULL: no screen there. */
static const Page *page_of(const NwRowsFrame *f, int row, int page)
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
    p->ok = nw_world_page(f->game, row, page, s_nametable);
    if (!p->ok) {
        return NULL;
    }
    if (f->edits) {
        nw_edits_overlay(f->edits, f->game, row, page, s_nametable);
    }
    const NvSegment *pf = &f->video->segment[f->video->segment_count - 1];
    NvVideo *v = &s_page_video;
    memcpy(v->chr, f->video->chr, sizeof v->chr);
    memcpy(v->palette, f->video->palette, sizeof v->palette);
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

bool nw_rows_sample(const NwRowsFrame *f, int wx, int wy, uint16_t *index, uint8_t *opaque)
{
    if (wx < 0 || wy < 0 || wx >= MAP_PAGES * NW_PAGE_PIXELS || wy / ROW_LINES >= f->game->ram[DT_ADDR_MAP_ROWS]) {
        return false;
    }
    const Page *p = page_of(f, wy / ROW_LINES, wx / NW_PAGE_PIXELS);
    if (!p) {
        return false;
    }
    int at = (wy % ROW_LINES) * NV_WIDTH + wx % NW_PAGE_PIXELS;
    *index = p->index[at];
    *opaque = p->opaque[at];
    return true;
}

/* The candidate world Y w0's counts, with the 8-line band that differs most
 * left out of the differing pixels. */
static void score(const NwRowsFrame *f, int top, int view_x, int w0, NwRowsMap *m)
{
    static long line_differ[NV_HEIGHT];
    m->checked = m->differ = m->none = m->left_out = 0;
    for (int y = top + 1; y < NV_HEIGHT; y++) {
        line_differ[y] = 0;
        for (int x = 0; x < NV_WIDTH; x++) {
            uint16_t index;
            uint8_t opaque;
            if (!nw_rows_sample(f, view_x + x, w0 + y, &index, &opaque)) {
                m->none++;
                continue;
            }
            m->checked++;
            line_differ[y] += index != f->guest_bg[y * NV_WIDTH + x];
        }
        m->differ += line_differ[y];
    }
    for (int y = top + 1; y + BAND_LINES <= NV_HEIGHT; y++) {
        long band = 0;
        for (int k = 0; k < BAND_LINES; k++) {
            band += line_differ[y + k];
        }
        m->left_out = band > m->left_out ? band : m->left_out;
    }
}

static int mod(int a, int b)
{
    return (a % b + b) % b;
}

/* The playfield segment of a land's frame that is scrolled vertically or
 * runs the row scroll, NULL else. */
static const NvSegment *scrolled(const NwRowsFrame *f)
{
    const NvVideo *v = f->video;
    const uint8_t *ram = f->game->ram;
    if (ram[DT_ADDR_LAND] >= LANDS || !ram[DT_ADDR_HUD_SPLIT] || ram[DT_ADDR_PPU_OFF] || v->segment_count != 2 ||
        v->segment[0].first_line != 0) {
        return NULL;
    }
    const NvSegment *pf = &v->segment[1];
    int coarse = (pf->y >> 3) & 31;
    bool moved = pf->y != pf->first_line || ram[DT_ADDR_ROW_SCROLL];
    return moved && coarse < 30 && (pf->mask & NV_MASK_BG) ? pf : NULL;
}

bool nw_rows_map(const NwRowsFrame *f, NwRowsMap *m)
{
    s_page_count = 0;
    memset(m, 0, sizeof *m);
    const NvSegment *pf = scrolled(f);
    if (!pf) {
        return false;
    }
    const uint8_t *ram = f->game->ram;
    int camera = (ram[DT_ADDR_CAMERA_PAGE] & 7) * NW_PAGE_PIXELS + ram[DT_ADDR_CAMERA_X];
    int top = pf->first_line;
    int view_x = camera + ((((pf->x & 0x1FF) - camera) % 512 + 512 + 256) % 512 - 256);
    int line = ((pf->y >> 3) & 31) * 8 + (pf->y & 7), offset = mod(line - top, ROW_LINES);
    int row = ram[DT_ADDR_MAP_ROW];
    NwRowsMap best = { -1, view_x, top, 0, 0, 0, 0 };
    for (int j = row - 2; j <= row + 1; j++) {
        NwRowsMap c = { j * ROW_LINES + offset, view_x, top, 0, 0, 0, 0 };
        score(f, top, view_x, c.w0, &c);
        if (c.checked > 0 && (best.w0 < 0 || c.checked - c.differ > best.checked - best.differ)) {
            best = c;
        }
    }
    *m = best;
    long kept = best.differ - best.left_out;
    return best.w0 >= 0 && best.checked >= MIN_CHECKED && kept * 1000 <= best.checked * OK_PERMILLE &&
           best.none * 1000 <= (best.checked + best.none) * NONE_PERMILLE;
}

bool nw_rows_bounds(const NwRowsFrame *f, int row, int view_x, int *left, int *right)
{
    const uint8_t *ram = f->game->ram;
    int page = ram[DT_ADDR_CAMERA_PAGE] & 7;
    if (nw_world_cell(f->game, row, page) == 0xFF) {
        return false;
    }
    int first = page, last = page;
    while (first > 0 && nw_world_cell(f->game, row, first - 1) != 0xFF) {
        first--;
    }
    while (last + 1 < MAP_PAGES && nw_world_cell(f->game, row, last + 1) != 0xFF) {
        last++;
    }
    uint16_t walls[MAP_PAGES] = { 0 };
    for (int p = first; p <= last; p++) {
        walls[p] = nw_world_walls(f->game, row, p);
        if (f->edits) {
            walls[p] &= (uint16_t)~nw_edits_columns(f->edits, f->game, row, p);
        }
    }
    int x = ram[DT_ROW_POS_PAGE] * NW_PAGE_PIXELS + ram[DT_ROW_POS_X];
    NwReach reach = nw_world_reach(walls, first, last, x);
    *left = reach.left < view_x ? reach.left : view_x;
    *right = reach.right > view_x + NV_WIDTH ? reach.right : view_x + NV_WIDTH;
    return true;
}
