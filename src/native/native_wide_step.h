/*
 * native_wide_step.h - spike: an object slot run by the game's own routines
 * in an isolated call (native_runtime.h), for the Hor+ resident pool and its
 * kind survey (native_wide_residents.h, native_wide_survey.h,
 * docs/WIDESCREEN.md "Actors: resident pool experiment"). Offline only; owns
 * no setting.
 *
 *   step   one frame of slot bytes in a copy of the machine: the kind's
 *          handler (bank 6, $802C/$806F) with gravity and $4A as $8000 sets
 *          them, then the builder's slot routine $80BE (bank 5). With a moved
 *          camera the builder puts the slot on its page (so it animates and
 *          its handler sees $0600 bit 7), and the copy's $0580 gets the level
 *          data's collision for its pages, except the blocks the game holds
 *          (the tile edit model). The copy is dropped; only the slot's bytes
 *          come back, with what the handler did outside the slot
 *   spawn  the game's own $AF2B for a land record in a copy of the machine
 *
 * Neither writes the machine.
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

#define NW_FIELDS   32 /* the slot's bytes: $0600 + 16 * field + slot */
#define NW_F_FLAGS  0
#define NW_F_FRAME  1
#define NW_F_ACTION 2
#define NW_F_Y      4
#define NW_F_X      5
#define NW_F_STATE  16
#define NW_F_KIND   17
#define NW_F_WX     18
#define NW_F_WP     19
#define NW_F_DIR    30
#define NW_F_RECORD 31
#define NW_SLOTS    16
#define NW_LIVE     0x80 /* $0700 bit 7 */
#define NW_ON_PAGE  0x80 /* $0600 bit 7 */
#define NW_FX_MAX   16
#define NW_GUARD    160 /* the contact guard: Scrooge this far from the slot, on his side */

extern const char *const NW_FIELD_NAMES[NW_FIELDS];

typedef struct {
    bool fake_camera; /* move the camera so the slot is on its page, and patch the collision */
    int player_x;     /* >= 0: put Scrooge (slot 0) at this world X first (his screen X follows) */
    int player_y;     /* >= 0: and at this Y */
    bool lone;        /* every other slot 1-15 not live first */
} NwStepMode;

typedef struct {
    int coll;                    /* collision cells the level data gave the copy */
    int fx;                      /* bytes the handler wrote outside the slot ($10-$7FF, stack aside) */
    uint16_t fx_addr[NW_FX_MAX]; /* the first of them */
    int children;                /* other slots the handler made live */
    bool handler_freed;          /* the handler cleared the slot's live bit */
    bool builder_freed;          /* the builder cleared it */
} NwStepInfo;

typedef struct {
    long failed_calls, coll_held;
    uint32_t fx[0x800], fx_builder[0x800];
} NwStepStats;

void nw_step_get_slot(const uint8_t *ram, int slot, uint8_t b[NW_FIELDS]);
void nw_step_put_slot(int slot, const uint8_t b[NW_FIELDS]);
int nw_step_world_x(const uint8_t b[NW_FIELDS]);
int nw_step_camera(const uint8_t *ram);
/* The live slot 1-15 other than except that holds land record `record`, or 0. */
int nw_step_slot_of(const uint8_t *ram, int record, int except);

int nw_step_record_x(const uint8_t *ram, int y);
int nw_step_record_page(const uint8_t *ram, int y);
/* The first record of map row `row` ($64). */
int nw_step_record_first(const uint8_t *ram, int row);
int nw_step_record_kind(const uint8_t *ram, int y);
bool nw_step_consumed(const uint8_t *ram, int y);

/* The contact guard's X for slot bytes b: Scrooge NW_GUARD pixels from the
 * slot on the side he is on. Obj_TouchScrooge ($F436) compares only the low
 * byte of the X distance, and a slot the builder put on its page is tested,
 * so a resident 256 pixels from Scrooge would touch him; natively a slot
 * that far is off the page and touches nothing. At NW_GUARD the step keeps
 * his side and is past every contact width and inside the 8-bit distance. */
int nw_step_guard_x(const uint8_t *ram, const uint8_t b[NW_FIELDS]);
/* One frame of b in slot `slot` of a copy of the machine; b gets the result.
 * coll_log: one line per patched cell (NW_RESIDENTS_COLL_DETAIL), or NULL. */
bool nw_step_isolated(uint8_t b[NW_FIELDS], int slot, const NwStepMode *mode, NwStepInfo *info, FILE *coll_log);
/* $AF2B for record y in a copy of the machine with the window's left end at
 * left (world X). borrow: free slot 15 of the copy first. */
bool nw_step_spawn(int y, int left, bool borrow, uint8_t b[NW_FIELDS], int *iso);
NwStepStats *nw_step_stats(void);

#ifdef __cplusplus
}
#endif
