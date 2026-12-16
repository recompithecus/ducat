/*
 * native_wide_watch.c - the run's tile edit model for the Hor+ picture
 * (native/native_wide_watch.h). The 6502 sites read the routine's inputs as
 * the original reads them (the tile edit: slot X's world X $0720, page $0730
 * and Y $0740, and entry $08 of the replacement table $F653 in the tileset
 * bank $F7) and return 0, so the original runs unchanged. Owns no setting.
 */
#include "native/native_wide_watch.h"

#include "native/native_runtime.h"

#include "decomp/level.h"
#include "ducktales/objects.h"
#include "game/ducktales_symbols.h"

#include "cyc_mod.h"
#include "mod_function_hooks.h"
#include "mod_runtime.h"

#include <stddef.h>
#include <string.h>

#define FIXED_BANK 0

static NwEdits s_edits;
static bool s_on;

static NwGame game(const uint8_t *ram)
{
    size_t size = 0;
    const uint8_t *prg = native_prg(&size);
    NwGame g = { ram, prg, size };
    return g;
}

static void c_decoding(const uint8_t *ram)
{
    NwGame g = game(ram);
    nw_edits_decoding(&s_edits, &g);
}

static void c_edited(const uint8_t *ram, uint8_t x, uint8_t page, uint8_t y, const uint8_t metatile[5])
{
    NwGame g = game(ram);
    nw_edits_edited(&s_edits, &g, x, page, y, metatile);
}

static const LevelWatch WATCH = { c_decoding, c_edited };

static int on_decode(uint16_t addr)
{
    (void)addr;
    if (s_on) {
        c_decoding(native_cpu_ram());
    }
    return 0;
}

static int on_edit(uint16_t addr)
{
    (void)addr;
    if (!s_on) {
        return 0;
    }
    CycModRegs regs;
    cyc_mod_regs(&regs);
    NwGame g = game(native_cpu_ram());
    uint8_t slot = regs.x & (OBJ_SLOTS - 1);
    uint8_t x = g.ram[DT_OBJ_BASE + offsetof(ObjectTable, worldX) + slot];
    uint8_t page = g.ram[DT_OBJ_BASE + offsetof(ObjectTable, worldPage) + slot];
    uint8_t y = g.ram[DT_OBJ_BASE + offsetof(ObjectTable, unk_0740) + slot];
    uint8_t index = nw_world_prg(&g, FIXED_BANK, (uint16_t)(DT_CODE_TILE_EDIT_METATILE + g.ram[DT_ADDR_TEMP08]));
    unsigned bank = g.ram[DT_ADDR_TILESET_BANK];
    uint8_t metatile[5];
    for (int k = 0; k < 4; k++) {
        metatile[k] = nw_world_prg(&g, bank, (uint16_t)(DT_METATILE_TILES + k * 0x100 + index));
    }
    metatile[4] = nw_world_prg(&g, bank, (uint16_t)(DT_METATILE_ATTR + index));
    nw_edits_edited(&s_edits, &g, x, page, y, metatile);
    return 0;
}

NES_MOD_CONSTRUCTOR(dt_register_wide_watch_sites)
{
    nes_mod_register_function_entry_plugin(DT_SITE_WIDE_DECODE_ID, DT_SITE_WIDE_DECODE, on_decode);
    nes_mod_register_function_entry_plugin(DT_SITE_WIDE_EDIT_ID, DT_SITE_WIDE_EDIT, on_edit);
}

void nw_watch_enable(bool on)
{
    if (on == s_on) {
        return;
    }
    s_on = on;
    nw_edits_forget(&s_edits);
    Level_Watch(on ? &WATCH : NULL);
    nes_mod_set_function_hook_enabled(DT_SITE_WIDE_DECODE_ID, on);
    nes_mod_set_function_hook_enabled(DT_SITE_WIDE_EDIT_ID, on);
}

bool nw_watch_enabled(void)
{
    return s_on;
}

void nw_watch_forget(void)
{
    nw_edits_forget(&s_edits);
}

void nw_watch_frame_end(void)
{
    if (s_on) {
        NwGame g = game(native_cpu_ram());
        nw_edits_frame_end(&s_edits, &g);
    }
}

const NwEdits *nw_watch_edits(void)
{
    return s_on ? &s_edits : NULL;
}

#define SECTION_HEAD 12

size_t nw_watch_save_section(uint8_t *out, size_t cap)
{
    if (!s_on) {
        return 0;
    }
    size_t model = nw_edits_save(&s_edits, NULL, 0), need = SECTION_HEAD + model;
    if (out && cap >= need) {
        uint32_t size = (uint32_t)model;
        memcpy(out, NW_WATCH_MAGIC, 8);
        memcpy(out + 8, &size, sizeof size);
        nw_edits_save(&s_edits, out + SECTION_HEAD, model);
    }
    return need;
}

bool nw_watch_section_fits(const uint8_t *in, size_t size)
{
    uint32_t model;
    if (!size) {
        return true;
    }
    if (size < SECTION_HEAD || memcmp(in, NW_WATCH_MAGIC, 8)) {
        return false;
    }
    memcpy(&model, in + 8, sizeof model);
    return model == size - SECTION_HEAD;
}

void nw_watch_load_section(const uint8_t *in, size_t size)
{
    if (!s_on || size < SECTION_HEAD || !nw_watch_section_fits(in, size) ||
        !nw_edits_load(&s_edits, in + SECTION_HEAD, size - SECTION_HEAD)) {
        nw_edits_forget(&s_edits);
    }
}
