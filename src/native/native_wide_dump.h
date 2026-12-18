/*
 * native_wide_dump.h - ducktales_native's offline Hor+ render
 * (native/native_wide_dump.c has the options and the files).
 */
#pragma once
#include "native/native_wide_plan.h"
#include "native/native_wide_residents.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

#define NW_DUMP_MAX_WINDOWS 8

typedef struct {
    int windows;
    int w[NW_DUMP_MAX_WINDOWS], h[NW_DUMP_MAX_WINDOWS];
    NwPlan plan[NW_DUMP_MAX_WINDOWS];
    long frames[64];
    int frame_count;
    long range_first, range_last;
    const char *out_dir, *canvas_dir, *log_path;
    FILE *log;
    const char *band_log_path, *band_out; /* --wide-band-log, --wide-band-out (native_wide_band.h) */
    FILE *band_log;
    bool no_edits;         /* --wide-edits off */
    bool actors;           /* --wide-actors on */
    bool hud_guest;        /* --wide-hud off */
    int hud_mode;          /* --wide-hud original|compact|hidden (NwHudMode) */
    bool hud_time_off;     /* the plates without TIME (the run's Infinite time; NwFrame.hud_time_off) */
    bool band_fill;        /* --wide-band-fill on */
    bool band_sprites_off; /* --wide-band-sprites off */
    bool classic;          /* --wide-continuity off */
    bool edge_off;         /* --wide-edge off */
    NwResidentsEdge edge;  /* the first window size's last frame, for the resident pool */
} NwDump;

/* argv[*i] is a --wide-* option: take it (and its value) and return true. */
bool nw_dump_arg(NwDump *dump, int argc, char **argv, int *i);
/* Plan every window size and open the log. False: report and stop. */
bool nw_dump_open(NwDump *dump);
/* After the frame ran: compose and write what was asked for. */
bool nw_dump_frame(NwDump *dump, long frame);
void nw_dump_close(NwDump *dump);
/* The resident pool's sprites the next frame's picture draws with the
 * actors (native_wide.h, NwFrame.residents); the first `exits` are live
 * slots off the page (NwFrame.exit_count); `band` more after the n are
 * deleted in the HUD band (NwFrame.band_count). */
void nw_dump_set_residents(const NwActorSprite *list, int n, int exits, int band);

#ifdef __cplusplus
}
#endif
