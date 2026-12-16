/*
 * native_wide_residents.c - spike: a resident pool for one object kind at the
 * Hor+ picture's right edge (native/native_wide_residents.h). The residents
 * run the game's own routines in isolated calls (native_runtime.h); the pool
 * writes the machine only at a handoff and when it removes a second spawn of
 * a record it handed off; the picture gets its residents' sprites from their
 * own bytes, never through a slot. Owns no setting.
 *
 *   --wide-residents KIND           hex object kind the pool takes (02: walker)
 *   --wide-residents-shadow RECORD  canary: shadow the record's live slot
 *   --wide-residents-audit on       the audit alone (no pool, writes nothing)
 *   --wide-residents-full A:B       harness: the slot chooser sees no free
 *                                   slot in frames A to B
 *   --wide-residents-log FILE       one line per event and per step:
 *       <frame> spawn rec= kind= wx= dx= iso=<slot> borrowed=0|1
 *       <frame> step rec= wx= y= dx= dir= st= act= af= coll=<cells patched>
 *               fx=<handler writes outside the slot> guest=<sprites in the guest's columns>
 *       <frame> handoff rec= slot= how=edge|spawner dx=
 *       <frame> defer rec= dx= why="no free slot"
 *       <frame> release rec= why=
 *       <frame> duplicate rec= slot=   (a second spawn removed)
 *       <frame> passed rec=            (the spawner passed it: the game's again)
 *       <frame> demote rec= slot= dx=  (the game removed it off its page: back
 *                                       to the pool)
 *       <frame> lost rec= slot= kind=  (removed on its page: beaten or taken)
 *       <frame> show rec= why=exit|pool|deferred|handed dx= sprites= [slot=]
 *               (what the next picture draws of it: native_wide.h; exit:
 *               a handed slot off the page, slot= the game's slot)
 *       <frame> shadow rec= slot= mode=real|margin diff=<field:shadow/game,...>
 *       <frame> violation what=two-slots|pool-and-slot|steal rec= ...
 *       <frame> miss rec= kind= free= handed=   (the spawner passed a record
 *               no slot holds: free slots and live handed slots after it)
 */
#include "native/native_wide_residents.h"

#include "game/ducktales_symbols.h"
#include "native/native_runtime.h"
#include "native/native_wide_actors.h"
#include "native/native_wide_watch.h"
#include "native/native_wide_world.h"

#include "cpu6502.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FIELDS       32
#define F_FLAGS      0
#define F_FRAME      1
#define F_ACTION     2
#define F_Y          4
#define F_X          5
#define F_STATE      16
#define F_KIND       17
#define F_WX         18
#define F_WP         19
#define F_DIR        30
#define F_RECORD     31
#define SLOTS        16
#define POOL         8
#define LIVE         0x80
#define ON_PAGE      0x80
#define CULL         0x40 /* the builder's off-page distance */
#define SPRITES_CAP  256
#define RECORD_NONE  0xFF
#define BANK_SPRITES 5
#define T_PAGE       0 /* the record tables ($60-$69, LEVELS.md) */
#define T_X          1
#define T_TYPE       4
#define LANDS        5 /* $F6 below it: a land */

static const char *const FIELD_NAMES[FIELDS] = {
    "flags", "frame", "action", "atimer", "y",   "x",      "yfrac", "xfrac",  "pose", "690",    "6A0",
    "timer", "6C0",   "6D0",    "6E0",    "6F0", "state",  "kind",  "wx",     "wp",   "740",    "750",
    "sfrac", "speed", "vdir",   "790",    "7A0", "vyfrac", "vy",    "hitbox", "dir",  "record",
};

typedef struct {
    bool used;
    int record;
    uint8_t b[FIELDS];
    long born;
    bool deferred; /* on the page this frame, no free slot */
} Resident;

typedef struct {
    bool used;
    int record, slot;
    bool lost;
    uint8_t last[FIELDS]; /* the slot at the end of the frame before */
    long at;              /* frame of the handoff */
    bool edge;            /* an edge handoff (the game did not spawn it) */
} Handed;

typedef struct {
    bool active, done;
    int slot;
    uint8_t real[FIELDS], margin[FIELDS];
    long frames, real_equal, margin_equal;
} Shadow;

