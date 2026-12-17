/*
 * ducktales_pogo.h - Easy pogo, the EasyPogo enhancement (game/enhancements.h).
 *
 * On the NES a pogo starts in the air only with B and Down held (docs/PLAYER.md
 * "Pogo"). With Easy pogo, B alone counts as B and Down in the air: the air
 * pose takes the pogo with B held, and a landing bounces with B held. The
 * push pose is left alone, so B in the push pose still swings the cane (golf),
 * on the ground and in the air. On the ground nothing changes.
 *
 * Two [[mod_function_hook]] sites (config/game.toml, evidence in
 * ducktales_symbols.h) change the register the original tests, and only while
 * Easy pogo is on; off, both are disabled and the machine runs the original.
 * The decompiled air pose and landing (src/decomp/player/) take the same rule
 * while the C replaces the original (dc_replacing()). In check mode's
 * isolated call the sites change nothing, as for the tunables (ducktales/tune.h).
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

void dt_pogo_set_easy(bool on);
bool dt_pogo_easy(void);
/* Frames a site changed what the original tests, since start. */
uint64_t dt_pogo_applied(void);

#ifdef __cplusplus
}
#endif
