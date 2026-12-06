/* frontend: animated hell-themed background.
 *
 * Flames are a small heat-field simulation, not a canned loop: heat is injected along
 * the bottom edge, rises through a coarse grid while being averaged sideways (diffusion),
 * pushed around by a drifting wind and eaten by scrolling turbulent cooling. Each frame the
 * grid is smoothly upsampled and run through a black-body colour ramp, so tongues form,
 * split, lean and die out on their own.
 *
 * Embers are particles: they are born inside hot cells, get lifted by the heat under
 * them, then drift on turbulence while they cool from white-yellow to orange to dull red
 * and fade out. They are drawn additively, with a soft halo and a short motion streak.
 *
 * Integer maths only (no libm), all procedural, no assets. Each frame: copy the cached sky
 * into a back buffer, draw flames and embers on top, copy the result to the screen. */
#include "frontend.h"

#include "games.h"
#include "input.h"
#include "launcher.h"
#include "menu.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAXW 4096
#define MAXGW 1024
#define MAXGH 256
#define NH 128                          /* rows of the scrolling cooling texture (wraps) */
#define TICK_MS 33                      /* simulation step */
#define MAXEMB 512

static struct fbi *SCREEN;
static struct fbi BACK, SKYF;
static unsigned char *SKY_BUF, *SUB_BUF, *BACK_BUF;   /* SUB: same sky with a menu panel, no buttons */
static size_t SIZE;
static int ROT, LW, LH;

static int VIG[MAXW];                   /* vignette factor 0..256 for each column */
static int HR[256], HG[256], HB[256];   /* black-body colour for each heat/temperature value */

/* flame grid */
static unsigned char H[MAXGH][MAXGW];   /* heat, row 0 = top of the band, GH-1 = source row */
static unsigned char NZ[NH][MAXGW];     /* turbulent cooling texture */
static int GW, GH, CELL, BANDTOP;
static int GXI[MAXW], GXF[MAXW];        /* per pixel column: grid cell and 0..255 position inside it */
static int WIND[MAXGH];                 /* sideways drift of each row this tick: -1, 0, 1 */
static int TK;                          /* simulation tick counter */
static unsigned LAST_MS;
static int STARTED;
static int SEL;                         /* selected launcher button */
static int MENU = -1;                   /* open menu (MENU_GAMES / MENU_SETTINGS), -1 = launcher */
static int LEVEL;                       /* Games menu: 0 = list of systems, 1 = ROMs of system SYS */
static int SYS, SYS_SEL, ROM_SEL, ROM_TOP;
static int LAUNCH_SYS, LAUNCH_ROM;
static unsigned PRESS_MS;               /* time of the last activation, 0 = never */
static unsigned NOW_MS;

static uint32_t RNG = 2463534242u;
static uint32_t rnd(void)
{
    RNG ^= RNG << 13; RNG ^= RNG >> 17; RNG ^= RNG << 5;
    return RNG;
}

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

/* same, but tiles vertically with `ny` lattice cells so a scrolling texture can wrap */
static int ntile(int x, int y, int px, int py, int ny, uint32_t seed)
{
    int ix = x / px, iy = y / py;
    uint32_t a = (uint32_t)ix * 2654435761u, b = (uint32_t)(ix + 1) * 2654435761u;
    uint32_t c = (uint32_t)(iy % ny) * 40503u ^ seed, d = (uint32_t)((iy + 1) % ny) * 40503u ^ seed;
    int n00 = hash(a ^ c) & 255, n10 = hash(b ^ c) & 255;
    int n01 = hash(a ^ d) & 255, n11 = hash(b ^ d) & 255;
    int sx = smooth(x % px, px), sy = smooth(y % py, py);
    int top = n00 + (n10 - n00) * sx / 256;
    int bot = n01 + (n11 - n01) * sx / 256;
    return top + (bot - top) * sy / 256;
}

static int lerp(int a, int b, int num, int den)
{
    return a + (b - a) * num / den;
}

