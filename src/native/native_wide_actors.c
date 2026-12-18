/*
 * native_wide_actors.c - the game's live objects in the Hor+ margins
 * (native/native_wide_actors.h). Read-only on the machine: it takes a RAM
 * image, the PRG and the frame's video state. Owns no setting.
 */
#include "native/native_wide_actors.h"

#include "ducktales/objects.h"
#include "game/ducktales_symbols.h"
#include "native/native_wide_plan.h"

#include <string.h>

#define STATUS_LIVE   0x80
#define STATUS_WORLD  0x20
#define STATUS_HIDDEN 0x10
#define FLAG_FLIP     0x40
#define FLAG_HUD_BAND 0x10
#define FLAG_PRIORITY 0x04
#define FLAG_BLINK    0x02
#define SLOT_SKIPPED  0xFF
#define ATTR_BEHIND   0x20
#define ATTR_FLIP_H   0x40
#define ATTR_FLIP_V   0x80

static uint8_t rd(const NwGame *g, uint16_t addr)
{
    return nw_world_prg(g, DT_SPR_BANK, addr);
}

static uint16_t rd16(const NwGame *g, uint16_t lo, uint16_t hi, uint8_t i)
{
    return (uint16_t)(rd(g, (uint16_t)(lo + i)) | rd(g, (uint16_t)(hi + i)) << 8);
}

static bool carries(uint8_t base, uint8_t offset)
{
    bool carry = base + offset > 0xFF;
    return offset & 0x80 ? !carry : carry;
}

typedef enum {
    BUILD_KEPT, /* every sprite but those the builder deletes for the HUD band */
    BUILD_BAND, /* only those, on its page, kept by both carry tests */
    BUILD_ALL,  /* both, the deleted ones marked cut */
} BuildMode;

static bool left_out(BuildMode mode, bool cut, bool anchor_on, bool x_carry)
{
    switch (mode) {
        case BUILD_KEPT:
            return cut;
        case BUILD_BAND:
            return !cut || !anchor_on || x_carry;
        default:
            return false;
    }
}

typedef struct {
    int dy;       /* signed Y offset from the slot's Y */
    uint8_t dx;   /* X offset */
    uint8_t tile; /* OAM tile */
    uint8_t attr; /* OAM attributes */
} Piece;

static bool has_piece(const Piece *p, int count, const Piece *like, int dy)
{
    for (int k = 0; k < count; k++) {
        if (p[k].dy == dy && p[k].dx == like->dx && p[k].tile == like->tile) {
            return true;
        }
    }
    return false;
}

/* A dangler (kind 6) hangs from its thread: a column of one tile at the
 * top of its metasprite, two sprites or more 8 lines apart with the same
 * tile and X offset. The builder draws the art's fixed length, which at
 * rest under the ceiling runs past the screen's top (the sprites the Y
 * carry drops, and the HUD over the rest); as the dangler drops, the top
 * end comes down with it. The column continued upward, 8 lines at a time,
 * until it covers line 0, with the art's own sprite there that the Y carry
 * dropped; marked cut and thread: the machine draws none of them. */
static int thread_sprites(const Piece *p, int count, int y0, int world, bool anchor_on, uint8_t screen_x, int n,
                          BuildMode mode, NwActorSprite *out, int cap)
{
    int top = 0, length = 1;
    for (int k = 1; k < count; k++) {
        top = p[k].dy < p[top].dy ? k : top;
    }
    while (has_piece(p, count, &p[top], p[top].dy + 8 * length)) {
        length++;
    }
    bool x_carry = carries(screen_x, p[top].dx);
    if (length < 2 || left_out(mode, true, anchor_on, x_carry)) {
        return 0;
    }
    int made = 0, y_top = y0 + p[top].dy;
    for (int j = length - 1; y_top + 8 * j >= -8 && made < cap; j--) {
        int y = y_top + 8 * j;
        if (j < 0 || y < 0) {
            out[made++] = (NwActorSprite){
                world + (int8_t)p[top].dx, y, p[top].tile, p[top].attr, (uint8_t)n, anchor_on, !x_carry, true, true
            };
        }
    }
    return made;
}

