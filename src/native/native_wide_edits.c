/*
 * native_wide_edits.c - the background the guest's nametables hold beyond
 * the level data, by world block (native/native_wide_edits.h). The slot,
 * quadrant and tile layout are the tile edit's ($F574, src/decomp/level/
 * screen.c) and the block decoder's ($CCBD, map.c); the timing is the NMI's
 * update block (docs/RENDERING.md "Frame structure"). Owns no setting.
 */
#include "native/native_wide_edits.h"

#include "game/ducktales_symbols.h"

#include <string.h>

#define LAND_COUNT   5
#define NO_LAND      0xFF
#define SCREEN_BYTES 72
#define TILE_ROWS    30
#define ATTR_TABLE   0x3C0
#define SAVE_MAGIC   0x4445574Eu /* "NWED" */
#define SAVE_VERSION 1u

static uint8_t ram(const NwGame *g, uint16_t addr)
{
    return g->ram[addr & 0x7FF];
}

static void forget_slots(NwEdits *e)
{
    memset(e->slot, 0, sizeof e->slot);
    e->stats.forgets++;
}

void nw_edits_forget(NwEdits *e)
{
    NwEditStats stats = e->stats;
    memset(e, 0, sizeof *e);
    e->stats = stats;
    e->land = NO_LAND;
    e->stats.forgets++;
}

/* A change of land (or leaving the lands) makes every slot unknown, before
 * anything of the new land applies. False outside the lands. */
static bool sync_land(NwEdits *e, const NwGame *g)
{
    uint8_t land = ram(g, DT_ADDR_LAND);
    if (land >= LAND_COUNT) {
        land = NO_LAND;
    }
    if (land != e->land) {
        nw_edits_forget(e);
        e->land = land;
    }
    return land != NO_LAND;
}

static void push(NwEdits *e, NwEditEvent *list, uint8_t *count, const NwEditEvent *ev)
{
    if (*count == NW_EDIT_PENDING) {
        forget_slots(e);
        *count = 0;
        e->stats.overflows++;
        return;
    }
    list[(*count)++] = *ev;
}

static void apply_decode(NwEdits *e, const NwEditEvent *ev)
{
    NwEditSlot *s = &e->slot[ev->slot];
    memset(s, 0, sizeof *s);
    s->bound = ev->bind;
    s->screen = ev->screen;
    if (ev->bind) {
        e->stats.decodes++;
    } else {
        e->stats.unbinds++;
    }
}

static void apply_edit(NwEdits *e, const NwEditEvent *ev)
{
    NwEditSlot *s = &e->slot[ev->slot];
    if (!s->bound) {
        e->stats.edits_unbound++;
        return;
    }
    e->stats.edits++;
    e->stats.edits_wrapped += s->screen != ev->screen;
    s->edited |= (uint8_t)(1u << ev->quadrant);
    memcpy(s->tiles[ev->quadrant], ev->tiles, sizeof ev->tiles);
    s->palette[ev->quadrant] = ev->palette;
}

static void begin_blank(NwEdits *e)
{
    if (!e->blank) {
        forget_slots(e);
        e->blank = 1;
    }
}

/* Whether the decoder works on map cell (row, page) of screen index `screen`:
 * the index is row * stride + page and ($22) points at that cell's screen. */
static bool decodes_screen(const NwGame *g, int screen, int page)
{
    int stride = ram(g, DT_ADDR_MAP_STRIDE), offset = screen - page;
    if (!stride || page >= stride || offset < 0 || offset % stride) {
        return false;
    }
    int id = nw_world_cell(g, offset / stride, page);
    uint16_t data = (uint16_t)(ram(g, DT_ADDR_SCREEN_DATA) | ram(g, DT_ADDR_SCREEN_DATA + 1) << 8);
    return id != 0xFF && data == DT_SCREEN_BASE + id * SCREEN_BYTES;
}

/* The screen index a decode of the row scroll draws (level/row_scroll.c):
 * the camera's screen $2D into the odd nametable ($CAA1), the screen to its
 * right from block column 0 or to its left from column 4 into the even one
 * ($CB5A/$CB6E). -1 when the decoder works on none of them (an even camera
 * page, a pointer that is not that screen's). */
static int row_scroll_screen(const NwGame *g, uint8_t page, uint8_t pos)
{
    int camera = ram(g, DT_ADDR_CAMERA_SCREEN), stride = ram(g, DT_ADDR_MAP_STRIDE);
    int screen = page & 1 ? camera : (pos >> 3 & 7) < 4 ? camera + 1 : camera - 1;
    if (!stride || screen < 0 || ((screen % stride) & 1) != (page & 1)) {
        return -1;
    }
    return decodes_screen(g, screen, screen % stride) ? screen : -1;
}

