/*
 * dt_mods_internal.h - what DuckTales' mods files share: the sound
 * replacements' loader (dt_mods_audio.c), the game's description for the
 * core (dt_mods_script.c), the palettes the loaded mods use (dt_mods.c,
 * painted by dt_mods_picture.c) and the sprite replacements' table
 * (dt_mods_sprites.c).
 */
#pragma once
#include "mods/app_mods.h"
#include "mods/core/fm_mods.h"
#include "mods/nes/fm_nes.h"

#define LANDS 5

/* The palettes loaded (dt_mods.c), and the one used for each land and,
 * at LANDS, everywhere else: the first mod's that has one wins. */
extern int dt_mods_palette_count;
extern const uint32_t *dt_mods_palette_for[LANDS + 1];

/* The density a tiles or sprites folder declares: name begins with base
 * ("tiles" or "sprites"), then nothing (APP_ART_1X), "@1.5x" or "@2x", then
 * '/'. 0 when it does not; *rest is what follows the '/'. */
int dt_mods_art_folder(const char *name, const char *base, const char **rest);
/* A sprite file's name (sprites/<kind>/<frame>_<x>_<y>[_flip].png, or the
 * same under sprites@1.5x/ or sprites@2x/) as its key and its density. */
bool dt_mods_sprite_key(const char *name, uint8_t *kind, uint8_t *frame, bool *flip, int *ax, int *ay, int *density);
/* Takes art->argb; false (and frees it) when the key is taken or memory is short. */
bool dt_mods_sprite_insert(uint8_t kind, uint8_t frame, bool flip, const AppModsSprite *art);
int dt_mods_sprite_count(void);
/* --mods-dump also writes object frames under dir/sprites. */
bool dt_mods_sprites_dump_to(const char *dir);

/* Denser art (dt_mods_art.c): art of this density is about to be used.
 * False when art of another density above 1x is in use already. */
bool dt_mods_art_loaded(int density);
/* The 256x240 table of the guest picture's denser tiles
 * (app_mods_video_apply fills it), NULL at APP_ART_1X. */
AppModsArt *dt_mods_art_tiles(void);
/* The entry of a background pixel that shows color: row and column (0-7) of
 * the denser tile art. */
AppModsArt dt_mods_art_tile(const FmNesTile *art, int row, int column, uint32_t color);

/* Tells the core about this game and its scripts, once (dt_mods_script.c). */
void dt_mods_configure(void);

/* Forgets every replacement. */
void mods_audio_clear(void);
/* The effect priorities and channel masks from the sound driver's table in
 * the player's PRG (docs/AUDIO.md "Sound table and headers"). */
void mods_audio_read_driver(const uint8_t *prg, size_t size);
/* A replacement for music (or an effect) id; takes file (malloc'd). The
 * first one added for an id wins (mods are added top first). */
bool mods_audio_add(bool music, int id, uint8_t *file, size_t size, char *err, size_t cap);
/* An id already has a replacement. */
bool mods_audio_has(bool music, int id);
