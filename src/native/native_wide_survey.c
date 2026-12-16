/*
 * native_wide_survey.c - spike: the per-kind survey for the Hor+ resident
 * pool (native/native_wide_survey.h). Reads the machine and runs isolated
 * calls only. Owns no setting.
 *
 *   --wide-residents-survey FILE   events and the per-kind table:
 *       land <land> census <kind>:<records> ...   (the land's records by kind)
 *       <frame> spawn rec= kind= slot= dx= side=left|right
 *       <frame> remove rec= kind= slot= dx= where=page|left|right by=handler|builder|other mass=0|1
 *       <frame> mismatch rec= kind= mode=real|margin|guard dx= [near=0|1] diff=<field:step/game,...>
 *       <frame> fx rec= kind= addr=<$addr,...>      (first per kind and address set)
 *       <frame> child rec= kind= slots=<n>
 *       <frame> depends rec= kind= on=player-far|player-side|player-alias|others dx= diff=<fields>
 *       kind <kind> ...                              (the table, at the end)
 */
#include "native/native_wide_survey.h"

#include "game/ducktales_symbols.h"
#include "native/native_runtime.h"
#include "native/native_wide_step.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define KINDS       0x43
#define LANDS       5
#define NEAR        64       /* Scrooge within this many pixels in X and Y: a mismatch may be his contact */
#define AWAY        NW_GUARD /* the player tests put Scrooge this far from the slot: past contact, inside 8 bits */
#define ALIAS       256      /* and this far: Obj_TouchScrooge ($F436) compares the low byte of the X distance */
#define LOG_PER     12       /* event lines per kind and event */
#define RECORD_NONE 0xFF
#define PLAYER      0

typedef enum {
    EV_MISMATCH,
    EV_FX,
    EV_CHILD,
    EV_DEPENDS,
    EV_COUNT
} Event;

typedef struct {
    long frames, real_eq;
    long on_frames, margin_eq, margin_eq_near, mismatch_near, mismatch_far;
    long guard_frames, guard_eq; /* on the page, Scrooge not near: the guarded step against the game */
    long eq_facing[2], on_facing[2];
    long field_diff[NW_FIELDS];
    long fx_steps, child_steps, player_far, player_side, player_alias, others_dep;
    long handler_freed[3]; /* by where the slot was: page, left, right */
    long removed[3][3];    /* [where][handler, builder, other] */
    long mass_removed;
    long spawns[2]; /* left half, right half */
    uint32_t fx[0x800];
    uint8_t seen[LANDS][32]; /* records seen, by land */
    long logged[EV_COUNT];
} KindStats;

typedef struct {
    bool valid;
    int record, kind;
    uint8_t before[NW_FIELDS], real[NW_FIELDS], margin[NW_FIELDS], guard[NW_FIELDS];
    NwStepInfo info;
    bool near;
} Prediction;

static struct {
    bool on;
    FILE *log;
    KindStats k[KINDS];
    Prediction p[NW_SLOTS];
    int land, row;
    uint8_t census_tables[10];
    long frames;
} sv = { .land = -1, .row = -1 };

bool nw_survey_open(const char *path)
{
    if (!(sv.log = fopen(path, "w"))) {
        fprintf(stderr, "cannot write %s\n", path);
        return false;
    }
    sv.on = true;
    return true;
}

static void say(long frame, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    fprintf(sv.log, "%ld ", frame);
    vfprintf(sv.log, fmt, ap);
    fputc('\n', sv.log);
    va_end(ap);
}

static bool may_log(int kind, Event e)
{
    return sv.k[kind].logged[e]++ < LOG_PER;
}

/* masked: the screen X and $0600 bit 7 aside (the builder's, from a camera
 * the step does not know or moved on purpose). */
static int diff_text(const uint8_t *a, const uint8_t *b, bool masked, char *text, size_t cap, long *hist)
{
    int at = 0, n = 0;
    text[0] = 0;
    for (int i = 0; i < NW_FIELDS; i++) {
        uint8_t x = a[i], y = b[i];
        if (masked && i == NW_F_X) {
            continue;
        }
        if (masked && i == NW_F_FLAGS) {
            x &= (uint8_t)~NW_ON_PAGE;
            y &= (uint8_t)~NW_ON_PAGE;
        }
        if (x == y) {
            continue;
        }
        n++;
        if (hist) {
            hist[i]++;
        }
        if (at < (int)cap - 32) {
            at += snprintf(text + at, cap - (size_t)at, "%s%s:%02X/%02X", at ? "," : "", NW_FIELD_NAMES[i], x, y);
        }
    }
    return n;
}

/* ---- the census ---- */

