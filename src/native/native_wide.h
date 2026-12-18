/*
 * native_wide.h - the Hor+ picture (native/native_wide.c): the guest's
 * 256x240 frame, unchanged, placed in a wider picture whose other columns
 * show the room from its level data (native_wide_world.h), drawn by the
 * native renderer (native_render.h) with the frame's own pattern tables,
 * palette, control and mask, at the frame's own playfield scroll. Outside
 * gameplay, or when the level data does not reproduce the guest's own
 * background, the picture is the guest frame centred on black, except on
 * the game's full-screen menus (title, Land Select, the ending's screens),
 * whose margins repeat the screen's own border (native_wide_menu.h); on the
 * title with side margins the title's own picture (native_wide_title.h).
 * docs/WIDESCREEN.md.
 *
 *   continuity a land's entry (one segment: split at line 47; the picture
 *              is wide from the first frame the level is visible, after a
 *              land load or a respawn, and the actors' window opens with
 *              it, nw_result_edges), row scrolls
 *              (two rows from the verified world Y, native_wide_rows.h), the
 *              boss pan and boss fights are wide too, and while paused the
 *              band is the pause screen, docked (Original) or as two plates
 *              (Compact, Hidden). NwFrame.classic composes as before
 *              (docs/WIDESCREEN.md "Continuity")
 *
 *   edge fill  where the room is narrower than the picture (a one-screen
 *              shaft, a room its walls narrow), the columns beside it show
 *              the room's own wall material repeated outward
 *              (native_wide_edge.h), on every line, the HUD band's too, by
 *              the same world Y; black before. NwFrame.edge_off and
 *              NwFrame.classic draw black as before
 *
 *   HUD band   the lines above the playfield: the HUD placed by the
 *              picture's width, its groups docked to the edges, and the
 *              gameplay drawn over it kept with the guest frame
 *              (native_wide_hud.h). With NwFrame.hud_guest the HUD stays in
 *              the guest's columns and the margins repeat its edge column
 *   seam       inside the guest's columns the decoded background is drawn
 *              too and compared with the guest's own background, pixel by
 *              pixel, on every playfield line below the split line: the
 *              count is the frame's evidence that the margins continue the
 *              guest's world
 *   tile edits the decoded pages carry the background the game changed
 *              over the level data and the nametables still hold (a broken
 *              block, an opened passage of the tile edit), from the run's
 *              model (native_wide_edits.h), by world block
 *   actors     by default none: sprites stay the guest's, clipped to its 256
 *              columns. With NwFrame.actors (the offline render's
 *              --wide-actors on, and the window's Widescreen actors) the
 *              live objects the game keeps are drawn in the margins at their
 *              world X (native_wide_actors.h)
 *   residents  with NwFrame.residents (the resident pool,
 *              native_wide_residents.h) the sprites of objects the machine's
 *              OAM does not show are drawn too: behind the live objects in
 *              the margins, and in the guest's columns on the pixels where
 *              the guest shows its background (behind-background sprites:
 *              where that background is transparent). The guest's own
 *              sprites and the machine frame are never changed
 *   exits      the first NwFrame.exit_count of the residents are a live
 *              slot the pool handed to the game, off the camera's page:
 *              the builder drew none of it, and the margins already draw
 *              it as a live object. They are drawn in the guest's columns
 *              alone, by the same background rule, in front of the
 *              residents
 *   band fill  with NwFrame.band_fill (the offline render's --wide-band-fill
 *              on) the HUD band shows the world instead of the HUD
 *              (native_wide_fill.h): in a wide frame from the room's strip,
 *              in a row-scroll frame from the verified world Y, in the
 *              guest's columns. With NwFrame.band_ram the object sprites the
 *              builder deletes in the band are drawn from those slots, by
 *              the residents' background rule
 *   HUD modes  with NwFrame.hud_mode Compact or Hidden (the HUD setting) the
 *              band is filled as above, and on each frame whose band was
 *              filled the HUD's plates (native_wide_plates.h) are drawn over
 *              it, behind the guest's gameplay pixels the fill keeps and in
 *              front of every sprite drawn there: Compact the purse and
 *              the clock, Hidden those NwFrame.hud_reveal names
 *              (native_wide_reveal.h). While the game's HUD gate is shut
 *              (a message box, a scene, the ending, a land's start) or it is
 *              paused, the band holds the game's message or pause screen, or
 *              nothing yet, and the picture is Original's (the docked
 *              band), with no plate; with continuity a message and the
 *              pause screen show over the world band as two plates each,
 *              docked at the purse's and the clock's places. The picture
 *              then holds the layout's pad_top rows above its 240 lines
 *              (nw_compose_rows), black but for the plates. A filled frame
 *              is composed from NwFrame.argb_raw when given: the clean HUD
 *              split line (HudSplit) marks a boundary the filled band no
 *              longer has. A frame whose band is not filled is the guest
 *              frame of NwFrame.argb with its own HUD, as Original shows it
 */
