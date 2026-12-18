/*
 * native_wide_plates.c - the HUD setting's plates (native/native_wide_plates.h).
 * The cut table comes from a probe of the game's HUD (full_himalayas frame
 * 1900; the anchor table of docs/WIDESCREEN.md "HUD" says the same columns).
 * Owns no setting.
 */
#include "native/native_wide_plates.h"

#include <string.h>

#define LEFT_BOX_X       9   /* the left box's first column */
#define TIME_BOX_X       161 /* the TIME box's first column */
#define NOTCH_FIRST      17  /* lines where a box's notch replaces its straight edge */
#define NOTCH_LAST       40
#define NOTCH_EDGE       16 /* the line whose straight edge replaces it */
#define LEFT_NOTCH       89 /* the left box's notch: columns 89-101 */
#define LEFT_NOTCH_END   101
#define TIME_NOTCH_END   173 /* the TIME box's notch: columns 161-173 */
#define LIVES_X0         104 /* the centre group's P.n: columns 104-159, lines 32-40 */
#define LIVES_X1         159
#define LIVES_TO_CLOCK   (-103) /* P (column 120) under TIME's T (plate column 17) */
#define LEFT_FIRST_LINE  8      /* the purse plate's first band line */
#define TIME_BOX_LAST    246    /* the TIME box's last column (docs/WIDESCREEN.md "HUD") */
#define PAUSE_BOX_LAST   245    /* the item box's last column */
#define PAUSE_BOX_FIRST  81     /* the item box's first column */
#define PAUSE_ITEM_FIRST 9      /* the ITEM box: columns 9-69 */
#define PAUSE_ITEM_LAST  69
#define LIVES_UNDER      (-16) /* lines 32-40 to plate lines 16-24, under TIME's row */
#define LIVES_TEXT_X0    120   /* P.n's three tiles: columns 120-143 */
#define LIVES_TEXT_X1    143
#define LIVES_CAP        17     /* lives alone: the box's first and last 17 columns, frame and TIME's inset */
#define LIVES_ALONE_X    (-104) /* lives alone: P (column 120) to plate column 16, 11 px from each inner edge */
#define LIVES_ALONE_Y    (-21)  /* lives alone: lines 32-40 to plate lines 11-19, 6 px from each inner edge */
#define MESSAGE_TOP      10     /* a message box's first and last band lines */
#define MESSAGE_BOTTOM   46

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
    int above = p->origin_y > 0 ? 2 * p->origin_y / p->scale2 : 0;
    int top = above - NW_PLATE_LETTERBOX_GAP - NW_PLATE_H;
    top = top < NW_PLATE_INSET ? NW_PLATE_INSET : top;
    int y = top - above;
    l->plate[NW_PLATE_PURSE] = (NwPlateRect){ l->field_x + NW_PLATE_INSET, y, NW_PLATE_PURSE_W, NW_PLATE_H };
    l->plate[NW_PLATE_CLOCK] = (NwPlateRect){ l->field_x + field - NW_PLATE_INSET - NW_PLATE_CLOCK_W, y,
                                              NW_PLATE_CLOCK_W, NW_PLATE_H };
    l->pad_top = y < 0 ? -y : 0;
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
 * frame's first to its last pixel. Plate columns from `right` on are the
 * box's last p->w - right columns (a plate narrower than its box). */
