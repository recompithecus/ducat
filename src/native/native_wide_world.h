/*
 * native_wide_world.h - DuckTales' world outside the guest frame, from the
 * level data the game keeps in its ROM and RAM (native/native_wide_world.c):
 * the room the camera is in, its bounds, and any page of it decoded to the
 * nametable and attribute bytes the game's own column streamer ($C830 /
 * $CCBD) would write for it. Never reads VRAM. docs/WIDESCREEN.md.
 *
 *   room   gameplay only (a land, the HUD split on, the screen not blanked,
 *          no row scroll, no boss fight, no script-moved camera); its row,
 *          and the run of map cells around the camera's page that are
 *          screens ($FF ends a row, as it stops the game's camera)
 *   page   1 KiB like a nametable: 30 tile rows of 32 and the attribute
 *          table at $3C0, decoded screen -> 32x32 blocks -> 16x16 metatiles,
 *          with the two opened-passage substitutions of $CD24
 */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define NW_PAGE_PIXELS 256

typedef struct {
    const uint8_t *ram; /* the 2 KiB of CPU RAM after the frame */
    const uint8_t *prg; /* the PRG ROM, 16 KiB banks, the last one fixed at $C000 */
    size_t prg_size;
} NwGame;

typedef struct {
    int row;
    int page_first, page_last; /* map columns of the room, inclusive */
    int bound_left, bound_right;
    int camera_x; /* $F3:$F2 */
} NwRoom;

/* The room the guest's camera is in. False (and *why) outside gameplay. */
bool nw_world_room(const NwGame *game, NwRoom *room, const char **why);

/* Page `page` (map column) of map row `row`, as a nametable. False when the
 * cell holds no screen. */
bool nw_world_page(const NwGame *game, int row, int page, uint8_t nametable[0x400]);

/* The byte at addr with PRG bank `bank` at $8000 (the last bank at $C000). */
uint8_t nw_world_prg(const NwGame *game, unsigned bank, uint16_t addr);

/* The screen id in map cell (row, page), 0xFF when there is none. */
int nw_world_cell(const NwGame *game, int row, int page);

/* The game's screen index of map cell (row, page): row * stride + page, as
 * the streamer counts its screen ($24). */
int nw_world_screen_index(const NwGame *game, int row, int page);

#ifdef __cplusplus
}
#endif
