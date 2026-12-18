/*
 * dt_mods_art.c - denser art (app_mods.h, docs/MODS.md "Denser art"): the
 * presented picture on a grid finer than the game's pixels, for art at 2x
 * (two art pixels per game pixel) or 1.5x (three per two). Spike.
 * Presentation only: the machine, its picture and the game-pixel picture
 * every layout is made from stay as they are; this draws their scaled copy
 * and the art's own pixels.
 *
 *   density   APP_ART_2X or APP_ART_1_5X once a tile of tiles@2x/ or
 *             tiles@1.5x/, or a sprite of sprites@2x/ or sprites@1.5x/, is
 *             loaded (dt_mods.c, dt_mods_sprites.c), else APP_ART_1X:
 *             nothing here runs and every picture is the one without it.
 *             One density above 1x at a time (dt_mods_art_loaded)
 *   units     a game pixel is APP_ART_GAME units wide and an art pixel
 *             APP_ART_PIXEL (2x: 2 and 1; 1.5x: 3 and 2), so a 1.5x art
 *             pixel may lie across two game pixels; a table entry names the
 *             unit of its art under the game pixel's corner
 *   tables    per game pixel of the guest's 256x240 picture, the art it
 *             shows (AppModsArt): the sprite compositor's for its denser
 *             sprite replacements (host/ducktales_sprites.c), the tile
 *             painting's for the background tiles with a denser tile
 *             (dt_mods_picture.c), and the caller's for the level data
 *             outside the guest's columns (app_mods_art_world)
 *   compose   the game-pixel picture scaled to the frame's grid (num / den
 *             output pixels per game pixel, nearest); then, where a pixel
 *             still shows what its table entry expects, the entry's art
 *             under each output pixel of it: the world's tiles outside the
 *             guest's columns (and in the band above the split when it
 *             shows the world), the guest's tiles from the split down, the
 *             guest's sprites on every line. A transparent art pixel shows
 *             the entry's under colour, or the denser tile behind a sprite
 *   limits    background tiles only (a sprite's tile with a denser tile
 *             stays as the game draws it); no palette mod in the world's
 *             entries
 */
#include "mods/app_mods.h"
#include "mods/ducktales/dt_mods_internal.h"
#include "mods/nes/fm_nes.h"

#include <stdlib.h>
#include <string.h>

#define GUEST_PIXELS (NV_WIDTH * NV_HEIGHT)

static AppModsArt s_sprites[GUEST_PIXELS], s_tiles[GUEST_PIXELS];
static int s_density = APP_ART_1X;

/* The output grid of the frame being composed: where each game column and
 * row starts, and the unit of its game pixel under each output pixel. */
typedef struct {
    int *x0, *y0;     /* w + 1 and h + 1 entries */
    uint8_t *ux, *uy; /* out_w and out_h entries */
    int out_w, out_h, pixel;
    size_t cap;
} Grid;

static Grid s_grid;

int app_mods_art_density(void)
{
    return s_density;
}

bool dt_mods_art_loaded(int density)
{
    if (density <= APP_ART_1X) {
        return true;
    }
    if (s_density != APP_ART_1X && s_density != density) {
        return false;
    }
    s_density = density;
    return true;
}

AppModsArt *app_mods_art_begin(void)
{
    if (s_density == APP_ART_1X) {
        return NULL;
    }
    memset(s_sprites, 0, sizeof s_sprites);
    memset(s_tiles, 0, sizeof s_tiles);
    return s_sprites;
}

AppModsArt *dt_mods_art_tiles(void)
{
    return s_density == APP_ART_1X ? NULL : s_tiles;
}

AppModsArt dt_mods_art_tile(const FmNesTile *art, int row, int column, uint32_t color)
{
    int game = APP_ART_GAME(s_density);
    return (AppModsArt){
        art->argb, (int16_t)art->w, (int16_t)art->h, (int16_t)(column * game), (int16_t)(row * game), 1, 0, color, color
    };
}

