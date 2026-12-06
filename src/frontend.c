/* frontend: animated hell-themed background. A dark crimson sky (painted once), a low
 * band of flames that flickers along the bottom edge, and embers drifting up. Integer
 * maths only (no libm), all procedural, so there are no assets to ship. Nothing else
 * is drawn.
 *
 * Each frame: copy the cached sky into a back buffer, draw only the flame band and the
 * embers on top, then copy the back buffer to the screen. */
#include "frontend.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define MAXW 4096
#define NEMBER_DIV 8                    /* one ember per this many logical pixels of width */

static struct fbi *SCREEN;
static struct fbi BACK, SKYF;
static unsigned char *SKY_BUF, *BACK_BUF;
static size_t SIZE;
static int ROT, LW, LH;

static int TOP[MAXW];                   /* flame tip row for each column (this frame) */
static int FLK[MAXW];                   /* per-column heat flicker (this frame) */
static int VIG[MAXW];                   /* vignette factor 0..256 for each column */
static int HR[256], HG[256], HB[256];   /* fire colour for each heat value */

static uint32_t hash(uint32_t x)
{
    x ^= x >> 16; x *= 0x7feb352du;
    x ^= x >> 15; x *= 0x846ca68bu;
    x ^= x >> 16;
    return x;
}

static int smooth(int f, int period)    /* f/period -> smoothstep 0..256 */
{
    int t = f * 256 / period;
    return (t * t * (768 - 2 * t)) >> 16;
}

/* smooth 1-D value noise, 0..255; one lattice point every `period` units */
static int vnoise(int x, int period, uint32_t seed)
{
    if (x < 0) x = 0;
    if (period < 1) period = 1;
    int i = x / period;
    int a = hash((uint32_t)i * 2654435761u ^ seed) & 255;
    int b = hash((uint32_t)(i + 1) * 2654435761u ^ seed) & 255;
    return a + (b - a) * smooth(x % period, period) / 256;
}

