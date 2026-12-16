/*
 * native_wide_plates.c - the HUD setting's plates (native/native_wide_plates.h).
 * The cut table comes from a probe of the game's HUD (full_himalayas frame
 * 1900; the anchor table of docs/WIDESCREEN.md "HUD" says the same columns).
 * Owns no setting.
 */
#include "native/native_wide_plates.h"

#include <string.h>

#define LEFT_BOX_X     9   /* the left box's first column */
#define TIME_BOX_X     161 /* the TIME box's first column */
#define NOTCH_FIRST    17  /* lines where a box's notch replaces its straight edge */
#define NOTCH_LAST     40
#define NOTCH_EDGE     16 /* the line whose straight edge replaces it */
#define LEFT_NOTCH     89 /* the left box's notch: columns 89-101 */
#define LEFT_NOTCH_END 101
#define TIME_NOTCH_END 173 /* the TIME box's notch: columns 161-173 */
#define LIVES_X0       104 /* the centre group's P.n: columns 104-159, lines 32-40 */
#define LIVES_X1       159
#define LIVES_TO_CLOCK (-103) /* P (column 120) under TIME's T (plate column 17) */
#define TOTAL_X0       96     /* TOTAL's $ ... 0: columns 96-167, the label 104-159 above */
#define TOTAL_X1       167
#define TOTAL_TO_PLATE (-86) /* $ (column 96) at plate column 10: the row centred in the box */

typedef struct {
    int box_x, w;
    int notch_x0, notch_x1;
} Box;

static const Box LEFT = { LEFT_BOX_X, NW_PLATE_PURSE_W, LEFT_NOTCH, LEFT_NOTCH_END };
static const Box TIME = { TIME_BOX_X, NW_PLATE_CLOCK_W, TIME_BOX_X, TIME_NOTCH_END };

void nw_plates_layout(const NwPlan *p, NwPlatesLayout *l)
{
    memset(l, 0, sizeof *l);
    long long num = p->aspect_num > 0 ? p->aspect_num : 1, den = p->aspect_den > 0 ? p->aspect_den : 1;
    long long cap = (long long)p->canvas_h * NW_PLATE_FIELD_NUM * den / (NW_PLATE_FIELD_DEN * num);
    int least = 3 * NW_PLATE_INSET + NW_PLATE_PURSE_W + NW_PLATE_CLOCK_W;
    int field = cap < p->picture_w ? (int)cap : p->picture_w;
    if (field < least) {
        field = least < p->picture_w ? least : p->picture_w;
    }
    l->field_w = field;
    l->field_x = (p->picture_w - field) / 2;
    int above = p->origin_y > 0 ? p->origin_y / p->scale : 0;
    int top = above - NW_PLATE_LETTERBOX_GAP - NW_PLATE_H;
    top = top < NW_PLATE_INSET ? NW_PLATE_INSET : top;
    int y = top - above;
    NwPlateRect *purse = &l->plate[NW_PLATE_PURSE], *clock = &l->plate[NW_PLATE_CLOCK];
    NwPlateRect *total = &l->plate[NW_PLATE_TOTAL];
    *purse = (NwPlateRect){ l->field_x + NW_PLATE_INSET, y, NW_PLATE_PURSE_W, NW_PLATE_H };
    *clock = (NwPlateRect){ l->field_x + field - NW_PLATE_INSET - NW_PLATE_CLOCK_W, y, NW_PLATE_CLOCK_W, NW_PLATE_H };
    *total = (NwPlateRect){ l->field_x + (field - NW_PLATE_TOTAL_W) / 2, y, NW_PLATE_TOTAL_W, NW_PLATE_H };
    bool fits = total->x >= purse->x + purse->w + NW_PLATE_INSET && total->x + total->w + NW_PLATE_INSET <= clock->x;
    if (!fits) {
        bool on_black = y + NW_PLATE_H <= 0, room = top - NW_PLATE_H - NW_PLATE_INSET >= NW_PLATE_INSET;
        total->y = on_black && room ? y - NW_PLATE_H - NW_PLATE_INSET : y + NW_PLATE_H + NW_PLATE_INSET;
    }
    int highest = total->y < y ? total->y : y;
    l->pad_top = highest < 0 ? -highest : 0;
}

int nw_plates_cover_permille(const NwPlatesLayout *l, const NwPlan *plan, unsigned shown)
{
    long covered = 0;
    for (int id = 0; id < NW_PLATES; id++) {
        const NwPlateRect *r = &l->plate[id];
        if (!(shown & NW_PLATE_BIT(id))) {
            continue;
        }
        int y0 = r->y < 0 ? 0 : r->y, y1 = r->y + r->h > plan->picture_h ? plan->picture_h : r->y + r->h;
        int x0 = r->x < 0 ? 0 : r->x, x1 = r->x + r->w > plan->picture_w ? plan->picture_w : r->x + r->w;
        covered += (long)(y1 > y0 ? y1 - y0 : 0) * (x1 > x0 ? x1 - x0 : 0);
    }
    return (int)(covered * 1000 / ((long)plan->picture_w * plan->picture_h));
}

