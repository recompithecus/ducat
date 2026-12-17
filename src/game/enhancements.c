#include "enhancements.h"
#include "ducktales_jump.h"
#include "ducktales_pogo.h"
#include "ducktales_symbols.h"

#include "decomp/decomp.h"

#include "ducktales/events.h"
#include "ducktales/game.h"
#include "ducktales/hud.h"

#include "cpu6502.h"
#include "cyc_mod.h"
#include "mod_function_hooks.h"
#include "mod_runtime.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const DtEnhInfo INFO[DT_ENH_COUNT] = {
    [DT_ENH_JUMP_SCALE] = { "JumpScale", "--jump-scale", "Jump height",
                            "Scrooge's jump take-off speed in percent (100 = original)", DT_ENH_KIND_PERCENT,
                            DT_JUMP_SCALE_MIN, DT_JUMP_SCALE_MAX, DT_JUMP_SCALE_STOCK, 5 },
    [DT_ENH_NO_DAMAGE] = { "NoDamage", "--no-damage", "No damage",
                           "Hits still knock Scrooge back but never cost health", DT_ENH_KIND_TOGGLE, 0, 1, 0, 1 },
    [DT_ENH_INFINITE_TIME] = { "InfiniteTime", "--infinite-time", "Infinite time",
                               "The level timer stops counting down and the treasure pays no time bonus",
                               DT_ENH_KIND_TOGGLE, 0, 1, 0, 1 },
    [DT_ENH_INFINITE_LIVES] = { "InfiniteLives", "--infinite-lives", "Infinite lives",
                                "Losing a life never lowers the lives counter", DT_ENH_KIND_TOGGLE, 0, 1, 0, 1 },
    [DT_ENH_START_LIVES] = { "StartLives", "--start-lives", "Extra lives at start",
                             "Extra lives for a new game, 0-9 (off = original, 2); applies from the next new game",
                             DT_ENH_KIND_COUNT_OR_OFF, -1, 9, -1, 1 },
    [DT_ENH_EASY_POGO] = { "EasyPogo", "--easy-pogo", "Easy pogo",
                           "B alone starts and keeps the pogo in the air (original: B and Down)", DT_ENH_KIND_TOGGLE, 0,
                           1, 0, 1 },
};

static int s_value[DT_ENH_COUNT] = { DT_JUMP_SCALE_STOCK, 0, 0, 0, -1, 0 };
static uint64_t s_applied[DT_ENH_COUNT];

const DtEnhInfo *dt_enh_info(DtEnh e)
{
    return e < DT_ENH_COUNT ? &INFO[e] : NULL;
}

bool dt_enh_parse(DtEnh e, const char *text, int *out)
{
    if (e >= DT_ENH_COUNT || !text) {
        return false;
    }
    while (*text == ' ' || *text == '\t') {
        text++;
    }
    char word[16];
    size_t n = 0;
    while (text[n] && text[n] != ' ' && text[n] != '\t' && text[n] != '\r' && text[n] != '\n' && n + 1 < sizeof word) {
        word[n] = (char)(text[n] >= 'A' && text[n] <= 'Z' ? text[n] + 32 : text[n]);
        n++;
    }
    word[n] = 0;
    for (const char *rest = text + n; *rest; rest++) {
        if (*rest != ' ' && *rest != '\t' && *rest != '\r' && *rest != '\n') {
            return false;
        }
    }
    const DtEnhInfo *in = &INFO[e];
    if (in->kind == DT_ENH_KIND_TOGGLE) {
        static const char *on[] = { "1", "on", "true", "yes" }, *off[] = { "0", "off", "false", "no" };
        for (int i = 0; i < 4; i++) {
            if (!strcmp(word, on[i])) {
                *out = 1;
                return true;
            }
            if (!strcmp(word, off[i])) {
                *out = 0;
                return true;
            }
        }
        return false;
    }
    if (in->kind == DT_ENH_KIND_COUNT_OR_OFF && !strcmp(word, "off")) {
        *out = in->stock;
        return true;
    }
    char *end;
    long v = strtol(word, &end, 10);
    if (end == word || *end || v < in->min || v > in->max) {
        return false;
    }
    *out = (int)v;
    return true;
}

const char *dt_enh_format(DtEnh e, int value, char *buf, unsigned cap)
{
    if (e >= DT_ENH_COUNT) {
        return "";
    }
    const DtEnhInfo *in = &INFO[e];
    if (in->kind == DT_ENH_KIND_TOGGLE) {
        snprintf(buf, cap, "%s", value ? "on" : "off");
    } else if (in->kind == DT_ENH_KIND_COUNT_OR_OFF && value == in->stock) {
        snprintf(buf, cap, "off");
    } else {
        snprintf(buf, cap, "%d", value);
    }
    return buf;
}

/* ---- the event handlers (ducktales/events.h) ---- */

/* A hit about to cost an HP dot: cancel it, so no dot is marked and the Easy
 * hit counter $5F is left alone. The knock-back is done by the callers and
 * still happens. */
static EventResult no_damage(EventId id, void *user)
{
    (void)id;
    (void)user;
    s_applied[DT_ENH_NO_DAMAGE]++;
    return EVENT_CANCEL;
}

/* A frame of the HUD timer: cancel it, so $B0 gets a full second again and
 * timer_tick returns: the HUD time never drops and the low-time warning never
 * sounds. Counts the frames held. */
static EventResult infinite_time(EventId id, void *user)
{
    (void)id;
    (void)user;
    s_applied[DT_ENH_INFINITE_TIME]++;
    return EVENT_CANCEL;
}