/* black-body-ish ramp, 0..255: dull red -> red -> orange -> yellow -> hot white */
static void fire(int t, int *r, int *g, int *b)
{
    static const int S[5][4] = {
        {0, 90, 0, 0}, {70, 200, 20, 0}, {130, 244, 80, 0}, {195, 255, 160, 30}, {255, 255, 238, 170},
    };
    for (int i = 0; i < 4; i++) {
        if (t <= S[i + 1][0]) {
            int span = S[i + 1][0] - S[i][0], n = t - S[i][0];
            *r = lerp(S[i][1], S[i + 1][1], n, span);
            *g = lerp(S[i][2], S[i + 1][2], n, span);
            *b = lerp(S[i][3], S[i + 1][3], n, span);
            return;
        }
    }
    *r = S[4][1]; *g = S[4][2]; *b = S[4][3];
}

static void sky_colour(int y, int vig, int *r, int *g, int *b)
{
    *r = lerp(8, 120, y, LH) * vig / 256;
    *g = lerp(0, 8, y, LH) * vig / 256;
    *b = lerp(2, 0, y, LH) * vig / 256;
}

/* ---------------------------------------------------------------- embers */

struct ember {
    int x, y, vx, vy;                   /* position (px) and velocity (px per tick), all in 1/256 */
    int life, max, size;
    uint32_t seed;
};
static struct ember EMB[MAXEMB];
static int NEMB_TARGET;

static void ember_spawn(void)
{
    int slot = -1;
    for (int i = 0; i < NEMB_TARGET; i++) if (EMB[i].life <= 0) { slot = i; break; }
    if (slot < 0) return;
    int gx = (int)(rnd() % (uint32_t)GW);
    int gy = GH / 3 + (int)(rnd() % (uint32_t)(GH / 2));              /* somewhere inside the fire */
    if (H[gy][gx] < 110) return;                                      /* only born from hot cells */
    struct ember *e = &EMB[slot];
    int sc = LH * 256 / 720;                                          /* speeds are tuned for 720 rows */
    e->x = (gx * CELL + (int)(rnd() % (uint32_t)CELL)) << 8;
    e->y = (BANDTOP + gy * CELL) << 8;
    e->vx = ((int)(rnd() % 513) - 256) * sc / 256 * 3 / 4;
    e->vy = -(int)((1200 + rnd() % 1400) * sc / 256);
    e->max = e->life = 50 + (int)(rnd() % 90);                        /* 1.6 .. 4.6 s */
    e->size = 1 + (int)(rnd() % 3 == 0);
    e->seed = rnd();
}

static void ember_tick(void)
{
    int sc = LH * 256 / 720;
    for (int i = 0; i < NEMB_TARGET; i++) {
        struct ember *e = &EMB[i];
        if (e->life <= 0) continue;
        int px = e->x >> 8, py = e->y >> 8;
        int frac = e->life * 255 / e->max;
        int lift = frac * 22 / 255;                                   /* cooling embers lose buoyancy */
        int gx = px / CELL, gy = (py - BANDTOP) / CELL;
        if (py >= BANDTOP && gx >= 0 && gx < GW && gy >= 0 && gy < GH)
            lift += H[gy][gx] / 4;                                    /* the flames push them up */
        e->vy -= lift * sc / 256;
        e->vx += (vnoise2(px, TK * TICK_MS, 90, 420, e->seed) - 128) * sc / 256 / 5;   /* turbulence */
        e->vx = e->vx * 244 / 256;                                    /* drag */
        e->vy = e->vy * 246 / 256;
        e->x += e->vx;
        e->y += e->vy;
        if (--e->life <= 0 || (e->y >> 8) < -8) e->life = 0;
    }
    for (int tries = 0; tries < 6; tries++) ember_spawn();            /* a few attempts per tick; cold cells refuse */
}

static void spot(int cx, int cy, int size, int r, int g, int b)   /* additive square */
{
    for (int dy = 0; dy < size; dy++)
        for (int dx = 0; dx < size; dx++)
            canvas_add(cx + dx - size / 2, cy + dy - size / 2, r, g, b);
}

