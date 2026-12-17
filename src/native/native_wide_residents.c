/*
 * native_wide_residents.c - spike: a resident pool for the object kinds the
 * kind survey proved, at the Hor+ picture's edges
 * (native/native_wide_residents.h). The residents run the game's own
 * routines in isolated calls (native_wide_step.h); the pool runs only at its
 * site in the frame loop ($DBE4, config/game.toml), and writes the machine
 * only there, at a handoff and when it removes a second spawn of a record it
 * handed off; the picture gets its residents' sprites from their own bytes,
 * never through a slot. Owns no setting.
 *
 *   --wide-residents KIND[,KIND...] hex object kinds the pool takes
 *                                   (docs/WIDESCREEN.md "Resident kinds")
 *   --wide-residents-shadow RECORD  canary: shadow the record's live slot
 *   --wide-residents-audit on       the audit alone (no pool, writes nothing)
 *   --wide-residents-survey FILE    the kind survey (native_wide_survey.h)
 *   --wide-residents-full A:B       harness: the slot chooser sees no free
 *                                   slot in frames A to B
 *   --wide-residents-log FILE       one line per event and per step:
 *       <frame> spawn rec= kind= wx= dx= iso=<slot> borrowed=0|1 [side=left]
 *       <frame> step rec= wx= y= dx= dir= st= act= af= coll=<cells patched>
 *               fx=<handler writes outside the slot> guest=<sprites in the guest's columns>
 *       <frame> handoff rec= slot= how=edge|spawner dx=
 *       <frame> defer rec= dx= why="no free slot"|"the last free slot is the spawner's"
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

#include "decomp/decomp.h"
#include "game/ducktales_symbols.h"
#include "native/native_runtime.h"
#include "native/native_wide_actors.h"
#include "native/native_wide_step.h"
#include "native/native_wide_survey.h"

#include "mod_function_hooks.h"
#include "mod_runtime.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FIELDS      NW_FIELDS
#define F_FLAGS     NW_F_FLAGS
#define F_FRAME     NW_F_FRAME
#define F_ACTION    NW_F_ACTION
#define F_Y         NW_F_Y
#define F_X         NW_F_X
#define F_STATE     NW_F_STATE
#define F_KIND      NW_F_KIND
#define F_DIR       NW_F_DIR
#define SLOTS       NW_SLOTS
#define LIVE        NW_LIVE
#define ON_PAGE     NW_ON_PAGE
#define POOL        8
#define RESERVE     1    /* free slots an edge handoff leaves to the game's spawner */
#define CULL        0x40 /* the builder's off-page distance */
#define SPRITES_CAP 256
#define RECORD_NONE 0xFF
#define LANDS       5 /* $F6 below it: a land */

typedef enum {
    SIDE_RIGHT,
    SIDE_LEFT
} Side;

typedef struct {
    bool used;
    int record;
    uint8_t b[FIELDS];
    long born;
    bool deferred; /* on the page this frame, no free slot */
    Side side;     /* the margin it entered from */
} Resident;

typedef struct {
    bool used;
    int record, slot;
    bool lost;
    uint8_t last[FIELDS]; /* the slot at the end of the frame before */
    long at;              /* frame of the handoff */
    bool edge;            /* an edge handoff (the game did not spawn it) */
    Side side;
} Handed;

typedef struct {
    bool active, done;
    int slot;
    uint8_t real[FIELDS], margin[FIELDS];
    long frames, real_equal, margin_equal;
} Shadow;

static struct {
    bool on, full, any_kind;
    bool kinds[NW_RESIDENT_KINDS];
    int shadow_record;
    long full_first, full_last;
    long frame;                                     /* the last frame the step ran in */
    NwResidentsEdge edge;                           /* the last picture's edges, for the next step */
    int at_land, at_row;                            /* where the pool's records belong */
    int last_right, last_left, last_land, last_row; /* the audit's spawner window */
    FILE *log;
    Resident pool[POOL];
    Handed handed[POOL];
    Shadow shadow;
    long spawns, spawns_left, borrowed, steps, handoffs_edge, handoffs_spawner, defers, releases, duplicates, passes;
    long coll_patched, coll_steps, guest_sprites;
    long shown, shown_deferred, shown_handed, shown_empty, shown_exit;
    long violations, misses, misses_full, full_frames, demotes, kills, forgets;
    long sites, sites_c, sites_twice, sites_skipped;
    bool coll_detail;
} s = { .shadow_record = -1,
        .full_first = -1,
        .full_last = -1,
        .frame = -1,
        .at_land = -1,
        .at_row = -1,
        .last_right = -1,
        .last_left = -1,
        .last_land = -1,
        .last_row = -1 };