static struct {
    bool on, full;
    int kind, shadow_record;
    long full_first, full_last;
    int last_right, last_land;
    FILE *log;
    Resident pool[POOL];
    Handed handed[POOL];
    Shadow shadow;
    long spawns, borrowed, steps, handoffs_edge, handoffs_spawner, defers, releases, duplicates, passes;
    long coll_patched, coll_steps, guest_sprites, failed_calls;
    long shown, shown_deferred, shown_handed, shown_empty, shown_exit;
    long violations, misses, misses_full, full_frames, demotes, kills;
    bool coll_detail;
    long coll_held;
    uint32_t fx[0x800], fx_builder[0x800];
} s = { .kind = -1, .shadow_record = -1, .full_first = -1, .full_last = -1, .last_right = -1, .last_land = -1 };

bool nw_residents_arg(NwResidentsOptions *o, int argc, char **argv, int *i)
{
    const char *a = argv[*i];
    if (*i + 1 >= argc) {
        return false;
    }
    const char *v = argv[*i + 1];
    char *end;
    if (!strcmp(a, "--wide-residents")) {
        o->kind = (int)strtol(v, &end, 16);
    } else if (!strcmp(a, "--wide-residents-shadow")) {
        o->shadow_record = (int)strtol(v, &end, 10);
    } else if (!strcmp(a, "--wide-residents-log")) {
        o->log_path = v;
        end = (char *)"";
    } else if (!strcmp(a, "--wide-residents-audit")) {
        o->audit = !strcmp(v, "on");
        end = (char *)(o->audit ? "" : v);
    } else if (!strcmp(a, "--wide-residents-full")) {
        o->full_first = strtol(v, &end, 10);
        if (*end != ':') {
            return false;
        }
        o->full_last = strtol(end + 1, &end, 10);
        if (o->full_first < 0 || o->full_last < o->full_first) {
            return false;
        }
    } else {
        return false;
    }
    if (*end || (o->kind > 0x42) || o->shadow_record > 0xFF) {
        return false;
    }
    (*i)++;
    return true;
}

bool nw_residents_open(const NwResidentsOptions *o)
{
    s.on = o->kind >= 0 || o->shadow_record >= 0 || o->audit;
    s.kind = o->kind;
    s.shadow_record = o->shadow_record;
    s.full_first = o->full_first;
    s.full_last = o->full_last;
    s.coll_detail = getenv("NW_RESIDENTS_COLL_DETAIL") != NULL;
    if (o->log_path && !(s.log = fopen(o->log_path, "w"))) {
        fprintf(stderr, "cannot write %s\n", o->log_path);
        return false;
    }
    return true;
}

bool nw_residents_on(void)
{
    return s.on;
}

/* ---- the machine ---- */

static NwGame game(void)
{
    size_t size = 0;
    const uint8_t *prg = native_prg(&size);
    return (NwGame){ native_cpu_ram(), prg, size };
}

static uint8_t rom6(uint16_t addr)
{
    NwGame g = game();
    return nw_world_prg(&g, DT_BANK_OBJECTS, addr);
}

static void get_slot(const uint8_t *ram, int slot, uint8_t b[FIELDS])
{
    for (int i = 0; i < FIELDS; i++) {
        b[i] = ram[0x600 + 16 * i + slot];
    }
}

static void put_slot(int slot, const uint8_t b[FIELDS])
{
    for (int i = 0; i < FIELDS; i++) {
        native_poke((uint16_t)(0x600 + 16 * i + slot), b[i]);
    }
}

static int world_x(const uint8_t b[FIELDS])
{
    return b[F_WP] << 8 | b[F_WX];
}

static int camera(const uint8_t *ram)
{
    return ram[DT_ADDR_CAMERA_PAGE] << 8 | ram[DT_ADDR_CAMERA_X];
}

static int free_slot(const uint8_t *ram)
{
    if (s.full) {
        return 0;
    }
    for (int slot = SLOTS - 1; slot > 0; slot--) {
        if (!(ram[DT_ROW_STATUS + slot] & LIVE)) {
            return slot;
        }
    }
    return 0;
}

static int slot_of(const uint8_t *ram, int record, int except)
{
    for (int slot = 1; slot < SLOTS; slot++) {
        if (slot != except && (ram[DT_ROW_STATUS + slot] & LIVE) && ram[DT_ROW_RECORD + slot] == record) {
            return slot;
        }
    }
    return 0;
}

static bool call(uint16_t routine, uint8_t a, uint8_t x, uint8_t y)
{
    NativeRegs r = { a, x, y, cpu.s, 0x24 };
    if (native_isolated_call(routine, &r)) {
        return true;
    }
    s.failed_calls++;
    return false;
}

