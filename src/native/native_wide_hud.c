/*
 * native_wide_hud.c - the HUD band of the Hor+ picture
 * (native/native_wide_hud.h). Read-only on the machine: it takes the frame's
 * video state, its picture and its RAM, and changes none of them. Owns no
 * setting.
 */
#include "native/native_wide_hud.h"

#include "game/ducktales_symbols.h"
#include "native/native_wide_plan.h"

#include <string.h>

#define HUD_ROWS        6
#define GROUP_RECORDS   16
#define HUD_SPRITES_MAX (3 * GROUP_RECORDS + 1)
#define PARKED_Y        0xEF

enum {
    KIND_HUD = NW_HUD_PIXEL_HUD,
    KIND_FRONT = NW_HUD_PIXEL_FRONT,
    KIND_BEHIND = NW_HUD_PIXEL_BEHIND,
    KIND_WORLD = NW_HUD_PIXEL_WORLD
};

/* Columns where the centre and the right group begin on each HUD tile row
 * (probe of the Amazon, frame 1900: docs/WIDESCREEN.md "HUD"). Row 3 holds
 * TOTAL's $ (tile column 12) and trailing 0 (column 20) in the boxes'
 * notches; the other rows give those columns to the boxes. */
static const int CUT_CENTRE[HUD_ROWS] = { 104, 104, 104, 96, 104, 104 };
static const int CUT_RIGHT[HUD_ROWS] = { 160, 160, 160, 168, 160, 160 };

static NvVideo s_band;
static NvSprite s_hud[HUD_SPRITES_MAX];
static NvSprite s_all[64 + HUD_SPRITES_MAX];
static NvSprite s_behind[64];
static uint16_t s_hud_index[NV_WIDTH * NV_HEIGHT];
static uint16_t s_scratch[NV_WIDTH * NV_HEIGHT];
static NvSource s_hud_src[NV_WIDTH * NV_HEIGHT];
static NvSource s_all_src[NV_WIDTH * NV_HEIGHT];
static NvSource s_behind_src[NV_WIDTH * NV_HEIGHT];
static uint32_t s_hud_argb[NV_WIDTH * NV_HEIGHT];
static uint8_t s_kind[NV_WIDTH * NV_HEIGHT];
static uint8_t s_shown[NV_WIDTH + 2 * NW_MAX_MARGIN];

NwHudPlan nw_hud_plan(int picture_w, int budget_left)
{
    NwHudPlan p;
    int spare = picture_w > NW_GUEST_WIDTH ? picture_w - NW_GUEST_WIDTH : 0;
    int left = budget_left < 0 ? 0 : budget_left > spare ? spare : budget_left;
    p.dx[NW_HUD_LEFT] = 0;
    p.dx[NW_HUD_CENTRE] = left;
    p.dx[NW_HUD_RIGHT] = spare;
    return p;
}

static int hud_row(int y)
{
    int row = y / 8;
    return row < 0 ? 0 : row >= HUD_ROWS ? HUD_ROWS - 1 : row;
}

NwHudGroup nw_hud_group(int x, int y)
{
    int row = hud_row(y);
    return x < CUT_CENTRE[row] ? NW_HUD_LEFT : x < CUT_RIGHT[row] ? NW_HUD_CENTRE : NW_HUD_RIGHT;
}

/* The band shows the pause screen, parted by NW_HUD_PAUSE_CUT. */
static bool pause_band(const NwHudBand *b)
{
    return b->pause_groups && b->ram[DT_ADDR_PAUSE];
}

static NwHudGroup group_of(const NwHudBand *b, int x, int y)
{
    if (pause_band(b)) {
        return x < NW_HUD_PAUSE_CUT ? NW_HUD_LEFT : NW_HUD_RIGHT;
    }
    return nw_hud_group(x, y);
}

bool nw_hud_gate_entry(const uint8_t *ram)
{
    return !(ram[DT_ADDR_HUD_GATE] & 0x80) && !ram[DT_ADDR_MESSAGE] && !ram[DT_ADDR_ENDING] &&
           ram[DT_ADDR_MODE] != DT_MODE_FROZEN;
}

bool nw_hud_gate_message(const uint8_t *ram)
{
    return ram[DT_ADDR_MODE] == DT_MODE_FROZEN && !ram[DT_ADDR_ENDING];
}

