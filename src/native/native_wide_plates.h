/*
 * native_wide_plates.h - the HUD setting's plates (native/native_wide_plates.c,
 * docs/WIDESCREEN.md "HUD modes"): with Compact or Hidden the HUD band shows
 * the world (native_wide_fill.h), and the game's HUD comes back as plates cut
 * from its own render (nw_hud_source) and docked to the window. Nothing is
 * redrawn or scaled: every plate pixel is a pixel of the game's HUD at the
 * picture's own scale. Read-only on the machine. Owns no setting.
 *
 *   plates   purse: the left box ($ and money, HP and its dots) without its
 *            tile row 3 (lines 24-31, the notch row) and with the notch on
 *            its right edge straightened from the edge of line 16. clock:
 *            the TIME box without tile row 2 (lines 16-23), its left notch
 *            straightened the same way, and the lives P.n cut from the
 *            centre group and placed under TIME. With the time off
 *            (Infinite time) the clock is the lives box: the TIME box's
 *            first and last 17 columns (57 wide), its text rows the box's
 *            line 16 (frame and background only), P.n centred in it, at
 *            the clock's right edge. Pixels outside a plate
 *            row's frame stay the world's, so the boxes keep their rounded
 *            corners. TOTAL has no plate: while paused the game shows its
 *            pause screen in the band (see pause below; with continuity off
 *            the modes show that band, native_wide.h "HUD modes")
 *   layout   a pure function of the window's plan: a HUD field, the picture
 *            capped at 16:9 of the canvas's height and centred, holds the
 *            purse at its left and the clock at its right, one tile in; the
 *            row sits one tile from the canvas's top, or on the black rows
 *            above the picture when they hold it. Height decides the row,
 *            width the spread
 *   front    the guest's gameplay pixels the fill keeps in the band
 *            (Scrooge, objects let into the band) stay in front of the
 *            plates. The sprites the picture draws there (the fill's
 *            redrawn band sprites, the margins') stay behind: the
 *            console's HUD covers band sprites
 *   pause    while paused, the pause screen's two boxes as plates at the
 *            purse's and the clock's places (nw_plates_pause_build)
 *   message  while a message shows, its two boxes the same way
 *            (nw_plates_message_build)
 */
#pragma once
#include "native/native_wide_hud.h"
#include "native/native_wide_plan.h"

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    NW_HUD_MODE_ORIGINAL, /* the game's band, its groups docked (native_wide_hud.h) */
    NW_HUD_MODE_COMPACT,  /* the band shows the world; purse and clock plates */
    NW_HUD_MODE_HIDDEN,   /* the band shows the world; plates only as native_wide_reveal.h shows them */
    NW_HUD_MODE_COUNT
} NwHudMode;

#define NW_PLATE_H             32 /* four tile rows */
#define NW_PLATE_INSET         8  /* one tile from the field's edges and the canvas's top */
#define NW_PLATE_LETTERBOX_GAP 8  /* plate to picture when the row sits on the black rows */
#define NW_PLATE_FIELD_NUM     16 /* the HUD field is at most 16:9 of the canvas's height */
#define NW_PLATE_FIELD_DEN     9
#define NW_PLATE_PURSE_W       93 /* the left box, columns 9-101: six dots (48-95) fit once the notch is gone */
#define NW_PLATE_CLOCK_W       87 /* the TIME box, columns 161-247 */
#define NW_PLATE_LIVES_W       57 /* the clock with the time off: the TIME box's two ends around P.n */
#define NW_PLATE_MAX_W         93
/* Rows above the picture a composed picture may hold: a plate and its gap. */
#define NW_PLATES_PAD_MAX (NW_PLATE_H + NW_PLATE_LETTERBOX_GAP)

typedef enum {
    NW_PLATE_PURSE,
    NW_PLATE_CLOCK,
    NW_PLATES
} NwPlateId;

#define NW_PLATE_BIT(id) (1u << (id))

typedef struct {
    int x, y, w, h; /* picture columns and lines; y < 0 lies on the rows above the picture */
} NwPlateRect;

typedef struct {
    int field_x, field_w; /* the HUD field's picture columns */
    int pad_top;          /* rows above the picture the composed picture holds (black but for plates) */
    NwPlateRect plate[NW_PLATES];
} NwPlatesLayout;

/* The plates' places for a window's plan (aspect included). */
void nw_plates_layout(const NwPlan *plan, NwPlatesLayout *out);

/* Pixels of the picture's 240 lines the plates in `shown` (NW_PLATE_BIT)
 * cover, per mille of the picture. */
int nw_plates_cover_permille(const NwPlatesLayout *l, const NwPlan *plan, unsigned shown);

typedef struct {
    int w;
    uint32_t argb[NW_PLATE_H * NW_PLATE_MAX_W];
    uint8_t opaque[NW_PLATE_H * NW_PLATE_MAX_W];
} NwPlate;

