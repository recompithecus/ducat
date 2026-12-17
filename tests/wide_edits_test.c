/* Unit test of src/native/native_wide_edits.c: the Hor+ tile edit model on
 * a made-up map (two screens in one row), no game and no ROM: binding by
 * decode, the NMI's upload timing, edits by world block, blanks, land
 * changes, the row scroll's binding, wrapped edits and save states. */
#include "native/native_wide_edits.h"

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

#define BANKS   8
#define GRID    0xE000 /* in the fixed bank */
#define ROW     1
#define ID_A    3 /* screen id of pages 0, 2 and 4 */
#define ID_B    5 /* screen id of pages 1 and 3 */
#define LAND    0
#define NT_ATTR 0x3C0

static uint8_t s_prg[BANKS * 0x4000];
static uint8_t s_ram[0x800];
static NwEdits s_e;
static const NwGame G = { s_ram, s_prg, sizeof s_prg };
static const uint8_t METATILE[5] = { 0x66, 0x67, 0x76, 0x77, 0x02 };

static void setup(void)
{
    memset(s_prg, 0, sizeof s_prg);
    memset(s_ram, 0, sizeof s_ram);
    uint8_t *fixed = s_prg + (BANKS - 1) * 0x4000;
    memset(fixed + (GRID - 0xC000), 0xFF, 16);
    for (int page = 0; page < 5; page++) {
        fixed[GRID - 0xC000 + ROW * 8 + page] = page & 1 ? ID_B : ID_A;
    }
    s_ram[DT_ADDR_MAP_GRID] = GRID & 0xFF;
    s_ram[DT_ADDR_MAP_GRID + 1] = GRID >> 8;
    s_ram[DT_ADDR_MAP_STRIDE] = 8;
    s_ram[DT_ADDR_MAP_ROWS] = 2;
    s_ram[DT_ADDR_MAP_ROW] = ROW;
    s_ram[DT_ADDR_LAND] = LAND;
    memset(&s_e, 0, sizeof s_e);
    nw_edits_forget(&s_e);
}

/* The decoder at block (block_row, column) of page `page` of row ROW. */
static void decode(int page, int block_row, int column)
{
    int id = page & 1 ? ID_B : ID_A;
    uint16_t data = (uint16_t)(DT_SCREEN_BASE + id * 72);
    s_ram[DT_ADDR_STREAM_SCREEN] = (uint8_t)(ROW * 8 + page);
    s_ram[DT_ADDR_STREAM_PAGE] = (uint8_t)page;
    s_ram[DT_ADDR_STREAM_POS] = (uint8_t)(column << 3 | block_row);
    s_ram[DT_ADDR_SCREEN_DATA] = data & 0xFF;
    s_ram[DT_ADDR_SCREEN_DATA + 1] = data >> 8;
    nw_edits_decoding(&s_e, &G);
}

/* A frame ends with the NMI's flags; the next frame end applies what it handed over. */
static void frame(int vram, int edits)
{
    s_ram[DT_ADDR_VRAM_PENDING] = (uint8_t)vram;
    s_ram[DT_ADDR_TILE_EDIT_PENDING] = (uint8_t)edits;
    nw_edits_frame_end(&s_e, &G);
    s_ram[DT_ADDR_VRAM_PENDING] = s_ram[DT_ADDR_TILE_EDIT_PENDING] = 0;
}

static int overlay(int page, uint8_t nt[0x400])
{
    memset(nt, 0, 0x400);
    return nw_edits_overlay(&s_e, &G, ROW, page, nt);
}

/* Page 2, block row 5, column 3, lower-right quadrant: world X 2*256+96+16, Y 176. */
#define EDIT_X    (96 + 16)
#define EDIT_PAGE 2
#define EDIT_Y    176

static void bound_edit(void)
{
    decode(EDIT_PAGE, 5, 3);
    frame(1, 0);
    frame(0, 0);
    nw_edits_edited(&s_e, &G, EDIT_X, EDIT_PAGE, EDIT_Y, METATILE);
    frame(0, 1);
}