void app_mods_art_world(const NvVideo *video, const NvSource *source, const uint16_t *index, int count, AppModsArt *out)
{
    static const FmNesTile *cache[512 * 4];
    static uint8_t cached[512 * 4];
    const uint32_t *base = nv_palette_argb();
    int side = 4 * s_density;
    memset(cached, 0, sizeof cached);
    for (int p = 0; p < count; p++) {
        AppModsArt *e = &out[p];
        NvSource s = source[p];
        memset(e, 0, sizeof *e);
        if (index[p] == 0xFFFF) {
            continue;
        }
        e->expect = e->under = base[index[p] & 0x1FF];
        if (s == NV_SOURCE_NONE || NV_SOURCE_PALETTE(s) >= 4) {
            continue;
        }
        unsigned tile = NV_SOURCE_TILE(s), group = NV_SOURCE_PALETTE(s), slot = tile * 4 + group;
        if (!cached[slot]) {
            const uint8_t *c = &video->palette[group * 4];
            uint32_t palette = (uint32_t)(video->palette[0] & 0x3F) << 24 | (uint32_t)(c[1] & 0x3F) << 16 |
                               (uint32_t)(c[2] & 0x3F) << 8 | (c[3] & 0x3F);
            uint64_t hash = fm_nes_tile_hash(&video->chr[tile * 16]);
            const FmNesTile *art = fm_nes_tile_find(hash, palette);
            art = art ? art : fm_nes_tile_find(hash, FM_NES_ANY_PALETTE);
            cache[slot] = art && art->w == side && art->h == side ? art : NULL;
            cached[slot] = 1;
        }
        if (cache[slot]) {
            *e = dt_mods_art_tile(cache[slot], NV_SOURCE_ROW(s), NV_SOURCE_COLUMN(s), e->expect);
        }
    }
}

/* ---- the output grid ---- */

static int ceil_div(long long a, long long b)
{
    return (int)(a <= 0 ? 0 : (a + b - 1) / b);
}

void app_mods_art_size(const AppModsArtFrame *f, int *out_w, int *out_h)
{
    *out_w = ceil_div((long long)f->w * f->num, f->den);
    *out_h = ceil_div((long long)f->h * f->num - f->skip_y, f->den);
}

/* One axis: start[g] the first output pixel of game pixel g (n of them, and
 * the end at start[n]), unit[o] the unit of its game pixel that output
 * pixel o's first edge is in. */
static void axis(int n, int num, int den, int skip, int game, int *start, uint8_t *unit)
{
    for (int g = 0; g <= n; g++) {
        start[g] = ceil_div((long long)g * num - skip, den);
    }
    for (int g = 0; g < n; g++) {
        for (int o = start[g]; o < start[g + 1]; o++) {
            long long r = (long long)o * den + skip - (long long)g * num;
            unit[o] = (uint8_t)(r * game / num);
        }
    }
}

static bool grid(const AppModsArtFrame *f)
{
    Grid *g = &s_grid;
    app_mods_art_size(f, &g->out_w, &g->out_h);
    size_t need = (size_t)(f->w + f->h + 2) * sizeof(int) + (size_t)(g->out_w + g->out_h);
    if (need > g->cap) {
        void *grown = realloc(g->x0, need);
        if (!grown) {
            return false;
        }
        g->x0 = grown;
        g->cap = need;
    }
    g->y0 = g->x0 + f->w + 1;
    g->ux = (uint8_t *)(g->y0 + f->h + 1);
    g->uy = g->ux + g->out_w;
    g->pixel = APP_ART_PIXEL(s_density);
    int game = APP_ART_GAME(s_density);
    axis(f->w, f->num, f->den, 0, game, g->x0, g->ux);
    axis(f->h, f->num, f->den, f->skip_y, game, g->y0, g->uy);
    return true;
}

static void scaled(const AppModsArtFrame *f, uint32_t *out)
{
    const Grid *g = &s_grid;
    for (int y = 0; y < f->h; y++) {
        const uint32_t *in = &f->picture[(size_t)y * (size_t)f->w];
        if (g->y0[y] == g->y0[y + 1]) {
            continue;
        }
        uint32_t *o = &out[(size_t)g->y0[y] * (size_t)g->out_w];
        for (int x = 0; x < f->w; x++) {
            uint32_t c = in[x] | 0xFF000000u;
            for (int i = g->x0[x]; i < g->x0[x + 1]; i++) {
                o[i] = c;
            }
        }
        for (int r = g->y0[y] + 1; r < g->y0[y + 1]; r++) {
            memcpy(&out[(size_t)r * (size_t)g->out_w], o, (size_t)g->out_w * sizeof *o);
        }
    }
}

