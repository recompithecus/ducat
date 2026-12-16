/*
 * native_wide_reveal.c - Hidden mode's reveal model
 * (native/native_wide_reveal.h). Owns no setting.
 */
#include "native/native_wide_reveal.h"

#include "game/ducktales_symbols.h"
#include "native/native_wide_hud.h"
#include "native/native_wide_plates.h"

#include <string.h>

#define LANDS        5
#define LOW_TIME_TEN 3 /* TIME under 30: tens digit under 3 with hundreds 0 (flow_hud.c TIME_LOW_TENS) */

void nw_reveal_reset(NwReveal *m)
{
    memset(m, 0, sizeof *m);
}

static void hp(const uint8_t *ram, uint8_t *shown, uint8_t *full)
{
    *shown = *full = 0;
    for (int i = 0; i < DT_HUD_SPRITE_RECORDS; i++) {
        const uint8_t *r = &ram[DT_ADDR_HUD_SPRITES + 4 * i];
        if (r[0] == DT_HUD_RECORD_END_Y) {
            return;
        }
        (*shown)++;
        *full += !(r[2] & DT_HP_DOT_LOST);
    }
}

static bool in_land(const uint8_t *ram)
{
    return ram[DT_ADDR_LAND] < LANDS;
}

void nw_reveal_step(NwReveal *m, const uint8_t *ram)
{
    uint8_t land = ram[DT_ADDR_LAND], lives = ram[DT_ADDR_LIVES], shown, full;
    hp(ram, &shown, &full);
    if (m->known && in_land(ram)) {
        if (land != m->land) {
            m->purse = m->clock = NW_REVEAL_FRAMES;
        }
        if (shown != m->hp_shown || full != m->hp_full) {
            m->purse = NW_REVEAL_FRAMES;
        }
        if (lives != m->lives) {
            m->clock = NW_REVEAL_FRAMES;
        }
    }
    m->known = true;
    m->land = land;
    m->hp_shown = shown;
    m->hp_full = full;
    m->lives = lives;
    bool paused;
    if (in_land(ram) && nw_hud_gate(ram, &paused) && !paused) {
        m->purse -= m->purse > 0;
        m->clock -= m->clock > 0;
    }
}

unsigned nw_reveal_plates(const NwReveal *m, const uint8_t *ram)
{
    if (!m->known || !in_land(ram)) {
        return 0;
    }
    if (ram[DT_ADDR_PAUSE]) {
        return NW_PLATE_BIT(NW_PLATE_PURSE) | NW_PLATE_BIT(NW_PLATE_CLOCK) | NW_PLATE_BIT(NW_PLATE_TOTAL);
    }
    const uint8_t *t = &ram[DT_ADDR_TIME_DIGITS];
    bool low = t[0] == 0 && t[4] < LOW_TIME_TEN;
    return (m->purse > 0 ? NW_PLATE_BIT(NW_PLATE_PURSE) : 0) | (m->clock > 0 || low ? NW_PLATE_BIT(NW_PLATE_CLOCK) : 0);
}
