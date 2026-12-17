/*
 * dt_mods_art.c - 2x art (app_mods.h, docs/MODS.md "2x art"): the presented
 * picture at two art pixels per game pixel. Spike. Presentation only: the
 * machine, its picture and the game-pixel picture every layout is made from
 * stay as they are; this draws their doubled copy and the art's own pixels.
 *
 *   scale     2 once a tile of tiles@2x/ or a sprite of sprites@2x/ is
 *             loaded (dt_mods.c, dt_mods_sprites.c), else 1: nothing here
 *             runs and every picture is the one without it
 *   tables    per game pixel of the guest's 256x240 picture, the art it
 *             shows (AppModsArt): the sprite compositor's for its 2x sprite
 *             replacements (host/ducktales_sprites.c), the tile painting's
 *             for the background tiles with a 2x tile (dt_mods_picture.c),
 *             and the caller's for the level data outside the guest's
 *             columns (app_mods_art_world)
 *   compose   the game-pixel picture doubled; then, where a pixel still
 *             shows what its table entry expects, the entry's 2x2 art
 *             pixels: the world's tiles outside the guest's columns (and in
 *             the band above the split when it shows the world), the guest's
 *             tiles from the split down, the guest's sprites on every line.
 *             A transparent art pixel shows the entry's under colour, or
 *             the 2x tile behind a sprite
 *   limits    background tiles only (a sprite's tile with a 2x tile stays as
 *             the game draws it); no palette mod in the world's entries
 */
#include "mods/app_mods.h"
#include "mods/ducktales/dt_mods_internal.h"
#include "mods/nes/fm_nes.h"

#include <string.h>

#define GUEST_PIXELS (NV_WIDTH * NV_HEIGHT)

static AppModsArt s_sprites[GUEST_PIXELS], s_tiles[GUEST_PIXELS];
static int s_scale = 1;

int app_mods_art_scale(void)
{
    return s_scale;
}

void dt_mods_art_loaded(int scale)
{
    if (scale > s_scale) {
        s_scale = scale > 2 ? 2 : scale;
    }
}

AppModsArt *app_mods_art_begin(void)
{
    if (s_scale < 2) {
        return NULL;
    }
    memset(s_sprites, 0, sizeof s_sprites);
    memset(s_tiles, 0, sizeof s_tiles);
    return s_sprites;
}

AppModsArt *dt_mods_art_tiles(void)
{
    return s_scale < 2 ? NULL : s_tiles;
}

void app_mods_art_world(const NvVideo *video, const NvSource *source, const uint16_t *index, int count, AppModsArt *out)
{
    static const FmNesTile *cache[512 * 4];
    static uint8_t cached[512 * 4];
    const uint32_t *base = nv_palette_argb();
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
            cache[slot] = art && art->w == 16 && art->h == 16 ? art : NULL;
            cached[slot] = 1;
        }
        if (cache[slot]) {
            e->px = &cache[slot]->argb[NV_SOURCE_ROW(s) * 32 + NV_SOURCE_COLUMN(s) * 2];
            e->stride = 16;
            e->step = 1;
        }
    }
}

/* The four art pixels of e over under's, at game pixel (x, y) of out. */
static void quad(uint32_t *out, int w2, int x, int y, const AppModsArt *e, const uint32_t under[4])
{
    const uint32_t *a = e->px;
    const uint32_t art[4] = { a[0], a[e->step], a[e->stride], a[e->stride + e->step] };
    uint32_t keep = (uint32_t)(4 - e->fade);
    uint32_t *o = &out[(size_t)(2 * y) * (size_t)w2 + (size_t)(2 * x)];
    for (int i = 0; i < 4; i++) {
        uint32_t c = art[i];
        o[(i >> 1) * w2 + (i & 1)] = (c >> 24) < 0x80 ? under[i]
                                                      : 0xFF000000u | ((c >> 16 & 0xFF) * keep / 4) << 16 |
                                                            ((c >> 8 & 0xFF) * keep / 4) << 8 | (c & 0xFF) * keep / 4;
    }
}

static void doubled(const AppModsArtFrame *f, uint32_t *out)
{
    int w2 = 2 * f->w;
    for (int y = 0; y < f->h; y++) {
        const uint32_t *in = &f->picture[(size_t)y * (size_t)f->w];
        uint32_t *o = &out[(size_t)(2 * y) * (size_t)w2];
        for (int x = 0; x < f->w; x++) {
            o[2 * x] = o[2 * x + 1] = in[x] | 0xFF000000u;
        }
        memcpy(o + w2, o, (size_t)w2 * sizeof *o);
    }
}

/* A table entry's art at the picture's (x, y), table line `line`, when the
 * picture still shows what it expects and nothing covers it. */
static void tile(const AppModsArtFrame *f, const AppModsArt *e, int x, int y, int line, uint32_t *out)
{
    if (!e->px || x < 0 || x >= f->w || y < 0 || y >= f->h || (f->cover && f->cover[line * f->w + x]) ||
        f->picture[y * f->w + x] != e->expect) {
        return;
    }
    const uint32_t under[4] = { e->under, e->under, e->under, e->under };
    quad(out, 2 * f->w, x, y, e, under);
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
 * world behind it in a band that shows the world, else its own under colour,
 * and in both the 2x tile there. */
static void behind(const AppModsArtFrame *f, int p, int x, const AppModsArt *e, uint32_t under[4])
{
    const AppModsArt *t = &s_tiles[p];
    uint32_t plain = e->under;
    if (f->world && f->world_band && p / NV_WIDTH < f->split) {
        t = &f->world[p / NV_WIDTH * f->w + x];
        plain = t->expect ? t->expect : plain;
    } else if (t->expect != plain) {
        t = NULL;
    }
    for (int i = 0; i < 4; i++) {
        uint32_t c = t && t->px ? t->px[(i >> 1) * t->stride + (i & 1)] : 0;
        under[i] = (c >> 24) < 0x80 ? plain : c | 0xFF000000u;
    }
}

static void guest(const AppModsArtFrame *f, uint32_t *out)
{
    for (int p = 0; p < GUEST_PIXELS; p++) {
        int x = f->guest_x + p % NV_WIDTH, line = p / NV_WIDTH, y = f->guest_y + line;
        const AppModsArt *e = &s_sprites[p];
        if (line >= f->split) {
            tile(f, &s_tiles[p], x, y, line, out);
        }
        if (!e->px || x < 0 || x >= f->w || y < 0 || y >= f->h || f->picture[y * f->w + x] != e->expect) {
            continue;
        }
        uint32_t under[4];
        behind(f, p, x, e, under);
        quad(out, 2 * f->w, x, y, e, under);
    }
}

void app_mods_art_compose(const AppModsArtFrame *f, uint32_t *out)
{
    doubled(f, out);
    world(f, out);
    guest(f, out);
}
