/*
 * native_wide_title.c - the title's Widescreen picture
 * (native/native_wide_title.h). Read-only on the machine: the frame's video
 * state, its RAM, its picture and the PRG. The tiles live in this module's
 * buffer for the run. Owns no setting.
 */
#include "native/native_wide_title.h"

#include "native/native_wide_menu.h"
#include "native/native_wide_plan.h"

#include "game/ducktales_symbols.h"

#include <string.h>

#define PRG_BANK        0x4000u
#define FIXED_BANK_ADDR 0xC000u
#define CHR_LISTS       (DT_TABLE_CHR_LIST_HI - DT_TABLE_CHR_LIST_LO)
#define CHR_LIST_END    0x80
#define CHR_RECORDS_MAX 32
#define BG_TABLE        0x1000u
#define SKY_LIST        8 /* scene $78 = 2's map: Scene_ScreenOff ($DF45) loads list scene + 6 */
#define END_TILES       13
#define END_CRC         0x41E557D0u
#define SKY_CRC         0x21EC8A3Du
#define TITLE_SET       0x60 /* Title_Chr ($D534): Land_LoadPalette's set */
#define TITLE_BACKDROP  0x11 /* $0110, the backdrop through $3F10 */
#define TITLE_CURSOR_A  0x2C /* $011A, $011F */
#define TITLE_CURSOR_B  0x20 /* $011E */
#define SKY             0x11
#define BLACK_COLOUR    0x0F
#define FADE_STEP       0x10
#define FADE_BLACK      0x40
#define CLOUD_SEAM_GAP  3 /* tiles between a cloud and the seam */
#define GUEST_COLUMNS   32
#define WALL_ROWS       6
#define TILE_ROWS       30
#define TILE_SIZE       8
#define MAX_W           (NW_GUEST_WIDTH + 2 * NW_MAX_MARGIN)
#define TILE_D6         0xD6
#define TILE_D7         0xD7
#define CLOUD_TOP_A     0x9D
#define CLOUD_TOP_B     0x9E
#define CLOUD_MID_LEFT  0xAE
#define CLOUD_MID       0x25
#define CLOUD_MID_RIGHT 0xAF
#define CLOUD_BOTTOM_A  0xBE
#define CLOUD_BOTTOM_B  0xBF
#define GREY_MASK       0x30
#define COLOUR_MASK     0x3F
#define EMPHASIS_SHIFT  5
#define INDEX_EMPHASIS  6

static const uint8_t TILE_ID[NW_TITLE_TILES] = { 0xA5, 0xA6, 0xA7, 0xA8, 0xA9, 0xB4, 0xB5, 0xB6, 0xB7, 0xB8,
                                                 0xB9, 0xD6, 0xD7, 0x9D, 0x9E, 0xAE, 0x25, 0xAF, 0xBE, 0xBF };

/* The ending's palettes: the wall (BG 0), the gold (BG 1); the sky scene's
 * clouds (BG 1). Colour 0 is the sky. */
static const uint8_t WALL_PAL[4] = { SKY, 0x16, 0x27, 0x0F };
static const uint8_t GOLD_PAL[4] = { SKY, 0x27, 0x20, 0x17 };
static const uint8_t CLOUD_PAL[4] = { SKY, 0x21, 0x20, 0x11 };

/* The piles, by the ending's tiles: / B4 left edge, \ B7 right edge, o B5
 * and O B6 coins, ( A5 and ) A6 lumps, b A8 d A9 over p B8 q B9 a bag, 7 A7
 * a bag on the edge. BIG is the ending's pile (nametable 0, rows 18-23,
 * columns 12-27); the others follow its rules. */
static const char *const BIG[] = { ".....()/O\\......", "..../OoooO\\.....", "...(OoOobdO\\)...",
                                   "../OoOoOpqoOb7..",  "./OobdbdOobdpq\\.", "/OoOpqpqoOpqoOo\\" };