static void check_timing_and_place(void)
{
    uint8_t nt[0x400];
    setup();
    nw_edits_edited(&s_e, &G, EDIT_X, EDIT_PAGE, EDIT_Y, METATILE);
    frame(0, 1);
    frame(0, 0);
    CHECK(overlay(EDIT_PAGE, nt) == 0);
    CHECK(s_e.stats.edits_unbound == 1);

    setup();
    decode(EDIT_PAGE, 5, 3);
    frame(0, 0);
    frame(0, 0);
    CHECK(!s_e.slot[5 * 8 + 3].bound);
    frame(1, 0);
    CHECK(!s_e.slot[5 * 8 + 3].bound);
    frame(0, 0);
    CHECK(s_e.slot[5 * 8 + 3].bound && s_e.slot[5 * 8 + 3].screen == ROW * 8 + EDIT_PAGE);

    nw_edits_edited(&s_e, &G, EDIT_X, EDIT_PAGE, EDIT_Y, METATILE);
    frame(0, 1);
    CHECK(overlay(EDIT_PAGE, nt) == 0);
    frame(0, 0);
    CHECK(overlay(EDIT_PAGE, nt) == 1);
    CHECK(nt[22 * 32 + 14] == 0x66 && nt[22 * 32 + 15] == 0x67);
    CHECK(nt[23 * 32 + 14] == 0x76 && nt[23 * 32 + 15] == 0x77);
    CHECK(nt[NT_ATTR + 5 * 8 + 3] == 0x02 << 6);
    CHECK(nt[20 * 32 + 12] == 0);
    CHECK(overlay(EDIT_PAGE + 2, nt) == 0);
    CHECK(overlay(EDIT_PAGE + 1, nt) == 0);
    CHECK(nw_edits_columns(&s_e, &G, ROW, EDIT_PAGE) == 1u << 7);
    CHECK(nw_edits_columns(&s_e, &G, ROW, EDIT_PAGE + 2) == 0);
}

static void check_rebinding(void)
{
    uint8_t nt[0x400];
    setup();
    bound_edit();
    frame(0, 0);
    decode(EDIT_PAGE + 2, 5, 3);
    frame(1, 0);
    CHECK(overlay(EDIT_PAGE, nt) == 1);
    frame(0, 0);
    CHECK(overlay(EDIT_PAGE, nt) == 0);
    CHECK(overlay(EDIT_PAGE + 2, nt) == 0);

    setup();
    bound_edit();
    frame(0, 0);
    decode(EDIT_PAGE, 5, 3);
    frame(1, 0);
    frame(0, 0);
    CHECK(overlay(EDIT_PAGE, nt) == 0);

    setup();
    decode(EDIT_PAGE, 5, 3);
    nw_edits_edited(&s_e, &G, EDIT_X, EDIT_PAGE, EDIT_Y, METATILE);
    frame(1, 1);
    frame(0, 0);
    CHECK(overlay(EDIT_PAGE, nt) == 1);
}

static void check_resets(void)
{
    uint8_t nt[0x400];
    setup();
    bound_edit();
    s_ram[DT_ADDR_PPU_OFF] = 1;
    frame(0, 0);
    CHECK(overlay(EDIT_PAGE, nt) == 0 && !s_e.slot[5 * 8 + 3].bound);
    decode(EDIT_PAGE, 5, 3);
    CHECK(s_e.slot[5 * 8 + 3].bound);
    frame(0, 0);
    CHECK(s_e.slot[5 * 8 + 3].bound);
    s_ram[DT_ADDR_PPU_OFF] = 0;
    frame(0, 0);
    CHECK(s_e.slot[5 * 8 + 3].bound && !s_e.blank);

    setup();
    bound_edit();
    s_ram[DT_ADDR_LAND] = LAND + 1;
    frame(0, 0);
    CHECK(overlay(EDIT_PAGE, nt) == 0 && !s_e.slot[5 * 8 + 3].bound && s_e.land == LAND + 1);
    s_ram[DT_ADDR_LAND] = 5;
    frame(0, 0);
    CHECK(s_e.land == 0xFF);

    setup();
    bound_edit();
    frame(0, 0);
    s_ram[DT_ADDR_ROW_SCROLL] = 0x0C;
    s_ram[DT_ADDR_CAMERA_SCREEN] = ROW * 8 + EDIT_PAGE;
    decode(EDIT_PAGE, 5, 3);
    frame(1, 0);
    frame(0, 0);
    CHECK(!s_e.slot[5 * 8 + 3].bound && s_e.stats.unbinds == 1);

    setup();
    decode(EDIT_PAGE, 5, 3);
    s_ram[DT_ADDR_SCREEN_DATA] ^= 1;
    nw_edits_decoding(&s_e, &G);
    frame(1, 0);
    frame(0, 0);
    CHECK(!s_e.slot[5 * 8 + 3].bound);

    setup();
    for (int i = 0; i <= NW_EDIT_PENDING; i++) {
        nw_edits_edited(&s_e, &G, EDIT_X, EDIT_PAGE, EDIT_Y, METATILE);
    }
    CHECK(s_e.stats.overflows == 1 && s_e.edits == 0);
}

/* The row scroll's decoder ($CAA1, $CB5A/$CB6E) at block (block_row, column)
 * of the screen of id `id`, into nametable `nt`, with the camera's screen at
 * `camera_page` of row ROW. */
