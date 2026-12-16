/*
 * native_wide_band.c - the HUD band coverage measure (native/native_wide_band.h).
 * Offline only (ducktales_native); read-only on the machine. Owns no setting.
 */
#include "native/native_wide_band.h"

#include "game/ducktales_symbols.h"

#include "cyc_png.h"

#include <limits.h>
#include <stdlib.h>
#include <string.h>

#define BLACK            0xFF000000u
#define ROW_LINES        NV_HEIGHT
#define MAP_PAGES        8
#define LANDS            5
#define ARENA_GRID       0xCF73u /* map 5's grid: one screen id per arena (docs/LEVELS.md, hypothesis) */
#define FINAL_ARENA      5
#define MAX_W            (NW_GUEST_WIDTH + 2 * NW_MAX_MARGIN)
#define CACHE            40
#define BOSS_BIT         0x80
#define OK_PERMILLE      20               /* a mapping is verified when under 2 % of its compared pixels differ */
#define NONE_PERMILLE    50               /* and under 5 % of the playfield has no decode */
#define MIN_CHECKED      (NV_WIDTH * 120) /* and at least half of the picture was compared */
#define HUD_TILE_ROWS    6
#define EDGE_GUARD       16 /* columns at the view's edges left out of the nametable check (streaming) */
#define SPRITE_PALETTE_0 4
#define SPLIT_TILE       0x21 /* sprite 0, the split sprite at X 8 ($C006) */
#define SPLIT_X          8

typedef enum {
    MAP_NONE,
    MAP_ROW,
    MAP_SCROLL,
    MAP_ARENA
} MapKind;

static const char *const MAP_NAME[] = { "none", "row", "scroll", "arena" };

typedef enum {
    D_SAME,
    D_ADJ,
    N_TOP,
    N_SEALED,
    N_BOUNDS,
    N_NODATA,
    CLASSES
} Class;

typedef struct {
    int row, page, arena;
    bool ok;
    uint16_t index[NV_WIDTH * NV_HEIGHT];
} Page;

typedef struct {
    long frame;
    int land, row, rows, cam_x, cam_page, top;
    uint8_t e9, fb, e8, ea, f8, s78;
    const NvSegment *pf;
    int view_x;
    MapKind map;
    int arena, w0;
    long vdiff, vchecked, vnone;
    bool verified;
    int nt1_match, nt1_checked;
    long fill_opaque, fill_px;
} State;

typedef struct {
    bool mapped;
    NwSpan span;
    int bl, br; /* world columns with data, [bl, br) */
} Ctx;

static State s = { .frame = -1 };
static Page s_pages[CACHE];
static int s_page_count;
static NvVideo s_video;
static uint8_t s_nt[0x400];
static uint8_t s_ram[0x800];
static uint16_t s_guest_bg[NV_WIDTH * NV_HEIGHT];
static uint16_t s_guest_index[NV_WIDTH * NV_HEIGHT];
static NvSource s_guest_source[NV_WIDTH * NV_HEIGHT];
static uint32_t s_hudless[MAX_W * NV_HEIGHT];

static int floor_div(int a, int b)
{
    return a >= 0 ? a / b : -((-a + b - 1) / b);
}

static int mod(int a, int b)
{
    return (a % b + b) % b;
}

static bool decode(const NwFrame *f, int row, int page, int arena)
{
    if (arena < 0) {
        return nw_world_page(&f->game, row, page, s_nt);
    }
    memcpy(s_ram, f->game.ram, sizeof s_ram);
    unsigned grid = ARENA_GRID + (unsigned)arena;
    s_ram[DT_ADDR_MAP_GRID] = (uint8_t)grid;
    s_ram[DT_ADDR_MAP_GRID + 1] = (uint8_t)(grid >> 8);
    s_ram[DT_ADDR_MAP_ROWS] = 1;
    s_ram[DT_ADDR_MAP_STRIDE] = 1;
    NwGame g = { s_ram, f->game.prg, f->game.prg_size };
    return nw_world_page(&g, 0, 0, s_nt);
}

/* Page (row, page) of the land's map, or the arena screen, drawn like
 * native_wide.c's draw_page: the frame's CHR, palette and playfield control,
 * the background on, no sprites. NULL: no screen there. */