static const char *const MED[] = { "....()/\\...", ".../OoOO\\..", "../ObdoOo\\.", "./OopqOobd\\", "/OoOoOOopqO\\" };
static const char *const SMALL[] = { "...()..", "../Oo\\.", "./bdOO\\", "/OpqoOo\\" };
static const char *const TINY[] = { ".().", "/Oo\\" };

static const struct {
    const char *const *rows;
    int width, height;
} PILES[NW_TITLE_PILE_KINDS] = { { BIG, 16, 6 }, { MED, 12, 5 }, { SMALL, 8, 4 }, { TINY, 4, 2 } };

/* Each side's piles in priority order: the first crosses its seam, the
 * second stands in for it on a narrow window. */
static const NwTitlePile LEFT[] = { { -13, NW_TITLE_BIG }, { -3, NW_TITLE_TINY },  { -23, NW_TITLE_SMALL },
                                    { -36, NW_TITLE_MED }, { -41, NW_TITLE_TINY }, { -60, NW_TITLE_BIG } };
static const NwTitlePile RIGHT[] = { { 28, NW_TITLE_MED },   { 27, NW_TITLE_SMALL }, { 41, NW_TITLE_TINY },
                                     { 47, NW_TITLE_SMALL }, { 58, NW_TITLE_BIG },   { 78, NW_TITLE_MED } };
static const NwTitleCloud CLOUDS_LEFT[] = { { -8, 6, 2 },  { -17, 11, 3 }, { -23, 3, 2 }, { -34, 8, 3 },
                                            { -44, 4, 2 }, { -52, 12, 2 }, { -62, 7, 3 } };
static const NwTitleCloud CLOUDS_RIGHT[] = { { 36, 4, 3 },  { 41, 12, 2 }, { 50, 7, 2 }, { 58, 3, 3 },
                                             { 66, 10, 2 }, { 74, 5, 3 },  { 84, 9, 2 } };

static NwTitleArt s_art;
static const uint8_t *s_art_prg;
static size_t s_art_size;
static bool s_art_tried, s_art_ok;
static uint8_t s_comp[MAX_W * NV_HEIGHT];
static uint8_t s_line_mask[NV_HEIGHT];

int nw_title_pile_width(int kind)
{
    return kind >= 0 && kind < NW_TITLE_PILE_KINDS ? PILES[kind].width : 0;
}

int nw_title_pile_height(int kind)
{
    return kind >= 0 && kind < NW_TITLE_PILE_KINDS ? PILES[kind].height : 0;
}

uint8_t nw_title_pile_tile(int kind, int column, int row)
{
    static const char CODE[] = "/\\oO()bdpq7";
    static const uint8_t TILE[] = { 0xB4, 0xB7, 0xB5, 0xB6, 0xA5, 0xA6, 0xA8, 0xA9, 0xB8, 0xB9, 0xA7 };
    if (kind < 0 || kind >= NW_TITLE_PILE_KINDS || row < 0 || row >= PILES[kind].height || column < 0 ||
        column >= (int)strlen(PILES[kind].rows[row])) {
        return 0;
    }
    const char *at = strchr(CODE, PILES[kind].rows[row][column]);
    return at && *at ? TILE[at - CODE] : 0;
}

int nw_title_tile_index(uint8_t tile)
{
    for (int i = 0; i < NW_TITLE_TILES; i++) {
        if (TILE_ID[i] == tile) {
            return i;
        }
    }
    return -1;
}

static bool fits(int column, int tiles, int width, int guest_x)
{
    return TILE_SIZE * column >= -guest_x && TILE_SIZE * (column + tiles) <= width - guest_x;
}

static void place_piles(const NwTitlePile *list, int count, int width, int guest_x, NwTitleLayout *out)
{
    int first = out->pile_count;
    for (int i = 0; i < count; i++) {
        int w = nw_title_pile_width(list[i].kind);
        if (!fits(list[i].column, w, width, guest_x)) {
            continue;
        }
        bool clear = true;
        for (int j = first; j < out->pile_count; j++) {
            int a = out->pile[j].column, b = a + nw_title_pile_width(out->pile[j].kind);
            if (list[i].column < b + 1 && a < list[i].column + w + 1) {
                clear = false;
            }
        }
        if (clear && out->pile_count < NW_TITLE_PILES_MAX) {
            out->pile[out->pile_count++] = list[i];
        }
    }
}

