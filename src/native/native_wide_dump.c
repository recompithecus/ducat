/*
 * native_wide_dump.c - ducktales_native's offline Hor+ render
 * (native/native_wide_dump.h): after each frame, the guest picture through
 * the native renderer (native_present.c), the Hor+ picture for every window
 * size asked for (native_wide.h), and the files:
 *
 *   --wide-window WxH       a drawable size (repeatable, up to 8)
 *   --wide-frames F,F,...   frames whose window pictures are written to
 *   --wide-out DIR          DIR/<W>x<H>-<frame>-wide.png and -native.png (the
 *                           normal picture at the same scale, to compare)
 *   --wide-range A:B        frames whose game-pixel pictures (first window
 *   --wide-canvas-out DIR   size) are written as DIR/<frame>.png, for a video
 *   --wide-log FILE         one line per frame and window size:
 *       <frame> <W>x<H> wide=0|1 [why="..."] [menu=1] [title=1 fade=<level>] view=<x> world=<x> guest=<col>
 *       room=<row>:<first page>-<last page> seam=<differ>/<checked>
 *       edits=<quadrants drawn from the tile edit model>
 *       hud=<docked|whole|guest|none> band=<gameplay>/<covered>
 *       (menu=1: a menu frame, its margins the screen's border,
 *       native_wide_menu.h; title=1: the title's picture at that fade
 *       level, native_wide_title.h)
 *       (native_wide_hud.h: where the HUD went, the band pixels kept with
 *       the guest frame and the HUD pixels drawn from its own render)
 *   and at the end, on stdout, the model's counts (native_wide_edits.h):
 *       wide edits: decodes= unbinds= edits= unbound= wrapped= forgets= overflows=
 *   --wide-band-log FILE    the HUD band coverage measure, one line per frame
 *   --wide-band-out DIR     and window size; HUD-less media of --wide-frames
 *                           (native_wide_band.h)
 *   --wide-edits off        draw the level data alone (the spike's picture),
 *                           without the tile edit model, to compare
 *   --wide-hud off          keep the HUD with the guest frame (the picture
 *                           before the HUD band was parted), to compare
 *   --wide-hud original|compact|hidden
 *                           the HUD setting (native_wide_plates.h): original
 *                           (= on) is the docked HUD; compact and hidden fill
 *                           the band and draw the HUD's plates, hidden as
 *                           its reveal model (native_wide_reveal.h, stepped
 *                           after every frame) says. The pictures then hold
 *                           the layout's rows above the picture, and each log
 *                           line ends with the fill fields and
 *       plates=<p purse, c clock, - none> platepx=<pixels drawn>
 *       pad=<rows above the picture>
 *   --wide-band-fill on     the HUD band shows the world instead of the HUD,
 *                           and the object sprites the builder deletes there
 *                           are drawn (native_wide_fill.h); each log line
 *                           then ends with
 *       fill=<none|row|scroll>:<world Y of line 0> data=<band pixels from the
 *       level data> black=<without data> kept=<guest gameplay pixels kept>
 *       split=<pixels of the split line that showed the HUD>
 *       scroll=<differ>/<checked>/<no decode> (a row scroll's mapping)
 *       bandobj=<objects with deleted band sprites> bandspr=<their sprites>
 *       bandpx=<pixels drawn> found=<of them in the shown OAM: 0>
 *       peers=<their other sprites in the OAM>/<kept by the builder>
 *       slots=<slot:kind:record,...>
 *   --wide-band-sprites off with --wide-band-fill on: measure the band's deleted
 *                           sprites but do not draw them, to compare
 *   --wide-continuity off   the picture before continuity (docs/WIDESCREEN.md
 *                           "Continuity"): only gameplay frames of two
 *                           segments are wide, and pause and a land's entry
 *                           keep Original's band, to compare. With it on (the
 *                           default) each log line ends with
 *       kind=<none|play|entry|rows|pan|arena> [flat=1: the guest frame is one
 *       colour] [pause=plates: the pause screen's plates] [message=plates:
 *       a message's plates] [edge=<pixels the edge fill drew beside a narrow
 *       room>]
 *   --wide-edge off         no edge fill (native_wide_edge.h): black beside a
 *                           room narrower than the picture, as before, to
 *                           compare
 *   --wide-actors on        draw the live objects in the margins
 *                           (native_wide_actors.h), from the RAM after the
 *                           frame before; each log line then ends with
 *       actors=<sprite pixels in the margins> check=<in OAM>/<guest sprites>
 *       and, with the resident pool (native_wide_residents.h),
 *       residents=<sprites listed> over=<their pixels in the guest's columns>
 *       exits=<listed sprites of handed slots off the page> found=<of them
 *       in the shown OAM: 0, the guest did not draw them>
 *
 * It reads the machine and writes files only: the run's RAM, cycles and
 * hashes are the same with and without it. With a window size the tile edit
 * watch is on (native_wide_watch.h) unless --wide-edits off; --save-state
 * then carries its model, and a state loaded without one (--load-state)
 * starts it with every slot unknown.
 */
