/*
 * level/spawn.c - the object spawner of bank 6: its tables, its reset, the
 * timed spawns at the camera's edge and the per-frame window update
 * (docs/DECOMPILATION.md).
 */
#include "decomp/level/level_internal.h"
#include "decomp/wide.h"

#include <string.h>

/* ---- the object spawner (bank 6) ----
 *
 * A land's objects are records in five tables ($60-$69: page, world X, the
 * first record of each map row, Y, type), sorted by world X within a row.
 * $AE60 puts both ends of the spawn window ($4C right, $4D left) on the
 * first record at or right of the camera page; every frame $AEA0 moves the
 * end on the side the camera went ($4B) over the records the window
 * ($F3:$F2 to 255 pixels right of it) reaches, spawning each one ($AF2B).
 * $B0AB first spawns the land's timed objects at the far edge.
 *
 * While Widescreen actors is active (decomp/wide.h) the window is the
 * picture's, L..R, and the update follows each end of it on its own
 * (Spawn_UpdateWide). */

#define gSpawnSide     RAM_U8(DT_ADDR_MOVE_SIDE)
#define gSpawnRight    RAM_U8(DT_ADDR_SPAWN_RIGHT)
#define gSpawnLeft     RAM_U8(DT_ADDR_SPAWN_LEFT)
#define gSpawnFirst    RAM_U8(DT_ADDR_SPAWN_FIRST)
#define gSpawnTimer    RAM_U8(DT_ADDR_HELD_SLOT)
#define SPAWN_TABLES   10
#define SPAWN_MAPS     9 /* entries per pointer table: the lands and the scenes */
#define SPAWN_TABLE(i) Ram_GetU16(DT_ADDR_SPAWN_TABLES + 2 * (i), DT_ADDR_SPAWN_TABLES + 2 * (i) + 1)
#define SPAWN_PAGE     0
#define SPAWN_X        1
#define SPAWN_ROWS     2

static uint8_t Spawn_Read(int table, uint8_t index)
{
    uint16_t addr = (uint16_t)(SPAWN_TABLE(table) + index);
    return addr < GAME_RAM_SIZE ? gRam[addr] : rom(addr);
}

/* bank 6 $AE22: the spawn table pointers of map x; $AE20 with the land.
 * Returns the last byte loaded, the original's A. */
uint8_t Spawn_TablesOf(uint8_t x)
{
    Decomp_Enter(DT_B6_SPAWN_TABLES_MAP, 0, x, 0);
    for (int i = 0; i < SPAWN_TABLES; i++) {
        RAM_U8(DT_ADDR_SPAWN_TABLES + i) = rom((uint16_t)(DT_B6_SPAWN_POINTERS + SPAWN_MAPS * i + x));
    }
    return RAM_U8(DT_ADDR_SPAWN_TABLES + SPAWN_TABLES - 1);
}

uint8_t Spawn_Tables(void)
{
    Decomp_Enter(DT_B6_SPAWN_TABLES, 0, 0, 0);
    return Spawn_TablesOf(gLand);
}

/* bank 6 $AE60: both window ends on the first record of the map row at or
 * right of the camera page (or with page bit 7). Returns that index. */
uint8_t Spawn_Reset(void)
{
    Decomp_Enter(DT_B6_SPAWN_RESET, 0, 0, 0);
    gSpawnFirst = Spawn_Read(SPAWN_ROWS, gMapRow);
    uint8_t y = gSpawnFirst;
    for (;;) {
        uint8_t page = Spawn_Read(SPAWN_PAGE, y);
        if ((page & 0x80) || page <= gCameraPage || !++y) {
            break;
        }
    }
    gSpawnRight = y;
    gSpawnLeft = y;
    gSpawnSide = 1;
    return y;
}

/* bank 6 $B105: a timed object of entry *y at world X $03:$02 in the
 * highest free slot, from the type's 4-byte template at $BE16. Returns the
 * slot (0 when every one is taken, which spawns nothing); *y is left as the
 * original's Y, the template's last offset. */
