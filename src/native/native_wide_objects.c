/*
 * native_wide_objects.c - Widescreen actors as the game's own objects
 * (native/native_wide_objects.h): the switch, the picture's edges, the
 * collision the game does not hold, the crossing sprites, the log and the
 * save-state section. Owns no setting.
 */
#include "native/native_wide_objects.h"

#include "decomp/decomp.h"
#include "decomp/wide.h"
#include "native/native_runtime.h"
#include "native/native_wide_watch.h"

#include <string.h>

#define HEAD        12
#define CACHE_PAGES 8
#define WORLD_SLOTS 16

static bool s_on, s_sites;
static FILE *s_log;
static long s_frames;

typedef struct {
    int land, row, page;
    bool has;
    uint8_t classes[64];
} CachedPage;

static CachedPage s_cache[CACHE_PAGES];
static int s_cache_next;

static NwGame game_of(const uint8_t *ram)
{
    size_t size = 0;
    const uint8_t *prg = native_prg(&size);
    return (NwGame){ ram, prg, size };
}

static void cache_forget(void)
{
    for (int i = 0; i < CACHE_PAGES; i++) {
        s_cache[i].page = -1;
    }
}

static const CachedPage *level_page(const uint8_t *ram, int page)
{
    int land = ram[DT_ADDR_LAND], row = ram[DT_ADDR_MAP_ROW];
    for (int i = 0; i < CACHE_PAGES; i++) {
        if (s_cache[i].page == page && s_cache[i].land == land && s_cache[i].row == row) {
            return &s_cache[i];
        }
    }
    CachedPage *c = &s_cache[s_cache_next];
    s_cache_next = (s_cache_next + 1) % CACHE_PAGES;
    NwGame g = game_of(ram);
    c->land = land;
    c->row = row;
    c->page = page;
    c->has = nw_world_collision(&g, row, page, c->classes);
    return c;
}

/* decomp/wide.h: the level data's byte where the game does not hold the
 * block (its tile edit slot is bound to another screen, or unknown). */
static bool collision(uint8_t page, uint8_t cell, uint8_t *byte)
{
    const uint8_t *ram = gRam ? gRam : native_cpu_ram();
    const NwEdits *e = nw_watch_edits();
    if (!e || cell >= NW_EDIT_SLOTS) {
        return false;
    }
    NwGame g = game_of(ram);
    int screen = nw_world_screen_index(&g, ram[DT_ADDR_MAP_ROW], page);
    const NwEditSlot *slot = &e->slot[cell];
    if (slot->bound && slot->screen == screen) {
        return false;
    }
    const CachedPage *c = level_page(ram, page);
    if (!c->has) {
        return false;
    }
    *byte = c->classes[cell & 0x3F];
    return true;
}

void nw_objects_enable(bool on)
{
    if (on == s_on) {
        return;
    }
    s_on = on;
    cache_forget();
    Wide_SetCollision(on ? collision : NULL);
    Wide_Enable(on);
    s_sites = false;
    Decomp_SetWideSites(false);
}

/* The decompiled code at the window's sites while the window holds edges of
 * a wide picture (from a land's first wide frame to the next land or row
 * that is not wide), and after that until the spawner has put its ends back
 * on the camera's 256 columns (a boss pan drops the edges a step before the
 * fight's first spawner step; the original spawner would take the wide ends
 * as its own and never spawn a record the window kept waiting): before, the
 * original runs as without the option. */
static void update_sites(void)
{
    bool want = s_on && (Wide_EdgesHeld() || Wide_Spawner()->valid);
    if (want != s_sites) {
        s_sites = want;
        Decomp_SetWideSites(want);
    }
}

bool nw_objects_on(void)
{
    return s_on;
}

void nw_objects_forget(void)
{
    Wide_Forget();
    cache_forget();
    update_sites();
}

void nw_objects_set_edge(const NwResidentsEdge *edge)
{
    const uint8_t *ram = native_cpu_ram();
    WideEdges e = { edge->wide,        edge->margin_left, edge->margin_right,  edge->bound_left,
                    edge->bound_right, ram[DT_ADDR_LAND], ram[DT_ADDR_MAP_ROW] };
    Wide_SetEdges(&e);
    cache_forget();
    update_sites();
}