/* The art pixel of e at unit (ux, uy) of its game pixel: 0 (transparent)
 * outside the art, or where there is none. */
static uint32_t sample(const AppModsArt *e, int ux, int uy, int pixel)
{
    if (!e || !e->argb) {
        return 0;
    }
    int lx = e->lx + e->dir * ux, ly = e->ly + uy;
    if (lx < 0 || ly < 0) {
        return 0;
    }
    lx /= pixel, ly /= pixel;
    return lx < e->w && ly < e->h ? e->argb[ly * e->w + lx] : 0;
}

/* e's art over game pixel (x, y) of out: under each output pixel, the art
 * pixel there, else the tile `below` there, else plain. */
static void block(uint32_t *out, int x, int y, const AppModsArt *e, const AppModsArt *below, uint32_t plain)
{
    const Grid *g = &s_grid;
    uint32_t keep = (uint32_t)(4 - e->fade);
    for (int oy = g->y0[y]; oy < g->y0[y + 1]; oy++) {
        uint32_t *o = &out[(size_t)oy * (size_t)g->out_w];
        for (int ox = g->x0[x]; ox < g->x0[x + 1]; ox++) {
            uint32_t c = sample(e, g->ux[ox], g->uy[oy], g->pixel);
            if ((c >> 24) >= 0x80) {
                o[ox] = 0xFF000000u | ((c >> 16 & 0xFF) * keep / 4) << 16 | ((c >> 8 & 0xFF) * keep / 4) << 8 |
                        (c & 0xFF) * keep / 4;
                continue;
            }
            c = sample(below, g->ux[ox], g->uy[oy], g->pixel);
            o[ox] = (c >> 24) >= 0x80 ? c | 0xFF000000u : plain;
        }
    }
}

/* A table entry's art at the picture's (x, y), table line `line`, when the
 * picture still shows what it expects and nothing covers it. */
static void tile(const AppModsArtFrame *f, const AppModsArt *e, int x, int y, int line, uint32_t *out)
{
    if (!e->argb || x < 0 || x >= f->w || y < 0 || y >= f->h || (f->cover && f->cover[line * f->w + x]) ||
        f->picture[y * f->w + x] != e->expect) {
        return;
    }
    block(out, x, y, e, NULL, e->under);
}

static void world(const AppModsArtFrame *f, uint32_t *out)
{
    for (int y = 0; f->world && y < NV_HEIGHT; y++) {
        bool band = y < f->split;
        for (int x = 0; x < f->w; x++) {
            bool guest = x >= f->guest_x && x < f->guest_x + NV_WIDTH;
            if (band ? f->world_band : !guest) {
                tile(f, &f->world[y * f->w + x], x, f->guest_y + y, y, out);
            }
        }
    }
}

/* What a sprite's transparent art pixels show at the guest's pixel p: the
 * world behind it in a band that shows the world, else its own under
 * colour, and in both the denser tile there. */
static const AppModsArt *behind(const AppModsArtFrame *f, int p, int x, const AppModsArt *e, uint32_t *plain)
{
    const AppModsArt *t = &s_tiles[p];
    *plain = e->under;
    if (f->world && f->world_band && p / NV_WIDTH < f->split) {
        t = &f->world[p / NV_WIDTH * f->w + x];
        *plain = t->expect ? t->expect : *plain;
    } else if (t->expect != *plain) {
        t = NULL;
    }
    return t;
}

static void guest(const AppModsArtFrame *f, uint32_t *out)
{
    for (int p = 0; p < GUEST_PIXELS; p++) {
        int x = f->guest_x + p % NV_WIDTH, line = p / NV_WIDTH, y = f->guest_y + line;
        const AppModsArt *e = &s_sprites[p];
        if (line >= f->split) {
            tile(f, &s_tiles[p], x, y, line, out);
        }
        if (!e->argb || x < 0 || x >= f->w || y < 0 || y >= f->h || f->picture[y * f->w + x] != e->expect) {
            continue;
        }
        uint32_t plain;
        const AppModsArt *t = behind(f, p, x, e, &plain);
        block(out, x, y, e, t, plain);
    }
}

bool app_mods_art_compose(const AppModsArtFrame *f, uint32_t *out)
{
    if (!grid(f)) {
        return false;
    }
    scaled(f, out);
    world(f, out);
    guest(f, out);
    return true;
}