static uint8_t Spawn_Timed(uint8_t *yp)
{
    uint8_t slot;
    uint8_t y = *yp;
    if (!Obj_FindFreeSlot(&slot)) {
        return slot;
    }
    gObjects->y[slot] = rom((uint16_t)(DT_B6_TIMED_Y + y));
    uint8_t type = rom((uint16_t)(DT_B6_TIMED_TYPE + y));
    gScratch4 = (uint8_t)DT_B6_SPAWN_TEMPLATES;
    gScratch5 = (uint8_t)((DT_B6_SPAWN_TEMPLATES >> 8) + (type >> 6 & 1));
    uint16_t t = (uint16_t)(Ram_GetU16(DT_ADDR_SCRATCH4, DT_ADDR_SCRATCH5) + (uint8_t)(type << 2));
    *yp = (uint8_t)((type << 2) + 3);
    gObjects->state[slot] = gObjects->flags[slot] = rom(t);
    gObjects->action[slot] = rom((uint16_t)(t + 1));
    gObjects->kind[slot] = rom((uint16_t)(t + 2));
    gObjects->hitbox[slot] = rom((uint16_t)(t + 3));
    gObjects->animTimer[slot] = 0;
    gObjects->animFrame[slot] = 0;
    gObjects->unk_0690[slot] = 0;
    gObjects->timer[slot] = 0;
    gObjects->unk_06C0[slot] = 0;
    gObjects->worldX[slot] = gScratch2;
    gObjects->worldPage[slot] = gScratch3;
    gObjects->record[slot] = 0xFF;
    gSpawnTimer = slot | 0x80;
    return slot;
}

/* bank 6 $B0AB: outside a boss fight, while no timed object is out ($4F
 * bit 7) and its countdown is done, the timed object the map row has for
 * the page at the far edge of the screen (bit 7 of the entry: a pair, the
 * second at Y $C0 and X mirrored). */
void Spawn_TimedAtEdge(uint8_t *xp, uint8_t *yp)
{
    Decomp_Enter(DT_B6_SPAWN_TIMED, 0, *xp, *yp);
    if ((gBossFight & 0x80) || (gSpawnTimer & 0x80)) {
        return;
    }
    if (gSpawnTimer) {
        gSpawnTimer--;
        return;
    }
    uint8_t row = (uint8_t)(rom((uint16_t)(DT_B6_TIMED_LAND + gLand)) + gMapRow);
    uint8_t y = rom((uint16_t)(DT_B6_TIMED_ROW + row));
    uint8_t edge = *xp = gSpawnSide & 2;
    uint16_t base = (uint16_t)(gCameraPage << 8 | gCameraX);
    if (Wide_Active()) {
        uint16_t left, right;
        Wide_Window(&left, &right);
        base = edge ? left : (uint16_t)(right - 0xFF);
    }
    uint16_t x = (uint16_t)(base + (rom((uint16_t)(DT_B6_TIMED_EDGE + edge)) |
                                    rom((uint16_t)(DT_B6_TIMED_EDGE + 1 + edge)) << 8));
    gScratch2 = (uint8_t)x;
    gScratch3 = (uint8_t)(x >> 8);
    for (;; y++) {
        uint8_t entry = rom((uint16_t)(DT_B6_TIMED_PAGE + y));
        *yp = y;
        if (entry == 0xFF) {
            return;
        }
        gScratch6 = entry & 0x80;
        if ((entry & 0x7F) == gScratch3) {
            break;
        }
        if (y == 0xFF) {
            *yp = 0;
            return;
        }
    }
    if (gScratch6) {
        gScratch7 = y;
        gObjects->y[Spawn_Timed(yp)] = 0xC0;
        *yp = gScratch7;
        gScratch2 ^= 0xF0;
    }
    *xp = Spawn_Timed(yp);
}

/* ---- the spawner at the picture's edges (decomp/wide.h) ---- */

static uint16_t Record_X(uint8_t y)
{
    return (uint16_t)(Spawn_Read(SPAWN_PAGE, y) << 8 | Spawn_Read(SPAWN_X, y));
}

/* The template of record y's type ($BE16): status in [0], kind in [2]. */
static uint16_t Record_Template(uint8_t y)
{
    uint8_t type = Spawn_Read(4, y);
    return (uint16_t)(DT_B6_SPAWN_TEMPLATES + ((type >> 6 & 1) << 8) + (uint8_t)(type << 2));
}

static bool Record_Native(uint8_t y)
{
    uint16_t t = Record_Template(y);
    return Wide_KindNative(rom((uint16_t)(t + 2)), rom(t));
}

static bool Slot_Free(void)
{
    for (int x = 1; x < OBJ_SLOTS; x++) {
        if (!(gObjects->state[x] & OBJ_STATUS_LIVE)) {
            return true;
        }
    }
    return false;
}

