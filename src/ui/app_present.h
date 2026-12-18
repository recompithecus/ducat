/*
 * app_present.h - how the window shows the machine's picture (window builds
 * only, DUCKTALES_WINDOW). docs/PRESENTATION.md has the measurements behind
 * each choice.
 *
 *   frame pacing   Auto, VSync or Steady: resolved at launch into the host's
 *                  [Display] VSync; with VSync off the window holds each
 *                  picture to an even period (NESRecomp's steady hold)
 *   HUD split      the line on which the game switches from the HUD to the
 *                  playfield, and the split sprite, drawn as the backdrop
 *   overscan       8 lines at the top and bottom, or 8 pixels on every edge
 *   pixels         nearest, sharp (area) or smooth (bilinear) scaling
 *   pixel aspect   square, or 8:7 as an NTSC television shows it
 *   widescreen     [Game] Widescreen (off by default), or --widescreen for
 *                  one run: the native player shows the room around the
 *                  guest frame when the window is wider (docs/WIDESCREEN.md,
 *                  native/native_wide_window.h); this file only keeps the
 *                  choice and the guest frame it starts from
 *   widescreen     [Game] WidescreenActors (off by default), or
 *   actors         --widescreen-actors for one run: a sub-setting of
 *                  Widescreen, in force only while Widescreen is. The
 *                  window runs the resident pool at the picture's edges
 *                  (native/native_wide_window_actors.h). Unlike the rest of
 *                  this file it changes the game: objects of the proven
 *                  kinds start in the margins and enter the game early
 *   HUD mode       [Game] HudMode = original (default), compact or hidden, or
 *                  --hud for one run: how the HUD sits over a wide picture
 *                  (docs/WIDESCREEN.md "HUD modes", native/native_wide_plates.h).
 *                  In force only while Widescreen is; Original is the docked
 *                  HUD band, Compact and Hidden show the level in the band
 *                  with the game's own boxes as plates
 *
 * Everything here works on the picture CycHostExtras.present hands the
 * window, after cyc_render_present (and any compositor the game installed),
 * never on the machine, its picture, its hashes or its frame logs.
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    APP_PACING_AUTO,
    APP_PACING_VSYNC,
    APP_PACING_STEADY,
    APP_PACING_COUNT
} AppPacing;

typedef enum {
    APP_PIXELS_NEAREST,
    APP_PIXELS_SHARP,
    APP_PIXELS_SMOOTH,
    APP_PIXELS_COUNT
} AppPixels;

typedef enum {
    APP_ASPECT_SQUARE,
    APP_ASPECT_8_7,
    APP_ASPECT_COUNT
} AppAspect;

typedef enum {
    APP_HUD_ORIGINAL,
    APP_HUD_COMPACT,
    APP_HUD_HIDDEN,
    APP_HUD_COUNT
} AppHudMode;

typedef enum {
    APP_OVERSCAN_OFF,
    APP_OVERSCAN_TOP_BOTTOM,
    APP_OVERSCAN_ALL,
    APP_OVERSCAN_COUNT
} AppOverscan;

typedef struct {
    int pacing;            /* AppPacing; applies at the next launch */
    int clean_split;       /* bool */
    int overscan;          /* AppOverscan */
    int pixels;            /* AppPixels */
    int aspect;            /* AppAspect */
    int widescreen;        /* bool: saved choice; app_present_widescreen() is the one in force */
    int widescreen_actors; /* bool: saved choice; app_present_widescreen_actors() is the one in force */
    int hud_mode;          /* AppHudMode: saved choice; app_present_hud_mode() is the one in force */
    int art_fit;           /* NwArtFit (native/native_wide_plan.h): saved choice; app_present_art_fit() is the
                              one in force */
} AppPresentation;

void app_present_get(AppPresentation *out);
void app_present_set(const AppPresentation *p);

/* config.ini [Game]: true if the key is one of ours. */
bool app_present_load(const char *key, const char *value);
void app_present_write(FILE *f);

/* The host's [Display] VSync for a pacing: Auto turns it on for a display of
 * up to 70 Hz (or an unknown rate, 0) and off, with the steady hold, above. */
bool app_present_vsync_for(int pacing, int refresh_hz);

/* The picture at 1x after the overscan crop and the pixel aspect: the window
 * size is a multiple of it. */
void app_present_base_size(int *w, int *h);

/* The picture for a drawable of out_w x out_h (0 x 0 before the window
 * exists). NULL keeps the host's own picture. *exact is set when the picture
 * is already at drawable resolution, to be drawn 1:1. */
const uint32_t *app_present_picture(int out_w, int out_h, bool integer_scale, int *w, int *h, bool *exact);

/* Widescreen in force: a --widescreen value for this run, else the saved
 * [Game] Widescreen. */
bool app_present_widescreen(void);
/* --widescreen on|off: this run only (-1 clears); config.ini keeps the saved
 * choice. A change in the menu replaces it. */
void app_present_override_widescreen(int on);
/* The WidescreenActors choice: a --widescreen-actors value for this run,
 * else the saved [Game] WidescreenActors, whatever Widescreen is. */
bool app_present_widescreen_actors_choice(void);
/* Actors in force: Widescreen in force and the WidescreenActors choice on. */
bool app_present_widescreen_actors(void);
/* --widescreen-actors on|off: this run only (-1 clears), as
 * app_present_override_widescreen. */
void app_present_override_widescreen_actors(int on);
/* The HUD mode (AppHudMode): a --hud value for this run, else the saved
 * [Game] HudMode. It applies while Widescreen is in force. */
int app_present_hud_mode(void);
const char *app_present_hud_mode_name(void);
/* original, compact or hidden into *mode; false for another name. */
bool app_present_parse_hud_mode(const char *name, int *mode);
/* --hud: this run only (-1 clears), as app_present_override_widescreen. */
void app_present_override_hud_mode(int mode);

/* What 1.5x art does with Widescreen where its pixels are an odd number of
 * window pixels (docs/MODS.md "Denser art"): an --art-fit value for this
 * run, else the saved [Game] ArtFit = fill (default), whole or nearest. */
int app_present_art_fit(void);
/* fill, whole or nearest into *fit; false for another name. */
bool app_present_parse_art_fit(const char *name, int *fit);
/* --art-fit: this run only (-1 clears), as app_present_override_widescreen. */
void app_present_override_art_fit(int fit);

/* The guest frame (256x240) as the window would show it before the crop and
 * scaling: cyc_render_present with the clean HUD split when it is on. */
const uint32_t *app_present_guest(void);

#ifdef __cplusplus
}
#endif