/* The step at the site ($DBE4), its frame and the list it made. */
static struct {
    long frame;  /* the machine frame that runs (nw_residents_before_frame) */
    long ran_in; /* the frame the step last ran in; -1: none since the pool was forgotten */
    NwActorSprite list[NW_ACTOR_SPRITES_MAX];
    int count, exits;
} site = { -1, -1, { { 0 } }, 0, 0 };

static void site_enable(bool on);

/* The kinds the survey proved (docs/WIDESCREEN.md "Resident kinds"): the
 * walker, the hidden item, the ledge walker, the door and the talker. Every
 * other kind stays native: a handler that writes outside its slot, makes
 * child slots, reads other slots or Scrooge's distance, steps unlike the
 * game, or was never seen live on the five full routes. */
static const uint8_t PROVEN[] = { 0x02, 0x14, 0x1E, 0x2F, 0x35 };

static bool proven(long kind)
{
    for (size_t i = 0; i < sizeof PROVEN; i++) {
        if (PROVEN[i] == kind) {
            return true;
        }
    }
    return false;
}

/* "02" or "02,14,35": hex kinds, each one of PROVEN. */
static bool parse_kinds(NwResidentsOptions *o, const char *v)
{
    char *end;
    for (;;) {
        long kind = strtol(v, &end, 16);
        if (end == v || kind < 0 || kind >= NW_RESIDENT_KINDS) {
            return false;
        }
        if (!proven(kind)) {
            fprintf(stderr, "--wide-residents: kind %02lX stays native (docs/WIDESCREEN.md \"Resident kinds\")\n",
                    kind);
            return false;
        }
        o->kinds[kind] = true;
        o->any_kind = true;
        if (*end != ',') {
            return *end == 0;
        }
        v = end + 1;
    }
}

