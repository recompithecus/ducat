/* Unit test of src/native/native_wide_reveal.c: when Hidden mode shows a
 * plate, from made-up RAM, no game and no ROM. Land start, HP lost and
 * regained, a dot added, a death and a 1-up, time under 30 and back, pause,
 * money (nothing), frames that are not play (the timer waits), a change
 * that restarts the timer, pause (no plate of its own: the modes show the
 * game's pause band; the timers wait), a reset, and the time off (Infinite
 * time: no low-time reveal). */
#include "native/native_wide_plates.h"
#include "native/native_wide_reveal.h"

#include "game/ducktales_symbols.h"

#include <stdio.h>
#include <string.h>

static int failures;
#define CHECK(c)                                               \
    do {                                                       \
        if (!(c)) {                                            \
            printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); \
            failures++;                                        \
        }                                                      \
    } while (0)

#define PURSE NW_PLATE_BIT(NW_PLATE_PURSE)
#define CLOCK NW_PLATE_BIT(NW_PLATE_CLOCK)

static uint8_t s_ram[0x800];
static NwReveal s_m;

static void dots(int shown, int full)
{
    for (int i = 0; i < DT_HUD_SPRITE_RECORDS; i++) {
        uint8_t *r = &s_ram[DT_ADDR_HUD_SPRITES + 4 * i];
        r[0] = i < shown ? 33 : DT_HUD_RECORD_END_Y;
        r[2] = i < full ? 0 : DT_HP_DOT_LOST;
    }
}

static void set_time(int t)
{
    s_ram[DT_ADDR_TIME_DIGITS] = (uint8_t)(t / 100);
    s_ram[DT_ADDR_TIME_DIGITS + 4] = (uint8_t)(t / 10 % 10);
    s_ram[DT_ADDR_TIME_DIGITS + 8] = (uint8_t)(t % 10);
}

static void play(int land)
{
    memset(s_ram, 0, sizeof s_ram);
    s_ram[DT_ADDR_LAND] = (uint8_t)land;
    s_ram[DT_ADDR_HUD_GATE] = 0x80;
    s_ram[DT_ADDR_LIVES] = 2;
    dots(3, 3);
    set_time(500);
}

static bool s_time_shown = true;

static unsigned step(int n)
{
    for (int i = 0; i < n; i++) {
        nw_reveal_step(&s_m, s_ram);
    }
    return nw_reveal_plates(&s_m, s_ram, s_time_shown);
}

static void test_land_start(void)
{
    nw_reveal_reset(&s_m);
    play(5);
    s_ram[DT_ADDR_HUD_GATE] = 0;
    CHECK(step(1) == 0);
    play(0);
    CHECK(step(1) == (PURSE | CLOCK));
    CHECK(step(NW_REVEAL_FRAMES - 2) == (PURSE | CLOCK));
    CHECK(step(1) == 0);
    play(3);
    CHECK(step(1) == (PURSE | CLOCK));
}

static void test_first_step(void)
{
    nw_reveal_reset(&s_m);
    play(0);
    CHECK(nw_reveal_plates(&s_m, s_ram, true) == 0);
    CHECK(step(1) == 0);
}

static void test_hp(void)
{
    nw_reveal_reset(&s_m);
    play(1);
    step(1);
    dots(3, 2);
    CHECK(step(1) == PURSE);
    CHECK(step(50) == PURSE);
    dots(3, 3);
    CHECK(step(NW_REVEAL_FRAMES - 1) == PURSE);
    CHECK(step(1) == 0);
    dots(4, 4);
    CHECK(step(1) == PURSE);
    s_ram[DT_ADDR_MONEY_DIGITS + 5] = 7;
    CHECK(step(NW_REVEAL_FRAMES) == 0);
}

/* A death: the lives change while play is held (no HUD gate); the clock's
 * time starts when play resumes. */
static void test_lives(void)
{
    nw_reveal_reset(&s_m);
    play(2);
    step(1);
    s_ram[DT_ADDR_HUD_GATE] = 0;
    s_ram[DT_ADDR_LIVES] = 1;
    CHECK(step(1) == CLOCK);
    CHECK(step(300) == CLOCK);
    s_ram[DT_ADDR_MODE] = DT_MODE_FROZEN;
    s_ram[DT_ADDR_HUD_GATE] = 0x80;
    CHECK(step(50) == CLOCK);
    s_ram[DT_ADDR_MODE] = 0;
    CHECK(step(NW_REVEAL_FRAMES - 1) == CLOCK);
    CHECK(step(1) == 0);
    s_ram[DT_ADDR_LIVES] = 2;
    CHECK(step(1) == CLOCK);
}

static void test_time_and_pause(void)
{
    nw_reveal_reset(&s_m);
    play(4);
    step(NW_REVEAL_FRAMES + 1);
    set_time(30);
    CHECK(step(1) == 0);
    set_time(29);
    CHECK(step(1) == CLOCK && step(500) == CLOCK);
    set_time(0);
    CHECK(step(1) == CLOCK);
    set_time(300);
    CHECK(step(1) == 0);
    s_ram[DT_ADDR_PAUSE] = 1;
    CHECK(step(1) == 0);
    dots(3, 1);
    CHECK(step(500) == PURSE);
    s_ram[DT_ADDR_PAUSE] = 0;
    CHECK(step(NW_REVEAL_FRAMES - 1) == PURSE);
    CHECK(step(1) == 0);
    dots(3, 2);
    CHECK(step(1) == PURSE);
    s_ram[DT_ADDR_LAND] = 9;
    CHECK(step(1) == 0);
    s_ram[DT_ADDR_PAUSE] = 1;
    CHECK(step(1) == 0);
}

/* With the time off, TIME under 30 shows nothing; a death still shows the
 * clock (its lives). */
static void test_time_off(void)
{
    nw_reveal_reset(&s_m);
    s_time_shown = false;
    play(4);
    step(NW_REVEAL_FRAMES + 1);
    set_time(29);
    CHECK(step(1) == 0 && step(500) == 0);
    set_time(0);
    CHECK(step(1) == 0);
    s_ram[DT_ADDR_LIVES] = 1;
    CHECK(step(1) == CLOCK);
    CHECK(step(NW_REVEAL_FRAMES) == 0);
    s_time_shown = true;
    CHECK(step(1) == CLOCK);
}

int main(void)
{
    test_first_step();
    test_land_start();
    test_hp();
    test_lives();
    test_time_and_pause();
    test_time_off();
    if (failures) {
        printf("wide_reveal_test: %d failure(s)\n", failures);
        return 1;
    }
    printf("wide_reveal_test: ok\n");
    return 0;
}
