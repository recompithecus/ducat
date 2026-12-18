/*
 * native_wide_step.c - spike: an object slot run by the game's own routines
 * in an isolated call (native/native_wide_step.h): the step of a Hor+
 * resident or of a surveyed slot, and the record spawn. Writes the machine
 * only inside native_isolate_begin/end, which restores it. Owns no setting.
 */
#include "native/native_wide_step.h"

#include "game/ducktales_symbols.h"
#include "native/native_runtime.h"
#include "native/native_wide_watch.h"
#include "native/native_wide_world.h"

#include "cpu6502.h"

#include <string.h>

#define BANK_SPRITES 5
#define T_PAGE       0 /* the record tables ($60-$69, LEVELS.md) */
#define T_X          1
#define T_ROWS       2
#define T_TYPE       4
#define PLAYER       0

const char *const NW_FIELD_NAMES[NW_FIELDS] = {
    "flags", "frame", "action", "atimer", "y",   "x",      "yfrac", "xfrac",  "pose", "690",    "6A0",
    "timer", "6C0",   "6D0",    "6E0",    "6F0", "state",  "kind",  "wx",     "wp",   "740",    "750",
    "sfrac", "speed", "vdir",   "790",    "7A0", "vyfrac", "vy",    "hitbox", "dir",  "record",
};

static NwStepStats st;

NwStepStats *nw_step_stats(void)
{
    return &st;
}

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

void nw_step_get_slot(const uint8_t *ram, int slot, uint8_t b[NW_FIELDS])
{
    for (int i = 0; i < NW_FIELDS; i++) {
        b[i] = ram[0x600 + 16 * i + slot];
    }
}

void nw_step_put_slot(int slot, const uint8_t b[NW_FIELDS])
{
    for (int i = 0; i < NW_FIELDS; i++) {
        native_poke((uint16_t)(0x600 + 16 * i + slot), b[i]);
    }
}

int nw_step_world_x(const uint8_t b[NW_FIELDS])
{
    return b[NW_F_WP] << 8 | b[NW_F_WX];
}

int nw_step_camera(const uint8_t *ram)
{
    return ram[DT_ADDR_CAMERA_PAGE] << 8 | ram[DT_ADDR_CAMERA_X];
}

int nw_step_slot_of(const uint8_t *ram, int record, int except)
{
    for (int slot = 1; slot < NW_SLOTS; slot++) {
        if (slot != except && (ram[DT_ROW_STATUS + slot] & NW_LIVE) && ram[DT_ROW_RECORD + slot] == record) {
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
    st.failed_calls++;
    return false;
}

int nw_step_guard_x(const uint8_t *ram, const uint8_t b[NW_FIELDS])
{
    int wx = nw_step_world_x(b), px = ram[DT_ROW_POS_PAGE + PLAYER] << 8 | ram[DT_ROW_POS_X + PLAYER];
    int x = px < wx ? wx - NW_GUARD : wx + NW_GUARD;
    return x < 0 ? 0 : x > 0x7FF ? 0x7FF : x;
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

int nw_step_record_page(const uint8_t *ram, int y)
{
    return record_byte(ram, T_PAGE, y);
}

int nw_step_record_first(const uint8_t *ram, int row)
{
    return record_byte(ram, T_ROWS, row);
}

int nw_step_record_x(const uint8_t *ram, int y)
{
    return record_byte(ram, T_PAGE, y) << 8 | record_byte(ram, T_X, y);
}

int nw_step_record_kind(const uint8_t *ram, int y)
{
    uint8_t type = record_byte(ram, T_TYPE, y);
    uint16_t at = (uint16_t)(DT_CODE_SPAWN_TEMPLATES + ((type >> 6 & 1) << 8) + (uint8_t)(type << 2));
    return rom6((uint16_t)(at + 2));
}

bool nw_step_consumed(const uint8_t *ram, int y)
{
    return ram[DT_ADDR_CONSUMED + (y >> 3)] >> (y & 7) & 1;
}

/* ---- isolated runs ---- */

/* Collision for the slot's page and the neighbour its probes may reach,
 * into the copy's $0580: a 32x32 block the game holds there (the tile edit
 * model has its slot bound to that page's screen, native_wide_edits.h) keeps
 * the game's bytes, edits included; any other block gets the level data's.
 * Returns the cells that differed from the level data where the game does
 * not hold the page (patched when patch). */
static int collision(const uint8_t b[NW_FIELDS], bool patch, FILE *log)
{
    NwGame g = game();
    const NwEdits *e = nw_watch_edits();
    int row = g.ram[DT_ADDR_MAP_ROW], page = b[NW_F_WP];
    int pages[2] = { page, b[NW_F_WX] >= 0x80 ? page + 1 : page - 1 };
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
                st.coll_held++;
                continue;
            }
            if (g.ram[base + i] == classes[i]) {
                continue;
            }
            differ++;
            if (log) {
                fprintf(log, "  coll page=%d own=%d cell=%d ram=%02X level=%02X\n", pages[k], k == 0, i,
                        g.ram[base + i], classes[i]);
            }
            if (patch) {
                native_poke((uint16_t)(base + i), classes[i]);
            }
        }
    }
    return differ;
}

