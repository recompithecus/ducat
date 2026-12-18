/*
 * native_wide.c - the Hor+ picture (native/native_wide.h): the guest frame
 * in a wider room drawn from the level data. Read-only on the machine: it
 * takes the frame's video state, its picture and its RAM, and changes none
 * of them. Owns no setting.
 */
#include "native/native_wide.h"

#include "native/native_wide_edge.h"
#include "native/native_wide_menu.h"
#include "native/native_wide_title.h"

#include "game/ducktales_symbols.h"
#include "native/native_wide_rows.h"

#include <string.h>

#define BLACK         0xFF000000u
#define WORLD_PAGES   8
#define MAX_PICTURE_W (NW_GUEST_WIDTH + 2 * NW_MAX_MARGIN)

static NvVideo s_page_video;
static uint16_t s_page_index[NV_WIDTH * NV_HEIGHT];
static uint8_t s_page_opaque[NV_WIDTH * NV_HEIGHT];
static uint8_t s_strip_opaque[MAX_PICTURE_W * NV_HEIGHT];
static NwActorSprite s_actors[NW_ACTOR_SPRITES_MAX];
static uint16_t s_guest_bg[NV_WIDTH * NV_HEIGHT];
static uint8_t s_guest_opaque[NV_WIDTH * NV_HEIGHT];
static uint16_t s_guest_index[NV_WIDTH * NV_HEIGHT];
static NvSource s_guest_source[NV_WIDTH * NV_HEIGHT];
static uint32_t s_guest_argb[NV_WIDTH * NV_HEIGHT];
static uint8_t s_guest_under[NV_WIDTH * NV_HEIGHT];
static uint16_t s_over[MAX_PICTURE_W * NV_HEIGHT];
static uint16_t s_strip[MAX_PICTURE_W * NV_HEIGHT];
static uint32_t s_strip_argb[MAX_PICTURE_W * NV_HEIGHT];
static uint8_t s_nametable[0x400];
static uint8_t s_strip_data[MAX_PICTURE_W * NV_HEIGHT];
static uint8_t s_band_under[NV_WIDTH * NV_HEIGHT];
static NwActorSprite s_band[NW_ACTOR_SPRITES_MAX];
static int s_band_count;
static uint8_t s_front[MAX_PICTURE_W * NV_HEIGHT];
static NwHudSource s_source;
static NwPlate s_plates[NW_PLATES];
static int s_fill_top, s_fill_guest_x;
static NvVideo s_split_video;
static NwPausePlate s_pause[NW_PAUSE_PLATES];
static NwEdge s_edge;
static uint8_t s_edge_column[MAX_PICTURE_W];
static NvSource s_page_source[NV_WIDTH * NV_HEIGHT];
static NvSource s_strip_source[MAX_PICTURE_W * NV_HEIGHT];
static uint16_t s_strip_bg[MAX_PICTURE_W * NV_HEIGHT];
static uint8_t s_art_cover[MAX_PICTURE_W * NV_HEIGHT];
static uint32_t s_art_scratch[MAX_PICTURE_W * (NV_HEIGHT + NW_PLATES_PAD_MAX)];
static bool s_art_world, s_art_band;
static int s_art_width;

#define ENTRY_SPLIT 47 /* the HUD split's line in play: the band of a one-segment frame */

static void place_guest(const NwPlan *plan, int guest_x, const uint32_t *argb, uint32_t *picture)
{
    for (int y = 0; y < NV_HEIGHT; y++) {
        for (int x = 0; x < NV_WIDTH; x++) {
            int px = guest_x + x;
            if (px >= 0 && px < plan->picture_w) {
                picture[y * plan->picture_w + px] = argb[y * NV_WIDTH + x];
            }
        }
    }
}

/* The guest frame centred; on black, or on a menu frame
 * (native_wide_menu.h) with the margins repeating the screen's border, or
 * on the title with its own picture (native_wide_title.h). */
static void native_picture(const NwFrame *f, const NwPlan *plan, uint32_t *picture, NwResult *r)
{
    for (int i = 0; i < plan->picture_w * plan->picture_h; i++) {
        picture[i] = BLACK;
    }
    place_guest(plan, plan->budget_left, f->argb, picture);
    r->menu = plan->picture_w <= MAX_PICTURE_W && plan->picture_h == NV_HEIGHT && nw_menu_frame(f->video, f->game.ram);
    r->title = false;
    if (!r->menu) {
        return;
    }
    const NwTitleArt *art = nw_title_screen(f->game.ram, f->game.prg, f->game.prg_size)
                                ? nw_title_art(f->game.prg, f->game.prg_size)
                                : NULL;
    r->title = art && nw_title_draw(f->video, f->game.ram, art, f->argb, plan->budget_left, plan->picture_w, picture);
    if (r->title) {
        r->title_fade = nw_title_fade(f->video, f->game.ram);
    } else {
        nw_menu_margins(f->video, f->argb, plan->budget_left, plan->picture_w, picture);
    }
}

/* The playfield segment of a gameplay frame: the HUD from line 0, the
 * playfield below the split with no vertical scroll (line L shows tile row
 * L / 8 of the nametables). */