static void census(const uint8_t *ram)
{
    int land = ram[DT_ADDR_LAND], rows = ram[DT_ADDR_MAP_ROWS];
    int count[KINDS] = { 0 };
    for (int row = 0; row < rows && row < 16; row++) {
        for (int y = nw_step_record_first(ram, row); y < 0xFF && !(nw_step_record_page(ram, y) & 0x80); y++) {
            int kind = nw_step_record_kind(ram, y);
            count[kind < KINDS ? kind : 0]++;
        }
    }
    fprintf(sv.log, "land %d census", land);
    for (int k = 0; k < KINDS; k++) {
        if (count[k]) {
            fprintf(sv.log, " %02X:%d", k, count[k]);
        }
    }
    fputc('\n', sv.log);
}

/* ---- observe ---- */

static int where_of(int dx)
{
    return dx < 0 ? 1 : dx >= 256 ? 2 : 0;
}

/* The builder deletes an off-page slot at an 8-bit distance of $40 or more
 * (docs/WIDESCREEN.md "Actors"), with the camera of the frame. */
static bool culled(int dx)
{
    int8_t low = (int8_t)(uint8_t)dx;
    return where_of(dx) != 0 && (low <= -0x40 || low >= 0x40);
}

static void compare(long frame, int slot, const Prediction *p, const uint8_t *game)
{
    KindStats *k = &sv.k[p->kind];
    char text[512];
    int dx = nw_step_world_x(p->before) - nw_step_camera(native_cpu_ram());
    k->frames++;
    bool real_eq = diff_text(p->real, game, true, text, sizeof text, NULL) == 0;
    k->real_eq += real_eq;
    if (!real_eq && may_log(p->kind, EV_MISMATCH)) {
        say(frame, "mismatch rec=%d kind=%02X slot=%d mode=real dx=%d near=%d diff=%s", p->record, p->kind, slot, dx,
            p->near, text);
    }
    if (!(p->before[NW_F_FLAGS] & NW_ON_PAGE) || !(game[NW_F_FLAGS] & NW_ON_PAGE)) {
        return;
    }
    int facing = p->before[NW_F_FLAGS] >> 6 & 1;
    k->on_frames++;
    k->on_facing[facing]++;
    bool eq = diff_text(p->margin, game, true, text, sizeof text, k->field_diff) == 0;
    k->margin_eq += eq;
    k->eq_facing[facing] += eq;
    k->margin_eq_near += eq && p->near;
    k->mismatch_near += !eq && p->near;
    k->mismatch_far += !eq && !p->near;
    if (!p->near) {
        bool geq = diff_text(p->guard, game, true, text, sizeof text, NULL) == 0;
        k->guard_frames++;
        k->guard_eq += geq;
        if (!geq && may_log(p->kind, EV_MISMATCH)) {
            say(frame, "mismatch rec=%d kind=%02X slot=%d mode=guard dx=%d diff=%s", p->record, p->kind, slot, dx,
                text);
        }
    }
    if (!eq && may_log(p->kind, EV_MISMATCH)) {
        say(frame, "mismatch rec=%d kind=%02X slot=%d mode=margin dx=%d near=%d diff=%s", p->record, p->kind, slot, dx,
            p->near, text);
    }
}

void nw_survey_observe(long frame)
{
    if (!sv.on) {
        return;
    }
    const uint8_t *ram = native_cpu_ram();
    int land = ram[DT_ADDR_LAND], row = ram[DT_ADDR_MAP_ROW], cam = nw_step_camera(ram);
    bool same = land < LANDS && land == sv.land && row == sv.row;
    if (land < LANDS && memcmp(sv.census_tables, ram + DT_ADDR_SPAWN_TABLES, sizeof sv.census_tables)) {
        memcpy(sv.census_tables, ram + DT_ADDR_SPAWN_TABLES, sizeof sv.census_tables);
        census(ram);
    }
    int removed = 0;
    for (int slot = 1; slot < NW_SLOTS; slot++) {
        const Prediction *p = &sv.p[slot];
        removed += same && p->valid && nw_step_slot_of(ram, p->record, 0) != slot;
    }
    for (int slot = 1; slot < NW_SLOTS && same; slot++) {
        const Prediction *p = &sv.p[slot];
        bool live = ram[DT_ROW_STATUS + slot] & NW_LIVE;
        int record = live ? ram[DT_ROW_RECORD + slot] : RECORD_NONE;
        if (p->valid && record == p->record) {
            uint8_t game[NW_FIELDS];
            nw_step_get_slot(ram, slot, game);
            compare(frame, slot, p, game);
            continue;
        }
        if (p->valid) {
            KindStats *k = &sv.k[p->kind];
            int dx = nw_step_world_x(p->before) - cam, where = where_of(dx);
            int by = p->info.handler_freed ? 0 : p->info.builder_freed || culled(dx) ? 1 : 2;
            bool mass = removed > 3;
            k->mass_removed += mass;
            if (!mass) {
                k->removed[where][by]++;
            }
            say(frame, "remove rec=%d kind=%02X slot=%d dx=%d where=%s by=%s mass=%d", p->record, p->kind, slot, dx,
                where == 0   ? "page"
                : where == 1 ? "left"
                             : "right",
                by == 0   ? "handler"
                : by == 1 ? "builder"
                          : "other",
                mass);
        }
        if (record != RECORD_NONE && nw_step_slot_of(ram, record, slot) == 0) {
            uint8_t b[NW_FIELDS];
            nw_step_get_slot(ram, slot, b);
            int kind = b[NW_F_KIND] < KINDS ? b[NW_F_KIND] : 0, dx = nw_step_world_x(b) - cam;
            sv.k[kind].spawns[dx >= 128]++;
            say(frame, "spawn rec=%d kind=%02X slot=%d dx=%d side=%s", record, kind, slot, dx,
                dx >= 128 ? "right" : "left");
        }
    }
    sv.land = land;
    sv.row = row;
}