#include "native/native_wide_dump.h"

#include "native/native_cycle.h"
#include "native/native_present.h"
#include "native/native_runtime.h"
#include "native/native_wide.h"
#include "native/native_wide_band.h"
#include "native/native_wide_reveal.h"
#include "native/native_wide_watch.h"

#include "game/ducktales_symbols.h"

#include "cyc_core.h"
#include "cyc_png.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_FRAMES_LISTED 64

static NvVideo s_video;
static uint8_t s_prev_ram[0x800];
static long s_prev_frame = -2;
static NwActorSprite s_residents[NW_ACTOR_SPRITES_MAX];
static int s_resident_count, s_exit_count, s_band_count;
static NwReveal s_reveal;

static bool parse_size(const char *s, int *w, int *h)
{
    return sscanf(s, "%dx%d", w, h) == 2 && *w > 0 && *h > 0 && *w <= 16384 && *h <= 16384;
}

bool nw_dump_arg(NwDump *d, int argc, char **argv, int *i)
{
    const char *a = argv[*i];
    if (*i + 1 >= argc) {
        return false;
    }
    const char *v = argv[*i + 1];
    if (!strcmp(a, "--wide-window") && d->windows < NW_DUMP_MAX_WINDOWS) {
        if (!parse_size(v, &d->w[d->windows], &d->h[d->windows])) {
            return false;
        }
        d->windows++;
    } else if (!strcmp(a, "--wide-frames")) {
        for (const char *p = v; *p && d->frame_count < MAX_FRAMES_LISTED;) {
            d->frames[d->frame_count++] = strtol(p, (char **)&p, 10);
            if (*p == ',') {
                p++;
            }
        }
    } else if (!strcmp(a, "--wide-out")) {
        d->out_dir = v;
    } else if (!strcmp(a, "--wide-canvas-out")) {
        d->canvas_dir = v;
    } else if (!strcmp(a, "--wide-range")) {
        if (sscanf(v, "%ld:%ld", &d->range_first, &d->range_last) != 2) {
            return false;
        }
    } else if (!strcmp(a, "--wide-log")) {
        d->log_path = v;
    } else if (!strcmp(a, "--wide-band-log")) {
        d->band_log_path = v;
    } else if (!strcmp(a, "--wide-band-out")) {
        d->band_out = v;
    } else if (!strcmp(a, "--wide-edits") && (!strcmp(v, "on") || !strcmp(v, "off"))) {
        d->no_edits = !strcmp(v, "off");
    } else if (!strcmp(a, "--wide-hud") && (!strcmp(v, "on") || !strcmp(v, "off"))) {
        d->hud_guest = !strcmp(v, "off");
        d->hud_mode = NW_HUD_MODE_ORIGINAL;
    } else if (!strcmp(a, "--wide-hud") && (!strcmp(v, "original") || !strcmp(v, "compact") || !strcmp(v, "hidden"))) {
        d->hud_guest = false;
        d->hud_mode = v[0] == 'o' ? NW_HUD_MODE_ORIGINAL : v[0] == 'c' ? NW_HUD_MODE_COMPACT : NW_HUD_MODE_HIDDEN;
    } else if (!strcmp(a, "--wide-band-fill") && (!strcmp(v, "on") || !strcmp(v, "off"))) {
        d->band_fill = !strcmp(v, "on");
    } else if (!strcmp(a, "--wide-band-sprites") && (!strcmp(v, "on") || !strcmp(v, "off"))) {
        d->band_sprites_off = !strcmp(v, "off");
    } else if (!strcmp(a, "--wide-actors") && (!strcmp(v, "on") || !strcmp(v, "off"))) {
        d->actors = !strcmp(v, "on");
    } else if (!strcmp(a, "--wide-continuity") && (!strcmp(v, "on") || !strcmp(v, "off"))) {
        d->classic = !strcmp(v, "off");
    } else if (!strcmp(a, "--wide-edge") && (!strcmp(v, "on") || !strcmp(v, "off"))) {
        d->edge_off = !strcmp(v, "off");
    } else {
        return false;
    }
    (*i)++;
    return true;
}