/* Cut the plates out of the HUD's own render; time_shown false: the clock
 * shows the lives alone. */
void nw_plates_build(const NwHudSource *src, NwPlate plates[NW_PLATES], bool time_shown);

/* Draw the plates in `shown` into picture (width columns, l->pad_top rows
 * above line 0, then the 240 lines), each at its place's right edge (a
 * plate narrower than its place: the lives box), but not over a pixel front
 * marks (width x 240, NULL: none). Returns the pixels drawn. */
long nw_plates_draw(const NwPlatesLayout *l, const NwPlate plates[NW_PLATES], unsigned shown, uint32_t *picture,
                    int width, const uint8_t *front);

/* The pause screen's plates: while paused the game draws its pause screen in
 * the band (an ITEM box, columns 9-69, and the item box, columns 81-245,
 * lines 10-46), and Compact and Hidden show it as two plates, cut from the
 * guest's own band pixels, docked where the purse and the clock sit: the
 * ITEM box's left edge on the purse's, the item box's right edge on the
 * clock's. */
#define NW_PAUSE_PLATES 2
#define NW_PAUSE_LINE   8  /* the plates' first band line */
#define NW_PAUSE_H      39 /* band lines 8-46 */
#define NW_PAUSE_ITEM_X 8  /* the ITEM plate: columns 8-71 */
#define NW_PAUSE_ITEM_W 64
#define NW_PAUSE_BOX_X  80 /* the item box's plate: columns 80-247 */
#define NW_PAUSE_BOX_W  168
#define NW_PAUSE_MAX_W  168

typedef struct {
    int w;
    uint32_t argb[NW_PAUSE_H * NW_PAUSE_MAX_W];
    uint8_t opaque[NW_PAUSE_H * NW_PAUSE_MAX_W];
} NwPausePlate;

/* Cut the pause plates out of the guest's picture (256x240): a plate line is
 * opaque from its first to its last pixel that differs from the band's
 * backdrop (the line's column 0), so the boxes keep their rounded corners. */
void nw_plates_pause_build(const uint32_t *guest, NwPausePlate plates[NW_PAUSE_PLATES]);

/* Where the pause plates go in the layout l: the picture column and line of
 * each plate's first pixel. */
void nw_plates_pause_place(const NwPlatesLayout *l, int x[NW_PAUSE_PLATES], int y[NW_PAUSE_PLATES]);

/* The game draws its pause screen over several frames after the pause and
 * the HUD back over several after it, each erased and drawn tile row by tile
 * row. A screen is whole when its boxes' bottom edge (band line 43) is
 * drawn: the pause screen's in the guest's picture (both boxes, and no HUD
 * box in the gap between them), the HUD's in its own render (the left box
 * and the TIME box). Plates are cut only from a whole screen. */
#define NW_PLATES_EDGE_LINE 43
bool nw_plates_pause_ready(const uint32_t *guest);
bool nw_plates_hud_ready(const NwHudSource *src);

/* Draw them as nw_plates_draw does. Returns the pixels drawn. */
long nw_plates_pause_draw(const NwPlatesLayout *l, const NwPausePlate plates[NW_PAUSE_PLATES], uint32_t *picture,
                          int width, const uint8_t *front);

/* A message's plates: while a message shows (Scrooge's mode $0F) the
 * game draws two boxes in the band, the MESSAGE box (columns 9-77) and the
 * text box (columns 81-245), lines 10-46, with the pause screen's frame and
 * corners. Compact and Hidden show them as two plates over the world band,
 * docked as the pause screen's: the MESSAGE box's left edge on the purse's,
 * the text box's right edge on the clock's. A plate line is opaque inside
 * the box's outline (its corners cut by two pixels on lines 10 and 46 and by
 * one on lines 11 and 45), so nothing outside the box (sprite 0 at the
 * split) is cut with it. The plates are NwPausePlate, band lines 8-46. */
#define NW_MESSAGE_PLATES  2
#define NW_MESSAGE_LABEL_X 9 /* the MESSAGE box: columns 9-77 */
#define NW_MESSAGE_LABEL_W 69
#define NW_MESSAGE_TEXT_X  81 /* the text box: columns 81-245 */
#define NW_MESSAGE_TEXT_W  165

/* The message screen is whole: both boxes' top (band line 12) and bottom
 * (band line 43) edges drawn and the gap between them (columns 78-80)
 * empty. Plates are cut only from a whole screen. */
bool nw_plates_message_ready(const uint32_t *guest);
void nw_plates_message_build(const uint32_t *guest, NwPausePlate plates[NW_MESSAGE_PLATES]);
void nw_plates_message_place(const NwPlatesLayout *l, int x[NW_MESSAGE_PLATES], int y[NW_MESSAGE_PLATES]);
long nw_plates_message_draw(const NwPlatesLayout *l, const NwPausePlate plates[NW_MESSAGE_PLATES], uint32_t *picture,
                            int width, const uint8_t *front);

#ifdef __cplusplus
}
#endif