static const NvSegment *playfield(const NvVideo *v, const char **why)
{
    if (v->segment_count != 2 || v->segment[0].first_line != 0) {
        *why = "not two segments";
        return NULL;
    }
    const NvSegment *s = &v->segment[1];
    if (s->y != s->first_line || !(s->mask & NV_MASK_BG)) {
        *why = "playfield scrolled vertically or hidden";
        return NULL;
    }
    return s;
}

/* World X of the guest's column 0: the playfield's own scroll (nametable bit,
 * coarse and fine X, modulo 512), placed at the camera's page. The game's
 * camera may already have moved on in this frame; the scroll the picture
 * was drawn with decides. */
static int view_x(const NvSegment *s, int camera_x)
{
    int scroll = s->x & 0x1FF;
    int delta = ((scroll - camera_x) % 512 + 512 + 256) % 512 - 256;
    return camera_x + delta;
}

/* Draw page `page` of the room with the native renderer into the strip's
 * columns it covers: the frame's pattern tables, palette, control and mask,
 * no sprites. */
static void draw_page(const NwFrame *f, const NvSegment *pf, const NwRoom *room, int page, int strip_x0, int width,
                      NwResult *r)
{
    if (!nw_world_page(&f->game, room->row, page, s_nametable)) {
        return;
    }
    if (f->edits) {
        r->edits_drawn += nw_edits_overlay(f->edits, &f->game, room->row, page, s_nametable);
    }
    NvVideo *v = &s_page_video;
    memcpy(v->chr, f->video->chr, sizeof v->chr);
    memcpy(v->palette, f->video->palette, sizeof v->palette);
    memcpy(v->ciram[0], s_nametable, sizeof s_nametable);
    memcpy(v->ciram[1], s_nametable, sizeof s_nametable);
    v->mirroring = NV_MIRROR_VERTICAL;
    v->segment_count = 1;
    v->segment[0] = (NvSegment){ 0, pf->ctrl, (uint8_t)(pf->mask | NV_MASK_BG_LEFT), 0, 0, NV_NO_SPLIT, 0, 0 };
    static const NvSprite none[1];
    NvRenderOptions bg_only = { 0, none, 0 };
    nv_render(v, &bg_only, s_page_index, s_page_opaque);
    if (f->art) {
        nv_render_source(v, &bg_only, s_page_index, s_page_source);
    }
    int page_x = page * NW_PAGE_PIXELS;
    for (int x = 0; x < NV_WIDTH; x++) {
        int sx = page_x + x - strip_x0;
        if (sx < 0 || sx >= width) {
            continue;
        }
        for (int y = 0; y < NV_HEIGHT; y++) {
            s_strip[y * width + sx] = s_page_index[y * NV_WIDTH + x];
            s_strip_opaque[y * width + sx] = s_page_opaque[y * NV_WIDTH + x];
            s_strip_source[y * width + sx] = f->art ? s_page_source[y * NV_WIDTH + x] : NV_SOURCE_NONE;
        }
    }
}

/* The edge fill (native_wide_edge.h) is drawn: a picture with continuity,
 * not turned off for a comparison. */
static bool edge_on(const NwFrame *f)
{
    return !f->classic && !f->edge_off;
}

/* The picture columns beside a room narrower than the picture: the room's
 * own wall material repeated outward, from the strip's room columns, before
 * any sprite is drawn into it. s_edge_column marks the columns filled. */
static void edge_fill(const NwFrame *f, int width, NwResult *r)
{
    memset(s_edge_column, 0, (size_t)width);
    if (!edge_on(f) || (r->span.room_x0 <= 0 && r->span.room_x1 >= width)) {
        return;
    }
    nw_edge_plan(&f->game, r->room.row, r->bound_left, r->bound_right, &s_edge);
    for (int x = 0; x < width; x++) {
        if (x >= r->span.room_x0 && x < r->span.room_x1) {
            continue;
        }
        for (int y = 0; y < NV_HEIGHT; y++) {
            int wx = nw_edge_source(&s_edge, r->span.world_x + x, y);
            int sx = wx - r->span.world_x;
            if (wx < 0 || sx < r->span.room_x0 || sx >= r->span.room_x1) {
                continue;
            }
            s_strip[y * width + x] = s_strip[y * width + sx];
            s_strip_opaque[y * width + x] = s_strip_opaque[y * width + sx];
            s_strip_source[y * width + x] = s_strip_source[y * width + sx];
            s_edge_column[x] = 1;
            r->edge_pixels++;
        }
    }
}

static void seam(const NwFrame *f, const NwResult *r, int width, NwResult *out)
{
    static const NvSprite none[1];
    NvRenderOptions bg_only = { 0, none, 0 };
    nv_render(f->video, &bg_only, s_guest_bg, s_guest_opaque);
    out->seam_checked = out->seam_differ = 0;
    for (int y = r->playfield_top + 1; y < NV_HEIGHT; y++) {
        for (int x = 0; x < NV_WIDTH; x++) {
            out->seam_checked++;
            out->seam_differ += s_strip[y * width + r->span.guest_x + x] != s_guest_bg[y * NV_WIDTH + x];
        }
    }
}

/* The band shows the world and its object sprites are drawn: the sprites
 * the builder deletes there, and every sprite on the band's lines. */