bool nw_dump_open(NwDump *d)
{
    if (!d->windows) {
        return !(d->out_dir || d->canvas_dir || d->log_path || d->frame_count || d->band_log_path || d->band_out);
    }
    for (int k = 0; k < d->windows; k++) {
        NwPlanInput in = { d->w[k], d->h[k], 1, 1 };
        if (!nw_plan(&in, &d->plan[k])) {
            fprintf(stderr, "--wide-window %dx%d: no picture fits\n", d->w[k], d->h[k]);
            return false;
        }
    }
    if (d->log_path && !(d->log = fopen(d->log_path, "w"))) {
        fprintf(stderr, "cannot write %s\n", d->log_path);
        return false;
    }
    if (d->band_log_path && !(d->band_log = fopen(d->band_log_path, "w"))) {
        fprintf(stderr, "cannot write %s\n", d->band_log_path);
        return false;
    }
    nw_watch_enable(!d->no_edits);
    return true;
}

static bool listed(const NwDump *d, long frame)
{
    for (int k = 0; k < d->frame_count; k++) {
        if (d->frames[k] == frame) {
            return true;
        }
    }
    return false;
}

static bool write_window(const NwDump *d, int k, long frame, const char *kind, const uint32_t *picture,
                         const uint32_t *guest, int pad_top)
{
    size_t n = (size_t)d->w[k] * (size_t)d->h[k];
    uint32_t *window = (uint32_t *)malloc(n * sizeof *window);
    if (!window) {
        return false;
    }
    if (picture) {
        NwPlan shown = nw_plan_padded(&d->plan[k], pad_top);
        nw_window(&shown, d->w[k], d->h[k], picture, window);
    } else {
        nw_window_native(&d->plan[k], d->w[k], d->h[k], guest, window);
    }
    char path[1024];
    snprintf(path, sizeof path, "%s/%dx%d-%06ld-%s.png", d->out_dir, d->w[k], d->h[k], frame, kind);
    bool ok = cyc_write_png(path, window, d->w[k], d->h[k]);
    free(window);
    if (!ok) {
        fprintf(stderr, "cannot write %s\n", path);
    }
    return ok;
}

static void fill_fields(FILE *log, const NwFillResult *b)
{
    static const char *const MAP[] = { "none", "row", "scroll" };
    fprintf(log, " fill=%s:%d data=%ld black=%ld kept=%ld split=%d scroll=%ld/%ld/%ld", MAP[b->map], b->w0, b->data,
            b->black, b->kept, b->split_hud, b->scroll_differ, b->scroll_checked, b->scroll_none);
    fprintf(log, " bandobj=%d bandspr=%d bandpx=%ld found=%d peers=%d/%d slots=", b->band_objects, b->band_sprites,
            b->band_pixels, b->band_found, b->peers_matched, b->peers_checked);
    const uint8_t *ram = s_prev_ram;
    const char *sep = "";
    for (int n = 0; n < NW_ACTOR_SLOTS; n++) {
        if ((b->band_slots >> n) & 1) {
            fprintf(log, "%s%d:%02X:%d", sep, n, ram[DT_ROW_KIND + n], ram[DT_ROW_RECORD + n]);
            sep = ",";
        }
    }
    if (!*sep) {
        fputc('-', log);
    }
}