/* Whether the spawner's $AF2B would take a slot for record y. */
static bool Record_NeedsSlot(uint8_t y)
{
    if (RAM_U8(DT_ADDR_CONSUMED + (y >> 3)) & (1 << (y & 7))) {
        return false;
    }
    for (int x = 1; x < OBJ_SLOTS; x++) {
        if (gObjects->record[x] == y && (gObjects->state[x] & OBJ_STATUS_LIVE)) {
            return false;
        }
    }
    return true;
}

#define PARK_RECORD (DT_ROW_RECORD - DT_OBJ_BASE) / OBJ_SLOTS /* the field of $07F0 */
#define PARK_NEAR   32                                        /* columns past the guest's an object comes back at */
#define PARK_MARGIN 32 /* a visible object is parked for one this much nearer Scrooge */

static uint16_t Parked_X(const uint8_t *b)
{
    return (uint16_t)(b[(DT_ROW_POS_PAGE - DT_OBJ_BASE) / OBJ_SLOTS] << 8 |
                      b[(DT_ROW_POS_X - DT_OBJ_BASE) / OBJ_SLOTS]);
}

static bool Parked(const WideSpawner *s, uint8_t y)
{
    for (int i = 0; i < s->parks; i++) {
        if (s->park[i][PARK_RECORD] == y) {
            return true;
        }
    }
    return false;
}

/* Kinds that write other slots (their children, a linked part): their slot
 * is never parked, so no link points at a freed slot. */
static bool Kind_Linked(uint8_t kind)
{
    return kind == 0x07 || kind == 0x12 || kind == 0x1C || kind == 0x26;
}

static uint16_t Distance(uint16_t a, uint16_t b)
{
    return (uint16_t)(a > b ? a - b : b - a);
}

/* A slot for an object at world X `want`: the record object outside the
 * guest's columns that is least needed, parked. A hidden one (it draws
 * nothing) goes first, the farthest from Scrooge; a visible one only on the
 * side the camera moves away from and when it is farther from Scrooge than
 * `want` by PARK_MARGIN, so the slots go to the objects nearest him. False
 * when none qualifies or the list is full. */
static bool Park_One(WideSpawner *s, uint16_t want)
{
    if (s->parks == WIDE_PARK_MAX) {
        return false;
    }
    uint16_t camera = (uint16_t)(gCameraPage << 8 | gCameraX), scrooge = Obj_GetWorldX(PLAYER_SLOT);
    int best = 0;
    long best_score = -1;
    for (int x = 1; x < OBJ_SLOTS; x++) {
        uint8_t st = gObjects->state[x];
        if (!(st & OBJ_STATUS_LIVE) || !(st & OBJ_STATUS_WORLD) || gObjects->record[x] == 0xFF ||
            (x | 0x80) == gSpawnTimer || Kind_Linked(gObjects->kind[x])) {
            continue;
        }
        uint16_t wx = Obj_GetWorldX(x);
        if (wx + PARK_NEAR >= camera && wx <= camera + 0xFF + PARK_NEAR) {
            continue;
        }
        uint16_t d = Distance(wx, scrooge);
        bool hidden = st & OBJ_STATUS_HIDDEN;
        bool trailing = (gSpawnSide & 1) ? wx < scrooge : (gSpawnSide & 2) ? wx > scrooge : true;
        if (!hidden && (!trailing || d < Distance(want, scrooge) + PARK_MARGIN)) {
            continue;
        }
        long score = d + (hidden ? 0x10000L : 0);
        if (score > best_score) {
            best = x;
            best_score = score;
        }
    }
    if (!best) {
        return false;
    }
    for (int f = 0; f < WIDE_FIELDS; f++) {
        s->park[s->parks][f] = gRam[DT_OBJ_BASE + f * OBJ_SLOTS + best];
    }
    s->parks++;
    gObjects->flags[best] = 0;
    gObjects->state[best] = 0;
    gObjects->record[best] = 0xFF;
    Wide_Stats()->parks++;
    return true;
}

static int Free_Slots(void)
{
    int n = 0;
    for (int x = 1; x < OBJ_SLOTS; x++) {
        n += !(gObjects->state[x] & OBJ_STATUS_LIVE);
    }
    return n;
}

/* Parked objects back into free slots when near the guest's columns (taking
 * another hidden object's slot then) or when two slots are free; dropped
 * when the window left them. */
