/*
 * native_wide_edits.h - the background the guest's nametables hold beyond
 * the level data, by world block, for the Hor+ margins
 * (native/native_wide_edits.c, docs/WIDESCREEN.md "Tile edits"). A pure
 * model: it is told what the game's own routines do (native_wide_watch.c)
 * and reads the RAM it is given; it never reads the nametables. Owns no
 * setting.
 *
 *   slots    the 128 32x32 blocks of the two nametables (page parity, block
 *            row * 8 + column). Each is bound to the screen index ($24) of
 *            the map block the game last decoded into it ($CCBD), or unknown
 *   edits    per bound slot, the metatiles the tile edit ($F574,
 *            Level_EditCell) queued over it since, by 16x16 quadrant: four
 *            tiles and the palette. A decode into the slot (the streamer
 *            reusing it, or drawing the block again) drops them, as the
 *            nametable loses them
 *   timing   what a logic step queues reaches the nametables at the NMI that
 *            uploads its queue: the decodes when $19 is set, then the edits
 *            when $1A is set, at an NMI that is not blanked ($E8). A decode
 *            while blanked is a direct draw, at once. The picture of a frame
 *            shows the uploads of the NMI that began it, so the uploads a
 *            frame end hands over apply at the next frame end
 *   unknown  every slot is unknown after nw_edits_forget (power-on, a state
 *            without this model, the watch turned on), a change of land,
 *            leaving the lands and the start of each blank (the nametables
 *            may be cleared there, $C203). A decode of the row scroll ($E9)
 *            binds its slot to the screen it draws (the camera's, or the
 *            half of the one beside it), and unbinds it when it is neither.
 *            An unknown slot adds nothing: its world block
 *            shows the level data. A full list of pending decodes or edits
 *            (NW_EDIT_PENDING) makes every slot unknown too
 *   lookup   world (row, page) -> screen index row * stride + page; the
 *            slots of the page's parity bound to that index give their edits
 */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "native/native_wide_world.h"

#ifdef __cplusplus
extern "C" {
#endif

#define NW_EDIT_SLOTS   128
#define NW_EDIT_PENDING 64

typedef struct {
    uint8_t bound;       /* 1: shows screen index `screen` */
    uint8_t screen;      /* screen index ($24) of the block it shows */
    uint8_t edited;      /* bit q: quadrant q (bit 0 right, bit 1 lower) holds an edit */
    uint8_t tiles[4][4]; /* by quadrant: top-left, top-right, bottom-left, bottom-right */
    uint8_t palette[4];  /* by quadrant */
} NwEditSlot;

typedef struct {
    uint8_t bind; /* decode: 1 bind slot to screen, 0 unbind it; edit: unused */
    uint8_t slot, screen, quadrant;
    uint8_t tiles[4];
    uint8_t palette;
} NwEditEvent;

typedef struct {
    uint32_t decodes, unbinds, edits, edits_unbound, edits_wrapped, forgets, overflows;
} NwEditStats;

typedef struct {
    NwEditSlot slot[NW_EDIT_SLOTS];
    NwEditEvent decode[NW_EDIT_PENDING], staged_decode[NW_EDIT_PENDING];
    NwEditEvent edit[NW_EDIT_PENDING], staged_edit[NW_EDIT_PENDING];
    uint8_t decodes, staged_decodes, edits, staged_edits;
    uint8_t land;  /* the land the slots belong to; 0xFF none */
    uint8_t blank; /* a blank started and has not ended */
    NwEditStats stats;
} NwEdits;

/* Every slot unknown, nothing pending. */
void nw_edits_forget(NwEdits *e);

/* The block decoder is about to decode block $26 of the screen at ($22) into
 * the slot of page parity $2C (game: the RAM the routine works on). */
void nw_edits_decoding(NwEdits *e, const NwGame *game);

/* The tile edit queued metatile[0-3] (tiles) and metatile[4] (attribute
 * byte) at world X page:x, Y y. */
void nw_edits_edited(NwEdits *e, const NwGame *game, uint8_t x, uint8_t page, uint8_t y, const uint8_t metatile[5]);

/* After each machine frame, before its picture is composed (game: the RAM
 * after the frame). */
void nw_edits_frame_end(NwEdits *e, const NwGame *game);

/* Puts the edits of map cell (row, page) into its decoded nametable
 * (nw_world_page). Returns the number of quadrants written. */
int nw_edits_overlay(const NwEdits *e, const NwGame *game, int row, int page, uint8_t nametable[0x400]);

/* Bit c: 16-pixel column c of map cell (row, page) holds an edited
 * quadrant, so its collision may differ from the level data's. */
uint16_t nw_edits_columns(const NwEdits *e, const NwGame *game, int row, int page);

/* The model as bytes, for a save state: the size needed when out is NULL or
 * cap is too small (nothing written). */
size_t nw_edits_save(const NwEdits *e, uint8_t *out, size_t cap);
/* False, and every slot unknown, when the bytes are not a saved model of
 * this build. */
bool nw_edits_load(NwEdits *e, const uint8_t *in, size_t size);

#ifdef __cplusplus
}
#endif