#pragma once
#include "native/native_render.h"
#include "native/native_wide_actors.h"
#include "native/native_wide_edits.h"
#include "native/native_wide_fill.h"
#include "native/native_wide_hud.h"
#include "native/native_wide_plan.h"
#include "native/native_wide_plates.h"
#include "native/native_wide_world.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Above this share of differing pixels the picture falls back to the guest
 * frame: one 16x16 tile edit is 0.5 % of the compared area. */
#define NW_SEAM_LIMIT_PERMILLE 20

typedef struct {
    const NvVideo *video; /* the guest frame's video state */
    const uint32_t *argb; /* the guest's picture, 256x240 */
    NwGame game;
    const NwEdits *edits; /* the run's tile edits; NULL: the level data alone */
    const NwGame *actors; /* the RAM the shown OAM was built from (the frame before); NULL: no actors */
    bool hud_records;     /* argb draws the HUD's sprite records whatever Scrooge's Y (the sprite compositor) */
    bool hud_guest;       /* the HUD stays with the guest frame (--wide-hud off) */
    const NwActorSprite *residents; /* sprites the shown OAM does not hold, front first; NULL: none */
    int resident_count;             /* including the exits */
    int exit_count;                 /* the first residents: live slots off the page, guest's columns only */
    bool band_fill;                 /* the band shows the world, not the HUD (native_wide_fill.h) */
    const NwGame *band_ram;         /* the RAM the shown OAM was built from: the band's object sprites; NULL: none */
    bool band_sprites_hidden;       /* list the band's object sprites but draw none (a comparison) */
    int hud_mode;                   /* NwHudMode; Compact and Hidden fill the band whatever band_fill says */
    unsigned hud_reveal;            /* Hidden: the plates shown (nw_reveal_plates) */
    const uint32_t *argb_raw;       /* HUD modes: the guest's picture before the window's split clean-up (the
                                       band and its split lines are filled from it); NULL: argb */
    int band_count;                 /* after the residents: the parked objects' sprites the builder deletes in the
                                       band (nw_objects_parked_band), drawn only while the band is filled */
    bool classic;                   /* the picture before continuity (ducktales_native --wide-continuity off): no
                                       frame of the kinds after NW_WIDE_PLAY is wide, and pause and a land's
                                       entry keep Original's band */
    bool hud_time_off;              /* Compact and Hidden: the clock plate without TIME (Infinite time) */
    bool edge_off;                  /* no edge fill (ducktales_native --wide-edge off, to compare): black beside a
                                       room narrower than the picture, as before */
    bool art;                       /* 2x art: keep what nw_compose_art gives (the window, mods/app_mods.h) */
} NwFrame;

/* What made a frame wide (docs/WIDESCREEN.md "Continuity"). */
typedef enum {
    NW_WIDE_NONE,  /* not wide */
    NW_WIDE_PLAY,  /* gameplay: two segments, no vertical scroll, no boss */
    NW_WIDE_ENTRY, /* one segment with the playfield unscrolled (a land's entry and fade-in): split at line 47 */
    NW_WIDE_ROWS,  /* the playfield scrolled vertically (a row scroll): the verified world Y, each row's room */
    NW_WIDE_PAN,   /* the boss pan ($F6 = 5): the land's row from the camera's screen */
    NW_WIDE_ARENA, /* a boss fight ($FB bit 7): the land's own row, its room and walls */
} NwWideKind;