/* ---- the level's records ---- */

static uint16_t table(const uint8_t *ram, int t)
{
    return (uint16_t)(ram[DT_ADDR_SPAWN_TABLES + 2 * t] | ram[DT_ADDR_SPAWN_TABLES + 2 * t + 1] << 8);
}

static uint8_t record_byte(const uint8_t *ram, int t, int y)
{
    uint16_t addr = (uint16_t)(table(ram, t) + y);
    return addr < 0x800 ? ram[addr] : rom6(addr);
}

static int record_x(const uint8_t *ram, int y)
{
    return record_byte(ram, T_PAGE, y) << 8 | record_byte(ram, T_X, y);
}

static int record_kind(const uint8_t *ram, int y)
{
    uint8_t type = record_byte(ram, T_TYPE, y);
    uint16_t at = (uint16_t)(DT_CODE_SPAWN_TEMPLATES + ((type >> 6 & 1) << 8) + (uint8_t)(type << 2));
    return rom6((uint16_t)(at + 2));
}

static bool consumed(const uint8_t *ram, int y)
{
    return ram[DT_ADDR_CONSUMED + (y >> 3)] >> (y & 7) & 1;
}

/* ---- isolated runs ---- */

/* Collision for the resident's page and the neighbour its probes may reach,
 * into the copy's $0580: a 32x32 block the game holds there (the tile edit
 * model has its slot bound to that page's screen, native_wide_edits.h) keeps
 * the game's bytes, edits included; any other block gets the level data's.
 * Returns the cells that differed from the level data where the game does
 * not hold the page (patched when patch). */
static int collision(const uint8_t b[FIELDS], bool patch)
{
    NwGame g = game();
    const NwEdits *e = nw_watch_edits();
    int row = g.ram[DT_ADDR_MAP_ROW], page = b[F_WP];
    int pages[2] = { page, b[F_WX] >= 0x80 ? page + 1 : page - 1 };
    int differ = 0;
    for (int k = 0; k < 2; k++) {
        uint8_t classes[64];
        if (pages[k] < 0 || !nw_world_collision(&g, row, pages[k], classes)) {
            continue;
        }
        int parity = pages[k] & 1, screen = nw_world_screen_index(&g, row, pages[k]);
        uint16_t base = (uint16_t)(DT_ADDR_COLLISION_MAP + parity * 0x40);
        for (int i = 0; i < 64; i++) {
            const NwEditSlot *slot = e ? &e->slot[parity * 64 + i] : NULL;
            if (slot && slot->bound && slot->screen == screen) {
                s.coll_held++;
                continue;
            }
            if (g.ram[base + i] == classes[i]) {
                continue;
            }
            differ++;
            if (s.log && s.coll_detail) {
                fprintf(s.log, "  coll page=%d own=%d cell=%d ram=%02X level=%02X\n", pages[k], k == 0, i,
                        g.ram[base + i], classes[i]);
            }
            if (patch) {
                native_poke((uint16_t)(base + i), classes[i]);
            }
        }
    }
    return differ;
}

/* One frame of the resident in slot `slot` of a copy of the machine: the
 * kind's handler, then the builder's slot routine, at the real camera or one
 * that puts the slot on its page. */