int nw_objects_crossing(const uint8_t *ram, NwActorSprite *out, int cap)
{
    static NwActorSprite all[NW_ACTOR_SPRITES_MAX];
    NwGame g = game_of(ram);
    int n = nw_actors_build(&g, all, NW_ACTOR_SPRITES_MAX), k = 0;
    for (int i = 0; i < n && k < cap; i++) {
        if (!all[i].anchor_on) {
            out[k++] = all[i];
        }
    }
    return k;
}

/* The parked objects' slots in a copy of ram (the other world slots empty). */
static const NwGame *parked_image(const uint8_t *ram)
{
    const WideSpawner *sp = Wide_Spawner();
    if (!s_on || !sp->parks) {
        return NULL;
    }
    static uint8_t image[0x800];
    memcpy(image, ram, sizeof image);
    for (int s = 1; s < WORLD_SLOTS; s++) {
        image[DT_ROW_STATUS + s] = 0;
    }
    for (int i = 0; i < sp->parks && 1 + i < WORLD_SLOTS; i++) {
        for (int f = 0; f < WIDE_FIELDS; f++) {
            image[DT_OBJ_BASE + f * WORLD_SLOTS + 1 + i] = sp->park[i][f];
        }
    }
    static NwGame g;
    g = game_of(image);
    return &g;
}

int nw_objects_parked(const uint8_t *ram, NwActorSprite *out, int cap)
{
    const NwGame *g = parked_image(ram);
    return g ? nw_actors_build(g, out, cap) : 0;
}

int nw_objects_parked_band(const uint8_t *ram, NwActorSprite *out, int cap)
{
    static NwActorSprite all[NW_ACTOR_SPRITES_MAX];
    const NwGame *g = parked_image(ram);
    int n = g ? nw_actors_build_all(g, all, NW_ACTOR_SPRITES_MAX) : 0, k = 0;
    for (int i = 0; i < n && k < cap; i++) {
        if (all[i].cut) {
            out[k++] = all[i];
        }
    }
    return k;
}

int nw_objects_list(const uint8_t *ram, NwActorSprite *out, int cap, int *crossing, int *band)
{
    int n = nw_objects_crossing(ram, out, cap);
    *crossing = n;
    n += nw_objects_parked(ram, out + n, cap - n);
    *band = nw_objects_parked_band(ram, out + n, cap - n);
    return n;
}

bool nw_objects_open_log(const char *path)
{
    s_log = fopen(path, "w");
    if (!s_log) {
        fprintf(stderr, "cannot write %s\n", path);
        return false;
    }
    return true;
}