static bool band_sprites(const NwFrame *f)
{
    return f->band_fill && !f->band_sprites_hidden;
}

/* The margin sprites drawn into s_over, into the strip. On the band's lines
 * they stay behind the plates: the console's HUD covers band sprites. */
static void merge_margins(int width)
{
    for (int i = 0; i < width * NV_HEIGHT; i++) {
        if (s_over[i] != 0xFFFF) {
            s_strip[i] = s_over[i];
            s_strip_source[i] = NV_SOURCE_NONE;
        }
    }
}

/* The live objects in the margins, from the RAM the shown OAM was built from
 * (native_wide_actors.h). While the band shows the world (band_sprites) the
 * band's lines too, and with them the sprites the builder deletes there, the
 * live objects' and the parked ones'. */
static void draw_actors(const NwFrame *f, const NvSegment *pf, int width, NwResult *r)
{
    bool band = band_sprites(f);
    int n = band ? nw_actors_build_all(f->actors, s_actors, NW_ACTOR_SPRITES_MAX)
                 : nw_actors_build(f->actors, s_actors, NW_ACTOR_SPRITES_MAX);
    int all = n, last = f->resident_count + (band ? f->band_count : 0);
    for (int i = f->exit_count; i < last && all < NW_ACTOR_SPRITES_MAX; i++) {
        s_actors[all++] = f->residents[i];
    }
    int top = band ? 0 : r->playfield_top;
    NwActorCanvas c = { f->video,        pf->ctrl,        pf->mask, r->span.world_x, r->span.guest_x,
                        r->span.room_x0, r->span.room_x1, top,      width,           NULL };
    if (band || f->art) {
        for (int i = 0; i < width * NV_HEIGHT; i++) {
            s_over[i] = 0xFFFF;
        }
        r->actor_pixels = nw_actors_draw(s_actors, all, &c, s_over, s_strip_opaque);
        merge_margins(width);
    } else {
        r->actor_pixels = nw_actors_draw(s_actors, all, &c, s_strip, s_strip_opaque);
    }
    r->actor_matched = nw_actors_check(s_actors, n, r->view_x, f->video->oam, &r->actor_checked);
}

/* Where the guest frame shows its background (nv_render_source: no sprite
 * pixel, and the guest's pixel is the native render's): 1 transparent, 2
 * opaque; 0 elsewhere. */
static void guest_under(const NwFrame *f)
{
    nv_render_source(f->video, NULL, s_guest_index, s_guest_source);
    nv_to_argb(s_guest_index, s_guest_argb, NV_WIDTH * NV_HEIGHT);
    for (int i = 0; i < NV_WIDTH * NV_HEIGHT; i++) {
        NvSource src = s_guest_source[i];
        bool sprite = src != NV_SOURCE_NONE && NV_SOURCE_PALETTE(src) >= 4;
        bool shown = f->argb[i] == s_guest_argb[i];
        s_guest_under[i] = (uint8_t)(sprite || !shown ? 0 : 1 + s_guest_opaque[i]);
    }
}

/* For the guest's columns of a filled band: the crossing sprites, the
 * crossing objects' sprites the builder deletes in the band, the parked
 * objects' sprites and theirs, front first, into s_actors. */
static int band_residents(const NwFrame *f)
{
    int n = 0;
    for (int i = 0; i < f->exit_count; i++) {
        s_actors[n++] = f->residents[i];
    }
    static NwActorSprite all[NW_ACTOR_SPRITES_MAX];
    int live = nw_actors_build_all(f->actors, all, NW_ACTOR_SPRITES_MAX);
    for (int i = 0; i < live && n < NW_ACTOR_SPRITES_MAX; i++) {
        if (all[i].cut && !all[i].anchor_on) {
            s_actors[n++] = all[i];
        }
    }
    for (int i = f->exit_count; i < f->resident_count + f->band_count && n < NW_ACTOR_SPRITES_MAX; i++) {
        s_actors[n++] = f->residents[i];
    }
    return n;
}

/* The residents over the guest's background, into the guest's columns of
 * the picture (after the guest frame is placed). While the band shows the
 * world (band_sprites) on its lines too, over the band's background
 * (fill_band's s_band_under), with the sprites the builder deletes there. */
static void draw_residents_over_guest(const NwFrame *f, const NvSegment *pf, int width, NwResult *r, uint32_t *picture)
{
    bool band = band_sprites(f);
    const NwActorSprite *list = f->residents;
    int n = f->resident_count;
    if (band) {
        n = band_residents(f);
        list = s_actors;
    } else {
        guest_under(f);
    }
    for (int i = 0; i < width * NV_HEIGHT; i++) {
        s_over[i] = 0xFFFF;
    }
    int top = band ? 0 : r->playfield_top;
    NwActorCanvas c = {
        f->video,        pf->ctrl,        pf->mask, r->span.world_x, r->span.guest_x,
        r->span.room_x0, r->span.room_x1, top,      width,           band ? s_band_under : s_guest_under
    };
    r->resident_pixels = nw_actors_draw(list, n, &c, s_over, NULL);
    r->exit_found = nw_actors_found(f->residents, f->exit_count, r->view_x, f->video->oam);
    for (int i = 0; i < width * NV_HEIGHT; i++) {
        if (s_over[i] != 0xFFFF) {
            nv_to_argb(&s_over[i], &picture[i], 1);
            s_art_cover[i] = 1;
        }
    }
}

