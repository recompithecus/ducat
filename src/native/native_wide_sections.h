/*
 * native_wide_sections.h - the Hor+ sections a save state carries after the
 * machine (native/native_wide_sections.c), for the window's F8/F9
 * (native_window.c) and ducktales_native's --save-state/--load-state
 * (native_main.c). In this order, each only while its owner runs:
 *
 *   DTNWIDE1   the tile edit model (native_wide_watch.h), while the watch is on
 *   DTNWRES2   the resident pool (native_wide_residents.h), while it runs
 *   DTNWOBJ1   Widescreen actors' window and spawner (native_wide_objects.h),
 *              while it is on
 *
 * A state with none is the machine alone, as before Widescreen. Loading
 * restores each section whose owner runs and forgets the others' state.
 * Owns no setting.
 */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The bytes after the machine: the size needed; written when out holds it. */
size_t nw_sections_save(uint8_t *out, size_t cap);
/* Whether the bytes after a state's machine are nothing, or the sections
 * above in their order, each whole. */
bool nw_sections_fit(const uint8_t *in, size_t size);
/* After the machine was loaded: restore or forget each owner's state. */
void nw_sections_load(const uint8_t *in, size_t size);

#ifdef __cplusplus
}
#endif