bool nw_residents_arg(NwResidentsOptions *o, int argc, char **argv, int *i)
{
    const char *a = argv[*i];
    if (*i + 1 >= argc) {
        return false;
    }
    const char *v = argv[*i + 1];
    char *end = (char *)"";
    if (!strcmp(a, "--wide-residents")) {
        if (!parse_kinds(o, v)) {
            return false;
        }
    } else if (!strcmp(a, "--wide-residents-shadow")) {
        o->shadow_record = (int)strtol(v, &end, 10);
    } else if (!strcmp(a, "--wide-residents-log")) {
        o->log_path = v;
    } else if (!strcmp(a, "--wide-residents-audit")) {
        o->audit = !strcmp(v, "on");
        end = (char *)(o->audit ? "" : v);
    } else if (!strcmp(a, "--wide-residents-survey")) {
        o->survey_path = v;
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
    if (*end || o->shadow_record > 0xFF) {
        return false;
    }
    (*i)++;
    return true;
}

bool nw_residents_open(const NwResidentsOptions *o)
{
    s.on = o->any_kind || o->shadow_record >= 0 || o->audit || o->survey_path;
    s.any_kind = o->any_kind;
    memcpy(s.kinds, o->kinds, sizeof s.kinds);
    s.shadow_record = o->shadow_record;
    s.full_first = o->full_first;
    s.full_last = o->full_last;
    s.coll_detail = getenv("NW_RESIDENTS_COLL_DETAIL") != NULL;
    site_enable(s.on);
    if (o->log_path && !(s.log = fopen(o->log_path, "w"))) {
        fprintf(stderr, "cannot write %s\n", o->log_path);
        return false;
    }
    return !o->survey_path || nw_survey_open(o->survey_path);
}

bool nw_residents_on(void)
{
    return s.on;
}

void nw_residents_forget(void)
{
    memset(s.pool, 0, sizeof s.pool);
    memset(s.handed, 0, sizeof s.handed);
    s.at_land = s.at_row = -1;
    s.last_right = s.last_left = s.last_land = s.last_row = -1;
    site.ran_in = -1;
}

void nw_residents_enable(bool on)
{
    if (on == s.on) {
        return;
    }
    s.on = s.any_kind = on;
    memset(s.kinds, 0, sizeof s.kinds);
    for (size_t i = 0; on && i < sizeof PROVEN; i++) {
        s.kinds[PROVEN[i]] = true;
    }
    nw_residents_forget();
    s.edge = (NwResidentsEdge){ false, 0, 0, 0, 0 };
    site_enable(on);
}

long nw_residents_last_frame(void)
{
    return s.frame;
}

/* ---- the machine ---- */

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

static NwGame game(void)
{
    size_t size = 0;
    const uint8_t *prg = native_prg(&size);
    return (NwGame){ native_cpu_ram(), prg, size };
}

static bool taken_kind(int kind)
{
    return kind >= 0 && kind < NW_RESIDENT_KINDS && s.kinds[kind];
}

/* guard: the contact guard (nw_step_guard_x), for the pool's residents; the
 * shadow canary runs without it. */
static void step_isolated(uint8_t b[FIELDS], int slot, bool fake_camera, bool guard, int *coll, int *fx)
{
    NwStepMode mode = { fake_camera, guard ? nw_step_guard_x(native_cpu_ram(), b) : -1, -1, false };
    NwStepInfo info;
    nw_step_isolated(b, slot, &mode, &info, s.coll_detail ? s.log : NULL);
    *coll = info.coll;
    *fx = info.fx;
}

/* $AF2B for record y in a copy of the machine, its window's left end at
 * left: the camera for a record right of the page, the record's X for one
 * left of it ($AF2B spawns nothing left of the window). */
static bool spawn_isolated(int y, int left, uint8_t b[FIELDS], int *iso, bool *borrowed)
{
    *borrowed = free_slot(native_cpu_ram()) == 0;
    return nw_step_spawn(y, left, *borrowed, b, iso);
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
    nw_step_put_slot(slot, r->b);
    for (int i = 0; i < POOL; i++) {
        if (!s.handed[i].used) {
            s.handed[i] = (Handed){ true, r->record, slot, false, { 0 }, frame, !strcmp(how, "edge"), r->side };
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
    int cam = nw_step_camera(ram);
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
        step_isolated(r->b, slot ? slot : SLOTS - 1, true, true, &coll, &fx);
        s.steps++;
        s.borrowed += slot == 0;
        s.coll_steps += coll > 0;
        s.coll_patched += coll;
        int dx = nw_step_world_x(r->b) - cam, guest = guest_sprites(r->b, cam);
        s.guest_sprites += guest;
        say(frame, "step rec=%d wx=%d y=%d dx=%d dir=%d st=%02X act=%02X af=%02X coll=%d fx=%d guest=%d", r->record,
            nw_step_world_x(r->b), r->b[F_Y], dx, r->b[F_DIR], r->b[F_STATE], r->b[F_ACTION], r->b[F_FRAME], coll, fx,
            guest);
        if (!(r->b[F_STATE] & LIVE)) {
            say(frame, "release rec=%d why=\"its own code freed it\"", r->record);
            s.releases++;
            r->used = false;
            continue;
        }
        int taken = nw_step_slot_of(ram, r->record, 0);
        if (taken && (dx < -CULL || dx >= 256 + CULL)) {
            native_poke((uint16_t)(DT_ROW_STATUS + taken), 0);
            native_poke((uint16_t)(DT_ROW_FLAGS + taken), 0);
            native_poke((uint16_t)(DT_ROW_RECORD + taken), RECORD_NONE);
            s.duplicates++;
            say(frame, "duplicate rec=%d slot=%d why=\"the builder would cull it at dx=%d\"", r->record, taken, dx);
        } else if (taken) {
            s.handoffs_spawner += hand(frame, r, taken, "spawner", dx);
        } else if (dx >= 0 && dx < 256) {
            int to = free_slot(ram), free = count_free(ram);
            if (to && free > RESERVE) {
                s.handoffs_edge += hand(frame, r, to, "edge", dx);
            } else {
                s.defers++;
                r->deferred = true;
                say(frame, "defer rec=%d dx=%d why=\"%s\" free=%d full=%d", r->record, dx,
                    to ? "the last free slot is the spawner's" : "no free slot", free, s.full);
            }
        } else if (dx < -e->margin_left - CULL || dx >= 256 + e->margin_right + CULL) {
            say(frame, "release rec=%d why=\"left the picture\" dx=%d", r->record, dx);
            s.releases++;
            r->used = false;
        }
    }
}

/* A handed object the game removed off its page (the builder's cull, or a
 * handler that frees an off-page slot) goes back to the pool with its bytes
 * of the frame before, on its page as every resident step leaves it ($0600
 * bit 7: a handler that frees an off-page slot would free it again);
 * step_pool releases it when it is outside the picture.
 * One removed on the page (beaten, taken) stays lost: a second spawn of its
 * record is removed until the spawner passes the record. */
static void demote(long frame, Handed *h)
{
    const uint8_t *ram = native_cpu_ram();
    int dx = nw_step_world_x(h->last) - nw_step_camera(ram);
    for (int i = 0; i < POOL; i++) {
        if (!s.pool[i].used) {
            s.pool[i] = (Resident){ true, h->record, { 0 }, frame, false, h->side };
            memcpy(s.pool[i].b, h->last, FIELDS);
            s.pool[i].b[F_FLAGS] |= ON_PAGE;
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

/* The spawner has reached the record (its window's end on the record's
 * side passed it): the game's again. */
static bool passed(const uint8_t *ram, Side side, int record)
{
    return side == SIDE_RIGHT ? ram[DT_ADDR_SPAWN_RIGHT] > record : ram[DT_ADDR_SPAWN_LEFT] <= record;
}

static void watch_handed(long frame)
{
    const uint8_t *ram = native_cpu_ram();
    for (int i = 0; i < POOL; i++) {
        Handed *h = &s.handed[i];
        if (!h->used) {
            continue;
        }
        if (passed(ram, h->side, h->record)) {
            say(frame, "passed rec=%d", h->record);
            s.passes++;
            h->used = false;
            continue;
        }
        bool holds = (ram[DT_ROW_STATUS + h->slot] & LIVE) && ram[DT_ROW_RECORD + h->slot] == h->record;
        if (holds) {
            nw_step_get_slot(ram, h->slot, h->last);
        } else if (!h->lost && taken_kind(h->last[F_KIND]) && !(h->last[F_FLAGS] & ON_PAGE)) {
            demote(frame, h);
            continue;
        } else if (!h->lost) {
            h->lost = true;
            s.kills++;
            say(frame, "lost rec=%d slot=%d kind=%02X why=\"removed on the page\"", h->record, h->slot,
                h->last[F_KIND]);
        }
        int other = h->lost ? nw_step_slot_of(ram, h->record, 0) : 0;
        if (other) {
            native_poke((uint16_t)(DT_ROW_STATUS + other), 0);
            native_poke((uint16_t)(DT_ROW_FLAGS + other), 0);
            native_poke((uint16_t)(DT_ROW_RECORD + other), RECORD_NONE);
            s.duplicates++;
            say(frame, "duplicate rec=%d slot=%d", h->record, other);
        }
    }
}

/* Record y becomes a resident: spawned by $AF2B in a copy, kept in the
 * pool. */
static void activate(long frame, int y, int left, Side side, int cam)
{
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
    if (free < 0 || !spawn_isolated(y, left, r->b, &iso, &borrowed)) {
        return;
    }
    r->used = true;
    r->record = y;
    r->born = frame;
    r->side = side;
    s.spawns++;
    s.spawns_left += side == SIDE_LEFT;
    s.borrowed += borrowed;
    say(frame, "spawn rec=%d kind=%02X wx=%d dx=%d iso=%d borrowed=%d%s", y, r->b[F_KIND], nw_step_world_x(r->b),
        nw_step_world_x(r->b) - cam, iso, borrowed, side == SIDE_LEFT ? " side=left" : "");
}

static bool candidate(const uint8_t *ram, int y)
{
    return !resident(y) && !nw_step_consumed(ram, y) && !nw_step_slot_of(ram, y, 0) &&
           taken_kind(nw_step_record_kind(ram, y));
}

/* The records of the kinds the pool takes whose X is in the picture's
 * margin on the side the camera moved, outside the spawner's window: right
 * of camera + 255 from $4C on, or left of the camera below $4D (down to the
 * row's first record, $4E). */
static void trigger(long frame, const NwResidentsEdge *e)
{
    const uint8_t *ram = native_cpu_ram();
    if (!s.any_kind || !e->wide) {
        return;
    }
    int cam = nw_step_camera(ram);
    if (ram[DT_ADDR_MOVE_SIDE] & 1) {
        int edge = cam + 256 + e->margin_right;
        edge = edge < e->bound_right ? edge : e->bound_right;
        for (int y = ram[DT_ADDR_SPAWN_RIGHT]; y < 0xFF; y++) {
            int x = nw_step_record_x(ram, y);
            if ((nw_step_record_page(ram, y) & 0x80) || x >= edge) {
                break;
            }
            if (x > cam + 0xFF && candidate(ram, y)) {
                activate(frame, y, cam, SIDE_RIGHT, cam);
            }
        }
    } else if (ram[DT_ADDR_MOVE_SIDE] & 2) {
        int edge = cam - e->margin_left;
        edge = edge > e->bound_left ? edge : e->bound_left;
        for (int y = ram[DT_ADDR_SPAWN_LEFT] - 1; y >= ram[DT_ADDR_SPAWN_FIRST]; y--) {
            int x = nw_step_record_x(ram, y);
            if (x < edge) {
                break;
            }
            if (x < cam && candidate(ram, y)) {
                activate(frame, y, x, SIDE_LEFT, cam);
            }
        }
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
        int other = nw_step_slot_of(ram, rec, a);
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

static void audit_passed(long frame, const uint8_t *ram, int from, int to)
{
    int free = count_free(ram);
    for (int y = from; y < to; y++) {
        if (nw_step_consumed(ram, y) || nw_step_slot_of(ram, y, 0) || resident(y)) {
            continue;
        }
        s.misses++;
        s.misses_full += free == 0;
        say(frame, "miss rec=%d kind=%02X free=%d handed=%d", y, nw_step_record_kind(ram, y), free, handed_live(ram));
    }
}

/* The records the spawner's window passed this frame, at its right end
 * ($4C up) and at its left end ($4D down), in the same land and row. */
static void audit_spawner(long frame, const uint8_t *ram)
{
    int right = ram[DT_ADDR_SPAWN_RIGHT], left = ram[DT_ADDR_SPAWN_LEFT];
    int land = ram[DT_ADDR_LAND], row = ram[DT_ADDR_MAP_ROW];
    if (land < LANDS && land == s.last_land && row == s.last_row) {
        if (right > s.last_right && right - s.last_right <= 4) {
            audit_passed(frame, ram, s.last_right, right);
        }
        if (left < s.last_left && s.last_left - left <= 4) {
            audit_passed(frame, ram, left, s.last_left);
        }
    }
    s.last_right = right;
    s.last_left = left;
    s.last_land = land;
    s.last_row = row;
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
            at += snprintf(text + at, sizeof text - (size_t)at, "%s%s:%02X/%02X", at ? "," : "", NW_FIELD_NAMES[i], a,
                           b);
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
        int slot = nw_step_slot_of(ram, s.shadow_record, 0);
        if (slot) {
            sh->active = true;
            sh->slot = slot;
            nw_step_get_slot(ram, slot, sh->real);
            nw_step_get_slot(ram, slot, sh->margin);
            say(frame, "shadow rec=%d slot=%d start wx=%d", s.shadow_record, slot, nw_step_world_x(sh->real));
        }
        return;
    }
    if (!(ram[DT_ROW_STATUS + sh->slot] & LIVE) || ram[DT_ROW_RECORD + sh->slot] != s.shadow_record) {
        say(frame, "shadow rec=%d slot=%d end", s.shadow_record, sh->slot);
        sh->done = true;
        return;
    }
    int coll_real = 0, coll_margin = 0, fx = 0;
    step_isolated(sh->real, sh->slot, false, false, &coll_real, &fx);
    step_isolated(sh->margin, sh->slot, true, false, &coll_margin, &fx);
    uint8_t game_b[FIELDS];
    nw_step_get_slot(ram, sh->slot, game_b);
    sh->frames++;
    say(frame, "shadow rec=%d coll_real=%d coll_margin=%d", s.shadow_record, coll_real, coll_margin);
    compare(frame, "real", sh->real, game_b, false, &sh->real_equal);
    compare(frame, "margin", sh->margin, game_b, true, &sh->margin_equal);
}

/* ---- the picture ---- */

static int show(long frame, const char *why, int record, const uint8_t b[FIELDS], NwActorSprite *out, int cap)
{
    int n = sprites_of(b, out, cap);
    say(frame, "show rec=%d why=%s dx=%d sprites=%d", record, why,
        nw_step_world_x(b) - nw_step_camera(native_cpu_ram()), n);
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
    int cam = nw_step_camera(ram), n = 0;
    for (int i = 0; i < POOL; i++) {
        const Handed *h = &s.handed[i];
        if (!h->used || h->lost || !(ram[DT_ROW_STATUS + h->slot] & LIVE) ||
            ram[DT_ROW_RECORD + h->slot] != h->record) {
            continue;
        }
        uint8_t b[FIELDS];
        nw_step_get_slot(ram, h->slot, b);
        int dx = nw_step_world_x(b) - cam;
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

/* The pool's records are the land's and the row's: when either changes
 * (another land, Land Select, the title, a row change), every resident and every handed object is forgotten. A handed object
 * stays in its slot as the game's own. */
static void leave_records(long frame, const uint8_t *ram)
{
    int land = ram[DT_ADDR_LAND], row = ram[DT_ADDR_MAP_ROW];
    if (land == s.at_land && row == s.at_row) {
        return;
    }
    bool any = false;
    for (int i = 0; i < POOL; i++) {
        any |= s.pool[i].used || s.handed[i].used;
    }
    if (any) {
        say(frame, "forget why=\"land %d row %d, was land %d row %d\"", land, row, s.at_land, s.at_row);
        s.forgets++;
    }
    memset(s.pool, 0, sizeof s.pool);
    memset(s.handed, 0, sizeof s.handed);
    s.at_land = land;
    s.at_row = row;
}

static int step_frame(long frame, const NwResidentsEdge *edge, NwActorSprite *shown, int cap, int *exits)
{
    *exits = 0;
    s.frame = frame;
    s.full = frame >= s.full_first && frame <= s.full_last;
    s.full_frames += s.full;
    nw_survey_observe(frame);
    leave_records(frame, native_cpu_ram());
    audit_spawner(frame, native_cpu_ram());
    step_shadow(frame);
    watch_handed(frame);
    step_pool(frame, edge);
    trigger(frame, edge);
    audit_owners(frame, native_cpu_ram());
    nw_survey_predict(frame);
    return shown_sprites(frame, shown, cap, exits);
}

/* ---- the site ($DBE4, config/game.toml "ducktales.widescreen.actors") ---- */

static void step_at_site(void)
{
    s.sites++;
    s.sites_twice += site.ran_in == site.frame;
    site.ran_in = site.frame;
    site.count = step_frame(site.frame, &s.edge, site.list, NW_ACTOR_SPRITES_MAX, &site.exits);
}

static int on_site(uint16_t addr)
{
    (void)addr;
    if (s.on && !native_isolated()) {
        step_at_site();
    }
    return 0;
}

/* The decompiled FrameLoop_AfterSpawn, in place of the original at the site:
 * ram is the C's image, taken at the routine's entry, so it is the machine's
 * RAM; the step runs on the machine as at the site and the image takes its
 * changes. An image that is not the machine's (an isolated call is open)
 * skips the step. */
static void c_after_spawn(uint8_t *ram)
{
    if (!s.on) {
        return;
    }
    if (native_isolated() || memcmp(ram, native_cpu_ram(), 0x800)) {
        s.sites_skipped++;
        return;
    }
    s.sites_c++;
    step_at_site();
    memcpy(ram, native_cpu_ram(), 0x800);
}

NES_MOD_CONSTRUCTOR(dt_register_wide_actors_site)
{
    nes_mod_register_function_entry_plugin(DT_SITE_WIDE_ACTORS_ID, DT_SITE_WIDE_ACTORS, on_site);
}

static void site_enable(bool on)
{
    nes_mod_set_function_hook_enabled(DT_SITE_WIDE_ACTORS_ID, on);
    Decomp_OnAfterSpawn(on ? c_after_spawn : NULL);
}

void nw_residents_set_edge(const NwResidentsEdge *edge)
{
    s.edge = *edge;
}

void nw_residents_before_frame(long frame)
{
    site.frame = frame;
}

bool nw_residents_after_frame(NwActorSprite *shown, int cap, int *count, int *exits)
{
    if (!s.on || site.ran_in < 0 || site.ran_in != site.frame) {
        return false;
    }
    int n = site.count < cap ? site.count : cap;
    memcpy(shown, site.list, (size_t)n * sizeof *shown);
    *count = n;
    *exits = site.exits < n ? site.exits : n;
    return true;
}

/* ---- the save-state section ---- */

#define SECTION_HEAD   12
#define RESIDENT_BYTES (4 + FIELDS + 4)
#define HANDED_BYTES   (6 + FIELDS + 4)
#define EDGE_BYTES     (4 * 5)
#define STATE_BYTES    (4 * 7 + EDGE_BYTES + POOL * (RESIDENT_BYTES + HANDED_BYTES))

typedef struct {
    uint8_t *p;
    const uint8_t *q;
} Cursor;

static void put8(Cursor *c, int v)
{
    *c->p++ = (uint8_t)v;
}

static void put32(Cursor *c, long v)
{
    uint32_t u = (uint32_t)v;
    for (int k = 0; k < 4; k++) {
        *c->p++ = (uint8_t)(u >> (8 * k));
    }
}

static int get8(Cursor *c)
{
    return *c->q++;
}

static long get32(Cursor *c)
{
    uint32_t u = 0;
    for (int k = 0; k < 4; k++) {
        u |= (uint32_t)*c->q++ << (8 * k);
    }
    return (long)(int32_t)u;
}

static void put_state(Cursor *c)
{
    const long head[7] = { s.frame, s.at_land, s.at_row, s.last_right, s.last_left, s.last_land, s.last_row };
    for (int k = 0; k < 7; k++) {
        put32(c, head[k]);
    }
    put32(c, s.edge.wide), put32(c, s.edge.margin_right), put32(c, s.edge.bound_right);
    put32(c, s.edge.margin_left), put32(c, s.edge.bound_left);
    for (int i = 0; i < POOL; i++) {
        const Resident *r = &s.pool[i];
        put8(c, r->used), put8(c, r->record), put8(c, r->deferred), put8(c, r->side);
        memcpy(c->p, r->b, FIELDS), c->p += FIELDS;
        put32(c, r->born);
    }
    for (int i = 0; i < POOL; i++) {
        const Handed *h = &s.handed[i];
        put8(c, h->used), put8(c, h->record), put8(c, h->slot), put8(c, h->lost), put8(c, h->edge), put8(c, h->side);
        memcpy(c->p, h->last, FIELDS), c->p += FIELDS;
        put32(c, h->at);
    }
}

static void get_state(Cursor *c)
{
    long head[7];
    for (int k = 0; k < 7; k++) {
        head[k] = get32(c);
    }
    s.frame = head[0], s.at_land = (int)head[1], s.at_row = (int)head[2];
    s.last_right = (int)head[3], s.last_left = (int)head[4], s.last_land = (int)head[5], s.last_row = (int)head[6];
    s.edge.wide = get32(c) != 0;
    s.edge.margin_right = (int)get32(c), s.edge.bound_right = (int)get32(c);
    s.edge.margin_left = (int)get32(c), s.edge.bound_left = (int)get32(c);
    for (int i = 0; i < POOL; i++) {
        Resident *r = &s.pool[i];
        r->used = get8(c) != 0, r->record = get8(c), r->deferred = get8(c) != 0;
        r->side = get8(c) ? SIDE_LEFT : SIDE_RIGHT;
        memcpy(r->b, c->q, FIELDS), c->q += FIELDS;
        r->born = get32(c);
    }
    for (int i = 0; i < POOL; i++) {
        Handed *h = &s.handed[i];
        h->used = get8(c) != 0, h->record = get8(c), h->slot = get8(c), h->lost = get8(c) != 0;
        h->edge = get8(c) != 0, h->side = get8(c) ? SIDE_LEFT : SIDE_RIGHT;
        memcpy(h->last, c->q, FIELDS), c->q += FIELDS;
        h->at = get32(c);
    }
}

size_t nw_residents_save_section(uint8_t *out, size_t cap)
{
    if (!s.on || !s.any_kind) {
        return 0;
    }
    size_t need = SECTION_HEAD + STATE_BYTES;
    if (out && cap >= need) {
        Cursor c = { out, NULL };
        memcpy(c.p, NW_RESIDENTS_MAGIC, 8), c.p += 8;
        put32(&c, STATE_BYTES);
        put_state(&c);
    }
    return need;
}

bool nw_residents_section_fits(const uint8_t *in, size_t size)
{
    if (size != SECTION_HEAD + STATE_BYTES || memcmp(in, NW_RESIDENTS_MAGIC, 8)) {
        return false;
    }
    Cursor c = { NULL, in + 8 };
    if (get32(&c) != STATE_BYTES) {
        return false;
    }
    for (int i = 0; i < POOL; i++) {
        const uint8_t *h = in + SECTION_HEAD + 4 * 7 + EDGE_BYTES + POOL * RESIDENT_BYTES + i * HANDED_BYTES;
        if (h[0] && (h[2] < 1 || h[2] >= SLOTS)) {
            return false;
        }
    }
    return true;
}

void nw_residents_load_section(const uint8_t *in, size_t size)
{
    nw_residents_forget();
    if (!s.on || !s.any_kind || !size || !nw_residents_section_fits(in, size)) {
        return;
    }
    Cursor c = { NULL, in + SECTION_HEAD };
    get_state(&c);
}

int nw_residents_shown(NwActorSprite *shown, int cap, int *exits)
{
    *exits = 0;
    return s.on ? shown_sprites(s.frame, shown, cap, exits) : 0;
}

void nw_residents_report(FILE *f, const char *prefix)
{
    fprintf(f,
            "%sspawns=%ld handoffs=%ld+%ld defers=%ld releases=%ld demotes=%ld lost=%ld passes=%ld duplicates=%ld "
            "forgets=%ld violations=%ld misses=%ld misses_full=%ld failed=%ld sites=%ld c=%ld twice=%ld skipped=%ld\n",
            prefix, s.spawns, s.handoffs_edge, s.handoffs_spawner, s.defers, s.releases, s.demotes, s.kills, s.passes,
            s.duplicates, s.forgets, s.violations, s.misses, s.misses_full, nw_step_stats()->failed_calls, s.sites,
            s.sites_c, s.sites_twice, s.sites_skipped);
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
    NwStepStats *t = nw_step_stats();
    printf("wide residents: spawns=%ld borrowed=%ld steps=%ld handoffs=%ld+%ld defers=%ld releases=%ld "
           "duplicates=%ld passes=%ld coll_steps=%ld coll_cells=%ld coll_held=%ld guest_sprites=%ld failed=%ld\n",
           s.spawns, s.borrowed, s.steps, s.handoffs_edge, s.handoffs_spawner, s.defers, s.releases, s.duplicates,
           s.passes, s.coll_steps, s.coll_patched, t->coll_held, s.guest_sprites, t->failed_calls);
    if (s.spawns_left) {
        printf("wide residents: spawns_left=%ld\n", s.spawns_left);
    }
    printf("wide residents: shown=%ld shown_deferred=%ld shown_handed=%ld shown_empty=%ld shown_exit=%ld\n", s.shown,
           s.shown_deferred, s.shown_handed, s.shown_empty, s.shown_exit);
    printf("wide residents: audit violations=%ld misses=%ld misses_full=%ld full_frames=%ld demotes=%ld lost=%ld\n",
           s.violations, s.misses, s.misses_full, s.full_frames, s.demotes, s.kills);
    printf("wide residents: site steps=%ld c=%ld twice=%ld skipped=%ld\n", s.sites, s.sites_c, s.sites_twice,
           s.sites_skipped);
    if (s.shadow_record >= 0) {
        printf("wide residents: shadow rec=%d frames=%ld real_equal=%ld margin_equal=%ld\n", s.shadow_record,
               s.shadow.frames, s.shadow.real_equal, s.shadow.margin_equal);
    }
    top("handler", t->fx);
    top("builder", t->fx_builder);
    nw_survey_close();
    if (s.log) {
        fclose(s.log);
        s.log = NULL;
    }
}