static void log_line(const NwDump *d, int k, long frame, const NwResult *r)
{
    fprintf(d->log, "%ld %dx%d wide=%d", frame, d->w[k], d->h[k], r->wide);
    if (!r->wide && r->why) {
        fprintf(d->log, " why=\"%s\"", r->why);
    }
    if (r->menu) {
        fprintf(d->log, " menu=1");
    }
    if (r->title) {
        fprintf(d->log, " title=1 fade=%d", r->title_fade);
    }
    fprintf(d->log, " view=%d world=%d guest=%d room=%d:%d-%d seam=%ld/%ld edits=%d", r->view_x, r->span.world_x,
            r->span.guest_x, r->room.row, r->room.page_first, r->room.page_last, r->seam_differ, r->seam_checked,
            r->edits_drawn);
    static const char *const HUD[] = { "none", "docked", "whole", "guest", "filled" };
    fprintf(d->log, " hud=%s band=%ld/%ld", HUD[r->hud.state], r->hud.gameplay, r->hud.covered);
    if (r->hud.why) {
        fprintf(d->log, " hud_why=\"%s\"", r->hud.why);
    }
    if (d->actors) {
        fprintf(d->log, " actors=%ld check=%d/%d", r->actor_pixels, r->actor_matched, r->actor_checked);
    }
    if (d->actors && s_resident_count) {
        fprintf(d->log, " residents=%d over=%ld", s_resident_count, r->resident_pixels);
    }
    if (d->actors && s_exit_count) {
        fprintf(d->log, " exits=%d found=%d", s_exit_count, r->exit_found);
    }
    if (r->wide) {
        fprintf(d->log, " bounds=%d-%d", r->bound_left, r->bound_right);
    }
    if (d->band_fill || d->hud_mode != NW_HUD_MODE_ORIGINAL) {
        fill_fields(d->log, &r->fill);
    }
    if (d->hud_mode != NW_HUD_MODE_ORIGINAL) {
        fprintf(d->log, " plates=%s%s%s platepx=%ld pad=%d", r->plates & NW_PLATE_BIT(NW_PLATE_PURSE) ? "p" : "",
                r->plates & NW_PLATE_BIT(NW_PLATE_CLOCK) ? "c" : "", r->plates ? "" : "-", r->plate_pixels, r->pad_top);
    }
    if (!d->classic) {
        static const char *const KIND[] = { "none", "play", "entry", "rows", "pan", "arena" };
        fprintf(d->log, " kind=%s%s%s%s", KIND[r->kind], r->flat ? " flat=1" : "",
                r->pause_plates ? " pause=plates" : "", r->message_plates ? " message=plates" : "");
        if (r->edge_pixels) {
            fprintf(d->log, " edge=%ld", r->edge_pixels);
        }
    }
    fputc('\n', d->log);
}