static void Wide_Unpark(WideSpawner *s, uint16_t left, uint16_t right)
{
    uint16_t camera = (uint16_t)(gCameraPage << 8 | gCameraX);
    bool gone[WIDE_PARK_MAX] = { false };
    int count = s->parks;
    for (int i = 0; i < count; i++) {
        const uint8_t *b = s->park[i];
        uint16_t x = Parked_X(b);
        if (x + 0x40 < left || x > right + 0x40) {
            Wide_Stats()->park_drops++;
            gone[i] = true;
            continue;
        }
        bool near = x + PARK_NEAR >= camera && x <= camera + 0xFF + PARK_NEAR;
        if (near && !Slot_Free() && !Park_One(s, x)) {
            Wide_Stats()->park_none++;
        }
        uint8_t slot;
        if ((near || Free_Slots() >= 2) && Obj_FindFreeSlot(&slot)) {
            for (int f = 0; f < WIDE_FIELDS; f++) {
                gRam[DT_OBJ_BASE + f * OBJ_SLOTS + slot] = b[f];
            }
            Wide_Stats()->unparks++;
            gone[i] = true;
        }
    }
    int kept = 0;
    for (int i = 0; i < s->parks; i++) {
        if (i >= count || !gone[i]) {
            memmove(s->park[kept++], s->park[i], WIDE_FIELDS);
        }
    }
    s->parks = (uint8_t)kept;
}

static void Wait_Add(WideSpawner *s, uint8_t y)
{
    for (int i = 0; i < s->waits; i++) {
        if (s->wait[i] == y) {
            return;
        }
    }
    if (s->waits < WIDE_WAIT_MAX) {
        s->wait[s->waits++] = y;
        Wide_Stats()->waits++;
    }
}

static bool In_Guest(uint16_t x)
{
    uint16_t camera = (uint16_t)(gCameraPage << 8 | gCameraX);
    return x >= camera && x <= camera + 0xFF;
}

/* Record y entering the window: spawned now, or kept waiting for the guest's
 * columns (a native kind) or a free slot. */
static void Wide_SpawnRecord(WideSpawner *s, uint8_t y, uint8_t *xp)
{
    if (Parked(s, y)) {
        return;
    }
    if (Record_Native(y) && !In_Guest(Record_X(y))) {
        Wait_Add(s, y);
        return;
    }
    if (Record_NeedsSlot(y) && !Slot_Free() && !Park_One(s, Record_X(y))) {
        Wide_Stats()->full++;
        Wait_Add(s, y);
        return;
    }
    Wide_Stats()->spawns++;
    *xp = Obj_SpawnRecord(y);
}

static void Wide_Waiting(WideSpawner *s, uint16_t left, uint16_t right, uint8_t *xp)
{
    int kept = 0;
    for (int i = 0; i < s->waits; i++) {
        uint8_t y = s->wait[i];
        uint16_t x = Record_X(y);
        if (x < left || x > right) {
            Wide_Stats()->wait_drops++;
            continue;
        }
        if (Parked(s, y)) {
            continue;
        }
        if ((Record_Native(y) && !In_Guest(x)) || (Record_NeedsSlot(y) && !Slot_Free() && !Park_One(s, x))) {
            s->wait[kept++] = y;
            continue;
        }
        Wide_Stats()->wait_spawns++;
        *xp = Obj_SpawnRecord(y);
    }
    s->waits = (uint8_t)kept;
}

/* Each end of the window on its own: the right end moved right spawns the
 * records it reaches and moved left passes them back; the left end the
 * same, mirrored. The ends keep $4C at the first record right of R and $4D
 * at the first at or right of L. Out of the active window (a frame that is
 * not wide, a boss fight), the ends go back to the camera's 256 columns once,
 * spawning the waiting records they hold, and the original update runs from
 * the next step. False, with nothing done, when the window is not active
 * and the game moved the ends itself (a row change or a respawn reset them):
 * the original update runs this step. */