static void prepare(const uint8_t b[NW_FIELDS], int slot, const NwStepMode *mode)
{
    const uint8_t *ram = native_cpu_ram();
    if (mode->player_x >= 0) {
        native_poke(DT_ROW_POS_PAGE + PLAYER, (uint8_t)(mode->player_x >> 8));
        native_poke(DT_ROW_POS_X + PLAYER, (uint8_t)mode->player_x);
        native_poke(DT_ROW_X + PLAYER, (uint8_t)(mode->player_x - nw_step_camera(ram)));
    }
    if (mode->player_y >= 0) {
        native_poke(DT_ROW_Y + PLAYER, (uint8_t)mode->player_y);
    }
    if (mode->lone) {
        for (int i = 1; i < NW_SLOTS; i++) {
            if (i != slot) {
                native_poke((uint16_t)(DT_ROW_STATUS + i), 0);
            }
        }
    }
    nw_step_put_slot(slot, b);
    native_poke(DT_ADDR_GRAVITY, 0x40);
    native_poke(DT_ADDR_OBJ_CURSOR, (uint8_t)slot);
}

static void handler_effects(const uint8_t *pre, const uint8_t *ram, int slot, NwStepInfo *info)
{
    for (int a = 0x10; a < 0x800; a++) {
        bool own = a >= 0x600 && (a & 0x0F) == slot;
        if (!own && pre[a] != ram[a] && !(a >= 0x100 && a < 0x200)) {
            st.fx[a]++;
            if (info->fx < NW_FX_MAX) {
                info->fx_addr[info->fx] = (uint16_t)a;
            }
            ++info->fx;
        }
    }
    for (int i = 1; i < NW_SLOTS; i++) {
        info->children += i != slot && !(pre[DT_ROW_STATUS + i] & NW_LIVE) && (ram[DT_ROW_STATUS + i] & NW_LIVE);
    }
    info->handler_freed = (pre[DT_ROW_STATUS + slot] & NW_LIVE) && !(ram[DT_ROW_STATUS + slot] & NW_LIVE);
}

bool nw_step_isolated(uint8_t b[NW_FIELDS], int slot, const NwStepMode *mode, NwStepInfo *info, FILE *coll_log)
{
    static uint8_t pre[0x800], mid[0x800];
    memset(info, 0, sizeof *info);
    if (!native_isolate_begin()) {
        st.failed_calls++;
        return false;
    }
    const uint8_t *ram = native_cpu_ram();
    bool ok = call(DT_CODE_BANK_SELECT, DT_BANK_OBJECTS, 0, 0);
    prepare(b, slot, mode);
    info->coll = collision(b, mode->fake_camera, coll_log);
    uint8_t kind = b[NW_F_KIND];
    uint16_t handler = (uint16_t)(rom6((uint16_t)(DT_CODE_OBJ_HANDLER_LO + kind)) |
                                  rom6((uint16_t)(DT_CODE_OBJ_HANDLER_HI + kind)) << 8);
    native_poke(0x00, (uint8_t)handler);
    native_poke(0x01, (uint8_t)(handler >> 8));
    memcpy(pre, ram, sizeof pre);
    ok = ok && call(handler, 0x22, (uint8_t)slot, kind);
    handler_effects(pre, ram, slot, info);
    ok = ok && call(DT_CODE_BANK_SELECT, BANK_SPRITES, 0, 0);
    if (mode->fake_camera) {
        uint8_t now[NW_FIELDS];
        nw_step_get_slot(ram, slot, now);
        int cam = nw_step_world_x(now) - 0x80;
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
            st.fx_builder[a]++;
        }
    }
    info->builder_freed = (mid[DT_ROW_STATUS + slot] & NW_LIVE) && !(ram[DT_ROW_STATUS + slot] & NW_LIVE);
    nw_step_get_slot(ram, slot, b);
    native_isolate_end();
    return ok;
}

bool nw_step_spawn(int y, int left, bool borrow, uint8_t b[NW_FIELDS], int *iso)
{
    if (!native_isolate_begin()) {
        st.failed_calls++;
        return false;
    }
    const uint8_t *ram = native_cpu_ram();
    bool ok = call(DT_CODE_BANK_SELECT, DT_BANK_OBJECTS, 0, 0);
    if (borrow) {
        native_poke((uint16_t)(DT_ROW_STATUS + NW_SLOTS - 1), 0);
    }
    native_poke(0x00, (uint8_t)left);
    native_poke(0x01, (uint8_t)(left >> 8));
    NativeRegs r = { 0, 0, (uint8_t)y, cpu.s, 0x24 };
    ok = ok && native_isolated_call(DT_CODE_SPAWN_RECORD, &r);
    int x = r.x;
    ok = ok && x > 0 && x < NW_SLOTS && ram[DT_ROW_RECORD + x] == y && (ram[DT_ROW_STATUS + x] & NW_LIVE);
    if (ok) {
        nw_step_get_slot(ram, x, b);
        *iso = x;
    }
    native_isolate_end();
    return ok;
}