static void place_clouds(const NwTitleCloud *list, int count, bool left, int width, int guest_x, NwTitleLayout *out)
{
    for (int i = 0; i < count; i++) {
        int w = 2 * list[i].pairs;
        bool beside = left ? list[i].column + w <= -CLOUD_SEAM_GAP : list[i].column >= GUEST_COLUMNS + CLOUD_SEAM_GAP;
        if (beside && fits(list[i].column, w, width, guest_x) && out->cloud_count < NW_TITLE_CLOUDS_MAX) {
            out->cloud[out->cloud_count++] = list[i];
        }
    }
}

void nw_title_layout(int width, int guest_x, NwTitleLayout *out)
{
    memset(out, 0, sizeof *out);
    if (width <= NV_WIDTH) {
        return;
    }
    place_piles(LEFT, (int)(sizeof LEFT / sizeof LEFT[0]), width, guest_x, out);
    place_piles(RIGHT, (int)(sizeof RIGHT / sizeof RIGHT[0]), width, guest_x, out);
    place_clouds(CLOUDS_LEFT, (int)(sizeof CLOUDS_LEFT / sizeof CLOUDS_LEFT[0]), true, width, guest_x, out);
    place_clouds(CLOUDS_RIGHT, (int)(sizeof CLOUDS_RIGHT / sizeof CLOUDS_RIGHT[0]), false, width, guest_x, out);
}

/* The PRG byte at addr with `bank` at $8000 (the last bank at $C000); -1
 * outside the ROM. */
static int prg_byte(const uint8_t *prg, size_t size, unsigned bank, unsigned addr)
{
    size_t banks = size / PRG_BANK;
    if (!banks || addr < 0x8000u || addr > 0xFFFFu) {
        return -1;
    }
    size_t at;
    if (addr >= FIXED_BANK_ADDR) {
        at = (banks - 1) * PRG_BANK + (addr - FIXED_BANK_ADDR);
    } else if (bank < banks) {
        at = bank * PRG_BANK + (addr - 0x8000u);
    } else {
        return -1;
    }
    return at < size ? prg[at] : -1;
}

/* The tiles first..first+count-1 of the art as CHR list `list` leaves them
 * in the background table: the last record that writes a tile's page. */
static bool read_list(const uint8_t *prg, size_t size, int list, int first, int count, NwTitleArt *art)
{
    int lo = prg_byte(prg, size, 0, (unsigned)(DT_TABLE_CHR_LIST_LO + list));
    int hi = prg_byte(prg, size, 0, (unsigned)(DT_TABLE_CHR_LIST_HI + list));
    if (list < 0 || list >= CHR_LISTS || lo < 0 || hi < 0 || (unsigned)(hi << 8 | lo) < FIXED_BANK_ADDR) {
        return false;
    }
    unsigned at = (unsigned)(hi << 8 | lo);
    for (int t = first; t < first + count; t++) {
        unsigned ppu = BG_TABLE + TILE_ID[t] * 16u;
        bool found = false;
        for (unsigned r = 0; r < CHR_RECORDS_MAX; r++) {
            int head = prg_byte(prg, size, 0, at + 3 * r);
            int source = prg_byte(prg, size, 0, at + 3 * r + 1);
            int page = prg_byte(prg, size, 0, at + 3 * r + 2);
            if (head < 0 || (head & CHR_LIST_END)) {
                break;
            }
            int pages = (head & 0x0F) + 1;
            int offset = (int)(ppu >> 8) - page;
            if (source < 0 || page < 0 || offset < 0 || offset >= pages) {
                continue;
            }
            for (int b = 0; b < 16; b++) {
                int v = prg_byte(prg, size, (unsigned)head >> 4, (unsigned)((source + offset) << 8) + (ppu & 0xFF) + b);
                if (v < 0) {
                    return false;
                }
                art->pattern[t][b] = (uint8_t)v;
            }
            found = true;
        }
        if (!found) {
            return false;
        }
    }
    return true;
}

