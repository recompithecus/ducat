/*
 * wide.c - Widescreen actors in the game's own code (decomp/wide.h,
 * docs/WIDESCREEN.md "Actors at the picture's edge"): the window, the
 * distance and collision rules, the spawner's state. The routines that use
 * it (spawn.c, sprites.c, objcommon.c, player/contact.c, collision.c) do
 * what the original does while it is not active. Owns no setting.
 */
#include "decomp/wide.h"

#include "ducktales/game.h"
#include "ducktales/objects.h"

#include <string.h>

#define WIDE_KEEP      0x40 /* an object closer than this past the window is kept, as past the page */
#define LAND_COUNT     5
#define SCENE_CAMERA   0x02 /* $78 bit 1: the camera moves by a script */
#define STATUS_HIDDEN  0x10
#define KIND_BLOCK     0x08
#define KIND_DROPPER   0x0A
#define SECTION_FIELDS 4
#define BLOCK_SIZE     32 /* a collision map cell: one 32x32 block */
#define BLOCK_COLUMNS  7  /* the cell's column bits */

static bool s_on;
static WideEdges s_edges;
static WideSpawner s_spawner;
static WideStats s_stats;
static WideCollisionFn s_collision;

void Wide_Enable(bool on)
{
    if (on != s_on) {
        Wide_Forget();
    }
    s_on = on;
}

bool Wide_Enabled(void)
{
    return s_on;
}

void Wide_Forget(void)
{
    memset(&s_edges, 0, sizeof s_edges);
    memset(&s_spawner, 0, sizeof s_spawner);
}

void Wide_SetEdges(const WideEdges *e)
{
    if (e->wide) {
        s_edges = *e;
    } else if (s_edges.wide && (e->land != s_edges.land || e->row != s_edges.row)) {
        memset(&s_edges, 0, sizeof s_edges);
    }
}

bool Wide_EdgesHeld(void)
{
    return s_edges.wide;
}

bool Wide_HasEdges(void)
{
    return s_edges.wide && gRam && gLand < LAND_COUNT && gLand == s_edges.land && gMapRow == s_edges.row &&
           !(gBossFight & 0x80) && !(RAM_U8(DT_ADDR_SCENE) & SCENE_CAMERA);
}

bool Wide_Active(void)
{
    return s_on && Wide_HasEdges();
}

void Wide_Window(uint16_t *left, uint16_t *right)
{
    int camera = gCameraPage << 8 | gCameraX;
    int l = camera - s_edges.margin_left, r = camera + 255 + s_edges.margin_right;
    if (l < s_edges.bound_left) {
        l = s_edges.bound_left < camera ? s_edges.bound_left : camera;
    }
    if (r > s_edges.bound_right - 1) {
        r = s_edges.bound_right - 1 > camera + 255 ? s_edges.bound_right - 1 : camera + 255;
    }
    *left = (uint16_t)(l < 0 ? 0 : l);
    *right = (uint16_t)(r > 0x7FFF ? 0x7FFF : r);
}

uint8_t Wide_DistanceX(uint16_t a, uint16_t b)
{
    uint16_t d = (uint16_t)(a >= b ? a - b : b - a);
    if (d > 0xFF && Wide_Active()) {
        s_stats.saturated++;
        return 0xFF;
    }
    return (uint8_t)d;
}

int Wide_OffPage(uint16_t world_x)
{
    if (!Wide_Active()) {
        return 0;
    }
    uint16_t l, r;
    Wide_Window(&l, &r);
    if (world_x >= l && world_x <= r) {
        s_stats.kept++;
        return 1;
    }
    int past = world_x < l ? l - world_x : world_x - r;
    if (past >= WIDE_KEEP) {
        s_stats.culled++;
        return -1;
    }
    return -2;
}

void Wide_SetCollision(WideCollisionFn fn)
{
    s_collision = fn;
}

bool Wide_InGuest(uint8_t page, uint8_t cell)
{
    int camera = gCameraPage << 8 | gCameraX;
    int left = page << 8 | (cell & BLOCK_COLUMNS) * BLOCK_SIZE;
    return left + BLOCK_SIZE > camera && left <= camera + 0xFF;
}

uint8_t Wide_Collision(uint8_t page, uint8_t cell, uint8_t game_byte)
{
    uint8_t byte = game_byte;
    if (!s_collision || !Wide_Active() || Wide_InGuest(page, cell) || !s_collision(page, cell, &byte)) {
        return game_byte;
    }
    s_stats.probes_level += byte != game_byte;
    return byte;
}

WideSpawner *Wide_Spawner(void)
{
    return &s_spawner;
}

bool Wide_KindBoss(uint8_t kind)
{
    return kind == OBJ_KIND_TRANSYLVANIA_BOSS || kind == OBJ_KIND_MINES_BOSS || kind == OBJ_KIND_MOON_BOSS ||
           kind == OBJ_KIND_HIMALAYAS_BOSS || kind == OBJ_KIND_AMAZON_BOSS;
}

bool Wide_KindNative(uint8_t kind, uint8_t status)
{
    return ((kind == KIND_BLOCK || kind == KIND_DROPPER) && (status & STATUS_HIDDEN)) || Wide_KindBoss(kind);
}

WideStats *Wide_Stats(void)
{
    return &s_stats;
}

/* on, the edges (as 16-bit fields), the spawner */
size_t Wide_Save(uint8_t *out, size_t cap)
{
    size_t need = 2 + SECTION_FIELDS * 2 + 2 + sizeof s_spawner;
    if (!out || cap < need) {
        return need;
    }
    size_t k = 0;
    out[k++] = s_on;
    out[k++] = s_edges.wide;
    int fields[SECTION_FIELDS] = { s_edges.margin_left, s_edges.margin_right, s_edges.bound_left, s_edges.bound_right };
    for (int i = 0; i < SECTION_FIELDS; i++) {
        out[k++] = (uint8_t)fields[i];
        out[k++] = (uint8_t)(fields[i] >> 8);
    }
    out[k++] = s_edges.land;
    out[k++] = s_edges.row;
    memcpy(out + k, &s_spawner, sizeof s_spawner);
    return need;
}

bool Wide_Load(const uint8_t *in, size_t size)
{
    if (size != Wide_Save(NULL, 0)) {
        return false;
    }
    size_t k = 1;
    s_edges.wide = in[k++];
    int *fields[SECTION_FIELDS] = { &s_edges.margin_left, &s_edges.margin_right, &s_edges.bound_left,
                                    &s_edges.bound_right };
    for (int i = 0; i < SECTION_FIELDS; i++) {
        *fields[i] = in[k] | in[k + 1] << 8;
        k += 2;
    }
    s_edges.land = in[k++];
    s_edges.row = in[k++];
    memcpy(&s_spawner, in + k, sizeof s_spawner);
    return true;
}