void nw_edits_decoding(NwEdits *e, const NwGame *g)
{
    if (!sync_land(e, g)) {
        return;
    }
    uint8_t pos = ram(g, DT_ADDR_STREAM_POS), page = ram(g, DT_ADDR_STREAM_PAGE);
    NwEditEvent ev;
    memset(&ev, 0, sizeof ev);
    ev.slot = (uint8_t)((page & 1) << 6 | (pos & 7) << 3 | (pos >> 3 & 7));
    ev.screen = ram(g, DT_ADDR_STREAM_SCREEN);
    if (ram(g, DT_ADDR_ROW_SCROLL)) {
        int screen = row_scroll_screen(g, page, pos);
        ev.bind = screen >= 0;
        ev.screen = (uint8_t)(screen >= 0 ? screen : 0);
    } else {
        ev.bind = decodes_screen(g, ev.screen, page);
    }
    if (ram(g, DT_ADDR_PPU_OFF)) {
        begin_blank(e);
        apply_decode(e, &ev);
    } else {
        push(e, e->decode, &e->decodes, &ev);
    }
}

void nw_edits_edited(NwEdits *e, const NwGame *g, uint8_t x, uint8_t page, uint8_t y, const uint8_t metatile[5])
{
    if (!sync_land(e, g)) {
        return;
    }
    NwEditEvent ev;
    memset(&ev, 0, sizeof ev);
    ev.slot = (uint8_t)((page & 1) << 6 | (y >> 2 & 0x38) | (x >> 5 & 7));
    ev.quadrant = (uint8_t)((y >> 3 & 2) | (x >> 4 & 1));
    ev.screen = (uint8_t)nw_world_screen_index(g, ram(g, DT_ADDR_MAP_ROW), page);
    memcpy(ev.tiles, metatile, sizeof ev.tiles);
    ev.palette = metatile[4] & 3;
    push(e, e->edit, &e->edits, &ev);
}

static void hand_over(NwEditEvent *to, uint8_t *to_count, NwEditEvent *from, uint8_t *from_count)
{
    memcpy(to, from, *from_count * sizeof *from);
    *to_count = *from_count;
    *from_count = 0;
}

void nw_edits_frame_end(NwEdits *e, const NwGame *g)
{
    for (int i = 0; i < e->staged_decodes; i++) {
        apply_decode(e, &e->staged_decode[i]);
    }
    for (int i = 0; i < e->staged_edits; i++) {
        apply_edit(e, &e->staged_edit[i]);
    }
    e->staged_decodes = e->staged_edits = 0;
    sync_land(e, g);
    if (ram(g, DT_ADDR_PPU_OFF)) {
        begin_blank(e);
        return;
    }
    e->blank = 0;
    if (ram(g, DT_ADDR_VRAM_PENDING)) {
        hand_over(e->staged_decode, &e->staged_decodes, e->decode, &e->decodes);
    }
    if (ram(g, DT_ADDR_TILE_EDIT_PENDING)) {
        hand_over(e->staged_edit, &e->staged_edits, e->edit, &e->edits);
    }
}

int nw_edits_overlay(const NwEdits *e, const NwGame *g, int row, int page, uint8_t nt[0x400])
{
    int screen = nw_world_screen_index(g, row, page), written = 0;
    for (int cell = 0; cell < 64; cell++) {
        const NwEditSlot *s = &e->slot[(page & 1) << 6 | cell];
        if (!s->bound || s->screen != (uint8_t)screen || !s->edited) {
            continue;
        }
        for (int q = 0; q < 4; q++) {
            if (!(s->edited >> q & 1)) {
                continue;
            }
            int r = (cell >> 3) * 4 + (q >> 1) * 2, c = (cell & 7) * 4 + (q & 1) * 2;
            for (int k = 0; k < 4; k++) {
                if (r + (k >> 1) < TILE_ROWS) {
                    nt[(r + (k >> 1)) * 32 + c + (k & 1)] = s->tiles[q][k];
                }
            }
            uint8_t shift = (uint8_t)(2 * q);
            nt[ATTR_TABLE + cell] = (uint8_t)((nt[ATTR_TABLE + cell] & ~(3u << shift)) | s->palette[q] << shift);
            written++;
        }
    }
    return written;
}

uint16_t nw_edits_columns(const NwEdits *e, const NwGame *g, int row, int page)
{
    int screen = nw_world_screen_index(g, row, page);
    uint16_t columns = 0;
    for (int cell = 0; cell < 64; cell++) {
        const NwEditSlot *s = &e->slot[(page & 1) << 6 | cell];
        if (!s->bound || s->screen != (uint8_t)screen) {
            continue;
        }
        for (int q = 0; q < 4; q++) {
            if (s->edited >> q & 1) {
                columns |= (uint16_t)(1u << ((cell & 7) * 2 + (q & 1)));
            }
        }
    }
    return columns;
}

size_t nw_edits_save(const NwEdits *e, uint8_t *out, size_t cap)
{
    const uint32_t head[3] = { SAVE_MAGIC, SAVE_VERSION, (uint32_t)sizeof *e };
    size_t need = sizeof head + sizeof *e;
    if (out && cap >= need) {
        memcpy(out, head, sizeof head);
        memcpy(out + sizeof head, e, sizeof *e);
    }
    return need;
}

bool nw_edits_load(NwEdits *e, const uint8_t *in, size_t size)
{
    uint32_t head[3] = { 0, 0, 0 };
    if (size == sizeof head + sizeof *e) {
        memcpy(head, in, sizeof head);
    }
    if (head[0] != SAVE_MAGIC || head[1] != SAVE_VERSION || head[2] != sizeof *e) {
        nw_edits_forget(e);
        return false;
    }
    memcpy(e, in + sizeof head, sizeof *e);
    return true;
}