bool nw_title_art_read(const uint8_t *prg, size_t prg_size, NwTitleArt *art)
{
    memset(art, 0, sizeof *art);
    int ending = prg_byte(prg, prg_size, 0, DT_DATA_ENDING_CHR);
    return ending >= 0 && read_list(prg, prg_size, ending, 0, END_TILES, art) &&
           read_list(prg, prg_size, SKY_LIST, END_TILES, NW_TITLE_TILES - END_TILES, art);
}

static uint32_t crc32(const uint8_t *data, size_t n)
{
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < n; i++) {
        crc ^= data[i];
        for (int k = 0; k < 8; k++) {
            crc = crc & 1 ? (crc >> 1) ^ 0xEDB88320u : crc >> 1;
        }
    }
    return ~crc;
}

bool nw_title_art_verify(const NwTitleArt *art)
{
    return crc32(art->pattern[0], END_TILES * 16) == END_CRC &&
           crc32(art->pattern[END_TILES], (NW_TITLE_TILES - END_TILES) * 16) == SKY_CRC;
}

const NwTitleArt *nw_title_art(const uint8_t *prg, size_t prg_size)
{
    if (!s_art_tried || prg != s_art_prg || prg_size != s_art_size) {
        s_art_tried = true;
        s_art_prg = prg;
        s_art_size = prg_size;
        s_art_ok = prg && nw_title_art_read(prg, prg_size, &s_art) && nw_title_art_verify(&s_art);
    }
    return s_art_ok ? &s_art : NULL;
}

bool nw_title_screen(const uint8_t *ram, const uint8_t *prg, size_t prg_size)
{
    for (int i = 0; i < 16; i++) {
        if (ram[DT_ADDR_PALETTE + i] != prg_byte(prg, prg_size, 0, DT_DATA_PALETTES + TITLE_SET + i)) {
            return false;
        }
    }
    return ram[DT_ADDR_PALETTE + 0x10] == TITLE_BACKDROP && ram[DT_ADDR_PALETTE + 0x1A] == TITLE_CURSOR_A &&
           ram[DT_ADDR_PALETTE + 0x1E] == TITLE_CURSOR_B && ram[DT_ADDR_PALETTE + 0x1F] == TITLE_CURSOR_A;
}

uint8_t nw_title_faded(uint8_t colour, int level)
{
    uint8_t c = (uint8_t)(colour - level);
    return c & 0x80 ? BLACK_COLOUR : c;
}

int nw_title_fade(const NvVideo *v, const uint8_t *ram)
{
    int best = 0, best_n = -1;
    for (int level = 0; level <= FADE_BLACK; level += FADE_STEP) {
        int n = 0;
        for (int i = 1; i < 16; i++) {
            if (i & 3) {
                n += (v->palette[i] & COLOUR_MASK) == nw_title_faded(ram[DT_ADDR_PALETTE + i], level);
            }
        }
        if (n > best_n) {
            best = level;
            best_n = n;
        }
    }
    return best;
}

static void draw_tile(const NwTitleArt *art, uint8_t tile, const uint8_t pal[4], bool opaque, int column, int row,
                      int width, int guest_x)
{
    int i = nw_title_tile_index(tile);
    if (i < 0) {
        return;
    }
    const uint8_t *p = art->pattern[i];
    for (int r = 0; r < TILE_SIZE; r++) {
        int y = row * TILE_SIZE + r;
        for (int c = 0; c < TILE_SIZE; c++) {
            int x = guest_x + column * TILE_SIZE + c;
            int v = (p[r] >> (7 - c) & 1) | (p[r + 8] >> (7 - c) & 1) << 1;
            if (x >= 0 && x < width && y >= 0 && y < NV_HEIGHT && (v || opaque)) {
                s_comp[y * width + x] = pal[v];
            }
        }
    }
}