/* ---- predict ---- */

static void effects(long frame, int slot, Prediction *p)
{
    KindStats *k = &sv.k[p->kind];
    const NwStepInfo *in = &p->info;
    if (in->fx) {
        k->fx_steps++;
        char text[256];
        int at = 0;
        bool fresh = false;
        for (int i = 0; i < in->fx && i < NW_FX_MAX; i++) {
            fresh |= k->fx[in->fx_addr[i]]++ == 0;
            at += snprintf(text + at, sizeof text - (size_t)at, "%s$%04X", i ? "," : "", in->fx_addr[i]);
        }
        if (fresh && may_log(p->kind, EV_FX)) {
            say(frame, "fx rec=%d kind=%02X slot=%d addr=%s", p->record, p->kind, slot, text);
        }
    }
    if (in->children) {
        k->child_steps++;
        if (may_log(p->kind, EV_CHILD)) {
            say(frame, "child rec=%d kind=%02X slot=%d slots=%d", p->record, p->kind, slot, in->children);
        }
    }
    if (in->handler_freed) {
        int dx = nw_step_world_x(p->before) - nw_step_camera(native_cpu_ram());
        k->handler_freed[where_of(dx)]++;
    }
}

static void depends(long frame, int slot, Prediction *p, const NwStepMode *mode, const char *what, long *count)
{
    uint8_t b[NW_FIELDS];
    NwStepInfo info;
    char text[512];
    memcpy(b, p->before, NW_FIELDS);
    nw_step_isolated(b, slot, mode, &info, NULL);
    if (diff_text(b, p->margin, false, text, sizeof text, NULL) == 0) {
        return;
    }
    ++*count;
    if (may_log(p->kind, EV_DEPENDS)) {
        int dx = nw_step_world_x(p->before) - nw_step_camera(native_cpu_ram());
        say(frame, "depends rec=%d kind=%02X slot=%d on=%s dx=%d diff=%s", p->record, p->kind, slot, what, dx, text);
    }
}

static int player_x(const uint8_t *ram)
{
    return ram[DT_ROW_POS_PAGE + PLAYER] << 8 | ram[DT_ROW_POS_X + PLAYER];
}

static bool near_player(const uint8_t *ram, const uint8_t *b)
{
    int dx = nw_step_world_x(b) - player_x(ram), dy = b[NW_F_Y] - ram[DT_ROW_Y + PLAYER];
    return dx > -NEAR && dx < NEAR && dy > -NEAR && dy < NEAR;
}

/* Scrooge AWAY pixels from the slot on the side he is on (a result that
 * changes reads his distance past contact), on the other side (one that
 * changes reads his side, as Obj_FaceScrooge does), and ALIAS pixels away at
 * the slot's Y (one that changes has a contact test in its handler that a
 * resident 256 pixels from him would pass). Only while he is not near,
 * where a contact would change it anyway. */
static void player_tests(long frame, int slot, Prediction *p)
{
    const uint8_t *ram = native_cpu_ram();
    if (p->near) {
        return;
    }
    KindStats *k = &sv.k[p->kind];
    int wx = nw_step_world_x(p->before), side = player_x(ram) < wx ? -1 : 1;
    NwStepMode same = { true, wx + side * AWAY, -1, false }, other = { true, wx - side * AWAY, -1, false };
    NwStepMode alias = { true, wx + side * ALIAS, p->before[NW_F_Y], false };
    if (same.player_x >= 0 && same.player_x < 0x800) {
        depends(frame, slot, p, &same, "player-far", &k->player_far);
    }
    if (other.player_x >= 0 && other.player_x < 0x800) {
        depends(frame, slot, p, &other, "player-side", &k->player_side);
    }
    if (alias.player_x >= 0 && alias.player_x < 0x800) {
        depends(frame, slot, p, &alias, "player-alias", &k->player_alias);
    }
}

