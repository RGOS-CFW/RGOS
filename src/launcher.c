/* launcher: four squarish, rounded buttons in a row. Everything is drawn procedurally:
 * the rounded squares and icons are shapes tested at 3x3 sub-pixel samples (anti-aliased
 * edges, no libm, no assets), the labels use the 5x7 pixel font. */
#include "launcher.h"

#include <stdlib.h>

#include "canvas.h"
#include "font.h"

enum { ICON_GAMES, ICON_GEAR, ICON_RESTART, ICON_POWER };

static const struct { const char *label; int icon; } BTN[LAUNCHER_BUTTONS] = {
    {"Games", ICON_GAMES}, {"Settings", ICON_GEAR}, {"Restart", ICON_RESTART}, {"Power Off", ICON_POWER},
};

/* ---- geometry --------------------------------------------------------- */

static void metrics(int *s, int *gap, int *x0, int *y0)
{
    int lw = canvas_width(), lh = canvas_height();
    *s = lh * 27 / 100;                                   /* button edge */
    *gap = *s * 22 / 100;
    *x0 = (lw - (4 * *s + 3 * *gap)) / 2;
    *y0 = lh * 16 / 100;
}

void launcher_button_rect(int i, int *x, int *y, int *w, int *h)
{
    int s, gap, x0, y0;
    metrics(&s, &gap, &x0, &y0);
    *x = x0 + i * (s + gap);
    *y = y0;
    *w = *h = s;
}

/* ---- shapes, in 1/6 pixel units --------------------------------------- */

static int iabs(int v) { return v < 0 ? -v : v; }

struct rr { int cx, cy, hw, hh, r; };                     /* rounded rectangle */

static int in_rr(int X, int Y, const struct rr *q)
{
    int dx = iabs(X - q->cx) - (q->hw - q->r);
    int dy = iabs(Y - q->cy) - (q->hh - q->r);
    if (dx < 0) dx = 0;
    if (dy < 0) dy = 0;
    return dx * dx + dy * dy <= q->r * q->r;
}

static int in_circ(int X, int Y, int r) { return X * X + Y * Y <= r * r; }

struct icon { int id, cx, cy, R; };                       /* centre and radius, 1/6 px */

#define F(p) (ic->R * (p) / 100)                          /* p percent of the icon radius */

static int icon_hit(int X, int Y, const struct icon *ic)
{
    X -= ic->cx;
    Y -= ic->cy;
    switch (ic->id) {
    case ICON_GAMES: {
        struct rr body = {0, 0, F(158), F(86), F(52)};
        if (!in_rr(X, Y, &body)) return 0;
        int px = iabs(X + F(74)), py = iabs(Y + F(4));
        if ((px < F(38) && py < F(12)) || (px < F(12) && py < F(38))) return 0;       /* d-pad */
        if (in_circ(X - F(56), Y + F(20), F(16)) || in_circ(X - F(92), Y - F(12), F(16))) return 0;   /* buttons */
        return 1;
    }
    case ICON_GEAR: {
        int u = (X + Y) * 181 / 256, v = (X - Y) * 181 / 256;                          /* 45 degree axes */
        int tooth = (iabs(X) <= F(108) && iabs(Y) <= F(21)) || (iabs(Y) <= F(108) && iabs(X) <= F(21)) ||
                    (iabs(u) <= F(108) && iabs(v) <= F(21)) || (iabs(v) <= F(108) && iabs(u) <= F(21));
        if (in_circ(X, Y, F(32))) return 0;                                            /* hub hole */
        return in_circ(X, Y, F(78)) || tooth;
    }
    case ICON_RESTART: {
        int ring = in_circ(X, Y, F(80)) && !in_circ(X, Y, F(57));
        if (ring && X > 0 && Y < 0 && 36 * X < 100 * -Y && 100 * -Y < 275 * X) ring = 0;   /* gap, 20..70 degrees */
        /* arrow head at the lower end of the gap, pointing up into it */
        int ax = F(33), bx = F(97), tx = F(65), by = -F(24), ty = -F(84);
        int head = 0;
        if (Y <= by && Y >= ty) {
            int half_l = (tx - ax) * (Y - ty) / (by - ty);                             /* left edge x offset from tip */
            int half_r = (bx - tx) * (Y - ty) / (by - ty);
            head = X >= tx - half_l && X <= tx + half_r;
        }
        return ring || head;
    }
    default: {                                                                         /* ICON_POWER */
        int ring = in_circ(X, Y, F(78)) && !in_circ(X, Y, F(56));
        if (ring && Y < 0 && iabs(X) < F(28)) ring = 0;                                /* gap at the top */
        int bar = iabs(X) <= F(11) && Y >= -F(98) && Y <= -F(8);
        return ring || bar;
    }
    }
}