static int step_isolated(uint8_t b[FIELDS], int slot, bool fake_camera, int *coll, int *fx)
{
    static uint8_t pre[0x800], mid[0x800];
    if (!native_isolate_begin()) {
        s.failed_calls++;
        return 0;
    }
    const uint8_t *ram = native_cpu_ram();
    bool ok = call(DT_CODE_BANK_SELECT, DT_BANK_OBJECTS, 0, 0);
    put_slot(slot, b);
    native_poke(DT_ADDR_GRAVITY, 0x40);
    native_poke(DT_ADDR_OBJ_CURSOR, (uint8_t)slot);
    *coll = collision(b, fake_camera);
    uint8_t kind = b[F_KIND];
    uint16_t handler = (uint16_t)(rom6((uint16_t)(DT_CODE_OBJ_HANDLER_LO + kind)) |
                                  rom6((uint16_t)(DT_CODE_OBJ_HANDLER_HI + kind)) << 8);
    native_poke(0x00, (uint8_t)handler);
    native_poke(0x01, (uint8_t)(handler >> 8));
    memcpy(pre, ram, sizeof pre);
    ok = ok && call(handler, 0x22, (uint8_t)slot, kind);
    memcpy(mid, ram, sizeof mid);
    *fx = 0;
    for (int a = 0x10; a < 0x800; a++) {
        bool own = a >= 0x600 && (a & 0x0F) == slot;
        if (!own && pre[a] != mid[a] && !(a >= 0x100 && a < 0x200)) {
            s.fx[a]++;
            ++*fx;
        }
    }
    ok = ok && call(DT_CODE_BANK_SELECT, BANK_SPRITES, 0, 0);
    if (fake_camera) {
        uint8_t now[FIELDS];
        get_slot(ram, slot, now);
        int cam = world_x(now) - 0x80;
        cam = cam < 0 ? 0 : cam;
        native_poke(DT_ADDR_CAMERA_X, (uint8_t)cam);
        native_poke(DT_ADDR_CAMERA_PAGE, (uint8_t)(cam >> 8));
    }
    native_poke(DT_ADDR_SPR_SLOT, (uint8_t)slot);
    native_poke(DT_ADDR_OAM_NEXT, 4);
    memcpy(mid, ram, sizeof mid);
    ok = ok && call(DT_CODE_OAM_SLOT, 0, (uint8_t)slot, 0);
    for (int a = 0x10; a < 0x800; a++) {
        bool own = a >= 0x600 && (a & 0x0F) == slot;
        if (!own && mid[a] != ram[a] && !(a >= 0x100 && a < 0x300)) {
            s.fx_builder[a]++;
        }
    }
    get_slot(ram, slot, b);
    native_isolate_end();
    return ok;
}

/* $AF2B for record y in a copy of the machine, its window's left end at the
 * camera. Returns false when it spawned nothing. */
static bool spawn_isolated(int y, uint8_t b[FIELDS], int *iso, bool *borrowed)
{
    if (!native_isolate_begin()) {
        s.failed_calls++;
        return false;
    }
    const uint8_t *ram = native_cpu_ram();
    bool ok = call(DT_CODE_BANK_SELECT, DT_BANK_OBJECTS, 0, 0);
    *borrowed = free_slot(ram) == 0;
    if (*borrowed) {
        native_poke((uint16_t)(DT_ROW_STATUS + SLOTS - 1), 0);
    }
    native_poke(0x00, ram[DT_ADDR_CAMERA_X]);
    native_poke(0x01, ram[DT_ADDR_CAMERA_PAGE]);
    NativeRegs r = { 0, 0, (uint8_t)y, cpu.s, 0x24 };
    ok = ok && native_isolated_call(DT_CODE_SPAWN_RECORD, &r);
    int x = r.x;
    ok = ok && x > 0 && x < SLOTS && ram[DT_ROW_RECORD + x] == y && (ram[DT_ROW_STATUS + x] & LIVE);
    if (ok) {
        get_slot(ram, x, b);
        *iso = x;
    }
    native_isolate_end();
    return ok;
}

/* ---- the pool ---- */

static void say(long frame, const char *fmt, ...)
{
    if (!s.log) {
        return;
    }
    va_list ap;
    va_start(ap, fmt);
    fprintf(s.log, "%ld ", frame);
    vfprintf(s.log, fmt, ap);
    fputc('\n', s.log);
    va_end(ap);
}

static bool resident(int record)
{
    for (int i = 0; i < POOL; i++) {
        if ((s.pool[i].used && s.pool[i].record == record) || (s.handed[i].used && s.handed[i].record == record)) {
            return true;
        }
    }
    return false;
}

static int count_free(const uint8_t *ram)
{
    int n = 0;
    for (int slot = 1; slot < SLOTS; slot++) {
        n += !(ram[DT_ROW_STATUS + slot] & LIVE);
    }
    return n;
}

/* A handoff may take only a free slot or the slot the spawner gave the
 * record. */
static bool hand(long frame, Resident *r, int slot, const char *how, int dx)
{
    const uint8_t *ram = native_cpu_ram();
    bool live = ram[DT_ROW_STATUS + slot] & LIVE;
    if (slot < 1 || slot >= SLOTS || (live && ram[DT_ROW_RECORD + slot] != r->record)) {
        s.violations++;
        say(frame, "violation what=steal rec=%d slot=%d how=%s holder=%d", r->record, slot, how,
            ram[DT_ROW_RECORD + slot]);
        return false;
    }
    r->b[F_FLAGS] |= ON_PAGE;
    r->b[F_X] = (uint8_t)dx;
    put_slot(slot, r->b);
    for (int i = 0; i < POOL; i++) {
        if (!s.handed[i].used) {
            s.handed[i] = (Handed){ true, r->record, slot, false, { 0 }, frame, !strcmp(how, "edge") };
            memcpy(s.handed[i].last, r->b, FIELDS);
            break;
        }
    }
    say(frame, "handoff rec=%d slot=%d how=%s dx=%d free=%d", r->record, slot, how, dx, count_free(ram));
    r->used = false;
    return true;
}