static uint8_t cloud_tile(int pairs, int row, int k)
{
    if (row == 0) {
        return k & 1 ? CLOUD_TOP_B : CLOUD_TOP_A;
    }
    if (row == 2) {
        return k & 1 ? CLOUD_BOTTOM_B : CLOUD_BOTTOM_A;
    }
    return k == 0 ? CLOUD_MID_LEFT : k == 2 * pairs - 1 ? CLOUD_MID_RIGHT : CLOUD_MID;
}

/* The composition's colours before the fade: sky, clouds, wall, piles. */
static void compose(const NwTitleArt *art, int width, int guest_x)
{
    memset(s_comp, SKY, (size_t)width * NV_HEIGHT);
    NwTitleLayout l;
    nw_title_layout(width, guest_x, &l);
    for (int i = 0; i < l.cloud_count; i++) {
        const NwTitleCloud *c = &l.cloud[i];
        for (int r = 0; r < 3; r++) {
            for (int k = 0; k < 2 * c->pairs; k++) {
                draw_tile(art, cloud_tile(c->pairs, r, k), CLOUD_PAL, true, c->column + k, c->row + r, width, guest_x);
            }
        }
    }
    for (int c = -((guest_x + TILE_SIZE - 1) / TILE_SIZE); guest_x + TILE_SIZE * c < width; c++) {
        for (int row = NW_TITLE_WALL_ROW; row < NW_TITLE_WALL_ROW + WALL_ROWS && row < TILE_ROWS; row++) {
            draw_tile(art, (c + row) & 1 ? TILE_D7 : TILE_D6, WALL_PAL, true, c, row, width, guest_x);
        }
    }
    for (int i = 0; i < l.pile_count; i++) {
        int kind = l.pile[i].kind, top = NW_TITLE_WALL_ROW - nw_title_pile_height(kind);
        for (int r = 0; r < nw_title_pile_height(kind); r++) {
            for (int k = 0; k < nw_title_pile_width(kind); k++) {
                uint8_t t = nw_title_pile_tile(kind, k, r);
                if (t) {
                    draw_tile(art, t, GOLD_PAL, false, l.pile[i].column + k, top + r, width, guest_x);
                }
            }
        }
    }
}

/* Each line's $2001 (emphasis, greyscale) from its segment. False when a
 * line's background is off. */
static bool line_masks(const NvVideo *v)
{
    if (v->segment_count < 1) {
        return false;
    }
    int s = 0;
    for (int y = 0; y < NV_HEIGHT; y++) {
        while (s + 1 < v->segment_count && v->segment[s + 1].first_line <= y) {
            s++;
        }
        if (!(v->segment[s].mask & NV_MASK_BG)) {
            return false;
        }
        s_line_mask[y] = v->segment[s].mask;
    }
    return true;
}

bool nw_title_draw(const NvVideo *v, const uint8_t *ram, const NwTitleArt *art, const uint32_t *guest, int guest_x,
                   int width, uint32_t *picture)
{
    if (width <= NV_WIDTH || width > MAX_W || !line_masks(v)) {
        return false;
    }
    int level = nw_title_fade(v, ram);
    nw_menu_colours(v, guest);
    compose(art, width, guest_x);
    for (int y = 0; y < NV_HEIGHT; y++) {
        uint8_t mask = s_line_mask[y];
        int colour_mask = mask & NV_MASK_GREYSCALE ? GREY_MASK : COLOUR_MASK;
        int emphasis = (mask >> EMPHASIS_SHIFT) << INDEX_EMPHASIS;
        for (int x = 0; x < width; x++) {
            int gx = x - guest_x;
            if (gx >= 0 && gx < NV_WIDTH && y < NW_TITLE_KEEP_ROWS) {
                continue;
            }
            uint8_t c = nw_title_faded(s_comp[y * width + x], level);
            picture[y * width + x] = nw_menu_colour((uint16_t)((c & colour_mask) | emphasis));
        }
    }
    return true;
}