static void fill_hud_band(const NwFrame *f, const NwPlan *plan, int guest_x, int top, uint32_t *picture)
{
    for (int y = 0; y < top; y++) {
        uint32_t left = f->argb[y * NV_WIDTH], right = f->argb[y * NV_WIDTH + NV_WIDTH - 1];
        for (int x = 0; x < plan->picture_w; x++) {
            if (x < guest_x) {
                picture[y * plan->picture_w + x] = left;
            } else if (x >= guest_x + NV_WIDTH) {
                picture[y * plan->picture_w + x] = right;
            }
        }
    }
}

/* World X of the guest's column 0 in a frame of two or more segments (the
 * playfield's scroll at the camera's page), as view_x. */
static int guest_view(const NwFrame *f)
{
    const uint8_t *ram = f->game.ram;
    int camera = (ram[DT_ADDR_CAMERA_PAGE] & (WORLD_PAGES - 1)) * NW_PAGE_PIXELS + ram[DT_ADDR_CAMERA_X];
    return view_x(&f->video->segment[1], camera);
}

/* The sprites the builder deleted in the band, from the RAM the shown OAM
 * was built from, and the evidence that the list is where the game draws:
 * none of them in the OAM, the same objects' other sprites in it. */
static void band_list(const NwFrame *f, int view_x, NwFillResult *r)
{
    s_band_count = nw_actors_build_band(f->band_ram, s_band, NW_ACTOR_SPRITES_MAX);
    r->band_sprites = s_band_count;
    r->band_found = nw_actors_found(s_band, s_band_count, view_x, f->video->oam);
    for (int i = 0; i < s_band_count; i++) {
        r->band_slots |= (uint16_t)(1u << s_band[i].slot);
    }
    for (int n = 0; n < NW_ACTOR_SLOTS; n++) {
        r->band_objects += (r->band_slots >> n) & 1;
    }
    int all = nw_actors_build(f->band_ram, s_actors, NW_ACTOR_SPRITES_MAX), peers = 0;
    for (int i = 0; i < all; i++) {
        if ((r->band_slots >> s_actors[i].slot) & 1) {
            s_actors[peers++] = s_actors[i];
        }
    }
    r->peers_matched = nw_actors_check(s_actors, peers, view_x, f->video->oam, &r->peers_checked);
}

/* The band's world over the HUD (s_strip_*: the level data's picture), then
 * the deleted band sprites on the pixels that show background: the world in
 * the band, the guest's background below it (guest_under). The redrawn
 * sprites stay behind the plates (not in s_front). */
static void fill_band(const NwFrame *f, const NvSegment *pf, const NwSpan *span, int x0, int x1, int width,
                      uint32_t *picture, NwResult *r)
{
    guest_under(f);
    memcpy(s_band_under, s_guest_under, sizeof s_band_under);
    NwFillBand b = { f->video,
                     f->argb,
                     f->game.ram,
                     f->hud_records,
                     pf->first_line,
                     span->guest_x,
                     width,
                     x0,
                     x1,
                     span->world_x + span->guest_x,
                     pf->y == pf->first_line,
                     s_strip_argb,
                     s_strip_opaque,
                     s_strip_data,
                     s_front,
                     !f->classic };
    nw_fill_band(&b, picture, s_band_under, &r->fill);
    r->hud.state = NW_HUD_FILLED;
    s_fill_top = pf->first_line;
    s_fill_guest_x = span->guest_x;
    if (!s_band_count || f->band_sprites_hidden) {
        return;
    }
    for (int i = 0; i < width * NV_HEIGHT; i++) {
        s_over[i] = 0xFFFF;
    }
    NwActorCanvas c = {
        f->video, pf->ctrl, pf->mask,    span->world_x, span->guest_x, span->guest_x, span->guest_x + NV_WIDTH,
        0,        width,    s_band_under
    };
    r->fill.band_pixels = nw_actors_draw(s_band, s_band_count, &c, s_over, NULL);
    for (int i = 0; i < width * NV_HEIGHT; i++) {
        if (s_over[i] != 0xFFFF) {
            nv_to_argb(&s_over[i], &picture[i], 1);
            s_art_cover[i] = 1;
            s_band_under[i / width * NV_WIDTH + i % width - span->guest_x] = 0;
        }
    }
}

/* A frame that is not wide: during a row scroll, the band of the guest's
 * columns from the world Y the playfield verifies. */
static void fill_scroll(const NwFrame *f, const NwPlan *plan, uint32_t *picture, NwResult *r)
{
    const NvVideo *v = f->video;
    if (v->segment_count < 2) {
        return;
    }
    static const NvSprite none[1];
    NvRenderOptions bg_only = { 0, none, 0 };
    nv_render(v, &bg_only, s_guest_bg, s_guest_opaque);
    int width = plan->picture_w, top = v->segment[1].first_line;
    memset(s_strip_data, 0, (size_t)width * NV_HEIGHT);
    NwFillScroll s = { v, &f->game, f->edits, s_guest_bg, top };
    if (!nw_fill_scroll(&s, plan->budget_left, width, s_strip_argb, s_strip_opaque, s_strip_data, &r->fill)) {
        return;
    }
    int vx = guest_view(f);
    NwSpan span = { vx - plan->budget_left, plan->budget_left, plan->budget_left, plan->budget_left + NV_WIDTH };
    fill_band(f, &v->segment[1], &span, span.room_x0, span.room_x1, width, picture, r);
}

