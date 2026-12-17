/*
 * ducktales_pogo.c - Easy pogo (game/ducktales_pogo.h). Owns the state of the
 * EasyPogo enhancement; the setting itself is in game/enhancements.c.
 */
#include "ducktales_pogo.h"
#include "ducktales_symbols.h"

#include "ducktales/player.h"

#include "decomp/decomp.h"

#include "cyc_mod.h"
#include "mod_function_hooks.h"
#include "mod_runtime.h"

static bool s_easy;
static uint64_t s_applied;

void dt_pogo_set_easy(bool on)
{
    s_easy = on;
    nes_mod_set_function_hook_enabled(DT_SITE_EASY_POGO_POSE_ID, on);
    nes_mod_set_function_hook_enabled(DT_SITE_EASY_POGO_BOUNCE_ID, on);
}

bool dt_pogo_easy(void)
{
    return s_easy;
}

uint64_t dt_pogo_applied(void)
{
    return s_applied;
}

/* ---- the sites (cyc_hooks.h): before the instruction ---- */

static bool applies(void)
{
    return s_easy && !(cyc_mod_isolated() && Decomp_Mode() == DECOMP_CHECK);
}

/* CMP #$44 with A = held AND (B | Down): B alone, outside the push pose, is
 * B and Down. */
static int on_pose(uint16_t addr)
{
    (void)addr;
    CycModRegs r;
    cyc_mod_regs(&r);
    if (applies() && r.a == DT_PAD_B && cyc_mod_peek(DT_ROW_ACTION + PLAYER_SLOT) != PLAYER_ACTION_PUSH) {
        r.a = DT_PAD_B | DT_PAD_DOWN;
        cyc_mod_set_regs(&r);
        s_applied++;
    }
    return 0;
}

/* AND #$04 with A = held: B held stands in for Down. */
static int on_bounce(uint16_t addr)
{
    (void)addr;
    CycModRegs r;
    cyc_mod_regs(&r);
    if (applies() && (r.a & DT_PAD_B) && !(r.a & DT_PAD_DOWN)) {
        r.a |= DT_PAD_DOWN;
        cyc_mod_set_regs(&r);
        s_applied++;
    }
    return 0;
}

NES_MOD_CONSTRUCTOR(dt_register_pogo_sites)
{
    nes_mod_register_function_entry_plugin(DT_SITE_EASY_POGO_POSE_ID, DT_SITE_EASY_POGO_POSE, on_pose);
    nes_mod_register_function_entry_plugin(DT_SITE_EASY_POGO_BOUNCE_ID, DT_SITE_EASY_POGO_BOUNCE, on_bounce);
}