static const uint16_t *page_pixels(const NwFrame *f, int row, int page, int arena)
{
    for (int i = 0; i < s_page_count; i++) {
        Page *p = &s_pages[i];
        if (p->row == row && p->page == page && p->arena == arena) {
            return p->ok ? p->index : NULL;
        }
    }
    if (s_page_count == CACHE) {
        return NULL;
    }
    Page *p = &s_pages[s_page_count++];
    p->row = row;
    p->page = page;
    p->arena = arena;
    p->ok = decode(f, row, page, arena);
    if (!p->ok) {
        return NULL;
    }
    NvVideo *v = &s_video;
    memcpy(v->chr, f->video->chr, sizeof v->chr);
    memcpy(v->palette, f->video->palette, sizeof v->palette);
    memcpy(v->ciram[0], s_nt, sizeof s_nt);
    memcpy(v->ciram[1], s_nt, sizeof s_nt);
    v->mirroring = NV_MIRROR_VERTICAL;
    v->segment_count = 1;
    v->segment[0] = (NvSegment){ 0, s.pf->ctrl, (uint8_t)(s.pf->mask | NV_MASK_BG | NV_MASK_BG_LEFT), 0, 0, NV_NO_SPLIT,
                                 0, 0 };
    static const NvSprite none[1];
    NvRenderOptions bg_only = { 0, none, 0 };
    nv_render(v, &bg_only, p->index, NULL);
    return p->index;
}

static bool sample(const NwFrame *f, MapKind kind, int arena, int wx, int wy, uint16_t *px)
{
    if (wx < 0 || wy < 0 || wx >= MAP_PAGES * NW_PAGE_PIXELS) {
        return false;
    }
    int page = wx / NW_PAGE_PIXELS, row = wy / ROW_LINES;
    const uint16_t *p = NULL;
    if (kind == MAP_ARENA) {
        p = row == 0 && page == s.cam_page ? page_pixels(f, 0, page, arena) : NULL;
    } else if (row < s.rows) {
        p = page_pixels(f, row, page, -1);
    }
    if (!p) {
        return false;
    }
    *px = p[(wy % ROW_LINES) * NV_WIDTH + wx % NW_PAGE_PIXELS];
    return true;
}

static void score(const NwFrame *f, MapKind kind, int arena, int w0, long *checked, long *differ, long *none)
{
    *checked = *differ = *none = 0;
    for (int y = s.top + 1; y < NV_HEIGHT; y++) {
        for (int x = 0; x < NV_WIDTH; x++) {
            uint16_t px;
            if (!sample(f, kind, arena, s.view_x + x, w0 + y, &px)) {
                (*none)++;
                continue;
            }
            (*checked)++;
            *differ += px != s_guest_bg[y * NV_WIDTH + x];
        }
    }
}

static void consider(const NwFrame *f, MapKind kind, int arena, int w0)
{
    long checked, differ, none;
    score(f, kind, arena, w0, &checked, &differ, &none);
    if (checked > 0 && (s.map == MAP_NONE || checked - differ > s.vchecked - s.vdiff)) {
        s.map = kind;
        s.arena = arena;
        s.w0 = w0;
        s.vchecked = checked;
        s.vdiff = differ;
        s.vnone = none;
    }
}

static int nametable_line(uint16_t y)
{
    int coarse = (y >> 3) & 31;
    return coarse < 30 ? coarse * 8 + (y & 7) : -1;
}

/* The world Y of the guest's line 0, from the candidates the frame allows,
 * each checked against the guest's own background. */
static void choose_map(const NwFrame *f)
{
    static const NvSprite none[1];
    NvRenderOptions bg_only = { 0, none, 0 };
    nv_render(f->video, &bg_only, s_guest_bg, NULL);
    if (s.pf->y == s.pf->first_line) {
        consider(f, MAP_ROW, -1, s.row * ROW_LINES);
    } else {
        int line = nametable_line(s.pf->y);
        if (line >= 0) {
            int m = mod(line - s.top, ROW_LINES);
            for (int j = s.row - 2; j <= s.row + 1; j++) {
                consider(f, MAP_SCROLL, -1, j * ROW_LINES + m);
            }
        }
    }
    if (s.fb & BOSS_BIT) {
        consider(f, MAP_ARENA, s.land, 0);
        consider(f, MAP_ARENA, FINAL_ARENA, 0);
    }
    s.verified = s.map != MAP_NONE && s.vchecked >= MIN_CHECKED && s.vdiff * 1000 <= s.vchecked * OK_PERMILLE &&
                 s.vnone * 1000 <= (s.vchecked + s.vnone) * NONE_PERMILLE;
}

