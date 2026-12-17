/*
 * native_wide.c - the Hor+ picture (native/native_wide.h): the guest frame
 * in a wider room drawn from the level data. Read-only on the machine: it
 * takes the frame's video state, its picture and its RAM, and changes none
 * of them. Owns no setting.
 */
#include "native/native_wide.h"

#include "native/native_wide_menu.h"

#include "game/ducktales_symbols.h"

#include <string.h>

#define BLACK         0xFF000000u
#define WORLD_PAGES   8
#define MAX_PICTURE_W (NW_GUEST_WIDTH + 2 * NW_MAX_MARGIN)
#define ENTRY_SPLIT   47 /* the playfield's first line under the HUD (docs/WIDESCREEN.md "HUD band coverage") */
#define PAGE_MASK     0x1FF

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
static NvVideo s_entry_video;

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
 * (native_wide_menu.h) with the margins repeating the screen's border. */
static void native_picture(const NwFrame *f, const NwPlan *plan, uint32_t *picture, NwResult *r)
{
    for (int i = 0; i < plan->picture_w * plan->picture_h; i++) {
        picture[i] = BLACK;
    }
    place_guest(plan, plan->budget_left, f->argb, picture);
    r->menu = plan->picture_w <= MAX_PICTURE_W && plan->picture_h == NV_HEIGHT && nw_menu_frame(f->video, f->game.ram);
    if (r->menu) {
        nw_menu_margins(f->video, f->argb, plan->budget_left, plan->picture_w, picture);
    }
}

/* A land's first frames after a land load or a respawn, while it fades in:
 * one segment with no scroll, the HUD in nametable 0's rows 0-5 above the
 * playfield, before the game turns the sprite-0 split on. Its video as the
 * split frame it becomes, the playfield from ENTRY_SPLIT; any other frame's
 * unchanged. */
static const NvVideo *entry_video(const NwFrame *f)
{
    const NvVideo *v = f->video;
    const NvSegment *s = &v->segment[0];
    if (!f->game.ram[DT_ADDR_HUD_SPLIT] || v->segment_count != 1 || s->first_line != 0 || s->y != 0 ||
        (s->x & PAGE_MASK) || !(s->mask & NV_MASK_BG) || s->split_column != NV_NO_SPLIT) {
        return v;
    }
    s_entry_video = *v;
    s_entry_video.segment_count = 2;
    s_entry_video.segment[1] = *s;
    s_entry_video.segment[1].first_line = ENTRY_SPLIT;
    s_entry_video.segment[1].y = ENTRY_SPLIT;
    return &s_entry_video;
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
    int page_x = page * NW_PAGE_PIXELS;
    for (int x = 0; x < NV_WIDTH; x++) {
        int sx = page_x + x - strip_x0;
        if (sx < 0 || sx >= width) {
            continue;
        }
        for (int y = 0; y < NV_HEIGHT; y++) {
            s_strip[y * width + sx] = s_page_index[y * NV_WIDTH + x];
            s_strip_opaque[y * width + sx] = s_page_opaque[y * NV_WIDTH + x];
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

/* The margin sprites drawn into s_over, into the strip, and on the band's
 * lines in front of the plates (s_front). */
static void merge_margins(int width, int top)
{
    for (int i = 0; i < width * NV_HEIGHT; i++) {
        if (s_over[i] != 0xFFFF) {
            s_strip[i] = s_over[i];
            s_front[i] = (uint8_t)(s_front[i] | (i < top * width));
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
    if (band) {
        for (int i = 0; i < width * NV_HEIGHT; i++) {
            s_over[i] = 0xFFFF;
        }
        r->actor_pixels = nw_actors_draw(s_actors, all, &c, s_over, s_strip_opaque);
        merge_margins(width, r->playfield_top);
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
 * the band, the guest's background below it (guest_under). */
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
                     s_front };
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
            s_front[i] = 1;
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
    if (!nw_world_room(&f->game, &r->room, &r->why)) {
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

static void compose(const NwFrame *frame, const NwPlan *plan, uint32_t *picture, NwResult *r)
{
    NwFrame entry = *frame;
    entry.video = entry_video(frame);
    const NwFrame *f = &entry;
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
    seam(f, r, width, r);
    if (r->seam_differ * 1000 > r->seam_checked * NW_SEAM_LIMIT_PERMILLE) {
        r->why = "level data differs from the guest's background";
        native_picture(f, plan, picture, r);
        return;
    }
    if (f->actors) {
        draw_actors(f, pf, width, r);
    }
    nv_to_argb(s_strip, s_strip_argb, width * NV_HEIGHT);
    for (int y = 0; y < NV_HEIGHT; y++) {
        for (int x = 0; x < width; x++) {
            bool room = x >= r->span.room_x0 && x < r->span.room_x1;
            picture[y * width + x] = room ? s_strip_argb[y * width + x] : BLACK;
            if (f->band_fill) {
                s_strip_data[y * width + x] = room;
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
        NwHudBand band = { f->video, f->argb, f->game.ram, f->hud_records, r->playfield_top, r->span.guest_x, width };
        NwHudPlan hud = nw_hud_plan(width, plan->budget_left);
        nw_hud_band(&band, &hud, picture, &r->hud);
    }
    if (f->actors && (f->resident_count || band_sprites(f))) {
        draw_residents_over_guest(f, pf, width, r, picture);
    }
    r->wide = true;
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
    p.origin_y -= pad_top * p.scale;
    return p;
}

/* The plates a frame shows: Compact the purse and the clock, Hidden what the
 * reveal model says; none while the HUD gate is shut. */
static unsigned plates_shown(const NwFrame *f, const NwHudSource *src)
{
    if (!src->open) {
        return 0;
    }
    return f->hud_mode == NW_HUD_MODE_HIDDEN ? f->hud_reveal
                                             : NW_PLATE_BIT(NW_PLATE_PURSE) | NW_PLATE_BIT(NW_PLATE_CLOCK);
}

void nw_compose(const NwFrame *f, const NwPlan *plan, uint32_t *picture, NwResult *r)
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
    if (!nw_hud_gate(f->game.ram, &paused) || paused) {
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
    NwHudBand band = { f->video, g.argb, f->game.ram, f->hud_records, s_fill_top, s_fill_guest_x, width };
    nw_hud_source(&band, &s_source);
    r->plates = plates_shown(f, &s_source);
    if (r->plates) {
        nw_plates_build(&s_source, s_plates);
        r->plate_pixels = nw_plates_draw(&l, s_plates, r->plates, picture, width, s_front);
    }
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