/* The builder's sprites of slot bytes b at their world X: an image of the
 * machine's RAM with b as its only live object, so no free slot is needed. */
static int sprites_of(const uint8_t b[FIELDS], NwActorSprite *out, int cap)
{
    static uint8_t img[0x800];
    NwGame g = game();
    memcpy(img, g.ram, sizeof img);
    for (int i = 0; i < SLOTS; i++) {
        img[DT_ROW_STATUS + i] = 0;
    }
    for (int i = 0; i < FIELDS; i++) {
        img[0x600 + 16 * i + 1] = b[i];
    }
    g.ram = img;
    return nw_actors_build(&g, out, cap);
}

static int guest_sprites(const uint8_t b[FIELDS], int cam)
{
    static NwActorSprite list[SPRITES_CAP];
    int n = sprites_of(b, list, SPRITES_CAP), in = 0;
    for (int k = 0; k < n; k++) {
        in += list[k].x + 8 > cam && list[k].x < cam + 256;
    }
    return in;
}

static void step_pool(long frame, const NwResidentsEdge *e)
{
    const uint8_t *ram = native_cpu_ram();
    int cam = camera(ram);
    for (int i = 0; i < POOL; i++) {
        Resident *r = &s.pool[i];
        if (!r->used) {
            continue;
        }
        int coll = 0, fx = 0, slot = free_slot(ram);
        r->deferred = false;
        if (!e->wide) {
            say(frame, "release rec=%d why=\"not wide\"", r->record);
            s.releases++;
            r->used = false;
            continue;
        }
        step_isolated(r->b, slot ? slot : SLOTS - 1, true, &coll, &fx);
        s.steps++;
        s.borrowed += slot == 0;
        s.coll_steps += coll > 0;
        s.coll_patched += coll;
        int dx = world_x(r->b) - cam, guest = guest_sprites(r->b, cam);
        s.guest_sprites += guest;
        say(frame, "step rec=%d wx=%d y=%d dx=%d dir=%d st=%02X act=%02X af=%02X coll=%d fx=%d guest=%d", r->record,
            world_x(r->b), r->b[F_Y], dx, r->b[F_DIR], r->b[F_STATE], r->b[F_ACTION], r->b[F_FRAME], coll, fx, guest);
        if (!(r->b[F_STATE] & LIVE)) {
            say(frame, "release rec=%d why=\"its own code freed it\"", r->record);
            s.releases++;
            r->used = false;
            continue;
        }
        int taken = slot_of(ram, r->record, 0);
        if (taken && (dx < -CULL || dx >= 256 + CULL)) {
            native_poke((uint16_t)(DT_ROW_STATUS + taken), 0);
            native_poke((uint16_t)(DT_ROW_FLAGS + taken), 0);
            native_poke((uint16_t)(DT_ROW_RECORD + taken), RECORD_NONE);
            s.duplicates++;
            say(frame, "duplicate rec=%d slot=%d why=\"the builder would cull it at dx=%d\"", r->record, taken, dx);
        } else if (taken) {
            s.handoffs_spawner += hand(frame, r, taken, "spawner", dx);
        } else if (dx >= 0 && dx < 256) {
            int to = free_slot(ram);
            if (to) {
                s.handoffs_edge += hand(frame, r, to, "edge", dx);
            } else {
                s.defers++;
                r->deferred = true;
                say(frame, "defer rec=%d dx=%d why=\"no free slot\" free=%d full=%d", r->record, dx, count_free(ram),
                    s.full);
            }
        } else if (dx < -CULL || dx >= 256 + e->margin_right + CULL) {
            say(frame, "release rec=%d why=\"left the picture\" dx=%d", r->record, dx);
            s.releases++;
            r->used = false;
        }
    }
}

/* A handed object the game removed off its page (the builder's cull, or a
 * handler that frees an off-page slot) goes back to the pool with its bytes
 * of the frame before; step_pool releases it when it is outside the picture.
 * One removed on the page (beaten, taken) stays lost: a second spawn of its
 * record is removed until the spawner passes the record. */