/* ---- drawing ---------------------------------------------------------- */

#define SS 3

static void paint_icon(int id, int cx, int cy, int R)
{
    struct icon ic = {id, cx * 6, cy * 6, R * 6};
    int ext = R * 12 / 10 + 1;
    for (int y = cy - ext; y <= cy + ext; y++) {
        for (int x = cx - ext; x <= cx + ext; x++) {
            int n = 0;
            for (int j = 0; j < SS; j++)
                for (int i = 0; i < SS; i++)
                    n += icon_hit(x * 6 + 2 * i + 1, y * 6 + 2 * j + 1, &ic);
            if (n) canvas_blend(x, y, 255, 234, 212, n * 256 / (SS * SS));
        }
    }
}

static void paint_button(int idx, int x, int y, int s)
{
    int edge = s * 24 / 100;                                                           /* corner radius */
    struct rr outer = {(x + s / 2) * 6, (y + s / 2) * 6, s * 3, s * 3, edge * 6};
    int bw = s / 60 + 2;                                                               /* border width */
    struct rr inner = {outer.cx, outer.cy, outer.hw - bw * 6, outer.hh - bw * 6, outer.r - bw * 6};

    /* soft ember glow around the button: a few widening rings, centre-sampled */
    for (int k = 4; k >= 1; k--) {
        int e = k * s / 22;
        struct rr big = {outer.cx, outer.cy, outer.hw + e * 6, outer.hh + e * 6, outer.r + e * 6};
        for (int py = y - e; py < y + s + e; py++)
            for (int px = x - e; px < x + s + e; px++)
                if (in_rr(px * 6 + 3, py * 6 + 3, &big)) canvas_blend(px, py, 190, 40, 10, 9 + (5 - k) * 2);
    }

    for (int py = y - 1; py < y + s + 1; py++) {
        int t = (py - y) * 256 / s;                                                    /* 0 top .. 256 bottom */
        if (t < 0) t = 0;
        if (t > 256) t = 256;
        for (int px = x - 1; px < x + s + 1; px++) {
            int all = 0, in = 0;
            for (int j = 0; j < SS; j++)
                for (int i = 0; i < SS; i++) {
                    int X = px * 6 + 2 * i + 1, Y = py * 6 + 2 * j + 1;
                    all += in_rr(X, Y, &outer);
                    in += in_rr(X, Y, &inner);
                }
            if (!all) continue;
            int rim = all - in;                                                        /* samples on the border ring */
            /* body: smoky glass, lighter at the top */
            if (in) canvas_blend(px, py, 78 - 34 * t / 256, 26 - 12 * t / 256, 22 - 10 * t / 256,
                                 in * 226 / (SS * SS));
            /* rim: hot at the top, cooling to deep red at the bottom */
            if (rim) canvas_blend(px, py, 255 - 90 * t / 256, 130 - 90 * t / 256, 40 - 25 * t / 256,
                                  rim * 256 / (SS * SS));
        }
    }

    paint_icon(BTN[idx].icon, x + s / 2, y + s * 38 / 100, s * 17 / 100);

    int lh = canvas_height();
    int scale = lh / 240 > 0 ? lh / 240 : 1;
    while (scale > 1 && font_width(BTN[idx].label, scale) > s * 88 / 100) scale--;
    font_draw(x + s / 2 - font_width(BTN[idx].label, scale) / 2,
              y + s * 80 / 100 - font_height(scale) / 2, BTN[idx].label, scale, 255, 234, 212);
}