bool nw_hud_gate(const uint8_t *ram, bool *paused)
{
    *paused = ram[DT_ADDR_PAUSE] != 0;
    return (ram[DT_ADDR_HUD_GATE] & 0x80) && !ram[DT_ADDR_MESSAGE] && !ram[DT_ADDR_ENDING] &&
           ram[DT_ADDR_MODE] != DT_MODE_FROZEN;
}

static bool hud_allowed(const uint8_t *ram)
{
    bool paused;
    return nw_hud_gate(ram, &paused) && !paused;
}

/* The HUD's sprite records in the builder's order. */
static int records(const uint8_t *ram, NvSprite *out)
{
    static const uint16_t GROUP[3] = { DT_ADDR_HUD_GROUP_HP, DT_ADDR_HUD_GROUP_LIVES, DT_ADDR_HUD_GROUP_TIME };
    uint16_t table = ram[DT_ADDR_LAND] == DT_LAND_HUD_TABLE_OFF ? 0 : 0x1000;
    int n = 0;
    for (int g = 0; g < 3; g++) {
        for (int i = 0; i < GROUP_RECORDS && ram[GROUP[g] + 4 * i] != DT_HUD_RECORD_END_Y; i++) {
            const uint8_t *r = &ram[GROUP[g] + 4 * i];
            out[n++] = (NvSprite){ r[0], r[1], r[2], r[3], table };
        }
    }
    return n;
}

/* OAM entry i is one of the records when it lies in the HUD block (the
 * band's top fetches sprites from $1000, which the NMI does exactly when
 * the builder copied the records first, and i is within the records'
 * count), or when its Y and X are a record's. The RAM is the one after the
 * frame, so a record may have changed since the builder ran (a time digit,
 * a dot, a life, the time box redrawn): either test alone may miss. */
static bool is_record(const uint8_t *e, int i, bool block, const NvSprite *rec, int n)
{
    if (block && i <= n) {
        return true;
    }
    for (int k = 0; k < n; k++) {
        if (e[0] == rec[k].y && e[3] == rec[k].x) {
            return true;
        }
    }
    return false;
}

static NvSprite oam_sprite(const uint8_t *oam, int i)
{
    return (NvSprite){ oam[i * 4], oam[i * 4 + 1], oam[i * 4 + 2], oam[i * 4 + 3], NV_TABLE_LINE };
}

typedef struct {
    int hud, all, behind;
} Lists;

/* The HUD's sprites (sprite 0, then the records) and the band's whole list
 * in drawing order (the OAM, then the records the picture draws over
 * Scrooge), with the gameplay sprites that go behind the background. */
static Lists lists(const NwHudBand *b)
{
    const uint8_t *oam = b->video->oam;
    static NvSprite rec[HUD_SPRITES_MAX];
    int n = hud_allowed(b->ram) ? records(b->ram, rec) : 0;
    int in_oam = 0;
    bool block = (b->video->segment[0].ctrl & NV_CTRL_SPRITE_1000) != 0;
    Lists l = { 0, 0, 0 };
    s_hud[l.hud++] = oam_sprite(oam, 0);
    s_all[l.all++] = oam_sprite(oam, 0);
    for (int i = 1; i < 64; i++) {
        NvSprite s = oam_sprite(oam, i);
        if (s.y >= PARKED_Y || s.y + 1 >= b->top) {
            continue;
        }
        s_all[l.all++] = s;
        if (pause_band(b) || is_record(&oam[i * 4], i, block, rec, n)) {
            s_hud[l.hud++] = s;
            in_oam++;
        } else if (s.attr & 0x20) {
            s_behind[l.behind++] = s;
        }
    }
    if (!in_oam && b->hud_records) {
        for (int i = 0; i < n; i++) {
            s_hud[l.hud++] = rec[i];
            s_all[l.all++] = rec[i];
        }
    }
    return l;
}

static void render(const NvSprite *list, int n, int top, uint16_t *index, NvSource *source)
{
    NvRenderOptions o = { 0, list, n };
    nv_render_source_lines(&s_band, &o, 0, top - 1, index, source);
}

static uint16_t backdrop_index(void)
{
    uint8_t mask = s_band.segment[0].mask;
    uint8_t grey = (mask & NV_MASK_GREYSCALE) ? 0x30 : 0x3F;
    return (uint16_t)((s_band.palette[0] & grey) | (uint16_t)((mask >> 5) << 6));
}

/* Each band pixel's layer: HUD, gameplay in front of or behind the
 * background, or the playfield the split line shows. */