static void plate_line(const NwHudSource *s, const Box *b, NwPlate *p, int py, int line, int right)
{
    int first = -1, last = -1;
    for (int px = 0; px < p->w; px++) {
        int i = source_at(s, b, px < right ? b->box_x + px : b->box_x + b->w - (p->w - px), line);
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

/* The time off: the box's two ends around P.n, its text rows the box's
 * line 16 (frame and background only), P.n centred in it. */
static void build_lives_alone(const NwHudSource *s, NwPlate *clock)
{
    clock->w = NW_PLATE_LIVES_W;
    for (int py = 0; py < NW_PLATE_H; py++) {
        int line = py < 8 ? py + 8 : py < 24 ? NOTCH_EDGE : py + 16;
        plate_line(s, &TIME, clock, py, line, NW_PLATE_LIVES_W - LIVES_CAP);
    }
    paste(s, clock, LIVES_TEXT_X0, LIVES_TEXT_X1, 32, 40, LIVES_ALONE_X, LIVES_ALONE_Y);
}

void nw_plates_build(const NwHudSource *s, NwPlate plates[NW_PLATES], bool time_shown)
{
    NwPlate *purse = &plates[NW_PLATE_PURSE], *clock = &plates[NW_PLATE_CLOCK];
    purse->w = NW_PLATE_PURSE_W;
    clock->w = NW_PLATE_CLOCK_W;
    for (int py = 0; py < NW_PLATE_H; py++) {
        plate_line(s, &LEFT, purse, py, py < 16 ? py + 8 : py + 16, purse->w);
        if (time_shown) {
            plate_line(s, &TIME, clock, py, py < 8 ? py + 8 : py + 16, clock->w);
        }
    }
    if (!time_shown) {
        build_lives_alone(s, clock);
        return;
    }
    paste(s, clock, LIVES_X0, LIVES_X1, 32, 40, LIVES_TO_CLOCK, LIVES_UNDER);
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
                int x = r->x + r->w - p->w + px;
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

void nw_plates_pause_build(const uint32_t *guest, NwPausePlate plates[NW_PAUSE_PLATES])
{
    static const int X0[NW_PAUSE_PLATES] = { NW_PAUSE_ITEM_X, NW_PAUSE_BOX_X };
    static const int W[NW_PAUSE_PLATES] = { NW_PAUSE_ITEM_W, NW_PAUSE_BOX_W };
    for (int id = 0; id < NW_PAUSE_PLATES; id++) {
        NwPausePlate *p = &plates[id];
        p->w = W[id];
        for (int py = 0; py < NW_PAUSE_H; py++) {
            const uint32_t *line = &guest[(NW_PAUSE_LINE + py) * NV_WIDTH];
            int first = -1, last = -1;
            for (int px = 0; px < p->w; px++) {
                uint32_t c = line[X0[id] + px];
                p->argb[py * NW_PAUSE_MAX_W + px] = c;
                if (c != line[0]) {
                    first = first < 0 ? px : first;
                    last = px;
                }
            }
            for (int px = 0; px < p->w; px++) {
                p->opaque[py * NW_PAUSE_MAX_W + px] = first >= 0 && px >= first && px <= last;
            }
        }
    }
}

void nw_plates_pause_place(const NwPlatesLayout *l, int x[NW_PAUSE_PLATES], int y[NW_PAUSE_PLATES])
{
    const NwPlateRect *purse = &l->plate[NW_PLATE_PURSE], *clock = &l->plate[NW_PLATE_CLOCK];
    x[0] = purse->x - (LEFT_BOX_X - NW_PAUSE_ITEM_X);
    x[1] = clock->x + (TIME_BOX_LAST - TIME_BOX_X) - (PAUSE_BOX_LAST - NW_PAUSE_BOX_X);
    y[0] = y[1] = purse->y + (NW_PAUSE_LINE - LEFT_FIRST_LINE);
}

/* Two band-screen plates at picture columns x0 and lines y0, as
 * nw_plates_draw draws. */
static long draw_screen(const NwPlatesLayout *l, const NwPausePlate plates[2], const int x0[2], const int y0[2],
                        uint32_t *picture, int width, const uint8_t *front)
{
    long drawn = 0;
    for (int id = 0; id < 2; id++) {
        const NwPausePlate *p = &plates[id];
        for (int py = 0; py < NW_PAUSE_H; py++) {
            int y = y0[id] + py;
            if (y < -l->pad_top || y >= NW_GUEST_HEIGHT) {
                continue;
            }
            for (int px = 0; px < p->w; px++) {
                int x = x0[id] + px;
                if (x < 0 || x >= width || !p->opaque[py * NW_PAUSE_MAX_W + px] ||
                    (y >= 0 && front && front[y * width + x])) {
                    continue;
                }
                picture[(y + l->pad_top) * width + x] = p->argb[py * NW_PAUSE_MAX_W + px];
                drawn++;
            }
        }
    }
    return drawn;
}

long nw_plates_pause_draw(const NwPlatesLayout *l, const NwPausePlate plates[NW_PAUSE_PLATES], uint32_t *picture,
                          int width, const uint8_t *front)
{
    int x0[NW_PAUSE_PLATES], y0[NW_PAUSE_PLATES];
    nw_plates_pause_place(l, x0, y0);
    return draw_screen(l, plates, x0, y0, picture, width, front);
}

void nw_plates_message_build(const uint32_t *guest, NwPausePlate plates[NW_MESSAGE_PLATES])
{
    static const int X0[NW_MESSAGE_PLATES] = { NW_MESSAGE_LABEL_X, NW_MESSAGE_TEXT_X };
    static const int W[NW_MESSAGE_PLATES] = { NW_MESSAGE_LABEL_W, NW_MESSAGE_TEXT_W };
    for (int id = 0; id < NW_MESSAGE_PLATES; id++) {
        NwPausePlate *p = &plates[id];
        p->w = W[id];
        for (int py = 0; py < NW_PAUSE_H; py++) {
            int line = NW_PAUSE_LINE + py;
            int cut = line == MESSAGE_TOP || line == MESSAGE_BOTTOM           ? 2
                      : line == MESSAGE_TOP + 1 || line == MESSAGE_BOTTOM - 1 ? 1
                                                                              : 0;
            bool inside = line >= MESSAGE_TOP && line <= MESSAGE_BOTTOM;
            for (int px = 0; px < p->w; px++) {
                p->argb[py * NW_PAUSE_MAX_W + px] = guest[line * NV_WIDTH + X0[id] + px];
                p->opaque[py * NW_PAUSE_MAX_W + px] = inside && px >= cut && px < p->w - cut;
            }
        }
    }
}

void nw_plates_message_place(const NwPlatesLayout *l, int x[NW_MESSAGE_PLATES], int y[NW_MESSAGE_PLATES])
{
    const NwPlateRect *purse = &l->plate[NW_PLATE_PURSE], *clock = &l->plate[NW_PLATE_CLOCK];
    x[0] = purse->x - (LEFT_BOX_X - NW_MESSAGE_LABEL_X);
    x[1] = clock->x + (TIME_BOX_LAST - TIME_BOX_X) - (NW_MESSAGE_TEXT_W - 1);
    y[0] = y[1] = purse->y + (NW_PAUSE_LINE - LEFT_FIRST_LINE);
}

long nw_plates_message_draw(const NwPlatesLayout *l, const NwPausePlate plates[NW_MESSAGE_PLATES], uint32_t *picture,
                            int width, const uint8_t *front)
{
    int x0[NW_MESSAGE_PLATES], y0[NW_MESSAGE_PLATES];
    nw_plates_message_place(l, x0, y0);
    return draw_screen(l, plates, x0, y0, picture, width, front);
}

/* Columns x0-x1 of guest line `line` all differ from the line's backdrop
 * (column 0), or (ink false) none does. */
static bool line_ink(const uint32_t *guest, int line, int x0, int x1, bool ink)
{
    const uint32_t *row = &guest[line * NV_WIDTH];
    for (int x = x0; x <= x1; x++) {
        if ((row[x] != row[0]) != ink) {
            return false;
        }
    }
    return true;
}

bool nw_plates_pause_ready(const uint32_t *guest)
{
    return line_ink(guest, NW_PLATES_EDGE_LINE, PAUSE_ITEM_FIRST, PAUSE_ITEM_LAST, true) &&
           line_ink(guest, NW_PLATES_EDGE_LINE, PAUSE_BOX_FIRST, PAUSE_BOX_LAST, true) &&
           line_ink(guest, NW_PLATES_EDGE_LINE, PAUSE_ITEM_LAST + 3, PAUSE_BOX_FIRST - 3, false);
}

bool nw_plates_message_ready(const uint32_t *guest)
{
    static const int LINES[2] = { MESSAGE_TOP + 2, NW_PLATES_EDGE_LINE };
    int label_last = NW_MESSAGE_LABEL_X + NW_MESSAGE_LABEL_W - 1, text_last = NW_MESSAGE_TEXT_X + NW_MESSAGE_TEXT_W - 1;
    for (int k = 0; k < 2; k++) {
        if (!line_ink(guest, LINES[k], NW_MESSAGE_LABEL_X, label_last, true) ||
            !line_ink(guest, LINES[k], NW_MESSAGE_TEXT_X, text_last, true)) {
            return false;
        }
    }
    return line_ink(guest, NW_PLATES_EDGE_LINE, label_last + 1, NW_MESSAGE_TEXT_X - 1, false);
}

bool nw_plates_hud_ready(const NwHudSource *s)
{
    static const int SPANS[2][2] = { { LEFT_BOX_X, LEFT_NOTCH_END }, { TIME_BOX_X, TIME_BOX_LAST - 1 } };
    for (int k = 0; k < 2; k++) {
        for (int x = SPANS[k][0]; x <= SPANS[k][1]; x++) {
            if (s->ink[NW_PLATES_EDGE_LINE * NV_WIDTH + x] != NW_HUD_INK_BACKGROUND) {
                return false;
            }
        }
    }
    return true;
}
