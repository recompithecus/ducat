/*
 * native_wide_survey.h - spike: the per-kind survey for the Hor+ resident
 * pool (native/native_wide_survey.c, docs/WIDESCREEN.md "Resident kind
 * survey"). Offline only (ducktales_native --wide-residents-survey FILE);
 * writes nothing to the machine. Owns no setting.
 *
 * After each frame in a land, every live slot that holds a land record is
 * stepped in isolated calls (native_wide_step.h) on the RAM of that frame's
 * end, as a resident is stepped, and the result is compared with the game's
 * slot after the next frame:
 *
 *   real      the real camera and the machine's collision: all 32 bytes
 *   margin    the camera moved so the slot is on its page and the level
 *             data's collision, as a resident runs: all bytes but the
 *             screen X and $0600 bit 7, on frames the slot is on the page
 *             before and after
 *   player    the margin step again with Scrooge 1,024 pixels away: a
 *             different result means the handler reads Scrooge
 *   lone      the margin step again with every other slot not live: a
 *             different result means the handler reads other slots
 *
 * and the handler's writes outside the slot, the slots it makes live
 * (children) and its own removal are counted. The game's own spawns and
 * removals are counted by side (left or right half of the page at a spawn;
 * on the page, left or right of it at a removal) and by who removed it.
 * At each land the record census lists the land's record kinds. FILE gets
 * the events; the per-kind table goes to it and to stdout at the end.
 */
#pragma once
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

bool nw_survey_open(const char *path);
/* After frame `frame`, before the pool writes anything: the game's slots
 * against the predictions made after the frame before. */
void nw_survey_observe(long frame);
/* After frame `frame`, after the pool: the predictions for the next frame. */
void nw_survey_predict(long frame);
void nw_survey_close(void);

#ifdef __cplusplus
}
#endif