static void demote(long frame, Handed *h)
{
    const uint8_t *ram = native_cpu_ram();
    int dx = world_x(h->last) - camera(ram);
    for (int i = 0; i < POOL; i++) {
        if (!s.pool[i].used) {
            s.pool[i] = (Resident){ true, h->record, { 0 }, frame, false };
            memcpy(s.pool[i].b, h->last, FIELDS);
            say(frame, "demote rec=%d slot=%d dx=%d why=\"removed off the page\"", h->record, h->slot, dx);
            s.demotes++;
            h->used = false;
            return;
        }
    }
    say(frame, "release rec=%d why=\"removed off the page, pool full\"", h->record);
    s.releases++;
    h->used = false;
}

static void watch_handed(long frame)
{
    const uint8_t *ram = native_cpu_ram();
    for (int i = 0; i < POOL; i++) {
        Handed *h = &s.handed[i];
        if (!h->used) {
            continue;
        }
        if (ram[DT_ADDR_SPAWN_RIGHT] > h->record) {
            say(frame, "passed rec=%d", h->record);
            s.passes++;
            h->used = false;
            continue;
        }
        bool holds = (ram[DT_ROW_STATUS + h->slot] & LIVE) && ram[DT_ROW_RECORD + h->slot] == h->record;
        if (holds) {
            get_slot(ram, h->slot, h->last);
        } else if (!h->lost && s.kind >= 0 && h->last[F_KIND] == s.kind && !(h->last[F_FLAGS] & ON_PAGE)) {
            demote(frame, h);
            continue;
        } else if (!h->lost) {
            h->lost = true;
            s.kills++;
            say(frame, "lost rec=%d slot=%d kind=%02X why=\"removed on the page\"", h->record, h->slot,
                h->last[F_KIND]);
        }
        int other = h->lost ? slot_of(ram, h->record, 0) : 0;
        if (other) {
            native_poke((uint16_t)(DT_ROW_STATUS + other), 0);
            native_poke((uint16_t)(DT_ROW_FLAGS + other), 0);
            native_poke((uint16_t)(DT_ROW_RECORD + other), RECORD_NONE);
            s.duplicates++;
            say(frame, "duplicate rec=%d slot=%d", h->record, other);
        }
    }
}

static void trigger(long frame, const NwResidentsEdge *e)
{
    const uint8_t *ram = native_cpu_ram();
    if (s.kind < 0 || !e->wide || !(ram[DT_ADDR_MOVE_SIDE] & 1)) {
        return;
    }
    int cam = camera(ram), edge = cam + 256 + e->margin_right;
    edge = edge < e->bound_right ? edge : e->bound_right;
    for (int y = ram[DT_ADDR_SPAWN_RIGHT]; y < 0xFF; y++) {
        int x = record_x(ram, y);
        if ((record_byte(ram, T_PAGE, y) & 0x80) || x >= edge) {
            break;
        }
        if (x <= cam + 0xFF || resident(y) || consumed(ram, y) || slot_of(ram, y, 0) || record_kind(ram, y) != s.kind) {
            continue;
        }
        int free = -1;
        for (int i = 0; i < POOL; i++) {
            if (!s.pool[i].used) {
                free = i;
                break;
            }
        }
        Resident *r = &s.pool[free < 0 ? 0 : free];
        int iso = 0;
        bool borrowed = false;
        if (free < 0 || !spawn_isolated(y, r->b, &iso, &borrowed)) {
            continue;
        }
        r->used = true;
        r->record = y;
        r->born = frame;
        s.spawns++;
        s.borrowed += borrowed;
        say(frame, "spawn rec=%d kind=%02X wx=%d dx=%d iso=%d borrowed=%d", y, r->b[F_KIND], world_x(r->b),
            world_x(r->b) - cam, iso, borrowed);
    }
}

/* ---- the audit ---- */

static int handed_live(const uint8_t *ram)
{
    int n = 0;
    for (int i = 0; i < POOL; i++) {
        const Handed *h = &s.handed[i];
        n += h->used && (ram[DT_ROW_STATUS + h->slot] & LIVE) && ram[DT_ROW_RECORD + h->slot] == h->record;
    }
    return n;
}