static void row_decode(int camera_page, int nt, int block_row, int column, int id)
{
    uint16_t data = (uint16_t)(DT_SCREEN_BASE + id * 72);
    s_ram[DT_ADDR_ROW_SCROLL] = 0x0C;
    s_ram[DT_ADDR_CAMERA_SCREEN] = (uint8_t)(ROW * 8 + camera_page);
    s_ram[DT_ADDR_STREAM_SCREEN] = 0x77;
    s_ram[DT_ADDR_STREAM_PAGE] = (uint8_t)nt;
    s_ram[DT_ADDR_STREAM_POS] = (uint8_t)(column << 3 | block_row);
    s_ram[DT_ADDR_SCREEN_DATA] = data & 0xFF;
    s_ram[DT_ADDR_SCREEN_DATA + 1] = data >> 8;
    nw_edits_decoding(&s_e, &G);
}

/* A row scroll draws the camera's screen and half of each screen beside it:
 * those slots show the new row's blocks, so the edits made over them after
 * the scroll are kept (before, every slot it drew stayed unknown, and a
 * broken block came back in the picture and in Widescreen actors' collision). */
static void check_row_scroll(void)
{
    uint8_t nt[0x400];
    setup();
    row_decode(3, 1, 5, 3, ID_B);
    row_decode(3, 0, 5, 1, ID_A);
    row_decode(3, 0, 5, 5, ID_A);
    frame(1, 0);
    s_ram[DT_ADDR_ROW_SCROLL] = 0;
    frame(0, 0);
    CHECK(s_e.slot[64 + 5 * 8 + 3].bound && s_e.slot[64 + 5 * 8 + 3].screen == ROW * 8 + 3);
    CHECK(s_e.slot[5 * 8 + 1].bound && s_e.slot[5 * 8 + 1].screen == ROW * 8 + 4);
    CHECK(s_e.slot[5 * 8 + 5].bound && s_e.slot[5 * 8 + 5].screen == ROW * 8 + 2);
    CHECK(s_e.stats.unbinds == 0);
    nw_edits_edited(&s_e, &G, EDIT_X, 3, EDIT_Y, METATILE);
    frame(0, 1);
    frame(0, 0);
    CHECK(overlay(3, nt) == 1 && s_e.stats.edits_unbound == 0);
    CHECK(nw_edits_columns(&s_e, &G, ROW, 3) == 1u << 7);
    CHECK(overlay(1, nt) == 0);

    setup();
    row_decode(3, 1, 5, 3, ID_A);
    row_decode(2, 1, 5, 3, ID_A);
    row_decode(3, 0, 5, 1, ID_B);
    frame(1, 0);
    frame(0, 0);
    CHECK(!s_e.slot[64 + 5 * 8 + 3].bound && !s_e.slot[5 * 8 + 1].bound && s_e.stats.unbinds == 3);
}

static void check_wrapped_and_states(void)
{
    uint8_t nt[0x400];
    setup();
    decode(EDIT_PAGE + 2, 5, 3);
    frame(1, 0);
    frame(0, 0);
    nw_edits_edited(&s_e, &G, EDIT_X, EDIT_PAGE, EDIT_Y, METATILE);
    frame(0, 1);
    frame(0, 0);
    CHECK(s_e.stats.edits_wrapped == 1);
    CHECK(overlay(EDIT_PAGE, nt) == 0);
    CHECK(overlay(EDIT_PAGE + 2, nt) == 1);

    setup();
    bound_edit();
    static uint8_t blob[sizeof(NwEdits) + 64];
    size_t n = nw_edits_save(&s_e, NULL, 0);
    CHECK(n <= sizeof blob && nw_edits_save(&s_e, blob, sizeof blob) == n);
    NwEdits saved = s_e;
    frame(0, 0);
    decode(EDIT_PAGE, 5, 3);
    frame(1, 0);
    frame(0, 0);
    CHECK(overlay(EDIT_PAGE, nt) == 0);
    CHECK(nw_edits_load(&s_e, blob, n));
    CHECK(!memcmp(&s_e, &saved, sizeof saved));
    frame(0, 0);
    CHECK(overlay(EDIT_PAGE, nt) == 1);
    blob[0] ^= 1;
    CHECK(!nw_edits_load(&s_e, blob, n));
    CHECK(!s_e.slot[5 * 8 + 3].bound && overlay(EDIT_PAGE, nt) == 0);
    CHECK(!nw_edits_load(&s_e, blob, n - 1));
}

int main(void)
{
    check_timing_and_place();
    check_rebinding();
    check_resets();
    check_row_scroll();
    check_wrapped_and_states();
    if (failures) {
        printf("wide_edits_test: %d failures\n", failures);
        return 1;
    }
    printf("wide_edits_test: ok\n");
    return 0;
}