static bool Spawn_UpdateWide(uint8_t *xp, uint8_t *yp)
{
    WideSpawner *s = Wide_Spawner();
    bool active = Wide_Active();
    uint16_t camera = (uint16_t)(gCameraPage << 8 | gCameraX);
    uint16_t left = camera, right = (uint16_t)(camera + 0xFF);
    bool stale = !s->valid || s->land != gLand || s->row != gMapRow || s->first != gSpawnFirst ||
                 s->index_left != gSpawnLeft || s->index_right != gSpawnRight;
    if (!active && stale) {
        s->valid = 0;
        s->waits = 0;
        s->parks = 0;
        return false;
    }
    if (active) {
        Spawn_TimedAtEdge(xp, yp);
        Wide_Window(&left, &right);
    }
    if (stale) {
        s->left = camera;
        s->right = (uint16_t)(camera + 0xFF);
        s->waits = 0;
        s->parks = 0;
    }
    gScratch0 = (uint8_t)left;
    gScratch1 = (uint8_t)(left >> 8);
    gScratch2 = (uint8_t)right;
    gScratch3 = (uint8_t)(right >> 8);
    if (right > s->right) {
        while (Record_X(gSpawnRight) <= right) {
            Wide_SpawnRecord(s, gSpawnRight, xp);
            if (!++gSpawnRight) {
                break;
            }
        }
    } else if (right < s->right) {
        while (gSpawnRight != gSpawnFirst && Record_X((uint8_t)(gSpawnRight - 1)) > right) {
            gSpawnRight--;
        }
    }
    if (left < s->left) {
        while (gSpawnLeft != gSpawnFirst && Record_X((uint8_t)(gSpawnLeft - 1)) >= left) {
            Wide_SpawnRecord(s, (uint8_t)(gSpawnLeft - 1), xp);
            gSpawnLeft--;
        }
    } else if (left > s->left) {
        while (Record_X(gSpawnLeft) < left && gSpawnLeft != gSpawnRight) {
            gSpawnLeft++;
        }
    }
    Wide_Unpark(s, left, right);
    Wide_Waiting(s, left, right, xp);
    *yp = gSpawnSide & 1 ? gSpawnLeft : gSpawnRight;
    s->left = left;
    s->right = right;
    s->index_left = gSpawnLeft;
    s->index_right = gSpawnRight;
    s->first = gSpawnFirst;
    s->land = gLand;
    s->row = gMapRow;
    s->valid = active;
    if (!active) {
        s->waits = 0;
        s->parks = 0;
    }
    return true;
}

/* bank 6 $AEA0. X and Y are left as the original leaves them (a caller's
 * task_yield keeps them): X the last record spawn's or the timed spawn's, Y
 * the right index ($4C) after a move left, the left one ($4D) after a move
 * right, else the timed spawn's. */
void Spawn_Update(uint8_t *xp, uint8_t *yp)
{
    Decomp_Enter(DT_B6_SPAWN, 0, *xp, *yp);
    if ((Wide_Active() || Wide_Spawner()->valid) && Spawn_UpdateWide(xp, yp)) {
        return;
    }
    Spawn_TimedAtEdge(xp, yp);
    unsigned right = (unsigned)(gCameraPage << 8 | gCameraX) + 0xFF;
    gScratch0 = gCameraX;
    gScratch1 = gCameraPage;
    gScratch2 = (uint8_t)right;
    gScratch3 = (uint8_t)(right >> 8);
    uint16_t left = (uint16_t)(gScratch1 << 8 | gScratch0);
    uint16_t edge = (uint16_t)(gScratch3 << 8 | gScratch2);
#define RECORD_X(y) ((uint16_t)(Spawn_Read(SPAWN_PAGE, (y)) << 8 | Spawn_Read(SPAWN_X, (y))))
    if (!(gSpawnSide & 3)) {
        return;
    }
    if (!(gSpawnSide & 1)) {
        while (gSpawnLeft != gSpawnFirst && RECORD_X((uint8_t)(gSpawnLeft - 1)) >= left) {
            *xp = Obj_SpawnRecord((uint8_t)(gSpawnLeft - 1));
            if (!--gSpawnLeft) {
                break;
            }
        }
        while (gSpawnRight != gSpawnFirst && RECORD_X((uint8_t)(gSpawnRight - 1)) >= edge) {
            if (--gSpawnRight == gSpawnFirst) {
                break;
            }
        }
        *yp = gSpawnRight;
        return;
    }
    while (RECORD_X(gSpawnRight) <= edge) {
        *xp = Obj_SpawnRecord(gSpawnRight);
        if (!++gSpawnRight) {
            break;
        }
    }
    uint8_t y = gSpawnLeft;
    while (RECORD_X(y) <= left && ++y) {
    }
    gSpawnLeft = *yp = y;
#undef RECORD_X
}