/* The game's own nametable 1 (odd pages, where the HUD guard of $C855 does
 * not apply) against the decode, tile rows 0-5, columns well inside the
 * view. */
static void check_nametable(const NwFrame *f)
{
    int odd = s.cam_page | 1;
    if (s.map != MAP_ROW || odd >= MAP_PAGES || !nw_world_page(&f->game, s.row, odd, s_nt)) {
        return;
    }
    for (int tc = 0; tc < 32; tc++) {
        int wx = odd * NW_PAGE_PIXELS + tc * 8;
        if (wx < s.view_x + EDGE_GUARD || wx + 8 > s.view_x + NV_WIDTH - EDGE_GUARD) {
            continue;
        }
        for (int tr = 0; tr < HUD_TILE_ROWS; tr++) {
            s.nt1_checked++;
            s.nt1_match += f->video->ciram[1][tr * 32 + tc] == s_nt[tr * 32 + tc];
        }
    }
}

static void fill(const NwFrame *f)
{
    uint8_t backdrop = f->video->palette[0] & 0x3F;
    for (int y = 0; y < s.top; y++) {
        for (int x = 0; x < NV_WIDTH; x++) {
            uint16_t px;
            if (sample(f, s.map, s.arena, s.view_x + x, s.w0 + y, &px)) {
                s.fill_px++;
                s.fill_opaque += (px & 0x3F) != backdrop;
            }
        }
    }
}

static void read_state(const NwFrame *f, long frame)
{
    const uint8_t *ram = f->game.ram;
    memset(&s, 0, sizeof s);
    s.frame = frame;
    s_page_count = 0;
    s.land = ram[DT_ADDR_LAND];
    s.row = ram[DT_ADDR_MAP_ROW];
    s.rows = ram[DT_ADDR_MAP_ROWS];
    s.cam_page = ram[DT_ADDR_CAMERA_PAGE] & 7;
    s.cam_x = s.cam_page * NW_PAGE_PIXELS + ram[DT_ADDR_CAMERA_X];
    s.e9 = ram[DT_ADDR_ROW_SCROLL];
    s.fb = ram[DT_ADDR_BOSS_FIGHT];
    s.e8 = ram[DT_ADDR_PPU_OFF];
    s.ea = ram[DT_ADDR_HUD_SPLIT];
    s.f8 = ram[DT_ADDR_BG_OFF_BELOW_SPLIT];
    s.s78 = ram[DT_ADDR_SCENE];
    s.top = -1;
    s.arena = -1;
    const NvVideo *v = f->video;
    if (v->segment_count >= 2 && v->segment[0].first_line == 0) {
        s.pf = &v->segment[1];
        s.top = s.pf->first_line;
    }
    if (!s.pf || s.land >= LANDS) {
        return;
    }
    int scroll = s.pf->x & 0x1FF;
    s.view_x = s.cam_x + ((scroll - s.cam_x) % 512 + 512 + 256) % 512 - 256;
    choose_map(f);
    if (s.verified) {
        check_nametable(f);
        fill(f);
    }
}

static void row_run(const NwFrame *f, int row, int *bl, int *br)
{
    int first = s.cam_page, last = s.cam_page;
    if (nw_world_cell(&f->game, row, s.cam_page) == 0xFF) {
        *bl = *br = s.view_x;
        return;
    }
    while (first > 0 && nw_world_cell(&f->game, row, first - 1) != 0xFF) {
        first--;
    }
    while (last + 1 < MAP_PAGES && nw_world_cell(&f->game, row, last + 1) != 0xFF) {
        last++;
    }
    *bl = first * NW_PAGE_PIXELS;
    *br = (last + 1) * NW_PAGE_PIXELS;
}

static Ctx context(const NwFrame *f, const NwPlan *plan, const NwResult *r)
{
    Ctx c = { 0 };
    c.mapped = s.verified;
    if (r->wide) {
        c.span = r->span;
        c.bl = r->bound_left;
        c.br = r->bound_right;
        return c;
    }
    if (!c.mapped) {
        c.span = (NwSpan){ 0, plan->budget_left, plan->budget_left, plan->budget_left + NV_WIDTH };
        c.bl = c.br = 0;
        return c;
    }
    if (s.map == MAP_ARENA) {
        c.bl = s.cam_page * NW_PAGE_PIXELS;
        c.br = c.bl + NW_PAGE_PIXELS;
    } else {
        row_run(f, s.row, &c.bl, &c.br);
    }
    c.bl = c.bl < s.view_x ? c.bl : s.view_x;
    c.br = c.br > s.view_x + NV_WIDTH ? c.br : s.view_x + NV_WIDTH;
    c.span = nw_slide(s.view_x, c.bl, c.br, plan->picture_w, plan->budget_left);
    return c;
}