/* Source pixel (x, y), with a box's notch replaced by its straight edge
 * (a sprite record over the notch's columns stays). */
static int source_at(const NwHudSource *s, const Box *b, int x, int y)
{
    int i = y * NV_WIDTH + x;
    bool notch = x >= b->notch_x0 && x <= b->notch_x1 && y >= NOTCH_FIRST && y <= NOTCH_LAST;
    return notch && s->ink[i] != NW_HUD_INK_SPRITE ? NOTCH_EDGE * NV_WIDTH + x : i;
}

/* Plate line py from source line `line` of the box: opaque from the
 * frame's first to its last pixel. */
static void plate_line(const NwHudSource *s, const Box *b, NwPlate *p, int py, int line)
{
    int first = -1, last = -1;
    for (int px = 0; px < p->w; px++) {
        int i = source_at(s, b, b->box_x + px, line);
        p->argb[py * NW_PLATE_MAX_W + px] = s->argb[i];
        if (s->ink[i] == NW_HUD_INK_BACKGROUND) {
            first = first < 0 ? px : first;
            last = px;
        }
    }
    for (int px = 0; px < p->w; px++) {
        p->opaque[py * NW_PLATE_MAX_W + px] = first >= 0 && px >= first && px <= last;
    }
}

/* The HUD's ink of columns x0-x1, lines y0-y1, onto the plate at (x + dx,
 * y + dy). */
static void paste(const NwHudSource *s, NwPlate *p, int x0, int x1, int y0, int y1, int dx, int dy)
{
    for (int y = y0; y <= y1; y++) {
        for (int x = x0; x <= x1; x++) {
            int i = y * NV_WIDTH + x, px = x + dx, py = y + dy;
            if (s->ink[i] == NW_HUD_INK_NONE || px < 0 || px >= p->w || py < 0 || py >= NW_PLATE_H) {
                continue;
            }
            p->argb[py * NW_PLATE_MAX_W + px] = s->argb[i];
            p->opaque[py * NW_PLATE_MAX_W + px] = 1;
        }
    }
}

void nw_plates_build(const NwHudSource *s, NwPlate plates[NW_PLATES])
{
    NwPlate *purse = &plates[NW_PLATE_PURSE], *clock = &plates[NW_PLATE_CLOCK], *total = &plates[NW_PLATE_TOTAL];
    purse->w = NW_PLATE_PURSE_W;
    clock->w = NW_PLATE_CLOCK_W;
    total->w = NW_PLATE_TOTAL_W;
    for (int py = 0; py < NW_PLATE_H; py++) {
        plate_line(s, &LEFT, purse, py, py < 16 ? py + 8 : py + 16);
        plate_line(s, &TIME, clock, py, py < 8 ? py + 8 : py + 16);
        plate_line(s, &LEFT, total, py, py < 8 ? py + 8 : py < 24 ? 24 : py + 16);
    }
    paste(s, clock, LIVES_X0, LIVES_X1, 32, 40, LIVES_TO_CLOCK, -16);
    paste(s, total, LIVES_X0, LIVES_X1, 16, 23, TOTAL_TO_PLATE, -8);
    paste(s, total, TOTAL_X0, TOTAL_X1, 24, 31, TOTAL_TO_PLATE, -8);
}

long nw_plates_draw(const NwPlatesLayout *l, const NwPlate plates[NW_PLATES], unsigned shown, uint32_t *picture,
                    int width, const uint8_t *front)
{
    long drawn = 0;
    for (int id = 0; id < NW_PLATES; id++) {
        const NwPlateRect *r = &l->plate[id];
        const NwPlate *p = &plates[id];
        if (!(shown & NW_PLATE_BIT(id))) {
            continue;
        }
        for (int py = 0; py < NW_PLATE_H; py++) {
            int y = r->y + py;
            if (y < -l->pad_top || y >= NW_GUEST_HEIGHT) {
                continue;
            }
            for (int px = 0; px < p->w; px++) {
                int x = r->x + px;
                if (x < 0 || x >= width || !p->opaque[py * NW_PLATE_MAX_W + px] ||
                    (y >= 0 && front && front[y * width + x])) {
                    continue;
                }
                picture[(y + l->pad_top) * width + x] = p->argb[py * NW_PLATE_MAX_W + px];
                drawn++;
            }
        }
    }
    return drawn;
}