static void classify(const NwHudBand *b, const Lists *l, int split, NwHudResult *r)
{
    for (int y = 0; y < b->top; y++) {
        for (int x = 0; x < NV_WIDTH; x++) {
            int i = y * NV_WIDTH + x;
            NvSource all = s_all_src[i];
            uint8_t kind = KIND_HUD;
            if (all != s_hud_src[i] && NV_SOURCE_PALETTE(all) >= 4) {
                kind = l->behind && s_behind_src[i] == all ? KIND_BEHIND : KIND_FRONT;
            } else if (y == b->top - 1 && x >= split && b->guest[i] != s_hud_argb[i]) {
                kind = KIND_WORLD;
            }
            s_kind[i] = kind;
            r->gameplay += kind != KIND_HUD;
        }
    }
}

static bool visible(int y, int x, uint16_t backdrop)
{
    return s_hud_index[y * NV_WIDTH + x] != backdrop;
}

/* Why the groups cannot part in this frame, NULL when they can. */
static const char *unsafe(const NwHudBand *b, const Lists *l, int split, uint16_t backdrop)
{
    bool pause = pause_band(b);
    for (int y = 0; y < b->top; y++) {
        int row = hud_row(y), last = y == b->top - 1 ? split : NV_WIDTH;
        int cut[2] = { pause ? NW_HUD_PAUSE_CUT : CUT_CENTRE[row], pause ? NW_HUD_PAUSE_CUT : CUT_RIGHT[row] };
        for (int k = 0; k < 2; k++) {
            if (cut[k] < last && visible(y, cut[k] - 1, backdrop) && visible(y, cut[k], backdrop)) {
                return "a HUD line crosses a group cut";
            }
        }
    }
    int tall = (s_band.segment[0].ctrl & NV_CTRL_SPRITE_8X16) ? 16 : 8;
    for (int i = 1; i < l->hud; i++) {
        const NvSprite *s = &s_hud[i];
        for (int y = s->y + 1; y < s->y + 1 + tall && y < b->top; y++) {
            NwHudGroup g = group_of(b, s->x, y);
            if (s->x + 7 < NV_WIDTH && group_of(b, s->x + 7, y) != g) {
                return "a HUD sprite straddles a group cut";
            }
        }
    }
    return NULL;
}

/* The backdrop's colour as the guest shows it on line y. */
static uint32_t line_backdrop(const NwHudBand *b, int y, uint16_t backdrop)
{
    for (int x = 0; x < NV_WIDTH; x++) {
        int i = y * NV_WIDTH + x;
        if (s_kind[i] == KIND_HUD && s_hud_index[i] == backdrop) {
            return b->guest[i];
        }
    }
    return nv_palette_argb()[backdrop & 0x1FF];
}

static void draw_line(const NwHudBand *b, const NwHudResult *r, int y, uint16_t backdrop, uint32_t *row)
{
    uint32_t base = line_backdrop(b, y, backdrop);
    const uint32_t *g = &b->guest[y * NV_WIDTH];
    const uint8_t *kind = &s_kind[y * NV_WIDTH];
    for (int x = 0; x < b->width; x++) {
        row[x] = base;
        s_shown[x] = 0;
    }
    for (int x = 0; x < NV_WIDTH; x++) {
        int px = x + r->dx[group_of(b, x, y)], i = y * NV_WIDTH + x;
        if (px < 0 || px >= b->width) {
            continue;
        }
        row[px] = kind[x] == KIND_HUD ? g[x] : s_hud_argb[i];
        s_shown[px] = s_hud_index[i] != backdrop;
    }
    if (kind[NV_WIDTH - 1] == KIND_WORLD) {
        for (int x = b->guest_x + NV_WIDTH; x < b->width; x++) {
            row[x] = s_shown[x] ? row[x] : g[NV_WIDTH - 1];
        }
    }
    for (int x = 0; x < NV_WIDTH; x++) {
        int px = b->guest_x + x;
        if (kind[x] == KIND_HUD || px < 0 || px >= b->width || (kind[x] == KIND_BEHIND && s_shown[px])) {
            continue;
        }
        row[px] = g[x];
    }
}

/* The band's layers into s_kind, and its HUD render; false when the band
 * cannot be drawn. */