typedef struct {
    bool wide;       /* false: the guest frame centred on black */
    const char *why; /* why not wide */
    NwRoom room;
    int bound_left, bound_right; /* the picture's world columns: the room's, narrowed by its walls (nw_world_reach)
                                    but never inside the guest's view */
    NwSpan span;
    int view_x;        /* world X of the guest's column 0 */
    int playfield_top; /* first line drawn from the level data */
    long seam_checked; /* guest pixels compared with the decode */
    long seam_differ;
    int edits_drawn;                  /* edited 16x16 quadrants drawn from the model */
    long actor_pixels;                /* sprite pixels drawn in the margins */
    int actor_checked, actor_matched; /* the guest's sprites in the list, and those its OAM holds */
    long resident_pixels;             /* residents' pixels drawn in the guest's columns */
    int exit_found;                   /* exit sprites that the shown OAM holds (0: no second drawing) */
    NwHudResult hud;                  /* where the HUD went */
    NwFillResult fill;                /* the band's world (NwFrame.band_fill) */
    int pad_top;                      /* rows above the picture's 240 lines (HUD modes) */
    bool menu;                        /* not wide: a menu frame, its margins the screen's border (native_wide_menu.h) */
    bool title;                       /* a menu frame drawn as the title's picture (native_wide_title.h) */
    int title_fade;                   /* the fade level its colours took (nw_title_fade) */
    unsigned plates;                  /* plates drawn (NW_PLATE_BIT) */
    long plate_pixels;
    int kind;            /* NwWideKind */
    bool flat;           /* the guest frame is one colour (a black or faded frame) */
    bool pause_plates;   /* the pause screen's plates were drawn (Compact, Hidden) */
    bool message_plates; /* a message's plates were drawn (Compact, Hidden) */
    long edge_pixels;    /* pixels the edge fill drew beside a narrow room (native_wide_edge.h) */
} NwResult;

/* The picture's edges are the ones Widescreen actors' window takes
 * (native_wide_objects.h): gameplay and a land's entry. A row scroll, the
 * boss pan and a boss fight keep the last ones, as before. */
bool nw_result_edges(const NwResult *result);

/* Rows the composed picture has: plan->picture_h, and with a HUD mode the
 * layout's rows above it (native_wide_plates.h). */
int nw_compose_rows(int hud_mode, const NwPlan *plan);

/* Compose the picture (plan->picture_w x nw_compose_rows ARGB). */
void nw_compose(const NwFrame *frame, const NwPlan *plan, uint32_t *picture, NwResult *result);

/* 2x art (NwFrame.art): what the last composition knows beyond its picture,
 * for the art pass over it (native_wide_window.c). False when it was not
 * wide from one map row (a row scroll, a centred guest frame). */
typedef struct {
    int width;              /* the picture's columns */
    const NvSource *source; /* width x 240: the tile of each background pixel of the level data's picture,
                               NV_SOURCE_NONE where it has none or a margin sprite was drawn over it */
    const uint16_t *index;  /* width x 240: that picture's colour index before any sprite, 0xFFFF outside it */
    const uint8_t *cover;   /* width x 240: 1 where a sprite or a plate was drawn over the level data's
                               picture or the guest frame after they were placed */
    bool band;              /* the lines above the playfield show the level data's picture */
} NwArt;

bool nw_compose_art(NwArt *out);

/* The plan of a composed picture with pad_top rows above its 240 lines: its
 * height and origin moved up by them. */
NwPlan nw_plan_padded(const NwPlan *plan, int pad_top);

/* The window's pixels (drawable_w x drawable_h): the picture scaled by
 * plan->scale with nearest neighbour at plan->origin, black around it. */
void nw_window(const NwPlan *plan, int drawable_w, int drawable_h, const uint32_t *picture, uint32_t *window);

/* The guest frame alone at the same scale, centred: the normal picture to
 * compare with (a picture with no margin). */
void nw_window_native(const NwPlan *plan, int drawable_w, int drawable_h, const uint32_t *guest, uint32_t *window);

#ifdef __cplusplus
}
#endif
