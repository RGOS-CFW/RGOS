/* menu: framed panel + title for the Games and Settings screens. Same smoky glass / ember rim
 * look as the launcher buttons, procedural, anti-aliased with 3x3 sub-pixel samples. */
#include "menu.h"

#include "canvas.h"
#include "font.h"

#include <stdio.h>
#include <string.h>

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

static int text_scale(void) { int sc = canvas_height() / 240; return sc > 0 ? sc : 1; }

static int title_height(void) { int t = canvas_height() / 100; return 7 * (t > 0 ? t : 1); }

void menu_draw_header(const char *title, const char *hint)
{
    int x, y, w, h;
    panel_rect(&x, &y, &w, &h);
    int lh = canvas_height();
    int pad = lh * 4 / 100;

    int ts = lh / 100 > 0 ? lh / 100 : 1;                 /* title, shrunk until it fits */
    while (ts > 1 && font_width(title, ts) > w - 2 * pad) ts--;
    font_draw(x + pad, y + pad, title, ts, 255, 234, 212);

    int hs = text_scale();
    font_draw(x + w - pad - font_width(hint, hs), y + h - pad - font_height(hs), hint, hs, 200, 140, 110);
}

static void list_area(int *x, int *y, int *w, int *h, int *rowh)
{
    int px, py, pw, ph;
    panel_rect(&px, &py, &pw, &ph);
    int lh = canvas_height(), pad = lh * 4 / 100, sc = text_scale();
    *rowh = 7 * sc + 4 * sc;
    *x = px + pad;
    *y = py + pad + title_height() + pad / 2;
    *w = pw - 2 * pad;
    *h = py + ph - pad - 7 * sc - pad / 2 - *y;           /* leaves room for the hint line */
}

int menu_list_rows(void)
{
    int x, y, w, h, rowh;
    list_area(&x, &y, &w, &h, &rowh);
    int n = h / rowh;
    return n > 0 ? n : 1;
}

void menu_draw_list(int n, int sel, int top, menu_item_fn item)
{
    int x, y, w, h, rowh;
    list_area(&x, &y, &w, &h, &rowh);
    int rows = menu_list_rows(), sc = text_scale();
    int sbw = sc * 2;                                     /* scrollbar width */
    for (int r = 0; r < rows && top + r < n; r++) {
        int i = top + r, ry = y + r * rowh;
        int on = i == sel;
        if (on) {
            for (int py = ry; py < ry + rowh - sc; py++)
                for (int px = x; px < x + w - 4 * sbw; px++)
                    canvas_blend(px, py, 255, 120, 30, 70);
            for (int py = ry; py < ry + rowh - sc; py++)  /* hot bar on the left edge */
                for (int px = x; px < x + 2 * sc; px++) canvas_blend(px, py, 255, 200, 120, 230);
        }
        char buf[96];
        snprintf(buf, sizeof buf, "%s", item(i));
        int avail = w - 4 * sbw - 6 * sc - 2 * sc;
        if (font_width(buf, sc) > avail) {                /* cut and mark */
            size_t len = strlen(buf);
            while (len > 3 && font_width(buf, sc) > avail - font_width("...", sc)) buf[--len] = 0;
            while (len > 0 && buf[len - 1] == ' ') buf[--len] = 0;
            strcat(buf, "...");
        }
        font_draw(x + 5 * sc, ry + 2 * sc - sc / 2, buf, sc, on ? 255 : 215, on ? 240 : 180, on ? 220 : 150);
    }
    if (n > rows) {                                       /* scrollbar */
        int bx = x + w - sbw;
        int th = h * rows / n < 3 * sc ? 3 * sc : h * rows / n;
        int ty = y + (h - th) * top / (n - rows);
        for (int py = y; py < y + h; py++)
            for (int px = bx; px < bx + sbw; px++) canvas_blend(px, py, 255, 160, 80, 30);
        for (int py = ty; py < ty + th; py++)
            for (int px = bx; px < bx + sbw; px++) canvas_blend(px, py, 255, 200, 120, 200);
    }
}

void menu_draw_message(const char *text)
{
    int x, y, w, h;
    panel_rect(&x, &y, &w, &h);
    int sc = text_scale();
    while (sc > 1 && font_width(text, sc) > w - 8 * sc) sc--;
    font_draw(x + w / 2 - font_width(text, sc) / 2, y + h / 2 - font_height(sc) / 2, text, sc, 215, 180, 150);
}