/* "F cam=X win=L-R|- live=N stats... slots: S:kind:record:wx:x0:x1[:h]" */
void nw_objects_log_frame(long frame)
{
    s_frames++;
    if (!s_log) {
        return;
    }
    static NwActorSprite sprites[NW_ACTOR_SPRITES_MAX];
    const uint8_t *ram = native_cpu_ram();
    NwGame g = game_of(ram);
    int n = nw_actors_build(&g, sprites, NW_ACTOR_SPRITES_MAX);
    int x0[WORLD_SLOTS], x1[WORLD_SLOTS];
    for (int s = 0; s < WORLD_SLOTS; s++) {
        x0[s] = 1 << 20;
        x1[s] = -(1 << 20);
    }
    for (int i = 0; i < n; i++) {
        int s = sprites[i].slot;
        x0[s] = sprites[i].x < x0[s] ? sprites[i].x : x0[s];
        x1[s] = sprites[i].x + 8 > x1[s] ? sprites[i].x + 8 : x1[s];
    }
    int camera = ram[DT_ADDR_CAMERA_PAGE] << 8 | ram[DT_ADDR_CAMERA_X];
    GameRam_Enter((uint8_t *)ram);
    bool active = Wide_Active(), edges = Wide_HasEdges();
    uint16_t l = 0, r = 0;
    if (edges) {
        Wide_Window(&l, &r);
    }
    GameRam_Leave();
    const WideStats *st = Wide_Stats();
    fprintf(s_log, "%ld cam=%d land=%d row=%d boss=%d active=%d pic=", frame, camera, ram[DT_ADDR_LAND],
            ram[DT_ADDR_MAP_ROW], ram[DT_ADDR_BOSS_FIGHT] >> 7, active);
    if (edges) {
        fprintf(s_log, "%d-%d", l, r);
    } else {
        fputc('-', s_log);
    }
    fprintf(s_log, " spawns=%u waits=%u wspawns=%u wdrops=%u full=%u culled=%u sat=%u probes=%u parks=%u unparks=%u",
            st->spawns, st->waits, st->wait_spawns, st->wait_drops, st->full, st->culled, st->saturated,
            st->probes_level, st->parks, st->unparks);
    const WideSpawner *sp = Wide_Spawner();
    fputs(" parked=", s_log);
    for (int i = 0; i < sp->parks; i++) {
        fprintf(s_log, "%s%d", i ? "," : "", sp->park[i][(DT_ROW_RECORD - DT_OBJ_BASE) / 16]);
    }
    if (!sp->parks) {
        fputc('-', s_log);
    }
    fputs(" wait=", s_log);
    for (int i = 0; i < sp->waits; i++) {
        fprintf(s_log, "%s%d", i ? "," : "", sp->wait[i]);
    }
    if (!sp->waits) {
        fputc('-', s_log);
    }
    fprintf(s_log, " idx=%d-%d", ram[DT_ADDR_SPAWN_LEFT], ram[DT_ADDR_SPAWN_RIGHT]);
    fputs(" slots=", s_log);
    for (int s = 1; s < WORLD_SLOTS; s++) {
        uint8_t status = ram[DT_ROW_STATUS + s];
        if (!(status & 0x80)) {
            continue;
        }
        int wx = ram[DT_ROW_POS_PAGE + s] << 8 | ram[DT_ROW_POS_X + s];
        fprintf(s_log, "%d:%02X:%d:%d:%02X:%02X:", s, ram[DT_ROW_KIND + s], ram[DT_ROW_RECORD + s], wx, status,
                ram[DT_ROW_FLAGS + s]);
        if (x0[s] <= x1[s]) {
            fprintf(s_log, "%d:%d ", x0[s], x1[s]);
        } else {
            fputs("-:- ", s_log);
        }
    }
    fputc('\n', s_log);
}

void nw_objects_close_log(void)
{
    if (s_log) {
        fclose(s_log);
        s_log = NULL;
    }
}

void nw_objects_report(FILE *f, const char *prefix)
{
    const WideStats *st = Wide_Stats();
    fprintf(f,
            "%sobjects frames=%ld spawns=%u waits=%u wait_spawns=%u wait_drops=%u full=%u kept=%u culled=%u "
            "saturated=%u probes_level=%u parks=%u unparks=%u park_drops=%u park_none=%u\n",
            prefix, s_frames, st->spawns, st->waits, st->wait_spawns, st->wait_drops, st->full, st->kept, st->culled,
            st->saturated, st->probes_level, st->parks, st->unparks, st->park_drops, st->park_none);
}

size_t nw_objects_save_section(uint8_t *out, size_t cap)
{
    if (!s_on) {
        return 0;
    }
    size_t body = Wide_Save(NULL, 0), need = HEAD + body;
    if (out && cap >= need) {
        memcpy(out, NW_OBJECTS_MAGIC, 8);
        uint32_t size = (uint32_t)body;
        memcpy(out + 8, &size, sizeof size);
        Wide_Save(out + HEAD, body);
    }
    return need;
}

bool nw_objects_section_fits(const uint8_t *in, size_t size)
{
    return size == HEAD + Wide_Save(NULL, 0) && !memcmp(in, NW_OBJECTS_MAGIC, 8);
}

void nw_objects_load_section(const uint8_t *in, size_t size)
{
    if (!s_on) {
        return;
    }
    if (!in || !nw_objects_section_fits(in, size) || !Wide_Load(in + HEAD, size - HEAD)) {
        Wide_Forget();
    }
    cache_forget();
    update_sites();
}
