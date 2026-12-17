/*
 * native_wide_world.c - DuckTales' rooms and pages from the level data
 * (native/native_wide_world.h). The tables and their layout are the ones
 * docs/RENDERING.md ("Map, screen, block and metatile format") verified
 * against the nametables; the decode follows the game's $CE2C, $CDAF and
 * $CCBD (src/decomp/level/map.c) without touching the machine. Owns no
 * setting.
 */
#include "native/native_wide_world.h"

#include "game/ducktales_symbols.h"

#include <string.h>

#define PRG_BANK      0x4000u
#define CELL_NONE     0xFF
#define MAP_PAGES     8
#define LAND_COUNT    5
#define LAND_HIMAL    3
#define LAND_MOON_    4
#define BLOCK_ROWS    8
#define BLOCK_COLUMNS 8
#define SCREEN_BYTES  72
#define TILE_ROWS     30
#define ATTR_TABLE    0x3C0
#define BOSS_BIT      0x80
#define SCENE_CAMERA  0x02
#define CLASS_SOLID   1

uint8_t nw_world_prg(const NwGame *g, unsigned bank, uint16_t addr)
{
    size_t banks = g->prg_size / PRG_BANK;
    if (!banks) {
        return 0;
    }
    size_t at = addr >= 0xC000 ? (banks - 1) * PRG_BANK + (addr - 0xC000u)
                               : (bank % banks) * PRG_BANK + ((addr - 0x8000u) & (PRG_BANK - 1));
    return at < g->prg_size ? g->prg[at] : 0;
}

static uint8_t ram(const NwGame *g, uint16_t addr)
{
    return g->ram[addr & 0x7FF];
}

int nw_world_cell(const NwGame *g, int row, int page)
{
    uint16_t grid = (uint16_t)(ram(g, DT_ADDR_MAP_GRID) | ram(g, DT_ADDR_MAP_GRID + 1) << 8);
    int stride = ram(g, DT_ADDR_MAP_STRIDE);
    if (grid < 0xC000 || row < 0 || row >= ram(g, DT_ADDR_MAP_ROWS) || page < 0 || page >= MAP_PAGES ||
        page >= stride) {
        return CELL_NONE;
    }
    return nw_world_prg(g, 0, (uint16_t)(grid + row * stride + page));
}

int nw_world_screen_index(const NwGame *g, int row, int page)
{
    return row * ram(g, DT_ADDR_MAP_STRIDE) + page;
}

/* The boss pan ($CF93): the camera moves to the arena with $F6 = 5 and $F1
 * reused; the grid, the tiles and the camera's screen $2D stay the land's. */
static bool boss_pan(const NwGame *g)
{
    return ram(g, DT_ADDR_LAND) == LAND_COUNT && ram(g, DT_ADDR_HUD_SPLIT) && ram(g, DT_ADDR_MAP_STRIDE) &&
           ram(g, DT_ADDR_CAMERA_SCREEN) / ram(g, DT_ADDR_MAP_STRIDE) < ram(g, DT_ADDR_MAP_ROWS);
}

bool nw_world_room(const NwGame *g, NwRoom *room, const char **why)
{
    return nw_world_room_wide(g, 0, room, why);
}

bool nw_world_room_wide(const NwGame *g, unsigned allow, NwRoom *room, const char **why)
{
    const char *reason = NULL;
    bool pan = (allow & NW_ROOM_BOSS) && boss_pan(g);
    if (ram(g, DT_ADDR_LAND) >= LAND_COUNT && !pan) {
        reason = "not a land";
    } else if (!ram(g, DT_ADDR_HUD_SPLIT)) {
        reason = "no HUD split";
    } else if (ram(g, DT_ADDR_PPU_OFF)) {
        reason = "blanked";
    } else if (ram(g, DT_ADDR_ROW_SCROLL)) {
        reason = "row scroll";
    } else if (ram(g, DT_ADDR_BG_OFF_BELOW_SPLIT)) {
        reason = "background off";
    } else if ((ram(g, DT_ADDR_BOSS_FIGHT) & BOSS_BIT) && !(allow & NW_ROOM_BOSS)) {
        reason = "boss fight";
    } else if (ram(g, DT_ADDR_SCENE) & SCENE_CAMERA) {
        reason = "scripted camera";
    }
    int row = pan ? ram(g, DT_ADDR_CAMERA_SCREEN) / ram(g, DT_ADDR_MAP_STRIDE) : ram(g, DT_ADDR_MAP_ROW);
    int page = ram(g, DT_ADDR_CAMERA_PAGE);
    if (!reason && nw_world_cell(g, row, page) == CELL_NONE) {
        reason = "no screen";
    }
    if (why) {
        *why = reason;
    }
    if (reason) {
        return false;
    }
    int first = page, last = page;
    while (first > 0 && nw_world_cell(g, row, first - 1) != CELL_NONE) {
        first--;
    }
    while (last + 1 < MAP_PAGES && nw_world_cell(g, row, last + 1) != CELL_NONE) {
        last++;
    }
    room->row = row;
    room->page_first = first;
    room->page_last = last;
    room->bound_left = first * NW_PAGE_PIXELS;
    room->bound_right = (last + 1) * NW_PAGE_PIXELS;
    room->camera_x = page * NW_PAGE_PIXELS + ram(g, DT_ADDR_CAMERA_X);
    return true;
}