/* The room's bounds narrowed to what the camera can reach from Scrooge's
 * side of the nearest wall on each side, never cutting the guest's view. A
 * column with a tile edit is not a wall: the edit may have opened it. */
static void reach_bounds(const NwFrame *f, NwResult *r)
{
    uint16_t walls[WORLD_PAGES] = { 0 };
    for (int page = r->room.page_first; page <= r->room.page_last && page < WORLD_PAGES; page++) {
        walls[page] = nw_world_walls(&f->game, r->room.row, page);
        if (f->edits) {
            walls[page] &= (uint16_t)~nw_edits_columns(f->edits, &f->game, r->room.row, page);
        }
    }
    const uint8_t *ram = f->game.ram;
    int x = ram[DT_ROW_POS_PAGE] * NW_PAGE_PIXELS + ram[DT_ROW_POS_X];
    NwReach reach = nw_world_reach(walls, r->room.page_first, r->room.page_last, x);
    r->bound_left = reach.left < r->view_x ? reach.left : r->view_x;
    r->bound_right = reach.right > r->view_x + NV_WIDTH ? reach.right : r->view_x + NV_WIDTH;
}

static bool wide_span(const NwFrame *f, const NwPlan *plan, NwResult *r, const NvSegment **pf)
{
    if (!nw_world_room_wide(&f->game, f->classic ? 0 : NW_ROOM_BOSS, &r->room, &r->why)) {
        return false;
    }
    if (!(*pf = playfield(f->video, &r->why))) {
        return false;
    }
    r->view_x = view_x(*pf, r->room.camera_x);
    if (r->view_x < r->room.bound_left || r->view_x + NV_WIDTH > r->room.bound_right) {
        r->why = "view outside the room";
        return false;
    }
    r->playfield_top = (*pf)->first_line;
    reach_bounds(f, r);
    r->span = nw_slide(r->view_x, r->bound_left, r->bound_right, plan->picture_w, plan->budget_left);
    return true;
}

static int floor_div(int a, int b)
{
    return a >= 0 ? a / b : -((-a + b - 1) / b);
}

/* The picture's world X for a row-scroll frame: each row's slide
 * (nw_slide), weighted by the playfield lines the row shows, so the guest
 * frame moves smoothly from the one row's place to the other's. False when
 * neither row has a room at the camera's page. */
static bool rows_world_x(const NwRowsFrame *rf, const NwRowsMap *m, const NwPlan *plan, int *world_x)
{
    int first = floor_div(m->w0 + m->top, NV_HEIGHT), last = floor_div(m->w0 + NV_HEIGHT - 1, NV_HEIGHT);
    long sum = 0, lines = 0;
    for (int row = first; row <= last; row++) {
        int l, rt;
        int y0 = row * NV_HEIGHT - m->w0, y1 = y0 + NV_HEIGHT;
        y0 = y0 < m->top ? m->top : y0;
        y1 = y1 > NV_HEIGHT ? NV_HEIGHT : y1;
        if (y1 <= y0 || !nw_rows_bounds(rf, row, m->view_x, &l, &rt)) {
            continue;
        }
        NwSpan s = nw_slide(m->view_x, l, rt, plan->picture_w, plan->budget_left);
        sum += (long)s.world_x * (y1 - y0);
        lines += y1 - y0;
    }
    if (!lines) {
        return false;
    }
    *world_x = (int)((sum + lines / 2) / lines);
    return true;
}

/* The level data's picture of every line of a row-scroll frame from world X
 * world_x into s_strip*, each row inside its own bounds, black elsewhere. */
static void rows_strip(const NwRowsFrame *rf, const NwRowsMap *m, int world_x, int width, bool edge, NwResult *r)
{
    int cached = -1 << 30, l = 0, rt = 0;
    bool has = false;
    for (int y = 0; y < NV_HEIGHT; y++) {
        int wy = m->w0 + y, row = floor_div(wy, NV_HEIGHT);
        if (row != cached) {
            cached = row;
            has = nw_rows_bounds(rf, row, m->view_x, &l, &rt);
            if (has && edge) {
                nw_edge_plan(rf->game, row, l, rt, &s_edge);
            }
            if (has && y >= m->top) {
                r->room.row = row;
                r->bound_left = l;
                r->bound_right = rt;
            }
        }
        for (int x = 0; x < width; x++) {
            int i = y * width + x, wx = world_x + x;
            uint16_t index = 0;
            uint8_t opaque = 0;
            bool data = has && wx >= l && wx < rt && nw_rows_sample(rf, wx, wy, &index, &opaque);
            if (has && edge && (wx < l || wx >= rt)) {
                int source = nw_edge_source(&s_edge, wx, wy - row * NV_HEIGHT);
                data = source >= 0 && nw_rows_sample(rf, source, wy, &index, &opaque);
                r->edge_pixels += data;
            }
            s_strip[i] = index;
            s_strip_opaque[i] = data && opaque;
            s_strip_data[i] = data;
        }
    }
}