/* What the level data holds at picture column x in map row `row` (world Y
 * row * 240 + line). */
static Class classify(const NwFrame *f, const Ctx *c, int x, int row)
{
    if (!c->mapped) {
        return N_NODATA;
    }
    int wx = c->span.world_x + x;
    if (row < 0) {
        return N_TOP;
    }
    if (wx < c->bl || wx >= c->br) {
        return N_BOUNDS;
    }
    if (s.map == MAP_ARENA) {
        return row == 0 ? D_SAME : N_SEALED;
    }
    if (row >= s.rows || nw_world_cell(&f->game, row, wx / NW_PAGE_PIXELS) == 0xFF) {
        return N_SEALED;
    }
    return row == s.row ? D_SAME : D_ADJ;
}

/* Band pixel counts by class: guest columns in g, margins in m. Lines of
 * one map row share a class per column. */
static void band_counts(const NwFrame *f, const Ctx *c, int pw, long g[CLASSES], long m[CLASSES])
{
    memset(g, 0, CLASSES * sizeof *g);
    memset(m, 0, CLASSES * sizeof *m);
    for (int y = 0; y < s.top;) {
        int row = c->mapped ? floor_div(s.w0 + y, ROW_LINES) : 0;
        int end = c->mapped ? (row + 1) * ROW_LINES - s.w0 : s.top;
        end = end < s.top ? end : s.top;
        int lines = end - y;
        for (int x = 0; x < pw; x++) {
            Class k = classify(f, c, x, row);
            bool guest = x >= c->span.guest_x && x < c->span.guest_x + NV_WIDTH;
            (guest ? g : m)[k] += lines;
        }
        y = end;
    }
}

static int columns_with_row(const NwFrame *f, const Ctx *c, int pw, int row)
{
    int n = 0;
    for (int x = 0; x < pw; x++) {
        Class k = classify(f, c, x, row);
        n += k == D_SAME || k == D_ADJ;
    }
    return n;
}

static void log_line(FILE *log, const NwFrame *f, const NwPlan *plan, int w, int h, const NwResult *r, const Ctx *c)
{
    int pw = plan->picture_w;
    fprintf(log, "%ld %dx%d land=%d row=%d cam=%d top=%d e9=%d fb=%d e8=%d ea=%d f8=%d s78=%d wide=%d why=\"%s\"",
            s.frame, w, h, s.land, s.row, s.cam_x, s.top, s.e9, s.fb, s.e8, s.ea, s.f8, s.s78, r->wide,
            r->wide ? "" : (r->why ? r->why : "?"));
    fprintf(log, " map=%s arena=%d w0=%d vseam=%ld/%ld vnone=%ld ok=%d", MAP_NAME[s.map], s.arena, s.map ? s.w0 : 0,
            s.vdiff, s.vchecked, s.vnone, s.verified);
    int room_w = r->wide ? (r->room.page_last - r->room.page_first + 1) * NW_PAGE_PIXELS : 0;
    int shown = r->wide ? r->span.room_x1 - r->span.room_x0 : NV_WIDTH;
    fprintf(log, " pw=%d gx=%d view=%d roomw=%d bw=%d mD=%d mB=%d", pw, c->span.guest_x, s.view_x, room_w,
            c->br - c->bl, shown - NV_WIDTH, pw - shown);
    long g[CLASSES], m[CLASSES];
    if (s.top > 0) {
        band_counts(f, c, pw, g, m);
    } else {
        memset(g, 0, sizeof g);
        memset(m, 0, sizeof m);
    }
    fprintf(log, " g=%ld,%ld,%ld,%ld,%ld,%ld m=%ld,%ld,%ld,%ld,%ld,%ld", g[0], g[1], g[2], g[3], g[4], g[5], m[0], m[1],
            m[2], m[3], m[4], m[5]);
    int extra = plan->canvas_h - NV_HEIGHT;
    if (c->mapped && extra > 0) {
        int above = floor_div(s.w0 - 1, ROW_LINES), below = floor_div(s.w0 + NV_HEIGHT, ROW_LINES);
        fprintf(log, " vx=%d up=%d down=%d", extra, columns_with_row(f, c, pw, above),
                columns_with_row(f, c, pw, below));
    }
    fprintf(log, " nt1=%d/%d fill=%ld/%ld\n", s.nt1_match, s.nt1_checked, s.fill_opaque, s.fill_px);
}