bool nw_dump_frame(NwDump *d, long frame)
{
    if (!d->windows) {
        return true;
    }
    nw_watch_frame_end();
    native_present_frame(native_last_frame());
    nv_cycle_fill(&s_video);
    size_t prg_size = 0;
    const uint8_t *prg = native_prg(&prg_size);
    NwGame before = { s_prev_ram, prg, prg_size };
    bool actors = d->actors && s_prev_frame == frame - 1;
    bool modes = d->hud_mode != NW_HUD_MODE_ORIGINAL;
    if (s_prev_frame != frame - 1) {
        nw_reveal_reset(&s_reveal);
    }
    nw_reveal_step(&s_reveal, native_cpu_ram());
    NwFrame f = { &s_video,
                  cyc_frame_argb(),
                  { native_cpu_ram(), prg, prg_size },
                  nw_watch_edits(),
                  actors ? &before : NULL,
                  false,
                  d->hud_guest,
                  s_residents,
                  actors ? s_resident_count : 0,
                  actors ? s_exit_count : 0,
                  d->band_fill,
                  (d->band_fill || modes) && s_prev_frame == frame - 1 ? &before : NULL,
                  d->band_sprites_off,
                  d->hud_mode,
                  nw_reveal_plates(&s_reveal, native_cpu_ram(), !d->hud_time_off),
                  NULL,
                  actors ? s_band_count : 0,
                  d->classic,
                  d->hud_time_off,
                  d->edge_off };
    static uint32_t picture[(NW_GUEST_WIDTH + 2 * NW_MAX_MARGIN) * (NW_GUEST_HEIGHT + NW_PLATES_PAD_MAX)];
    bool ok = true;
    for (int k = 0; k < d->windows; k++) {
        NwResult r;
        nw_compose(&f, &d->plan[k], picture, &r);
        if (d->log) {
            log_line(d, k, frame, &r);
        }
        if (d->band_log || (d->band_out && listed(d, frame))) {
            ok = nw_band_frame(&f, &d->plan[k], d->w[k], d->h[k], &r, picture, frame, d->band_log,
                               d->band_out && listed(d, frame) ? d->band_out : NULL) &&
                 ok;
        }
        if (k == 0) {
            d->edge = (NwResidentsEdge){ nw_result_edges(&r), d->plan[k].picture_w - r.span.guest_x - NW_GUEST_WIDTH,
                                         r.bound_right, r.span.guest_x, r.bound_left };
        }
        if (d->out_dir && listed(d, frame)) {
            ok = write_window(d, k, frame, "wide", picture, NULL, r.pad_top) && ok;
            ok = write_window(d, k, frame, "native", NULL, f.argb, 0) && ok;
        }
        if (k == 0 && d->canvas_dir && frame >= d->range_first && frame <= d->range_last) {
            char path[1024];
            snprintf(path, sizeof path, "%s/%06ld.png", d->canvas_dir, frame);
            ok = cyc_write_png(path, picture, d->plan[k].picture_w, d->plan[k].picture_h + r.pad_top) && ok;
        }
    }
    memcpy(s_prev_ram, native_cpu_ram(), sizeof s_prev_ram);
    s_prev_frame = frame;
    s_resident_count = s_exit_count = s_band_count = 0;
    return ok;
}

void nw_dump_set_residents(const NwActorSprite *list, int n, int exits, int band)
{
    s_resident_count = n < NW_ACTOR_SPRITES_MAX ? n : NW_ACTOR_SPRITES_MAX;
    s_exit_count = exits < s_resident_count ? exits : s_resident_count;
    s_band_count = band < NW_ACTOR_SPRITES_MAX - s_resident_count ? band : NW_ACTOR_SPRITES_MAX - s_resident_count;
    memcpy(s_residents, list, (size_t)(s_resident_count + s_band_count) * sizeof *list);
}

void nw_dump_close(NwDump *d)
{
    const NwEdits *e = nw_watch_edits();
    if (e) {
        const NwEditStats *t = &e->stats;
        printf("wide edits: decodes=%u unbinds=%u edits=%u unbound=%u wrapped=%u forgets=%u overflows=%u\n",
               (unsigned)t->decodes, (unsigned)t->unbinds, (unsigned)t->edits, (unsigned)t->edits_unbound,
               (unsigned)t->edits_wrapped, (unsigned)t->forgets, (unsigned)t->overflows);
    }
    if (d->log) {
        fclose(d->log);
        d->log = NULL;
    }
    if (d->band_log) {
        fclose(d->band_log);
        d->band_log = NULL;
    }
}