static void audit_owners(long frame, const uint8_t *ram)
{
    if (ram[DT_ADDR_LAND] >= LANDS) {
        return;
    }
    for (int a = 1; a < SLOTS; a++) {
        int rec = ram[DT_ROW_RECORD + a];
        if (!(ram[DT_ROW_STATUS + a] & LIVE) || rec == RECORD_NONE) {
            continue;
        }
        int other = slot_of(ram, rec, a);
        if (other > a) {
            s.violations++;
            say(frame, "violation what=two-slots rec=%d slot=%d slot=%d", rec, a, other);
        }
        for (int i = 0; i < POOL; i++) {
            if (s.pool[i].used && s.pool[i].record == rec) {
                s.violations++;
                say(frame, "violation what=pool-and-slot rec=%d slot=%d", rec, a);
            }
        }
    }
}

static void audit_spawner(long frame, const uint8_t *ram)
{
    int right = ram[DT_ADDR_SPAWN_RIGHT], land = ram[DT_ADDR_LAND];
    if (land < LANDS && land == s.last_land && right > s.last_right && right - s.last_right <= 4) {
        int free = count_free(ram);
        for (int y = s.last_right; y < right; y++) {
            if (consumed(ram, y) || slot_of(ram, y, 0) || resident(y)) {
                continue;
            }
            s.misses++;
            s.misses_full += free == 0;
            say(frame, "miss rec=%d kind=%02X free=%d handed=%d", y, record_kind(ram, y), free, handed_live(ram));
        }
    }
    s.last_right = right;
    s.last_land = land;
}

/* ---- the shadow canary ---- */

static void compare(long frame, const char *mode, const uint8_t *mine, const uint8_t *theirs, bool margin, long *equal)
{
    char text[512];
    int at = 0;
    for (int i = 0; i < FIELDS && at < (int)sizeof text - 32; i++) {
        uint8_t a = mine[i], b = theirs[i];
        if (margin && i == F_X) {
            continue;
        }
        if (margin && i == F_FLAGS) {
            a &= (uint8_t)~ON_PAGE;
            b &= (uint8_t)~ON_PAGE;
        }
        if (a != b) {
            at += snprintf(text + at, sizeof text - (size_t)at, "%s%s:%02X/%02X", at ? "," : "", FIELD_NAMES[i], a, b);
        }
    }
    *equal += at == 0;
    say(frame, "shadow rec=%d slot=%d mode=%s diff=%s", s.shadow_record, s.shadow.slot, mode, at ? text : "-");
}

static void step_shadow(long frame)
{
    Shadow *sh = &s.shadow;
    const uint8_t *ram = native_cpu_ram();
    if (s.shadow_record < 0 || sh->done) {
        return;
    }
    if (!sh->active) {
        int slot = slot_of(ram, s.shadow_record, 0);
        if (slot) {
            sh->active = true;
            sh->slot = slot;
            get_slot(ram, slot, sh->real);
            get_slot(ram, slot, sh->margin);
            say(frame, "shadow rec=%d slot=%d start wx=%d", s.shadow_record, slot, world_x(sh->real));
        }
        return;
    }
    if (!(ram[DT_ROW_STATUS + sh->slot] & LIVE) || ram[DT_ROW_RECORD + sh->slot] != s.shadow_record) {
        say(frame, "shadow rec=%d slot=%d end", s.shadow_record, sh->slot);
        sh->done = true;
        return;
    }
    int coll_real = 0, coll_margin = 0, fx = 0;
    step_isolated(sh->real, sh->slot, false, &coll_real, &fx);
    step_isolated(sh->margin, sh->slot, true, &coll_margin, &fx);
    uint8_t game_b[FIELDS];
    get_slot(ram, sh->slot, game_b);
    sh->frames++;
    say(frame, "shadow rec=%d coll_real=%d coll_margin=%d", s.shadow_record, coll_real, coll_margin);
    compare(frame, "real", sh->real, game_b, false, &sh->real_equal);
    compare(frame, "margin", sh->margin, game_b, true, &sh->margin_equal);
}

/* ---- the picture ---- */

static int show(long frame, const char *why, int record, const uint8_t b[FIELDS], NwActorSprite *out, int cap)
{
    int n = sprites_of(b, out, cap);
    say(frame, "show rec=%d why=%s dx=%d sprites=%d", record, why, world_x(b) - camera(native_cpu_ram()), n);
    s.shown++;
    s.shown_empty += n == 0;
    return n;
}

/* The objects handed to the game that it still holds in their slot, off the
 * camera's page, with sprites in the guest's columns: the builder drew none
 * of them, so the guest's OAM has none. Listed from the live slot's bytes of
 * this frame, the bytes the next picture's margins draw it from. */