/* A frame whose playfield is scrolled vertically (a row scroll, and its last
 * frames): the margins, and the band when filled, from the world Y the
 * playfield verifies (native_wide_rows.h). The HUD as in a wide frame; no
 * actor is drawn in the margins (their Y is the row's). */
static bool compose_rows(const NwFrame *f, const NwPlan *plan, uint32_t *picture, NwResult *r)
{
    static const NvSprite none[1];
    NvRenderOptions bg_only = { 0, none, 0 };
    if (f->video->segment_count != 2) {
        return false;
    }
    nv_render(f->video, &bg_only, s_guest_bg, s_guest_opaque);
    NwRowsFrame rf = { f->video, &f->game, f->edits, s_guest_bg };
    NwRowsMap m;
    bool ok = nw_rows_map(&rf, &m);
    int width = plan->picture_w, world_x = 0;
    if (!ok || !rows_world_x(&rf, &m, plan, &world_x)) {
        if (m.checked) {
            r->why = "row scroll not verified";
            r->seam_checked = m.checked;
            r->seam_differ = m.differ;
        }
        return false;
    }
    const NvSegment *pf = &f->video->segment[1];
    r->view_x = m.view_x;
    r->playfield_top = m.top;
    r->seam_checked = m.checked;
    r->seam_differ = m.differ;
    r->span = (NwSpan){ world_x, m.view_x - world_x, 0, width };
    rows_strip(&rf, &m, world_x, width, edge_on(f), r);
    nv_to_argb(s_strip, s_strip_argb, width * NV_HEIGHT);
    for (int i = 0; i < width * NV_HEIGHT; i++) {
        picture[i] = s_strip_data[i] ? s_strip_argb[i] : BLACK;
    }
    if (f->hud_guest && !f->band_fill) {
        fill_hud_band(f, plan, r->span.guest_x, m.top, picture);
        r->hud.state = NW_HUD_GUEST;
    }
    place_guest(plan, r->span.guest_x, f->argb, picture);
    if (f->band_fill) {
        r->fill.map = NW_FILL_SCROLL;
        r->fill.w0 = m.w0;
        r->fill.scroll_checked = m.checked;
        r->fill.scroll_differ = m.differ;
        r->fill.scroll_none = m.none;
        fill_band(f, pf, &r->span, 0, width, width, picture, r);
    } else if (!f->hud_guest) {
        NwHudBand band = { f->video, f->argb, f->game.ram, f->hud_records, m.top, r->span.guest_x, width, true };
        NwHudPlan hud = nw_hud_plan(width, plan->budget_left);
        nw_hud_band(&band, &hud, picture, &r->hud);
    }
    r->wide = true;
    r->kind = NW_WIDE_ROWS;
    return true;
}

static void compose(const NwFrame *f, const NwPlan *plan, uint32_t *picture, NwResult *r)
{
    memset(r, 0, sizeof *r);
    s_band_count = 0;
    const NvSegment *pf = NULL;
    int width = plan->picture_w;
    if (width > MAX_PICTURE_W || plan->picture_h != NV_HEIGHT) {
        r->why = "picture too large";
        native_picture(f, plan, picture, r);
        return;
    }
    if (f->band_fill && f->band_ram && f->video->segment_count >= 2) {
        band_list(f, guest_view(f), &r->fill);
    }
    if (!wide_span(f, plan, r, &pf)) {
        if (!f->classic && compose_rows(f, plan, picture, r)) {
            return;
        }
        native_picture(f, plan, picture, r);
        if (f->band_fill) {
            fill_scroll(f, plan, picture, r);
        }
        return;
    }
    for (int i = 0; i < width * NV_HEIGHT; i++) {
        s_strip[i] = 0;
        s_strip_opaque[i] = 0;
    }
    int lo = r->span.world_x > r->bound_left ? r->span.world_x : r->bound_left;
    int hi = r->span.world_x + width < r->bound_right ? r->span.world_x + width : r->bound_right;
    for (int page = lo / NW_PAGE_PIXELS; page <= (hi - 1) / NW_PAGE_PIXELS && page < WORLD_PAGES; page++) {
        draw_page(f, pf, &r->room, page, r->span.world_x, width, r);
    }
    edge_fill(f, width, r);
    seam(f, r, width, r);
    if (r->seam_differ * 1000 > r->seam_checked * NW_SEAM_LIMIT_PERMILLE) {
        r->why = "level data differs from the guest's background";
        native_picture(f, plan, picture, r);
        return;
    }
    if (f->art) {
        memcpy(s_strip_bg, s_strip, (size_t)width * NV_HEIGHT * sizeof *s_strip);
    }
    if (f->actors) {
        draw_actors(f, pf, width, r);
    }
    nv_to_argb(s_strip, s_strip_argb, width * NV_HEIGHT);
    for (int y = 0; y < NV_HEIGHT; y++) {
        for (int x = 0; x < width; x++) {
            bool room = (x >= r->span.room_x0 && x < r->span.room_x1) || s_edge_column[x];
            picture[y * width + x] = room ? s_strip_argb[y * width + x] : BLACK;
            if (f->band_fill) {
                s_strip_data[y * width + x] = room;
            }
            if (f->art && !room) {
                s_strip_source[y * width + x] = NV_SOURCE_NONE;
                s_strip_bg[y * width + x] = 0xFFFF;
            }
        }
    }
    if (f->hud_guest && !f->band_fill) {
        fill_hud_band(f, plan, r->span.guest_x, r->playfield_top, picture);
        r->hud.state = NW_HUD_GUEST;
    }
    place_guest(plan, r->span.guest_x, f->argb, picture);
    if (f->band_fill) {
        r->fill.map = NW_FILL_ROW;
        r->fill.w0 = f->game.ram[DT_ADDR_MAP_ROW] * NV_HEIGHT;
        fill_band(f, pf, &r->span, 0, width, width, picture, r);
    } else if (!f->hud_guest) {
        NwHudBand band = { f->video,         f->argb,         f->game.ram, f->hud_records,
                           r->playfield_top, r->span.guest_x, width,       !f->classic };
        NwHudPlan hud = nw_hud_plan(width, plan->budget_left);
        nw_hud_band(&band, &hud, picture, &r->hud);
    }
    if (f->actors && (f->resident_count || band_sprites(f))) {
        draw_residents_over_guest(f, pf, width, r, picture);
    }
    r->wide = true;
    s_art_world = f->art;
    s_art_band = r->hud.state == NW_HUD_FILLED;
    const uint8_t *ram = f->game.ram;
    r->kind = ram[DT_ADDR_LAND] >= 5 ? NW_WIDE_PAN : (ram[DT_ADDR_BOSS_FIGHT] & 0x80) ? NW_WIDE_ARENA : NW_WIDE_PLAY;
}