static int slot_sprites(const NwGame *g, int n, NwActorSprite *out, int cap, BuildMode mode)
{
    const uint8_t *ram = g->ram;
    uint8_t status = ram[DT_ROW_STATUS + n], flags = ram[DT_ROW_FLAGS + n];
    if (!(status & STATUS_LIVE) || !(status & STATUS_WORLD) || (status & STATUS_HIDDEN) || flags == SLOT_SKIPPED) {
        return 0;
    }
    if ((flags & FLAG_BLINK) && !(ram[DT_ADDR_SPR_PHASE] & 0x02)) {
        return 0;
    }
    int camera = ram[DT_ADDR_CAMERA_PAGE] << 8 | ram[DT_ADDR_CAMERA_X];
    int world = ram[DT_ROW_POS_PAGE + n] << 8 | ram[DT_ROW_POS_X + n];
    bool anchor_on = world - camera >= 0 && world - camera < 256;
    uint8_t screen_x = (uint8_t)(world - camera);
    bool flip = (flags & FLAG_FLIP) != 0;
    uint16_t script = rd16(g, DT_SPR_SCRIPT_LO, DT_SPR_SCRIPT_HI, ram[DT_ROW_ACTION + n]);
    uint8_t id = rd(g, (uint16_t)(script + 2 + (ram[DT_ROW_FRAME + n] & 0x7F)));
    uint16_t meta = rd16(g, DT_SPR_META_LO, DT_SPR_META_HI, id);
    int count = rd(g, meta) + 1;
    uint8_t table = (uint8_t)(rd(g, (uint16_t)(meta + 1)) + (flip ? 1 : 0));
    uint16_t offsets = (uint16_t)(rd16(g, DT_SPR_OFFSET_LO, DT_SPR_OFFSET_HI, table) - 2);
    uint8_t y0 = ram[DT_ROW_Y + n];
    bool band = n != DT_SLOT_SCROOGE && !(flags & FLAG_HUD_BAND);
    static Piece pieces[256];
    int made = 0;
    for (int k = 0; k < count; k++) {
        int at = 2 + 2 * k;
        uint8_t dy = rd(g, (uint16_t)(offsets + at)), dx = rd(g, (uint16_t)(offsets + at + 1));
        uint8_t y = (uint8_t)(y0 + dy);
        bool cut = band && y < DT_HUD_BAND_Y;
        uint8_t attr = (uint8_t)((rd(g, (uint16_t)(meta + at + 1)) ^ (flip ? ATTR_FLIP_H : 0)) |
                                 ((flags & FLAG_PRIORITY) << 3));
        uint8_t tile = rd(g, (uint16_t)(meta + at));
        pieces[k] = (Piece){ (int8_t)dy, dx, tile, attr };
        if (made >= cap || carries(y0, dy) || left_out(mode, cut, anchor_on, carries(screen_x, dx))) {
            continue;
        }
        out[made++] = (NwActorSprite){ world + (int8_t)dx,     y,   tile, attr, (uint8_t)n, anchor_on,
                                       !carries(screen_x, dx), cut, false };
    }
    if (mode != BUILD_KEPT && ram[DT_ROW_KIND + n] == OBJ_KIND_DANGLER) {
        made += thread_sprites(pieces, count, y0, world, anchor_on, screen_x, n, mode, out + made, cap - made);
    }
    return made;
}

static int build(const NwGame *game, NwActorSprite *out, int cap, BuildMode mode)
{
    int n = 0;
    bool descending = game->ram[DT_ADDR_SPR_PHASE] & 1;
    for (int i = 0; i < NW_ACTOR_SLOTS; i++) {
        int slot = descending ? NW_ACTOR_SLOTS - 1 - i : i;
        n += slot_sprites(game, slot, out + n, cap - n, mode);
    }
    return n;
}

int nw_actors_build(const NwGame *game, NwActorSprite *out, int cap)
{
    return build(game, out, cap, BUILD_KEPT);
}

int nw_actors_build_band(const NwGame *game, NwActorSprite *out, int cap)
{
    return build(game, out, cap, BUILD_BAND);
}

int nw_actors_build_all(const NwGame *game, NwActorSprite *out, int cap)
{
    return build(game, out, cap, BUILD_ALL);
}