static void ember_draw(int frame)
{
    int s0 = LW / 640 + 1;
    for (int i = 0; i < NEMB_TARGET; i++) {
        struct ember *e = &EMB[i];
        if (e->life <= 0) continue;
        int t = e->life * 255 / e->max;                               /* temperature 255 hot .. 0 dead */
        int bright = 90 + t * 165 / 255;
        if (t < 48) bright = bright * t / 48;                         /* fade out at the end */
        bright = bright * (190 + (int)(hash(e->seed + (uint32_t)(frame / 3)) & 63)) / 255;   /* flicker */
        int sz = s0 * e->size * (t + 70) / 325;
        if (sz < 1) sz = 1;
        int x = e->x >> 8, y = e->y >> 8;
        int r = HR[t] * bright / 255, g = HG[t] * bright / 255, b = HB[t] * bright / 255;
        spot(x, y, sz + 2 * s0, r / 6, g / 6, b / 6);                 /* soft halo */
        spot(x - (e->vx >> 9), y - (e->vy >> 9), sz, r / 2, g / 2, b / 2);   /* motion streak */
        spot(x, y, sz, r, g, b);                                      /* hot core */
    }
}

/* ---------------------------------------------------------------- flames */

static void flame_tick(void)
{
    int t = TK * TICK_MS;

    for (int y = 0; y < GH; y++) {                                    /* wind: coherent in space and time */
        int w = vnoise(y * 5 + TK * 2, 36, 0xA1) - 128;
        WIND[y] = (y & 1) ? 0 : w > 52 ? 1 : w < -52 ? -1 : 0;
    }

    for (int x = 0; x < GW; x++) {                                    /* fuel: smooth, uneven, flickering */
        int s1 = vnoise2(x, t, GW / 34 + 1, 520, 3);
        int s2 = vnoise2(x, t, GW / 90 + 1, 190, 5);
        int src = 100 + (s1 * 3 + s2) / 4 * 155 / 255;
        H[GH - 1][x] = (unsigned char)src;
    }

    for (int y = 0; y < GH - 1; y++) {                                /* top to bottom: reads rows not yet updated */
        const unsigned char *below = H[y + 1];
        const unsigned char *nz = NZ[(y + TK) % NH];
        int wy = WIND[y];
        int fade = y < 10 ? (10 - y) * 3 : 0;                         /* heat dies out before the top of the band: no clipped tips */
        for (int x = 0; x < GW; x++) {
            uint32_t r = rnd();
            int xs = x + wy;
            if (!(r & 15)) xs += (r & 16) ? 1 : -1;                   /* small random jitter */
            xs = xs < 0 ? xs + GW : xs >= GW ? xs - GW : xs;          /* the grid wraps sideways: no edge artefacts */
            int xl = xs > 0 ? xs - 1 : GW - 1, xr = xs < GW - 1 ? xs + 1 : 0;
            int v = (below[xl] + 14 * below[xs] + below[xr]) >> 4;
            int c = 1 + ((nz[x] * nz[x]) >> 13) + fade;               /* turbulent cooling, contrasty */
            H[y][x] = (unsigned char)(v > c ? v - c : 0);
        }
    }
    ember_tick();
    TK++;
}

static void flame_draw(void)
{
    for (int y = BANDTOP; y < LH; y++) {
        int gy = (y - BANDTOP) / CELL, fy = (y - BANDTOP) % CELL * 256 / CELL;
        const unsigned char *r0 = H[gy], *r1 = H[gy + 1 < GH ? gy + 1 : gy];
        for (int x = 0; x < LW; x++) {
            int gx = GXI[x < MAXW ? x : MAXW - 1], fx = GXF[x < MAXW ? x : MAXW - 1];
            int top = r0[gx] + ((r0[gx + 1] - r0[gx]) * fx >> 8);
            int bot = r1[gx] + ((r1[gx + 1] - r1[gx]) * fx >> 8);
            int h = top + ((bot - top) * fy >> 8);
            if (h < 16) continue;                                     /* cold: just sky */
            int e = (h - 16) * 256 / 90;                              /* how much light the cell emits */
            if (e > 256) e = 256;
            int vig = VIG[x < MAXW ? x : MAXW - 1];
            int r, g, b;
            sky_colour(y, vig, &r, &g, &b);
            r += (HR[h] * vig >> 8) * e >> 8;                         /* fire adds light, it never darkens the sky */
            g += (HG[h] * vig >> 8) * e >> 8;
            b += (HB[h] * vig >> 8) * e >> 8;
            if (r > 255) r = 255;
            if (g > 255) g = 255;
            if (b > 255) b = 255;
            canvas_put(x, y, canvas_color(r, g, b));
        }
    }
}