/* A death about to cost a life: cancel it, so the count stays. The counter
 * is 1-9 here (0 went to game over before this point). */
static EventResult infinite_lives(EventId id, void *user)
{
    (void)id;
    (void)user;
    if (gLives == 0xFF) {
        return EVENT_CONTINUE;
    }
    s_applied[DT_ENH_INFINITE_LIVES]++;
    return EVENT_CANCEL;
}

/* The title set-up copied the HUD template (lives = 2): the player's count
 * instead. */
static EventResult start_lives(EventId id, void *user)
{
    (void)id;
    (void)user;
    gLives = (uint8_t)s_value[DT_ENH_START_LIVES];
    s_applied[DT_ENH_START_LIVES]++;
    return EVENT_CONTINUE;
}

/* ---- Infinite time's tally: the sites (cyc_hooks.h), before the instruction ---- */

static uint8_t s_time_ones;

static bool time_bonus_applies(void)
{
    return s_value[DT_ENH_INFINITE_TIME] && !(cyc_mod_isolated() && Decomp_Mode() == DECOMP_CHECK);
}

/* The tick is about to clear TIME's ones digit: remember it. */
static int on_time_bonus_keep(uint16_t addr)
{
    (void)addr;
    s_time_ones = cyc_mod_peek(DT_ADDR_TIME_DIGITS + 8);
    return 0;
}

/* BEQ $EFDA after the test for time left: put the ones digit back and take
 * the branch, so no time turns into money and the land is left as with no
 * time left (docs/PLAYER.md mode 16). */
static int on_time_bonus_skip(uint16_t addr)
{
    (void)addr;
    if (!time_bonus_applies()) {
        return 0;
    }
    cyc_mod_poke(DT_ADDR_TIME_DIGITS + 8, s_time_ones);
    CycModRegs r;
    cyc_mod_regs(&r);
    r.p |= P_Z;
    cyc_mod_set_regs(&r);
    s_applied[DT_ENH_INFINITE_TIME]++;
    return 0;
}

NES_MOD_CONSTRUCTOR(dt_register_time_bonus_sites)
{
    nes_mod_register_function_entry_plugin(DT_SITE_TIME_BONUS_KEEP_ID, DT_SITE_TIME_BONUS_KEEP, on_time_bonus_keep);
    nes_mod_register_function_entry_plugin(DT_SITE_TIME_BONUS_SKIP_ID, DT_SITE_TIME_BONUS_SKIP, on_time_bonus_skip);
}

static const struct {
    EventId event;
    EventHandler fn;
} HANDLER[DT_ENH_COUNT] = {
    [DT_ENH_NO_DAMAGE] = { EVENT_PLAYER_DAMAGED, no_damage },
    [DT_ENH_INFINITE_TIME] = { EVENT_TIMER_TICK, infinite_time },
    [DT_ENH_INFINITE_LIVES] = { EVENT_LIFE_LOST, infinite_lives },
    [DT_ENH_START_LIVES] = { EVENT_NEW_GAME, start_lives },
};

bool dt_enh_set(DtEnh e, int value)
{
    if (e >= DT_ENH_COUNT || value < INFO[e].min || value > INFO[e].max) {
        return false;
    }
    if (e == DT_ENH_JUMP_SCALE && !dt_jump_set_scale(value)) {
        return false;
    }
    if (e == DT_ENH_EASY_POGO) {
        dt_pogo_set_easy(value != 0);
    }
    if (e == DT_ENH_INFINITE_TIME) {
        nes_mod_set_function_hook_enabled(DT_SITE_TIME_BONUS_KEEP_ID, value != 0);
        nes_mod_set_function_hook_enabled(DT_SITE_TIME_BONUS_SKIP_ID, value != 0);
    }
    s_value[e] = value;
    if (HANDLER[e].fn) {
        if (value != INFO[e].stock) {
            Events_On(HANDLER[e].event, HANDLER[e].fn, NULL);
        } else {
            Events_Off(HANDLER[e].event, HANDLER[e].fn, NULL);
        }
    }
    return true;
}

int dt_enh_get(DtEnh e)
{
    return e < DT_ENH_COUNT ? s_value[e] : 0;
}

uint64_t dt_enh_applied(DtEnh e)
{
    if (e == DT_ENH_JUMP_SCALE) {
        return dt_jump_rescaled();
    }
    if (e == DT_ENH_EASY_POGO) {
        return dt_pogo_applied();
    }
    return e < DT_ENH_COUNT ? s_applied[e] : 0;
}

/* Between frames the CPU is at an instruction boundary. Raising the reset
 * line there (cpu.do_reset) is not enough: a frame starts at VBlank, and the
 * NMI that arrives during the 7-cycle reset sequence takes over its vector
 * (cpu6502.c cpu_interrupt models that hijack; seen in a trace of
 * amazon_intro frame 1200, which read $FFFA instead of $FFFC). On the NES the
 * reset button also resets the PPU, so no NMI follows. So the CPU is put
 * where the sequence leaves it: S lowered by 3, I set, PC from the reset
 * vector, pending interrupts dropped. The game's reset handler then
 * re-initialises everything else itself (FUNCTIONS.md `reset`). */
void dt_soft_reset(void)
{
    uint16_t vector = (uint16_t)(cyc_mod_peek(0xFFFC) | cyc_mod_peek(0xFFFD) << 8);
    cpu.do_nmi = cpu.do_irq = cpu.do_reset = 0;
    cpu.nmi_edge = 0;
    cpu.s = (uint8_t)(cpu.s - 3);
    cpu.i = 1;
    cpu.pc = vector;
}