void launcher_draw(void)
{
    for (int i = 0; i < LAUNCHER_BUTTONS; i++) {
        int x, y, w, h;
        launcher_button_rect(i, &x, &y, &w, &h);
        paint_button(i, x, y, w);
    }
}

/* ---- selection highlight ----------------------------------------------- */

/* The highlight is a per-pixel strength mask (0..255) around a button: a bright rim, a faint
 * inner glow and a soft outer glow. It depends only on the button size, so it is built once and
 * then each frame only has to blend it in with the current pulse strength. */
static unsigned char *MASK;
static int MASK_S, MASK_E, MASK_N;

static int isqrt(int v)
{
    int r = 0;
    while ((r + 1) * (r + 1) <= v) r++;
    return r;
}

static void build_mask(int s)
{
    free(MASK);
    MASK = 0;
    MASK_S = s;
    MASK_E = s / 4 + 2;                                   /* how far the outer glow reaches */
    MASK_N = s + 2 * MASK_E;
    MASK = malloc((size_t)MASK_N * MASK_N);
    if (!MASK) return;

    int edge = s * 24 / 100, bw = s / 60 + 2;
    int rim = bw * 2;                                     /* the highlight rim is twice the border */
    int inner = s / 9;                                    /* depth of the inner glow */
    int half = s * 4 / 2;                                 /* all distances in 1/4 pixel */
    int r4 = edge * 4;
    for (int y = 0; y < MASK_N; y++) {
        for (int x = 0; x < MASK_N; x++) {
            int dx = iabs((x - MASK_E) * 4 + 2 - half) - (half - r4);
            int dy = iabs((y - MASK_E) * 4 + 2 - half) - (half - r4);
            int ox = dx > 0 ? dx : 0, oy = dy > 0 ? dy : 0;
            int d = isqrt(ox * ox + oy * oy) + (dx > dy ? (dx < 0 ? dx : 0) : (dy < 0 ? dy : 0)) - r4;
            int m;                                        /* d: signed distance to the edge, 1/4 px, <0 inside */
            if (d > 0) {
                int e4 = MASK_E * 4;
                int k = d >= e4 ? 0 : 256 - d * 256 / e4;     /* outer glow, quadratic falloff */
                m = 150 * (k * k >> 8) / 256;
            } else if (d > -rim * 4) {
                m = 255;                                  /* rim */
                if (d > -4) m = 255 + d * 64;             /* 1px soft outer edge */
                if (m < 150) m = 150;
            } else {
                int dep = -d - rim * 4;                   /* inner glow, linear falloff */
                m = dep >= inner * 4 ? 0 : 90 * (inner * 4 - dep) / (inner * 4);
            }
            MASK[(size_t)y * MASK_N + x] = (unsigned char)m;
        }
    }
}

void launcher_draw_selection(int sel, unsigned ms, int pressed)
{
    int x, y, w, h;
    if (sel < 0 || sel >= LAUNCHER_BUTTONS) return;
    launcher_button_rect(sel, &x, &y, &w, &h);
    if (!MASK || MASK_S != w) build_mask(w);
    if (!MASK) return;

    int ph = (int)(ms % 1400);                            /* triangle wave 0..256..0 */
    int tri = (ph < 700 ? ph : 1400 - ph) * 256 / 700;
    int pulse = 150 + tri * 106 / 256;                    /* 150..256 */
    if (pressed > 0) pulse = 256;

    int ox = x - MASK_E, oy = y - MASK_E;
    for (int j = 0; j < MASK_N; j++) {
        const unsigned char *row = MASK + (size_t)j * MASK_N;
        for (int i = 0; i < MASK_N; i++) {
            int m = row[i];
            if (!m) continue;
            int a = m * pulse >> 8;
            if (pressed > 0 && m < 255) a += m * pressed / 512;       /* flash: everything lights up */
            if (a > 256) a = 256;
            int r = 235 + 20 * m / 255, g = 70 + 160 * m / 255, b = 15 + 150 * m / 255;   /* ember -> hot white */
            canvas_blend(ox + i, oy + j, r, g, b, a);
        }
    }
}