static bool layers(const NwHudBand *b, Lists *l, int *split, NwHudResult *r)
{
    memset(r, 0, sizeof *r);
    if (b->top <= 0 || b->top > NV_HEIGHT || b->width > NV_WIDTH + 2 * NW_MAX_MARGIN || b->video->segment_count < 1) {
        r->state = NW_HUD_NONE;
        return false;
    }
    memcpy(&s_band, b->video, sizeof s_band);
    s_band.segment_count = 1;
    *split = s_band.segment[0].split_column < NV_NO_SPLIT ? s_band.segment[0].split_column : NV_WIDTH;
    s_band.segment[0].split_column = NV_NO_SPLIT;
    *l = lists(b);
    render(s_hud, l->hud, b->top, s_hud_index, s_hud_src);
    render(s_all, l->all, b->top, s_scratch, s_all_src);
    if (l->behind) {
        render(s_behind, l->behind, b->top, s_scratch, s_behind_src);
    }
    nv_to_argb(s_hud_index, s_hud_argb, b->top * NV_WIDTH);
    classify(b, l, *split, r);
    return true;
}

long nw_hud_layers(const NwHudBand *b, uint8_t *kind)
{
    Lists l;
    int split;
    NwHudResult r;
    if (!layers(b, &l, &split, &r)) {
        return -1;
    }
    memcpy(kind, s_kind, (size_t)b->top * NV_WIDTH);
    return r.gameplay;
}

void nw_hud_band(const NwHudBand *b, const NwHudPlan *plan, uint32_t *picture, NwHudResult *r)
{
    Lists l;
    int split;
    if (!layers(b, &l, &split, r)) {
        return;
    }
    uint16_t backdrop = backdrop_index();
    r->why = unsafe(b, &l, split, backdrop);
    r->state = r->why ? NW_HUD_WHOLE : NW_HUD_DOCKED;
    for (int g = 0; g < NW_HUD_GROUPS; g++) {
        r->dx[g] = r->why ? plan->dx[NW_HUD_CENTRE] : plan->dx[g];
    }
    for (int i = 0; i < b->top * NV_WIDTH; i++) {
        r->covered += s_kind[i] != KIND_HUD && s_hud_index[i] != backdrop;
    }
    for (int y = 0; y < b->top; y++) {
        draw_line(b, r, y, backdrop, &picture[y * b->width]);
    }
}

/* The plates' sprite list: the HUD layer's records (sprite 0 left out), or
 * the RAM's while the gate is open. *ram_only: the guest does not draw them. */
static int source_list(const NwHudBand *b, const NwHudSource *out, const Lists *l, bool layered, NvSprite *list,
                       bool *ram_only)
{
    int n = 0;
    for (int i = 1; layered && i < l->hud; i++) {
        list[n++] = s_hud[i];
    }
    *ram_only = false;
    if (!n && out->open) {
        n = records(b->ram, list);
        *ram_only = out->paused || !b->hud_records;
    }
    return n;
}

void nw_hud_source(const NwHudBand *b, NwHudSource *out)
{
    memset(out, 0, sizeof *out);
    out->open = nw_hud_gate(b->ram, &out->paused);
    if (b->video->segment_count < 1) {
        return;
    }
    Lists l = { 0, 0, 0 };
    int split;
    NwHudResult r;
    int top = b->top < NW_HUD_SOURCE_LINES ? b->top : NW_HUD_SOURCE_LINES;
    bool layered = b->top > 0 && layers(b, &l, &split, &r);
    memcpy(&s_band, b->video, sizeof s_band);
    s_band.segment_count = 1;
    s_band.segment[0].split_column = NV_NO_SPLIT;
    static NvSprite list[HUD_SPRITES_MAX];
    bool ram_only;
    int n = source_list(b, out, &l, layered, list, &ram_only);
    NvRenderOptions o = { 0, list, n };
    nv_render_source_lines(&s_band, &o, 0, NW_HUD_SOURCE_LINES - 1, s_scratch, s_all_src);
    uint16_t backdrop = backdrop_index();
    for (int i = 0; i < NW_HUD_SOURCE_LINES * NV_WIDTH; i++) {
        NvSource src = s_all_src[i];
        bool sprite = src != NV_SOURCE_NONE && NV_SOURCE_PALETTE(src) >= 4;
        out->ink[i] = s_scratch[i] == backdrop ? NW_HUD_INK_NONE : sprite ? NW_HUD_INK_SPRITE : NW_HUD_INK_BACKGROUND;
        nv_to_argb(&s_scratch[i], &out->argb[i], 1);
        bool guest = layered && i < top * NV_WIDTH && s_kind[i] == KIND_HUD && s_hud_index[i] == s_scratch[i];
        if (guest && !(ram_only && sprite)) {
            out->argb[i] = b->guest[i];
        }
    }
}