int nw_compose_rows(int hud_mode, const NwPlan *plan)
{
    if (hud_mode == NW_HUD_MODE_ORIGINAL) {
        return plan->picture_h;
    }
    NwPlatesLayout l;
    nw_plates_layout(plan, &l);
    return plan->picture_h + l.pad_top;
}

NwPlan nw_plan_padded(const NwPlan *plan, int pad_top)
{
    NwPlan p = *plan;
    p.picture_h += pad_top;
    p.origin_y -= pad_top * p.scale2 / 2;
    return p;
}

/* The plates a frame shows: Compact the purse and the clock, Hidden what the
 * reveal model says; none while the HUD gate is shut, but for a land's entry
 * (entry: the band holds the HUD's empty boxes). */
static unsigned plates_shown(const NwFrame *f, const NwHudSource *src, bool entry)
{
    if (!src->open && !entry) {
        return 0;
    }
    return f->hud_mode == NW_HUD_MODE_HIDDEN ? f->hud_reveal
                                             : NW_PLATE_BIT(NW_PLATE_PURSE) | NW_PLATE_BIT(NW_PLATE_CLOCK);
}

/* 2x art: the plates' pixels, drawn a second time into the emptied
 * s_art_scratch, cover what is under them. */
static void art_plates(int pad_top, int width)
{
    for (int i = 0; i < width * NV_HEIGHT; i++) {
        s_art_cover[i] |= s_art_scratch[pad_top * width + i] != 0;
    }
}

bool nw_compose_art(NwArt *out)
{
    for (int i = 0; s_art_world && s_art_band && i < s_art_width * NV_HEIGHT; i++) {
        s_art_cover[i] |= s_front[i];
    }
    *out = (NwArt){ s_art_width, s_strip_source, s_strip_bg, s_art_cover, s_art_band };
    return s_art_world;
}

