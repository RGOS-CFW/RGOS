/* frontend: hell-themed background. A dark crimson sky, a wall of flames licking
 * up from the bottom edge, and drifting embers. Integer maths only (no libm), all
 * procedural, so there are no assets to ship. Nothing else is drawn. */
#include "frontend.h"

#define MAXW 4096

static int TOP[MAXW];                   /* flame tip row for each column */

static uint32_t hash(uint32_t x)
{
    x ^= x >> 16; x *= 0x7feb352du;
    x ^= x >> 15; x *= 0x846ca68bu;
    x ^= x >> 16;
    return x;
}

/* smooth 1-D value noise, 0..255; one noise lattice point every `period` units */
static int vnoise(int x, int period, uint32_t seed)
{
    if (x < 0) x = 0;
    if (period < 1) period = 1;
    int i = x / period, f = x % period;
    int a = hash((uint32_t)i * 2654435761u ^ seed) & 255;
    int b = hash((uint32_t)(i + 1) * 2654435761u ^ seed) & 255;
    int t = f * 256 / period;
    int s = (t * t * (768 - 2 * t)) >> 16;               /* smoothstep, 0..256 */
    return a + (b - a) * s / 256;
}

static int lerp(int a, int b, int num, int den)
{
    return a + (b - a) * num / den;
}

/* fire colour for heat 0..255: dark red -> red -> orange -> yellow */
static void fire(int t, int *r, int *g, int *b)
{
    static const int S[4][4] = {
        {0, 150, 8, 0}, {96, 232, 40, 0}, {176, 255, 130, 8}, {255, 255, 224, 110},
    };
    for (int i = 0; i < 3; i++) {
        if (t <= S[i + 1][0]) {
            int span = S[i + 1][0] - S[i][0], n = t - S[i][0];
            *r = lerp(S[i][1], S[i + 1][1], n, span);
            *g = lerp(S[i][2], S[i + 1][2], n, span);
            *b = lerp(S[i][3], S[i + 1][3], n, span);
            return;
        }
    }
    *r = S[3][1]; *g = S[3][2]; *b = S[3][3];
}

static void embers(int lw, int lh)
{
    int cell = lw / 48 + 1, s = lw / 320 + 1;
    for (int cy = 0; cy <= lh / cell; cy++) {
        for (int cx = 0; cx <= lw / cell; cx++) {
            uint32_t h = hash((uint32_t)cx * 73856093u ^ (uint32_t)cy * 19349663u ^ 0xE3Bu);
            if (h & 7) continue;                                  /* ~1 cell in 8 holds an ember */
            int ex = cx * cell + (int)((h >> 8) % (uint32_t)cell);
            int ey = cy * cell + (int)((h >> 16) % (uint32_t)cell);
            int k = ey * 255 / lh;                                /* brighter closer to the fire */
            int size = (h & 0x100000) ? s * 2 : s;
            int dim = 70 + k * 185 / 255;
            uint32_t c = canvas_color(255 * dim / 255, (60 + k * 110 / 255) * dim / 255, 10);
            for (int dy = 0; dy < size; dy++)
                for (int dx = 0; dx < size; dx++)
                    canvas_put(ex + dx, ey + dy, c);
        }
    }
}

void frontend_draw(struct fbi *f, int rot)
{
    canvas_begin(f, rot);
    int lw = canvas_width(), lh = canvas_height();
    int n = lw < MAXW ? lw : MAXW;

    /* flame silhouette: three octaves of noise give a few big tongues with small flicks */
    for (int x = 0; x < n; x++) {
        int h = (vnoise(x, lw / 5 + 1, 11) * 5 + vnoise(x, lw / 13 + 1, 23) * 3 +
                 vnoise(x, lw / 40 + 1, 37) * 2) / 10;            /* 0..255 */
        TOP[x] = lh - lh * (22 + h * 48 / 255) / 100;             /* tips 22%..70% up the screen */
    }
    int fh = lh * 55 / 100 + 1;                                   /* depth over which heat ramps up */
    int soft = lh / 18 + 1;                                       /* soft edge at the flame tips */

    for (int y = 0; y < lh; y++) {
        int br = lerp(8, 120, y, lh), bg = lerp(0, 8, y, lh), bb = lerp(2, 0, y, lh);   /* sky */
        /* each row is shifted sideways a little, which turns straight spikes into licks */
        int wig = (vnoise(y, lh / 12 + 1, 5) - 128) * lw / 2048 +
                  (vnoise(y, lh / 40 + 1, 9) - 128) * lw / 8192;
        for (int x = 0; x < lw; x++) {
            int xi = x + wig;
            xi = xi < 0 ? 0 : xi >= lw ? lw - 1 : xi;
            int d = y - TOP[xi < MAXW ? xi : MAXW - 1];
            int r = br, g = bg, b = bb;
            if (d > 0) {
                int a = d * 255 / soft;  if (a > 255) a = 255;
                int heat = d * 255 / fh; if (heat > 255) heat = 255;
                int fr, fg, fb;
                fire(heat, &fr, &fg, &fb);
                r += (fr - r) * a / 255;
                g += (fg - g) * a / 255;
                b += (fb - b) * a / 255;
            }
            int dx = (2 * x - lw) * 256 / lw;                     /* vignette: darker towards the sides */
            if (dx < 0) dx = -dx;
            int v = 256 - dx * dx / 1024;
            canvas_put(x, y, canvas_color(r * v / 256, g * v / 256, b * v / 256));
        }
    }
    embers(lw, lh);
}