/* The HUD-less picture: lines 0 to the split line (included: the HUD covers
 * its first columns) from the level data where c finds it, black where it
 * finds none, the guest's gameplay sprites (pattern table $0000) kept in the
 * guest's columns; below the split the current picture (wide frames) or the
 * guest frame and the level data around it (c). */
static void hudless(const NwFrame *f, const NwPlan *plan, const NwResult *r, const Ctx *c, const uint32_t *picture)
{
    int pw = plan->picture_w;
    nv_render_source(f->video, NULL, s_guest_index, s_guest_source);
    for (int y = 0; y < NV_HEIGHT; y++) {
        int row = floor_div(s.w0 + y, ROW_LINES);
        for (int x = 0; x < pw; x++) {
            uint32_t *out = &s_hudless[y * pw + x];
            int gx = x - c->span.guest_x;
            bool guest = gx >= 0 && gx < NV_WIDTH, band = y <= s.top;
            if (!c->mapped || (!band && r->wide)) {
                *out = picture[y * pw + x];
                continue;
            }
            if (!band && guest) {
                *out = f->argb[y * NV_WIDTH + gx];
                continue;
            }
            uint16_t px;
            Class k = classify(f, c, x, row);
            bool data = (k == D_SAME || k == D_ADJ) && sample(f, s.map, s.arena, c->span.world_x + x, s.w0 + y, &px);
            *out = BLACK;
            if (data) {
                nv_to_argb(&px, out, 1);
            }
            if (guest) {
                NvSource src = s_guest_source[y * NV_WIDTH + gx];
                bool split = NV_SOURCE_TILE(src) == SPLIT_TILE && gx >= SPLIT_X && gx < SPLIT_X + 8;
                if (src != NV_SOURCE_NONE && NV_SOURCE_PALETTE(src) >= SPRITE_PALETTE_0 &&
                    NV_SOURCE_TILE(src) < 0x100 && !split) {
                    *out = f->argb[y * NV_WIDTH + gx];
                }
            }
        }
    }
}

static bool write_media(const NwPlan *plan, int w, int h, long frame, const char *dir, const char *kind,
                        const uint32_t *pic)
{
    char path[1024];
    snprintf(path, sizeof path, "%s/%dx%d-%06ld-%s-px.png", dir, w, h, frame, kind);
    bool ok = cyc_write_png(path, pic, plan->picture_w, plan->picture_h);
    uint32_t *window = (uint32_t *)malloc((size_t)w * (size_t)h * sizeof *window);
    if (!window) {
        return false;
    }
    nw_window(plan, w, h, pic, window);
    snprintf(path, sizeof path, "%s/%dx%d-%06ld-%s.png", dir, w, h, frame, kind);
    ok = cyc_write_png(path, window, w, h) && ok;
    free(window);
    return ok;
}

bool nw_band_frame(const NwFrame *f, const NwPlan *plan, int w, int h, const NwResult *r, const uint32_t *picture,
                   long frame, FILE *log, const char *out_dir)
{
    if (plan->picture_w > MAX_W) {
        return true;
    }
    if (s.frame != frame) {
        read_state(f, frame);
    }
    Ctx c = context(f, plan, r);
    if (log) {
        log_line(log, f, plan, w, h, r, &c);
    }
    if (!out_dir) {
        return true;
    }
    bool ok = write_media(plan, w, h, frame, out_dir, "docked", picture);
    if (!r->wide && c.mapped) {
        hudless(f, plan, r, &c, picture);
        ok = write_media(plan, w, h, frame, out_dir, "hudless-data", s_hudless) && ok;
        c.span = (NwSpan){ s.view_x - plan->budget_left, plan->budget_left, plan->budget_left,
                           plan->budget_left + NV_WIDTH };
        c.bl = s.view_x;
        c.br = s.view_x + NV_WIDTH;
    }
    hudless(f, plan, r, &c, picture);
    return write_media(plan, w, h, frame, out_dir, "hudless", s_hudless) && ok;
}
