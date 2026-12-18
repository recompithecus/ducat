/*
 * native_wide_window_actors.h - Widescreen actors in the player's window
 * (native/native_wide_window_actors.c, docs/WIDESCREEN.md "Window actors" and
 * "Actors at the picture's edge"): every object kind at the edges of the
 * Hor+ picture the window shows, as the game's own objects
 * (native_wide_objects.h), and the live objects in the margins. The window
 * (native_window.c) runs it while [Game] WidescreenActors is in force
 * (ui/app_present.h). Owns no setting.
 *
 *   before   nw_window_actors_before_frame before each machine frame keeps
 *            the RAM the next picture's live objects are drawn from (the
 *            shown OAM is built from the frame before), and the list of the
 *            crossing and parked objects of that RAM
 *   after    nw_window_actors_after_frame after each machine frame, shown or
 *            not (the menu's frames and fast-forward included): this frame's
 *            picture is composed for the drawable's size now, and its edges
 *            go to the game's window for the next step. So the window
 *            follows the picture the window shows, and a resize moves the
 *            edges from the next frame. A drawable with no game pixel
 *            (minimised) has no edge: the last wide picture's are kept
 *   states   nw_window_actors_loaded after F9 loaded a state (its section,
 *            native_wide_sections.h): the next picture's list is made from
 *            the loaded RAM
 *   off      turning it off (the setting, or Widescreen) forgets the
 *            window's state; objects already in slots stay the game's
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

void nw_window_actors_enable(bool on);
bool nw_window_actors_on(void);
void nw_window_actors_before_frame(void);
/* true: the objects' edges are the shown picture's, also when denser art
 * makes it wider than the window's picture without it (to measure; the
 * machine then depends on the art's density). */
void nw_window_actors_shown_edges(bool on);

/* guest and hud_records as nw_window_frame (native_wide_window.h). */
void nw_window_actors_after_frame(int drawable_w, int drawable_h, int aspect_num, int aspect_den, const uint32_t *guest,
                                  bool hud_records);
void nw_window_actors_loaded(void);
/* One line on stdout with the pool's counts, when it ran this session. */
void nw_window_actors_report(void);

#ifdef __cplusplus
}
#endif
