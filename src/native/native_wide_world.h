/*
 * native_wide_world.h - DuckTales' world outside the guest frame, from the
 * level data the game keeps in its ROM and RAM (native/native_wide_world.c):
 * the room the camera is in, its bounds, and any page of it decoded to the
 * nametable and attribute bytes the game's own column streamer ($C830 /
 * $CCBD) would write for it. Never reads VRAM. docs/WIDESCREEN.md.
 *
 *   room   gameplay only (a land, the HUD split on, the screen not blanked,
 *          no row scroll, no boss fight, no script-moved camera; with
 *          NW_ROOM_BOSS a boss fight and its pan too); its row,
 *          and the run of map cells around the camera's page that are
 *          screens ($FF ends a row, as it stops the game's camera)
 *   page   1 KiB like a nametable: 30 tile rows of 32 and the attribute
 *          table at $3C0, decoded screen -> 32x32 blocks -> 16x16 metatiles,
 *          with the two opened-passage substitutions of $CD24
 *   walls  the 16-pixel columns of a page that are solid (collision class 1,
 *          $BF00 bits 4-5) in all 15 of its 16x16 rows, so nothing walks
 *          through them, and the world columns the camera ($EFE2 keeps
 *          Scrooge at screen X $80) can reach from Scrooge's side of them
 */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define NW_PAGE_PIXELS   256
#define NW_WALL_PIXELS   16  /* a wall column: one 16x16 metatile wide */
#define NW_WALL_COLUMNS  16  /* wall columns in a page */
#define NW_CAMERA_CENTER 128 /* Scrooge's screen X while the camera follows him ($EFE2) */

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

/* nw_world_room_wide's allow: a boss fight ($FB bit 7) and the boss pan
 * before it ($F6 = 5 with the HUD split on; the row from the camera's screen
 * $2D, which stays the land's) are rooms too. */
#define NW_ROOM_BOSS 0x01u

/* nw_world_room, with the frames `allow` names counted as gameplay. */
bool nw_world_room_wide(const NwGame *game, unsigned allow, NwRoom *room, const char **why);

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

/* Bit c: 16-pixel column c of map cell (row, page) is a wall: every 16x16
 * metatile in it is class 1 (solid) in the level data, the Himalayas
 * passage of $CD24 cleared as the original clears it. 0 for no screen. */
uint16_t nw_world_walls(const NwGame *game, int row, int page);

/* The collision bytes the streamer ($CDAB) would store in $0580 for map cell
 * (row, page): 64 bytes, one per 32x32 block (row * 8 + column), class of
 * 16x16 quadrant q in bits 2q-2q+1, from the level data with the opened
 * passages of $CD24. False (all zero) for no screen. */
bool nw_world_collision(const NwGame *game, int row, int page, uint8_t classes[64]);

typedef struct {
    int left, right; /* world columns [left, right) */
} NwReach;

/* What the camera can show from world X x in the room of pages
 * [page_first, page_last] (walls[page] from nw_world_walls): up to
 * NW_CAMERA_CENTER past the near face of the nearest wall on each side,
 * since the camera keeps Scrooge at that screen X and he cannot pass it;
 * the room's bounds where there is no wall, or when x is outside the room
 * or in a wall column. */
NwReach nw_world_reach(const uint16_t walls[], int page_first, int page_last, int x);

#ifdef __cplusplus
}
#endif