static int exit_sprites(long frame, NwActorSprite *out, int cap)
{
    const uint8_t *ram = native_cpu_ram();
    int cam = camera(ram), n = 0;
    for (int i = 0; i < POOL; i++) {
        const Handed *h = &s.handed[i];
        if (!h->used || h->lost || !(ram[DT_ROW_STATUS + h->slot] & LIVE) ||
            ram[DT_ROW_RECORD + h->slot] != h->record) {
            continue;
        }
        uint8_t b[FIELDS];
        get_slot(ram, h->slot, b);
        int dx = world_x(b) - cam;
        if ((dx >= 0 && dx < 256) || (b[F_FLAGS] & ON_PAGE) || !guest_sprites(b, cam)) {
            continue;
        }
        int k = sprites_of(b, out + n, cap - n);
        say(frame, "show rec=%d why=exit dx=%d sprites=%d slot=%d", h->record, dx, k, h->slot);
        s.shown++;
        s.shown_exit += k > 0;
        n += k;
    }
    return n;
}

/* The pool's residents, and each object handed off at the edge this frame
 * (the OAM the next picture shows was built before the handoff), after the
 * exits. */
static int shown_sprites(long frame, NwActorSprite *out, int cap, int *exits)
{
    int n = *exits = exit_sprites(frame, out, cap);
    for (int i = 0; i < POOL; i++) {
        const Resident *r = &s.pool[i];
        if (r->used) {
            int k = show(frame, r->deferred ? "deferred" : "pool", r->record, r->b, out + n, cap - n);
            s.shown_deferred += r->deferred && k > 0;
            n += k;
        }
    }
    for (int i = 0; i < POOL; i++) {
        const Handed *h = &s.handed[i];
        if (h->used && h->edge && h->at == frame) {
            int k = show(frame, "handed", h->record, h->last, out + n, cap - n);
            s.shown_handed += k > 0;
            n += k;
        }
    }
    return n;
}

/* ---- the frame ---- */

int nw_residents_frame(long frame, const NwResidentsEdge *edge, NwActorSprite *shown, int cap, int *exits)
{
    *exits = 0;
    if (!s.on) {
        return 0;
    }
    s.full = frame >= s.full_first && frame <= s.full_last;
    s.full_frames += s.full;
    audit_spawner(frame, native_cpu_ram());
    step_shadow(frame);
    watch_handed(frame);
    step_pool(frame, edge);
    trigger(frame, edge);
    audit_owners(frame, native_cpu_ram());
    return shown_sprites(frame, shown, cap, exits);
}

static void top(const char *what, const uint32_t *counts)
{
    printf("wide residents: %s writes outside the slot:", what);
    for (int k = 0; k < 12; k++) {
        int best = -1;
        for (int a = 0; a < 0x800; a++) {
            if (counts[a] && (best < 0 || counts[a] > counts[best])) {
                best = a;
            }
        }
        if (best < 0) {
            break;
        }
        printf(" $%04X:%u", best, counts[best]);
        ((uint32_t *)counts)[best] = 0;
    }
    printf("\n");
}

void nw_residents_close(void)
{
    if (!s.on) {
        return;
    }
    printf("wide residents: spawns=%ld borrowed=%ld steps=%ld handoffs=%ld+%ld defers=%ld releases=%ld "
           "duplicates=%ld passes=%ld coll_steps=%ld coll_cells=%ld coll_held=%ld guest_sprites=%ld failed=%ld\n",
           s.spawns, s.borrowed, s.steps, s.handoffs_edge, s.handoffs_spawner, s.defers, s.releases, s.duplicates,
           s.passes, s.coll_steps, s.coll_patched, s.coll_held, s.guest_sprites, s.failed_calls);
    printf("wide residents: shown=%ld shown_deferred=%ld shown_handed=%ld shown_empty=%ld shown_exit=%ld\n", s.shown,
           s.shown_deferred, s.shown_handed, s.shown_empty, s.shown_exit);
    printf("wide residents: audit violations=%ld misses=%ld misses_full=%ld full_frames=%ld demotes=%ld lost=%ld\n",
           s.violations, s.misses, s.misses_full, s.full_frames, s.demotes, s.kills);
    if (s.shadow_record >= 0) {
        printf("wide residents: shadow rec=%d frames=%ld real_equal=%ld margin_equal=%ld\n", s.shadow_record,
               s.shadow.frames, s.shadow.real_equal, s.shadow.margin_equal);
    }
    top("handler", s.fx);
    top("builder", s.fx_builder);
    if (s.log) {
        fclose(s.log);
        s.log = NULL;
    }
}
