/*
 * native_wide_hud.h - the HUD band of the Hor+ picture (native/native_wide_hud.c,
 * docs/WIDESCREEN.md "HUD"): the lines above the playfield split into the
 * HUD and the gameplay drawn over it. The HUD is placed by the picture's
 * width alone, so it stays in place while the world slides against a room's
 * bound; the gameplay stays with the guest frame. Read-only on the machine.
 * Owns no setting.
 *
 *   plan    each group's shift from its guest column, a pure function of
 *           the picture's width and left budget: the left group docks to the
 *           picture's left edge (0), the right group to its right edge (the
 *           width less 256), the centre group keeps its place at the
 *           picture's centre (the left budget). No margin: every shift is 0
 *   groups  the anchor table: per HUD tile row, the two columns where the
 *           left box ($, HP), the centre (TOTAL, its $ and trailing 0,
 *           lives) and the TIME box divide, from a probe of the Amazon
 *           (docs/WIDESCREEN.md "HUD")
 *   layers  HUD: the band's own background (segment 0 without the split),
 *           sprite 0 and the OAM entries that are the HUD's sprite records
 *           (or the records themselves when the picture draws them over
 *           Scrooge, hud_records). Gameplay: every other OAM entry the band
 *           shows, and on the split line the playfield the split shows. A
 *           pixel keeps the guest's own colour; a HUD pixel that gameplay
 *           covered in the guest comes from the HUD's own render
 *   pause   with NwHudBand.pause_groups, while paused the band is the game's
 *           pause screen: the ITEM box docks left, the item box right
 *   safety  the groups part only when, in this frame, no visible HUD pixel
 *           touches another across a group cut and no HUD sprite straddles
 *           one. Otherwise the HUD stays whole at the picture's centre
 *   source  the HUD alone as the game draws it, tile rows 0-5, for the HUD
 *           setting's plates (native_wide_plates.h): the band's own
 *           background and the HUD's sprite records (the OAM's, or the RAM's
 *           when the OAM holds none: over Scrooge and while paused), with
 *           the guest's own colour wherever the guest shows that pixel
 */
#pragma once
#include "native/native_render.h"

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    NW_HUD_LEFT,
    NW_HUD_CENTRE,
    NW_HUD_RIGHT,
    NW_HUD_GROUPS,
} NwHudGroup;

typedef enum {
    NW_HUD_NONE,   /* not a wide frame: the HUD is the guest's */
    NW_HUD_DOCKED, /* groups at the plan's places */
    NW_HUD_WHOLE,  /* this frame cannot part the groups: the HUD whole at the centre */
    NW_HUD_GUEST,  /* the HUD moves with the guest frame (--wide-hud off) */
    NW_HUD_FILLED, /* no HUD: the band shows the world (native_wide_fill.h) */
} NwHudState;

typedef struct {
    int dx[NW_HUD_GROUPS]; /* picture column of a group's guest column 0 */
} NwHudPlan;

NwHudPlan nw_hud_plan(int picture_w, int budget_left);

/* The group of guest pixel (x, y) of the band. */
NwHudGroup nw_hud_group(int x, int y);

typedef struct {
    const NvVideo *video;
    const uint32_t *guest; /* the guest's picture, 256x240 */
    const uint8_t *ram;    /* 2 KiB after the frame: the HUD's sprite records */
    bool hud_records;      /* the picture draws the records whatever Scrooge's Y (the sprite compositor) */
    int top;               /* first playfield line: the band is lines 0 to top - 1 */
    int guest_x;           /* picture column of the guest's column 0 */
    int width;             /* picture columns */
    bool pause_groups;     /* while paused ($E6) the band is the pause screen: its two boxes are the left and right
                              groups (NW_HUD_PAUSE_CUT), and every sprite in it is the screen's */
} NwHudBand;

/* The pause screen's cut: the ITEM box (columns 9-69) is the left group, the
 * item box (columns 81-245) the right one; no centre group. */
#define NW_HUD_PAUSE_CUT 76

typedef struct {
    NwHudState state;
    const char *why; /* why whole */
    int dx[NW_HUD_GROUPS];
    long gameplay; /* band pixels kept with the guest frame */
    long covered;  /* HUD pixels drawn from the HUD's own render */
} NwHudResult;

/* Draw lines 0 to b->top - 1 of the picture (b->width x 240 ARGB). */
void nw_hud_band(const NwHudBand *b, const NwHudPlan *plan, uint32_t *picture, NwHudResult *r);

/* A band pixel's layer (nw_hud_layers). */
typedef enum {
    NW_HUD_PIXEL_HUD,    /* the HUD: its background, sprite 0 or a sprite record */
    NW_HUD_PIXEL_FRONT,  /* a gameplay sprite in front of the background */
    NW_HUD_PIXEL_BEHIND, /* a gameplay sprite behind the background */
    NW_HUD_PIXEL_WORLD,  /* the playfield the split line shows from its split column */
} NwHudPixel;

/* The layer of each guest pixel of lines 0 to b->top - 1 into kind
 * (b->top x 256, NwHudPixel), by the rules nw_hud_band parts them with;
 * draws nothing. Returns the gameplay pixels, -1 when there is no band. */
long nw_hud_layers(const NwHudBand *b, uint8_t *kind);

/* Lines of the HUD's own art: tile rows 0-5 of the HUD's nametable. */
#define NW_HUD_SOURCE_LINES 48

typedef enum {
    NW_HUD_INK_NONE,       /* the backdrop */
    NW_HUD_INK_BACKGROUND, /* a HUD tile: the boxes' frames, $, HP, TOTAL */
    NW_HUD_INK_SPRITE,     /* a sprite record: TIME, digits, P.n, HP dots */
} NwHudInk;

typedef struct {
    bool open;   /* the game's HUD gate, the pause aside ($7F bit 7, no message, no ending, not frozen) */
    bool paused; /* $E6 */
    uint32_t argb[NW_HUD_SOURCE_LINES * NV_WIDTH];
    uint8_t ink[NW_HUD_SOURCE_LINES * NV_WIDTH]; /* NwHudInk */
} NwHudSource;

/* The game's HUD gate without the pause: may the HUD be drawn? */
bool nw_hud_gate(const uint8_t *ram, bool *paused);

/* The gate is shut by $7F bit 7 alone (no message, no ending, not frozen):
 * a land's entry, whose band holds the HUD's boxes with no values yet. */
bool nw_hud_gate_entry(const uint8_t *ram);

/* The gate is shut by a message box (Scrooge's mode $39 = $0F, PLAYER.md;
 * not the ending): the band holds the message screen, or is being erased or
 * drawn for it. */
bool nw_hud_gate_message(const uint8_t *ram);

/* The HUD alone, lines 0-47, at its guest columns (b->guest_x and b->width
 * are not used). Its sprite records are the OAM's when it holds them, else
 * the RAM's while the gate is open (paused or not); sprite 0 is left out.
 * A pixel the guest shows as HUD keeps the guest's colour. */
void nw_hud_source(const NwHudBand *b, NwHudSource *out);

#ifdef __cplusplus
}
#endif