/* smooth 2-D value noise (space x time), 0..255 */
static int vnoise2(int x, int t, int px, int pt, uint32_t seed)
{
    int ix = x / px, it = t / pt;
    uint32_t a = (uint32_t)ix * 2654435761u, b = (uint32_t)(ix + 1) * 2654435761u;
    uint32_t c = (uint32_t)it * 40503u ^ seed, d = (uint32_t)(it + 1) * 40503u ^ seed;
    int n00 = hash(a ^ c) & 255, n10 = hash(b ^ c) & 255;
    int n01 = hash(a ^ d) & 255, n11 = hash(b ^ d) & 255;
    int sx = smooth(x % px, px), st = smooth(t % pt, pt);
    int top = n00 + (n10 - n00) * sx / 256;
    int bot = n01 + (n11 - n01) * sx / 256;
    return top + (bot - top) * st / 256;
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

static void sky_colour(int y, int vig, int *r, int *g, int *b)
{
    *r = lerp(8, 120, y, LH) * vig / 256;
    *g = lerp(0, 8, y, LH) * vig / 256;
    *b = lerp(2, 0, y, LH) * vig / 256;
}

int frontend_init(struct fbi *screen, int rot)
{
    SCREEN = screen;
    ROT = rot;
    SIZE = (size_t)screen->h * screen->stride;
    SKY_BUF = calloc(1, SIZE);
    BACK_BUF = calloc(1, SIZE);
    if (!SKY_BUF || !BACK_BUF) return -1;
    SKYF = BACK = *screen;
    SKYF.p = SKY_BUF;
    BACK.p = BACK_BUF;

    canvas_begin(&SKYF, rot);
    LW = canvas_width();
    LH = canvas_height();

    for (int x = 0; x < LW && x < MAXW; x++) {
        int dx = (2 * x - LW) * 256 / LW;                 /* vignette: darker towards the sides */
        if (dx < 0) dx = -dx;
        VIG[x] = 256 - dx * dx / 1024;
    }
    for (int i = 0; i < 256; i++) fire(i, &HR[i], &HG[i], &HB[i]);

    for (int y = 0; y < LH; y++) {                        /* sky, painted once */
        for (int x = 0; x < LW; x++) {
            int r, g, b;
            sky_colour(y, VIG[x < MAXW ? x : MAXW - 1], &r, &g, &b);
            canvas_put(x, y, canvas_color(r, g, b));
        }
    }
    return 0;
}

static void draw_embers(int t)
{
    int n = LW / NEMBER_DIV, s = LW / 320 + 1;
    for (int i = 0; i < n; i++) {
        uint32_t h = hash((uint32_t)i * 73856093u ^ 0xE3Bu);
        int x0 = (int)(h % (uint32_t)LW);
        int y0 = (int)(hash(h ^ 0x51u) % (uint32_t)LH);
        int speed = LH / 12 + (int)((h >> 20) % (uint32_t)(LH / 8 + 1));   /* px per second, upwards */
        int rise = (int)((int64_t)speed * t / 1000 % LH);
        int y = ((y0 - rise) % LH + LH) % LH;
        int sway = (vnoise(t / 14 + i * 131, 60, h) - 128) * LW / 6400;    /* slow side to side drift */
        int x = x0 + sway;
        if (((t / 120) + i * 7) % 11 == 0) continue;                       /* occasional blink */
        int k = y * 255 / LH;                                              /* brighter closer to the fire */
        int dim = 70 + k * 185 / 255;
        int size = (h & 0x100000) ? s * 2 : s;
        uint32_t c = canvas_color(255 * dim / 255, (60 + k * 110 / 255) * dim / 255, 10);
        for (int dy = 0; dy < size; dy++)
            for (int dx = 0; dx < size; dx++)
                canvas_put(x + dx, y + dy, c);
    }
}

void frontend_frame(unsigned ms)
{
    int t = (int)(ms & 0x3fffffff);
    memcpy(BACK_BUF, SKY_BUF, SIZE);
    canvas_begin(&BACK, ROT);

    /* flame silhouette: three octaves of noise that also change over time. Low and small:
     * tips reach 8%..30% of the way up the screen. */
    int n = LW < MAXW ? LW : MAXW, ymin = LH;
    for (int x = 0; x < n; x++) {
        int h = (vnoise2(x, t, LW / 8 + 1, 900, 11) * 5 + vnoise2(x, t, LW / 20 + 1, 450, 23) * 3 +
                 vnoise2(x, t, LW / 60 + 1, 220, 37) * 2) / 10;     /* 0..255 */
        TOP[x] = LH - LH * (8 + h * 22 / 255) / 100;
        if (TOP[x] < ymin) ymin = TOP[x];
        FLK[x] = (vnoise2(x, t, LW / 30 + 1, 130, 77) - 128) / 6;
    }
    int fh = LH * 30 / 100 + 1;                                     /* depth over which heat ramps up */
    int soft = LH / 30 + 1;                                         /* soft edge at the flame tips */
    int hinv = (int)(255 * 65536LL / fh), ainv = (int)(255 * 65536LL / soft);
    int rise = (int)((int64_t)t * LH / 2500);                       /* wobble climbs the flames */

    for (int y = ymin; y < LH; y++) {
        /* each row is shifted sideways a little, which turns straight spikes into licks */
        int wig = (vnoise(y + rise, LH / 12 + 1, 5) - 128) * LW / 3072 +
                  (vnoise(y + rise * 2, LH / 40 + 1, 9) - 128) * LW / 12288;
        for (int x = 0; x < LW; x++) {
            int xi = x + wig;
            xi = xi < 0 ? 0 : xi >= LW ? LW - 1 : xi;
            if (xi >= MAXW) xi = MAXW - 1;
            int d = y - TOP[xi];
            if (d <= 0) continue;                                   /* sky: already in the back buffer */
            int a = d * ainv >> 16;     if (a > 255) a = 255;
            int heat = (d * hinv >> 16) + FLK[xi];
            heat = heat < 0 ? 0 : heat > 255 ? 255 : heat;
            int r, g, b, vig = VIG[x < MAXW ? x : MAXW - 1];
            sky_colour(y, vig, &r, &g, &b);
            r += (HR[heat] * vig / 256 - r) * a / 255;
            g += (HG[heat] * vig / 256 - g) * a / 255;
            b += (HB[heat] * vig / 256 - b) * a / 255;
            canvas_put(x, y, canvas_color(r, g, b));
        }
    }
    draw_embers(t);

    memcpy(SCREEN->p, BACK_BUF, SIZE);
}