static void compose_modes(const NwFrame *f, const NwPlan *plan, uint32_t *picture, NwResult *r)
{
    if (f->hud_mode == NW_HUD_MODE_ORIGINAL) {
        compose(f, plan, picture, r);
        return;
    }
    NwPlatesLayout l;
    nw_plates_layout(plan, &l);
    int width = plan->picture_w;
    for (int i = 0; i < l.pad_top * width; i++) {
        picture[i] = BLACK;
    }
    uint32_t *pic = picture + (size_t)l.pad_top * width;
    bool paused;
    bool open = nw_hud_gate(f->game.ram, &paused);
    bool entry = !f->classic && nw_hud_gate_entry(f->game.ram);
    bool pause = !f->classic && open && paused;
    bool message = !f->classic && !paused && nw_hud_gate_message(f->game.ram);
    if ((!open && !entry && !message) || (paused && !pause)) {
        NwFrame o = *f;
        o.band_fill = false;
        o.band_ram = NULL;
        o.hud_mode = NW_HUD_MODE_ORIGINAL;
        compose(&o, plan, pic, r);
        r->pad_top = l.pad_top;
        return;
    }
    NwFrame g = *f;
    g.band_fill = true;
    g.argb = f->argb_raw ? f->argb_raw : f->argb;
    if (width <= MAX_PICTURE_W) {
        memset(s_front, 0, (size_t)width * NV_HEIGHT);
    }
    compose(&g, plan, pic, r);
    r->pad_top = l.pad_top;
    if (r->fill.map == NW_FILL_NONE) {
        if (g.argb != f->argb) {
            native_picture(f, plan, pic, r);
        }
        return;
    }
    if (message) {
        if (nw_plates_message_ready(g.argb)) {
            nw_plates_message_build(g.argb, s_pause);
            r->plate_pixels = nw_plates_message_draw(&l, s_pause, picture, width, s_front);
            if (f->art) {
                memset(s_art_scratch, 0, sizeof s_art_scratch);
                nw_plates_message_draw(&l, s_pause, s_art_scratch, width, s_front);
                art_plates(l.pad_top, width);
            }
            r->message_plates = true;
        }
        return;
    }
    if (pause) {
        if (nw_plates_pause_ready(g.argb)) {
            nw_plates_pause_build(g.argb, s_pause);
            r->plate_pixels = nw_plates_pause_draw(&l, s_pause, picture, width, s_front);
            if (f->art) {
                memset(s_art_scratch, 0, sizeof s_art_scratch);
                nw_plates_pause_draw(&l, s_pause, s_art_scratch, width, s_front);
                art_plates(l.pad_top, width);
            }
            r->pause_plates = true;
        }
        return;
    }
    NwHudBand band = { f->video, g.argb, f->game.ram, f->hud_records, s_fill_top, s_fill_guest_x, width };
    nw_hud_source(&band, &s_source);
    r->plates = f->classic || nw_plates_hud_ready(&s_source) ? plates_shown(f, &s_source, entry) : 0;
    if (r->plates) {
        nw_plates_build(&s_source, s_plates, !f->hud_time_off);
        r->plate_pixels = nw_plates_draw(&l, s_plates, r->plates, picture, width, s_front);
        if (f->art) {
            memset(s_art_scratch, 0, sizeof s_art_scratch);
            nw_plates_draw(&l, s_plates, r->plates, s_art_scratch, width, s_front);
            art_plates(l.pad_top, width);
        }
    }
}

/* A land's frame of one segment with its playfield unscrolled (the land's
 * entry and fade-in, before the split runs): line L shows nametable line L,
 * as in a frame split at line 47 with the same scroll. */
static bool single_segment(const NwFrame *f)
{
    const NvVideo *v = f->video;
    const uint8_t *ram = f->game.ram;
    const NvSegment *s = &v->segment[0];
    return v->segment_count == 1 && s->first_line == 0 && s->y == 0 && (s->mask & NV_MASK_BG) &&
           ram[DT_ADDR_LAND] < 5 && ram[DT_ADDR_HUD_SPLIT] && !ram[DT_ADDR_PPU_OFF];
}

static bool flat(const uint32_t *argb)
{
    for (int i = 1; i < NV_WIDTH * NV_HEIGHT; i++) {
        if (argb[i] != argb[0]) {
            return false;
        }
    }
    return true;
}

void nw_compose(const NwFrame *f, const NwPlan *plan, uint32_t *picture, NwResult *r)
{
    s_art_world = false;
    s_art_width = plan->picture_w <= MAX_PICTURE_W ? plan->picture_w : 0;
    if (f->art) {
        memset(s_art_cover, 0, sizeof s_art_cover);
    }
    if (f->classic || !single_segment(f)) {
        compose_modes(f, plan, picture, r);
        r->flat = flat(f->argb);
        return;
    }
    s_split_video = *f->video;
    s_split_video.segment_count = 2;
    s_split_video.segment[1] = s_split_video.segment[0];
    s_split_video.segment[1].first_line = ENTRY_SPLIT;
    s_split_video.segment[1].y = ENTRY_SPLIT;
    NwFrame split = *f;
    split.video = &s_split_video;
    compose_modes(&split, plan, picture, r);
    r->kind = r->wide ? NW_WIDE_ENTRY : NW_WIDE_NONE;
    r->flat = flat(f->argb);
}

bool nw_result_edges(const NwResult *r)
{
    return r->wide && (r->kind == NW_WIDE_PLAY || r->kind == NW_WIDE_ENTRY);
}

static void blit(const NwPlan *plan, int picture_w, int origin_x, int w, int h, const uint32_t *picture,
                 uint32_t *window)
{
    long long k = plan->scale, num = plan->aspect_num, den = plan->aspect_den;
    for (int y = 0; y < h; y++) {
        int py = y - plan->origin_y;
        int row = py >= 0 ? (int)(py / k) : -1;
        for (int x = 0; x < w; x++) {
            int px = x - origin_x;
            int column = px >= 0 ? (int)(px * den / (k * num)) : -1;
            bool in = row >= 0 && row < plan->picture_h && column >= 0 && column < picture_w;
            window[(long long)y * w + x] = in ? picture[row * picture_w + column] : BLACK;
        }
    }
}

void nw_window(const NwPlan *plan, int w, int h, const uint32_t *picture, uint32_t *window)
{
    blit(plan, plan->picture_w, plan->origin_x, w, h, picture, window);
}

void nw_window_native(const NwPlan *plan, int w, int h, const uint32_t *guest, uint32_t *window)
{
    long long shown = (long long)NV_WIDTH * plan->scale * plan->aspect_num / plan->aspect_den;
    blit(plan, NV_WIDTH, (int)((w - shown) / 2), w, h, guest, window);
}