void nw_survey_predict(long frame)
{
    if (!sv.on) {
        return;
    }
    const uint8_t *ram = native_cpu_ram();
    bool land = ram[DT_ADDR_LAND] < LANDS;
    sv.frames += land;
    for (int slot = 1; slot < NW_SLOTS; slot++) {
        Prediction *p = &sv.p[slot];
        p->valid = false;
        if (!land || !(ram[DT_ROW_STATUS + slot] & NW_LIVE) || ram[DT_ROW_RECORD + slot] == RECORD_NONE) {
            continue;
        }
        nw_step_get_slot(ram, slot, p->before);
        p->record = p->before[NW_F_RECORD];
        p->kind = p->before[NW_F_KIND] < KINDS ? p->before[NW_F_KIND] : 0;
        p->near = near_player(ram, p->before);
        sv.k[p->kind].seen[ram[DT_ADDR_LAND]][p->record >> 3] |= (uint8_t)(1 << (p->record & 7));
        memcpy(p->real, p->before, NW_FIELDS);
        memcpy(p->margin, p->before, NW_FIELDS);
        memcpy(p->guard, p->before, NW_FIELDS);
        NwStepMode guard = { true, nw_step_guard_x(ram, p->before), -1, false };
        NwStepMode real = { false, -1, -1, false }, margin = { true, -1, -1, false }, lone = { true, -1, -1, true };
        NwStepInfo info;
        bool ok = nw_step_isolated(p->real, slot, &real, &p->info, NULL);
        ok = nw_step_isolated(p->margin, slot, &margin, &info, NULL) && ok;
        ok = nw_step_isolated(p->guard, slot, &guard, &info, NULL) && ok;
        if (!ok) {
            continue;
        }
        p->valid = true;
        effects(frame, slot, p);
        player_tests(frame, slot, p);
        depends(frame, slot, p, &lone, "others", &sv.k[p->kind].others_dep);
    }
}

/* ---- the table ---- */

static int records_seen(const KindStats *k)
{
    int n = 0;
    for (int l = 0; l < LANDS; l++) {
        for (int i = 0; i < 32; i++) {
            for (int b = 0; b < 8; b++) {
                n += k->seen[l][i] >> b & 1;
            }
        }
    }
    return n;
}

static void row(FILE *f, int kind)
{
    const KindStats *k = &sv.k[kind];
    fprintf(f,
            "kind %02X records=%d frames=%ld real_eq=%ld on=%ld margin_eq=%ld mm_near=%ld mm_far=%ld "
            "guard=%ld/%ld "
            "facing_l=%ld/%ld facing_r=%ld/%ld fx=%ld child=%ld player_far=%ld player_side=%ld player_alias=%ld "
            "others=%ld "
            "freed=%ld/%ld/%ld "
            "removed_page=%ld/%ld/%ld removed_left=%ld/%ld/%ld removed_right=%ld/%ld/%ld mass=%ld spawns=%ld/%ld",
            kind, records_seen(k), k->frames, k->real_eq, k->on_frames, k->margin_eq, k->mismatch_near, k->mismatch_far,
            k->guard_eq, k->guard_frames, k->eq_facing[0], k->on_facing[0], k->eq_facing[1], k->on_facing[1],
            k->fx_steps, k->child_steps, k->player_far, k->player_side, k->player_alias, k->others_dep,
            k->handler_freed[0], k->handler_freed[1], k->handler_freed[2], k->removed[0][0], k->removed[0][1],
            k->removed[0][2], k->removed[1][0], k->removed[1][1], k->removed[1][2], k->removed[2][0], k->removed[2][1],
            k->removed[2][2], k->mass_removed, k->spawns[0], k->spawns[1]);
    fprintf(f, " fields=");
    int at = 0;
    for (int i = 0; i < NW_FIELDS; i++) {
        if (k->field_diff[i]) {
            fprintf(f, "%s%s:%ld", at++ ? "," : "", NW_FIELD_NAMES[i], k->field_diff[i]);
        }
    }
    fprintf(f, " fx_addr=");
    at = 0;
    for (int a = 0; a < 0x800; a++) {
        if (k->fx[a]) {
            fprintf(f, "%s$%04X:%u", at++ ? "," : "", a, k->fx[a]);
        }
    }
    fputc('\n', f);
}

void nw_survey_close(void)
{
    if (!sv.on) {
        return;
    }
    for (int kind = 0; kind < KINDS; kind++) {
        if (sv.k[kind].frames || sv.k[kind].spawns[0] || sv.k[kind].spawns[1]) {
            row(stdout, kind);
            row(sv.log, kind);
        }
    }
    printf("wide survey: land frames=%ld\n", sv.frames);
    fclose(sv.log);
    sv.log = NULL;
    sv.on = false;
}