int frontend_init(struct fbi *screen, int rot)
{
    SCREEN = screen;
    ROT = rot;
    SIZE = (size_t)screen->h * screen->stride;
    SKY_BUF = calloc(1, SIZE);
    SUB_BUF = calloc(1, SIZE);
    BACK_BUF = calloc(1, SIZE);
    if (!SKY_BUF || !SUB_BUF || !BACK_BUF) return -1;
    SKYF = BACK = *screen;
    SKYF.p = SKY_BUF;
    BACK.p = BACK_BUF;

    canvas_begin(&SKYF, rot);
    LW = canvas_width();
    LH = canvas_height();

    for (int x = 0; x < LW && x < MAXW; x++) {
        int dx = (2 * x - LW) * 256 / LW;                             /* vignette: darker towards the sides */
        if (dx < 0) dx = -dx;
        VIG[x] = 256 - dx * dx / 1024;
    }
    for (int i = 0; i < 256; i++) fire(i, &HR[i], &HG[i], &HB[i]);

    for (int y = 0; y < LH; y++) {                                    /* sky, painted once */
        for (int x = 0; x < LW; x++) {
            int r, g, b;
            sky_colour(y, VIG[x < MAXW ? x : MAXW - 1], &r, &g, &b);
            canvas_put(x, y, canvas_color(r, g, b));
        }
    }

    memcpy(SUB_BUF, SKY_BUF, SIZE);                                   /* plain sky, copied before the buttons go on */
    launcher_draw();                                                  /* the buttons live in the cached background */
    SKYF.p = SUB_BUF;
    canvas_begin(&SKYF, rot);
    menu_draw_panel();                                                /* menus get their own cached background */
    SKYF.p = SKY_BUF;
    canvas_begin(&SKYF, rot);

    /* flame grid: ~320 cells across whatever the screen width is */
    CELL = LW / 320 > 1 ? LW / 320 : 1;
    while ((LW - 1) / CELL + 2 > MAXGW) CELL++;
    GW = (LW - 1) / CELL + 2;
    GH = LH * 40 / 100 / CELL;
    if (GH > MAXGH) GH = MAXGH;
    BANDTOP = LH - GH * CELL;
    for (int x = 0; x < LW && x < MAXW; x++) { GXI[x] = x / CELL; GXF[x] = x % CELL * 256 / CELL; }
    for (int y = 0; y < NH; y++)
        for (int x = 0; x < GW; x++)
            NZ[y][x] = (unsigned char)((ntile(x, y, GW / 42 + 1, 64, NH / 64, 0x11) * 2 +
                                        ntile(x, y, GW / 110 + 1, 32, NH / 32, 0x22)) / 3);
    NEMB_TARGET = LW / 8 < MAXEMB ? LW / 8 : MAXEMB;
    for (int i = 0; i < 160; i++) flame_tick();                       /* warm up: start with a fire already burning */
    return 0;
}

static void list_move(int *sel, int *top, int n, int delta, int rows)
{
    if (n <= 0) return;
    int v = *sel + delta;
    if (v < 0) v = delta < -1 ? 0 : n - 1;                            /* a single step wraps, a page stops */
    else if (v >= n) v = delta > 1 ? n - 1 : 0;
    *sel = v;
    if (*sel < *top) *top = *sel;
    if (*sel >= *top + rows) *top = *sel - rows + 1;
    if (*top < 0) *top = 0;
}