/* $CD24's Himalayas passage: the two blocks it opens, which the original
 * draws as metatile $88 with palette 0 and collision class 0. */
static bool himalayas_passage(const NwGame *g, int screen, int cell)
{
    return ram(g, DT_ADDR_LAND) == LAND_HIMAL && ram(g, DT_ADDR_HIMALAYAS_OPEN) && screen == 0x28 &&
           (cell == 0x21 || cell == 0x29);
}

/* $CD24: the opened passages, drawn over the map unless a row scroll runs
 * (the caller's room excludes one). Returns the metatile to draw and clears
 * *attr like the original when the Himalayas passage is drawn. */
static uint8_t substitute(const NwGame *g, int screen, int cell, int quadrant, uint8_t metatile, uint8_t *attr)
{
    int land = ram(g, DT_ADDR_LAND);
    if (land == LAND_MOON_) {
        if (!(ram(g, DT_ADDR_PROGRESS_A1) & 0x80) || screen != 0x27 || cell < 0x20) {
            return metatile;
        }
        int column = (cell & 7) << 3;
        if (column == 0x18 && (quadrant & 1)) {
            return 0xD6;
        }
        if (column == 0x20 && !(quadrant & 1)) {
            return 0xD7;
        }
        return metatile;
    }
    if (!himalayas_passage(g, screen, cell)) {
        return metatile;
    }
    *attr = 0;
    return 0x88;
}

/* Block (r, c) of the screen at `screen` in bank 4, with its 9th bit. */
static unsigned screen_block(const NwGame *g, uint16_t screen, int r, int c)
{
    unsigned block = nw_world_prg(g, DT_SCREEN_BANK, (uint16_t)(screen + r * BLOCK_COLUMNS + c));
    uint8_t ninth = nw_world_prg(g, DT_SCREEN_BANK, (uint16_t)(screen + DT_SCREEN_NINTH_BITS + r));
    if (ninth & nw_world_prg(g, 0, (uint16_t)(DT_CODE_NINTH_BIT_MASK + c))) {
        block |= 0x100;
    }
    return block;
}

static void put_metatile(uint8_t *nt, int tile_row, int tile_col, const NwGame *g, unsigned bank, uint8_t metatile)
{
    for (int k = 0; k < 4; k++) {
        int r = tile_row + (k >> 1), c = tile_col + (k & 1);
        if (r < TILE_ROWS) {
            nt[r * 32 + c] = nw_world_prg(g, bank, (uint16_t)(DT_METATILE_TILES + k * 0x100 + metatile));
        }
    }
}

bool nw_world_page(const NwGame *g, int row, int page, uint8_t nt[0x400])
{
    int id = nw_world_cell(g, row, page);
    memset(nt, 0, 0x400);
    if (id == CELL_NONE) {
        return false;
    }
    int screen_index = nw_world_screen_index(g, row, page);
    uint16_t screen = (uint16_t)(DT_SCREEN_BASE + id * SCREEN_BYTES);
    unsigned tiles = ram(g, DT_ADDR_TILESET_BANK);
    for (int r = 0; r < BLOCK_ROWS; r++) {
        for (int c = 0; c < BLOCK_COLUMNS; c++) {
            int cell = r * BLOCK_COLUMNS + c;
            uint16_t entry = (uint16_t)(DT_BLOCK_BASE + screen_block(g, screen, r, c) * 4);
            uint8_t attr = 0;
            for (int q = 3; q >= 0; q--) {
                if (q >= 2 && r == BLOCK_ROWS - 1) {
                    continue;
                }
                uint8_t metatile = nw_world_prg(g, tiles, (uint16_t)(entry + q));
                attr |= (uint8_t)((nw_world_prg(g, tiles, (uint16_t)(DT_METATILE_ATTR + metatile)) & 3) << 2 * q);
                metatile = substitute(g, screen_index, cell, q, metatile, &attr);
                put_metatile(nt, r * 4 + (q >> 1) * 2, c * 4 + (q & 1) * 2, g, tiles, metatile);
            }
            nt[ATTR_TABLE + cell] = attr;
        }
    }
    return true;
}