static uint16_t pattern(const NwActorCanvas *c, const NwActorSprite *s, int row, int h)
{
    int r = (s->attr & ATTR_FLIP_V) ? h - 1 - row : row;
    if (h == 16) {
        return (uint16_t)(((s->tile & 1) ? 0x1000 : 0) + (s->tile & 0xFE) * 16 + (r >= 8 ? 16 : 0) + (r & 7));
    }
    return (uint16_t)(((c->ctrl & NV_CTRL_SPRITE_1000) ? 0x1000 : 0) + s->tile * 16 + r);
}

/* What lies under picture pixel (px, y) where the canvas draws: -1 nothing
 * is drawn there, 0 transparent background, 1 opaque background. */
static int under(const NwActorCanvas *c, const uint8_t *bg_opaque, int px, int y)
{
    if (px < 0 || px >= c->width || px < c->room_x0 || px >= c->room_x1) {
        return -1;
    }
    int gx = px - c->guest_x;
    bool in_guest = gx >= 0 && gx < NV_WIDTH;
    if (!c->guest_bg) {
        return in_guest ? -1 : bg_opaque[(size_t)y * c->width + px];
    }
    return in_guest ? c->guest_bg[y * NV_WIDTH + gx] - 1 : -1;
}

long nw_actors_draw(const NwActorSprite *list, int n, const NwActorCanvas *c, uint16_t *index, const uint8_t *bg_opaque)
{
    static uint8_t taken[(NV_WIDTH + 2 * NW_MAX_MARGIN) * NV_HEIGHT];
    int h = (c->ctrl & NV_CTRL_SPRITE_8X16) ? 16 : 8;
    uint16_t emphasis = (uint16_t)((c->mask >> 5) << 6);
    uint8_t grey = (c->mask & NV_MASK_GREYSCALE) ? 0x30 : 0x3F;
    long drawn = 0;
    if (!(c->mask & NV_MASK_SPRITES) || (size_t)c->width * NV_HEIGHT > sizeof taken) {
        return 0;
    }
    memset(taken, 0, (size_t)c->width * NV_HEIGHT);
    for (int i = 0; i < n; i++) {
        const NwActorSprite *s = &list[i];
        for (int row = 0; row < h; row++) {
            int y = s->y + 1 + row;
            if (y < c->top || y >= NV_HEIGHT) {
                continue;
            }
            uint16_t p = pattern(c, s, row, h);
            uint8_t lo = c->video->chr[p & 0x1FFF], hi = c->video->chr[(p + 8) & 0x1FFF];
            for (int col = 0; col < 8; col++) {
                int px = s->x - c->world_x + col, bg = under(c, bg_opaque, px, y);
                if (bg < 0) {
                    continue;
                }
                int bit = (s->attr & ATTR_FLIP_H) ? col : 7 - col;
                int v = ((lo >> bit) & 1) | (((hi >> bit) & 1) << 1);
                size_t at = (size_t)y * c->width + px;
                if (!v || taken[at]) {
                    continue;
                }
                taken[at] = 1;
                if ((s->attr & ATTR_BEHIND) && bg) {
                    continue;
                }
                index[at] = (uint16_t)((c->video->palette[16 + (s->attr & 3) * 4 + v] & grey) | emphasis);
                drawn++;
            }
        }
    }
    return drawn;
}

static bool in_oam(const NwActorSprite *s, int view_x, const uint8_t oam[256])
{
    int x = s->x - view_x;
    for (int e = 0; e < 64; e++) {
        const uint8_t *o = &oam[e * 4];
        if (o[0] == s->y && o[1] == s->tile && o[2] == s->attr && o[3] == x) {
            return true;
        }
    }
    return false;
}

int nw_actors_check(const NwActorSprite *list, int n, int view_x, const uint8_t oam[256], int *checked)
{
    int matched = 0;
    *checked = 0;
    for (int i = 0; i < n; i++) {
        const NwActorSprite *s = &list[i];
        if (!s->anchor_on || !s->x_fits || s->cut) {
            continue;
        }
        ++*checked;
        matched += in_oam(s, view_x, oam);
    }
    return matched;
}

int nw_actors_found(const NwActorSprite *list, int n, int view_x, const uint8_t oam[256])
{
    int found = 0;
    for (int i = 0; i < n; i++) {
        found += in_oam(&list[i], view_x, oam);
    }
    return found;
}
