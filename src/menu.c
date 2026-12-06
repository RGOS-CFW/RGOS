/* menu: framed panel + title for the Games and Settings screens. Same smoky glass / ember rim
 * look as the launcher buttons, procedural, anti-aliased with 3x3 sub-pixel samples. */
#include "menu.h"

#include "canvas.h"
#include "font.h"

static const char *const TITLE[MENU_COUNT] = {"Games", "Settings"};

#define SS 3

struct rr { int cx, cy, hw, hh, r; };                     /* rounded rectangle, 1/6 px units */

static int iabs(int v) { return v < 0 ? -v : v; }

static int in_rr(int X, int Y, const struct rr *q)
{
    int dx = iabs(X - q->cx) - (q->hw - q->r);
    int dy = iabs(Y - q->cy) - (q->hh - q->r);
    if (dx < 0) dx = 0;
    if (dy < 0) dy = 0;
    return dx * dx + dy * dy <= q->r * q->r;
}

static void panel_rect(int *x, int *y, int *w, int *h)
{
    int lw = canvas_width(), lh = canvas_height();
    *x = lw * 8 / 100;
    *y = lh * 8 / 100;
    *w = lw - 2 * *x;
    *h = lh * 48 / 100;                                   /* ends at 56%: the flame band starts at 60% */
}

void menu_draw_panel(void)
{
    int x, y, w, h;
    panel_rect(&x, &y, &w, &h);
    int lh = canvas_height();
    int edge = lh * 4 / 100;
    int bw = lh / 300 + 2;
    struct rr outer = {(x + w / 2) * 6, (y + h / 2) * 6, w * 3, h * 3, edge * 6};
    struct rr inner = {outer.cx, outer.cy, outer.hw - bw * 6, outer.hh - bw * 6, outer.r - bw * 6};

    for (int k = 4; k >= 1; k--) {                        /* soft ember glow around the panel */
        int e = k * lh / 100;
        struct rr big = {outer.cx, outer.cy, outer.hw + e * 6, outer.hh + e * 6, outer.r + e * 6};
        for (int py = y - e; py < y + h + e; py++)
            for (int px = x - e; px < x + w + e; px++)
                if (in_rr(px * 6 + 3, py * 6 + 3, &big)) canvas_blend(px, py, 190, 40, 10, 9 + (5 - k) * 2);
    }

    for (int py = y - 1; py < y + h + 1; py++) {
        int t = (py - y) * 256 / h;                       /* 0 top .. 256 bottom */
        if (t < 0) t = 0;
        if (t > 256) t = 256;
        for (int px = x - 1; px < x + w + 1; px++) {
            int all = 0, in = 0;
            for (int j = 0; j < SS; j++)
                for (int i = 0; i < SS; i++) {
                    int X = px * 6 + 2 * i + 1, Y = py * 6 + 2 * j + 1;
                    all += in_rr(X, Y, &outer);
                    in += in_rr(X, Y, &inner);
                }
            if (!all) continue;
            int rim = all - in;
            if (in) canvas_blend(px, py, 78 - 34 * t / 256, 26 - 12 * t / 256, 22 - 10 * t / 256,
                                 in * 226 / (SS * SS));
            if (rim) canvas_blend(px, py, 255 - 90 * t / 256, 130 - 90 * t / 256, 40 - 25 * t / 256,
                                  rim * 256 / (SS * SS));
        }
    }
}

void menu_draw_text(int m)
{
    if (m < 0 || m >= MENU_COUNT) return;
    int x, y, w, h;
    panel_rect(&x, &y, &w, &h);
    int lh = canvas_height();
    int pad = lh * 4 / 100;

    int ts = lh / 100 > 0 ? lh / 100 : 1;                 /* title */
    font_draw(x + pad, y + pad, TITLE[m], ts, 255, 234, 212);

    const char *hint = "B Back";
    int hs = lh / 240 > 0 ? lh / 240 : 1;
    font_draw(x + w - pad - font_width(hint, hs), y + h - pad - font_height(hs), hint, hs, 200, 140, 110);
}
