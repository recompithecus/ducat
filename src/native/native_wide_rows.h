/*
 * native_wide_rows.h - the world across map rows for the Hor+ picture
 * (native/native_wide_rows.c, docs/WIDESCREEN.md "Continuity"): a frame whose
 * playfield is scrolled vertically (the row scroll $C976 and its last frames)
 * shows parts of two map rows. Its world Y is the candidate whose decode
 * reproduces the guest's own playfield background, and each row keeps its
 * own room bounds. Read-only on the machine. Owns no setting.
 *
 *   map      world Y of the guest's line 0: a map row is one 240-line
 *            screen, and line L of the playfield shows nametable line
 *            (scroll + L - top) mod 240, so the candidates are rows $F1 - 2
 *            to $F1 + 1 at that offset ($F1 changes on the scroll's first
 *            frame, before the picture moves). The best candidate verifies
 *            when at least half of the playfield was compared, under 5 % of
 *            it has no decode, and under 2 % differs once the one 8-line
 *            band that differs most is left out: during the scroll the game
 *            writes each new tile row in the frame it first shows, so that
 *            row still shows the old screen for one frame
 *   rows     the room of each row around the camera's page, narrowed by its
 *            walls (nw_world_reach), never inside the guest's view
 *   sample   any world pixel of the land's map, with its tile edits
 */
#pragma once
#include "native/native_render.h"
#include "native/native_wide_edits.h"
#include "native/native_wide_world.h"

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    const NvVideo *video;
    const NwGame *game;
    const NwEdits *edits;     /* NULL: the level data alone */
    const uint16_t *guest_bg; /* the guest's background alone, 256x240 colour indices */
} NwRowsFrame;

typedef struct {
    int w0;              /* world Y of the guest's line 0 */
    int view_x;          /* world X of the guest's column 0 */
    int top;             /* the playfield's first line */
    long checked;        /* playfield pixels compared with the decode */
    long differ;         /* of them, differing */
    long none;           /* playfield pixels with no decode */
    long left_out;       /* differing pixels of the 8-line band left out */
} NwRowsMap;

/* A land's frame whose playfield is scrolled vertically, or whose row scroll
 * ($E9) runs: true with the verified world Y in *m. False (m keeps the best
 * candidate's counts) when the frame is not one, or no candidate verifies. */
bool nw_rows_map(const NwRowsFrame *f, NwRowsMap *m);

/* World pixel (wx, wy) of the land's map: its colour index and whether the
 * background is opaque there. False where no screen holds it. The pages are
 * decoded once per frame (nw_rows_map starts a frame). */
bool nw_rows_sample(const NwRowsFrame *f, int wx, int wy, uint16_t *index, uint8_t *opaque);

/* The picture's world columns [*left, *right) for map row `row`: the room
 * around the camera's page, narrowed by its walls from Scrooge's X, never
 * inside the guest's view [view_x, view_x + 256). False when the camera's
 * page of that row holds no screen. */
bool nw_rows_bounds(const NwRowsFrame *f, int row, int view_x, int *left, int *right);

#ifdef __cplusplus
}
#endif
