/*
 * wide.h - Widescreen actors in the game's own code: the object window the
 * spawner, the builder and the distance tests use, widened from the guest's
 * 256 columns to the Hor+ picture the window shows (decomp/wide.c,
 * docs/WIDESCREEN.md "Actors at the picture's edge"). Owns no setting: the
 * native layer turns it on and gives it the picture's edges
 * (native_wide_objects.h).
 *
 *   window   the world columns L..R the picture showed at its last wide
 *            frame, placed at the camera now: L = camera - left margin,
 *            R = camera + 255 + right margin, each cut at the picture's
 *            room bound. Active only while on, in a land (not a boss fight,
 *            not a camera moved by a script) and with edges of the same
 *            land and map row. Off, or not active, every routine below
 *            does what the original does
 *   spawner  Spawn_Update spawns the land's records as they enter L..R
 *            and passes them as they leave it (spawn.c); a timed object
 *            enters at the window's edge instead of the camera's
 *   builder  an object off the camera's page but inside L..R keeps $0600
 *            bit 7 (so its handler keeps it, and it touches and is touched)
 *            and its animation runs; the builder puts none of its sprites
 *            in the OAM (the window draws it). It is deleted $40 past the
 *            window, as the original deletes $40 past the page
 *   distance the X distances of the contact and distance tests saturate at
 *            255 instead of keeping the low byte: in a window wider than
 *            256 an object 256 + n pixels away would otherwise test as n
 *   collision a probe of a 32x32 block the game does not hold in $0580
 *            reads the level data's class (Wide_SetCollision). A block
 *            that overlaps the camera's 256 columns is always the game's:
 *            the console shows it, so $0580 holds it with every edit
 *   records  a record of a kind the window keeps native (its spawn edits
 *            the nametables, or a boss, whose arena code runs from its
 *            first step) waits until the guest's 256 columns reach it;
 *            a record that finds no free slot waits until one frees. Both
 *            wait in a list of WIDE_WAIT_MAX, in force while they are in
 *            L..R
 *   parking  the game has 15 object slots and a picture twice as wide
 *            needs more. A record that finds no free slot takes the slot
 *            of a record object outside the guest's columns: a hidden one
 *            (status bit 4: it draws nothing) first, the farthest from
 *            Scrooge, else a visible one on the side the camera moves away
 *            from and farther from him than the record by 32 pixels, so the
 *            slots go to the objects nearest him.
 *            Kinds that write other slots ($07, $12, $1C, $26) are never
 *            parked. Its 32 slot bytes are kept, unchanged, until a slot is
 *            free and it is near the guest's columns or two slots are free;
 *            it leaves the list when the window leaves it ($40 past L..R),
 *            as the builder would cull it. A parked record is not spawned
 *            again. The window draws a parked object where it waits (it is
 *            not stepped meanwhile)
 */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    bool wide;         /* the last picture was wide */
    int margin_left;   /* picture columns left of the guest's */
    int margin_right;  /* picture columns right of the guest's 256 */
    int bound_left;    /* world column the picture starts at */
    int bound_right;   /* world column the picture ends at (exclusive) */
    uint8_t land, row; /* $F6 and $F1 when the picture was composed */
} WideEdges;

#define WIDE_WAIT_MAX 16
#define WIDE_PARK_MAX 8
#define WIDE_FIELDS   32 /* bytes of one object slot ($0600-$07FF, stride 16) */

typedef struct {
    uint32_t spawns, waits, wait_spawns, wait_drops, full, kept, culled, saturated, probes_level;
    uint32_t parks, unparks, park_drops, park_none;
} WideStats;

void Wide_Enable(bool on);
bool Wide_Enabled(void);
/* The edges of the picture just composed; a frame that is not wide keeps the
 * last wide one's within the same land and row. */
void Wide_SetEdges(const WideEdges *e);
/* The window is in force now (on, edges, in play). */
bool Wide_Active(void);
/* Edges of a wide picture are known for the land and row in gRam (on or not:
 * the log measures the picture with the option off too). */
bool Wide_HasEdges(void);
/* Edges of a wide picture are held (any land and row). */
bool Wide_EdgesHeld(void);
/* L and R as world columns, at the camera now. */
void Wide_Window(uint16_t *left, uint16_t *right);
/* |a - b|: saturated at 255 while active, the low byte otherwise. */
uint8_t Wide_DistanceX(uint16_t a, uint16_t b);

/* The builder's test for a world object off the camera's page at world X:
 * 1 keep it (bit 7, animate, no sprites), 0 not active (the original's
 * rule), -1 delete it, -2 clear bit 7 (the original's off-page path). */
int Wide_OffPage(uint16_t world_x);

/* The collision byte of cell (page parity, block row * 8 + column) for a
 * probe at world page; *byte is the game's $0580 byte on entry. */
typedef bool (*WideCollisionFn)(uint8_t page, uint8_t cell, uint8_t *byte);
void Wide_SetCollision(WideCollisionFn fn);
uint8_t Wide_Collision(uint8_t page, uint8_t cell, uint8_t game_byte);
/* Whether the 32x32 block of cell at world page overlaps the camera's 256
 * columns (the game holds it there). */
bool Wide_InGuest(uint8_t page, uint8_t cell);

/* ---- the spawner's state (spawn.c) ---- */
typedef struct {
    uint16_t left, right; /* the window the last update used */
    uint8_t index_left, index_right, first, land, row, valid;
    uint8_t wait[WIDE_WAIT_MAX]; /* records waiting for a slot or the guest's columns */
    uint8_t waits;
    uint8_t park[WIDE_PARK_MAX][WIDE_FIELDS]; /* parked slots' bytes, by field */
    uint8_t parks;
} WideSpawner;

WideSpawner *Wide_Spawner(void);
/* Whether a record of this kind spawns only in the guest's columns: a hidden
 * block or dropper, or a boss. */
bool Wide_KindNative(uint8_t kind, uint8_t status);
/* The five land bosses ($26, $28, $29, $2A, $2E). */
bool Wide_KindBoss(uint8_t kind);

WideStats *Wide_Stats(void);
/* The state a save state carries: edges, spawner, on. */
size_t Wide_Save(uint8_t *out, size_t cap);
bool Wide_Load(const uint8_t *in, size_t size);
void Wide_Forget(void);

#ifdef __cplusplus
}
#endif