uint16_t nw_world_walls(const NwGame *g, int row, int page)
{
    int id = nw_world_cell(g, row, page);
    if (id == CELL_NONE) {
        return 0;
    }
    int screen_index = nw_world_screen_index(g, row, page);
    uint16_t screen = (uint16_t)(DT_SCREEN_BASE + id * SCREEN_BYTES);
    unsigned tiles = ram(g, DT_ADDR_TILESET_BANK);
    uint16_t walls = 0xFFFF;
    for (int r = 0; r < BLOCK_ROWS; r++) {
        for (int c = 0; c < BLOCK_COLUMNS; c++) {
            uint16_t entry = (uint16_t)(DT_BLOCK_BASE + screen_block(g, screen, r, c) * 4);
            bool cleared = himalayas_passage(g, screen_index, r * BLOCK_COLUMNS + c);
            for (int q = 0; q < 4; q++) {
                if (q >= 2 && r == BLOCK_ROWS - 1) {
                    continue;
                }
                uint8_t metatile = nw_world_prg(g, tiles, (uint16_t)(entry + q));
                int cls = nw_world_prg(g, tiles, (uint16_t)(DT_METATILE_ATTR + metatile)) >> 4 & 3;
                if (cleared || cls != CLASS_SOLID) {
                    walls &= (uint16_t)~(1u << (c * 2 + (q & 1)));
                }
            }
        }
    }
    return walls;
}

bool nw_world_collision(const NwGame *g, int row, int page, uint8_t classes[64])
{
    int id = nw_world_cell(g, row, page);
    memset(classes, 0, 64);
    if (id == CELL_NONE) {
        return false;
    }
    int screen_index = nw_world_screen_index(g, row, page);
    uint16_t screen = (uint16_t)(DT_SCREEN_BASE + id * SCREEN_BYTES);
    unsigned tiles = ram(g, DT_ADDR_TILESET_BANK);
    for (int r = 0; r < BLOCK_ROWS; r++) {
        for (int c = 0; c < BLOCK_COLUMNS; c++) {
            int cell = r * BLOCK_COLUMNS + c;
            uint16_t entry = (uint16_t)(DT_BLOCK_BASE + screen_block(g, screen, r, c) * 4);
            uint8_t byte = 0;
            for (int q = 3; q >= 0; q--) {
                if (q >= 2 && r == BLOCK_ROWS - 1) {
                    continue;
                }
                uint8_t attr = 0;
                uint8_t metatile = nw_world_prg(g, tiles, (uint16_t)(entry + q));
                metatile = substitute(g, screen_index, cell, q, metatile, &attr);
                int cls = nw_world_prg(g, tiles, (uint16_t)(DT_METATILE_ATTR + metatile)) >> 4 & 3;
                if (himalayas_passage(g, screen_index, cell)) {
                    cls = 0;
                }
                byte |= (uint8_t)(cls << 2 * q);
            }
            classes[cell] = byte;
        }
    }
    return true;
}

static bool wall_at(const uint16_t walls[], int column)
{
    return walls[column / NW_WALL_COLUMNS] >> (column % NW_WALL_COLUMNS) & 1;
}

NwReach nw_world_reach(const uint16_t walls[], int page_first, int page_last, int x)
{
    NwReach reach = { page_first * NW_PAGE_PIXELS, (page_last + 1) * NW_PAGE_PIXELS };
    int first = page_first * NW_WALL_COLUMNS, end = (page_last + 1) * NW_WALL_COLUMNS;
    int at = x / NW_WALL_PIXELS;
    if (x < reach.left || x >= reach.right || wall_at(walls, at)) {
        return reach;
    }
    for (int column = at - 1; column >= first; column--) {
        if (wall_at(walls, column)) {
            int left = (column + 1) * NW_WALL_PIXELS - NW_CAMERA_CENTER;
            reach.left = left > reach.left ? left : reach.left;
            break;
        }
    }
    for (int column = at + 1; column < end; column++) {
        if (wall_at(walls, column)) {
            int right = column * NW_WALL_PIXELS + NW_CAMERA_CENTER;
            reach.right = right < reach.right ? right : reach.right;
            break;
        }
    }
    return reach;
}
