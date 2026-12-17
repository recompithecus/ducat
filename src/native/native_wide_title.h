/*
 * native_wide_title.h - the title's Widescreen picture (native/
 * native_wide_title.c, docs/WIDESCREEN.md "Title"): when the window has side
 * margins, the title shows the game's own sky ($11) with Launchpad's clouds
 * in the upper margins, the ending's brick wall across the whole picture
 * under the title, and piles of the ending's gold of four sizes, and leaves
 * out the five green credit rows (guest rows 152-239). The game still writes
 * them: nothing here touches the machine. The logo and menu rows (guest rows
 * 0-151) stay the guest picture, pixel for pixel. Owns no setting; it runs
 * while [Game] Widescreen does, on the frames native_wide_menu.h calls menu
 * frames. With no margin (4:3, 8:7) the title is the original.
 *
 *   tiles   read once from the player's imported ROM (the PRG in memory)
 *           through the game's own CHR lists ($C301's records, pointers at
 *           $C358/$C363): the ending's pile screen (list at $E121) and the
 *           sky scene ($78 = 2: list 8, Scene_ScreenOff $DF45), into a
 *           buffer of this module; never into a file. A CRC-32 of the tiles
 *           decides: when it differs the title keeps the menus' margins
 *   layout  a pure function of the picture's width and the guest's place in
 *           it (nw_title_layout): fixed lists of piles and clouds by guest
 *           tile column (guest 0-31, left margin < 0, right margin >= 32);
 *           a list entry shows when it fits whole and clear of the ones
 *           placed before it, so the content near a seam never moves
 *   fade    each composition colour follows the game's fade ($C28D
 *           Fade_Step: shown = loaded - level, black when that goes below
 *           0), at the level the frame's own palette shows against the
 *           loaded one ($0100)
 *   colour  the frame's emphasis and greyscale, and the colour the guest
 *           picture shows for a palette index (native_wide_menu.h), so a
 *           palette mod stays continuous
 */
#pragma once
#include "native/native_render.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define NW_TITLE_KEEP_ROWS  152 /* guest rows 0-151: the logo, GAME START, the difficulty row */
#define NW_TITLE_TILES      20  /* the ending's 13 pile and wall tiles, the sky's 7 cloud tiles */
#define NW_TITLE_PILES_MAX  12
#define NW_TITLE_CLOUDS_MAX 14
#define NW_TITLE_WALL_ROW   24 /* the wall: tile rows 24-29; a pile stands on row 23 */

typedef enum {
    NW_TITLE_BIG,   /* the ending's own pile, 16x6 */
    NW_TITLE_MED,   /* 12x5 */
    NW_TITLE_SMALL, /* 8x4 */
    NW_TITLE_TINY,  /* 4x2 */
    NW_TITLE_PILE_KINDS
} NwTitlePileKind;

typedef struct {
    int column; /* guest tile column of the pile's left edge */
    int kind;   /* NwTitlePileKind */
} NwTitlePile;

typedef struct {
    int column, row; /* guest tile column of its left edge, its top tile row */
    int pairs;       /* 2 * pairs tiles wide, 3 rows high */
} NwTitleCloud;

typedef struct {
    int pile_count;
    NwTitlePile pile[NW_TITLE_PILES_MAX];
    int cloud_count;
    NwTitleCloud cloud[NW_TITLE_CLOUDS_MAX];
} NwTitleLayout;

/* The 2-bit patterns of the tiles, in the order of nw_title_tile_index. */
typedef struct {
    uint8_t pattern[NW_TITLE_TILES][16];
} NwTitleArt;

/* The piles and clouds of a picture of width columns whose guest frame
 * starts at column guest_x. No margin: none. */
void nw_title_layout(int width, int guest_x, NwTitleLayout *out);

int nw_title_pile_width(int kind);
int nw_title_pile_height(int kind);
/* The tile of a pile at its column and row (0 = top), 0 for none. */
uint8_t nw_title_pile_tile(int kind, int column, int row);

/* The art index of a game tile number, -1 when the title does not use it. */
int nw_title_tile_index(uint8_t tile);

/* Read the tiles from the PRG ROM (16 KiB banks, the last at $C000) through
 * the game's CHR lists. False when a list or a page is out of range or a
 * tile is not in its list. */
bool nw_title_art_read(const uint8_t *prg, size_t prg_size, NwTitleArt *art);

/* The tiles are the USA ROM's (CRC-32 of each set). */
bool nw_title_art_verify(const NwTitleArt *art);

/* The art read and verified from this PRG, read once; NULL when it does not
 * verify. */
const NwTitleArt *nw_title_art(const uint8_t *prg, size_t prg_size);

/* The title's palette is the one loaded ($0100: set $60 from the PRG, the
 * backdrop $11 and the cursor's colours): the title or its fades. */
bool nw_title_screen(const uint8_t *ram, const uint8_t *prg, size_t prg_size);

/* Fade_Step's rule: colour less level, black ($0F) below 0. */
uint8_t nw_title_faded(uint8_t colour, int level);

/* The fade level ($00-$40, steps of $10) that takes the loaded background
 * colours ($0100) to the frame's palette; the one most colours agree on,
 * the lowest of a tie. */
int nw_title_fade(const NvVideo *video, const uint8_t *ram);

/* Draw the title's picture around and under the guest frame already placed
 * at column guest_x of a picture of width columns: every margin pixel, and
 * the guest's columns from row NW_TITLE_KEEP_ROWS down. False (nothing
 * drawn) with no margin or with a line whose background is off. */
bool nw_title_draw(const NvVideo *video, const uint8_t *ram, const NwTitleArt *art, const uint32_t *guest, int guest_x,
                   int width, uint32_t *picture);

#ifdef __cplusplus
}
#endif