static int games_input(int ev)
{
    int rows = menu_list_rows();
    if (LEVEL == 0) {
        if (ev == IN_BACK) MENU = -1;
        else if (ev == IN_UP || ev == IN_DOWN) {
            int top = 0;
            list_move(&SYS_SEL, &top, games_system_count(), ev == IN_UP ? -1 : 1, rows);
        } else if (ev == IN_ACCEPT && !games_problem()) {
            SYS = SYS_SEL;
            ROM_SEL = ROM_TOP = 0;
            LEVEL = 1;
        }
        return -1;
    }
    int n = games_count(SYS);
    if (ev == IN_BACK) LEVEL = 0;
    else if (ev == IN_UP) list_move(&ROM_SEL, &ROM_TOP, n, -1, rows);
    else if (ev == IN_DOWN) list_move(&ROM_SEL, &ROM_TOP, n, 1, rows);
    else if (ev == IN_PREV) list_move(&ROM_SEL, &ROM_TOP, n, -rows, rows);    /* left / L: page up */
    else if (ev == IN_NEXT) list_move(&ROM_SEL, &ROM_TOP, n, rows, rows);     /* right / R: page down */
    else if (ev == IN_ACCEPT && n > 0) {
        LAUNCH_SYS = SYS;
        LAUNCH_ROM = ROM_SEL;
        return ACT_LAUNCH;
    }
    return -1;
}

int frontend_input(int ev)
{
    if (MENU == MENU_GAMES) return games_input(ev);
    if (MENU >= 0) {                                                  /* Settings: still empty */
        if (ev == IN_BACK) MENU = -1;
        return -1;
    }
    if (ev == IN_ACCEPT && (SEL == 0 || SEL == 1)) {                  /* Games / Settings */
        MENU = SEL == 0 ? MENU_GAMES : MENU_SETTINGS;
        if (MENU == MENU_GAMES) {
            games_refresh();                                          /* mounts SHARE, rescans the ROM folders */
            LEVEL = 0;
            SYS_SEL = 0;
        }
        return -1;
    }
    if (ev == IN_PREV) SEL = (SEL + LAUNCHER_BUTTONS - 1) % LAUNCHER_BUTTONS;
    else if (ev == IN_NEXT) SEL = (SEL + 1) % LAUNCHER_BUTTONS;
    else if (ev == IN_ACCEPT) { PRESS_MS = NOW_MS ? NOW_MS : 1; return SEL; }
    return -1;
}

void frontend_launch_target(int *system, int *rom)
{
    *system = LAUNCH_SYS;
    *rom = LAUNCH_ROM;
}

static const char *system_row(int i)
{
    static char buf[96];
    snprintf(buf, sizeof buf, "%s (%d)", games_system_name(i), games_count(i));
    return buf;
}

static const char *rom_row(int i) { return games_title(SYS, i); }

static void games_draw(void)
{
    const char *problem = games_problem();
    if (LEVEL == 0) {
        menu_draw_header("Games", "B Back");
        if (problem) menu_draw_message(problem);
        else menu_draw_list(games_system_count(), SYS_SEL, 0, system_row);
    } else {
        menu_draw_header(games_system_name(SYS), "A Play   B Back");
        if (games_count(SYS) == 0) menu_draw_message("NO ROMS FOUND");
        else menu_draw_list(games_count(SYS), ROM_SEL, ROM_TOP, rom_row);
    }
}

void frontend_frame(unsigned ms)
{
    NOW_MS = ms;
    if (!STARTED) { LAST_MS = ms; STARTED = 1; }
    for (int n = 0; ms - LAST_MS >= TICK_MS && n < 4; n++) {          /* fixed-step simulation, catches up if late */
        flame_tick();
        LAST_MS += TICK_MS;
    }
    if (ms - LAST_MS >= TICK_MS) LAST_MS = ms;                        /* too far behind: skip ahead */

    memcpy(BACK_BUF, MENU >= 0 ? SUB_BUF : SKY_BUF, SIZE);
    canvas_begin(&BACK, ROT);
    flame_draw();
    ember_draw(TK);
    if (MENU == MENU_GAMES) {
        games_draw();
    } else if (MENU >= 0) {
        menu_draw_header("Settings", "B Back");
    } else {
        int flash = PRESS_MS && ms - PRESS_MS < 260 ? 256 - (int)(ms - PRESS_MS) * 256 / 260 : 0;
        launcher_draw_selection(SEL, ms, flash);
    }
    memcpy(SCREEN->p, BACK_BUF, SIZE);
}
