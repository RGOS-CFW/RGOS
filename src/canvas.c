#include "canvas.h"

#include <stddef.h>

static struct fbi *CV;
static int ROT;
static uint32_t PAD;                    /* 32 bpp: bits outside the colour channels, forced on */

void canvas_begin(struct fbi *f, int rot)
{
    CV = f;
    ROT = rot;
    /* alpha/padding bits fully on: the display engine treats alpha 0 as transparent */
    uint32_t m = (((1u << f->rl) - 1) << f->ro) | (((1u << f->gl) - 1) << f->go) |
                 (((1u << f->bl) - 1) << f->bo);
    PAD = f->bpp == 32 ? ~m : 0;
}

int canvas_width(void)  { return (ROT == 90 || ROT == 270) ? CV->h : CV->w; }
int canvas_height(void) { return (ROT == 90 || ROT == 270) ? CV->w : CV->h; }

uint32_t canvas_color(int r, int g, int b)
{
    return ((uint32_t)(r >> (8 - CV->rl)) << CV->ro) |
           ((uint32_t)(g >> (8 - CV->gl)) << CV->go) |
           ((uint32_t)(b >> (8 - CV->bl)) << CV->bo) | PAD;
}

static unsigned char *addr(int px, int py)
{
    if (px < 0 || py < 0 || px >= CV->w || py >= CV->h) return 0;
    return CV->p + (size_t)py * CV->stride + (size_t)px * (CV->bpp / 8);
}

static unsigned char *phys(int x, int y)   /* logical (rotated) coordinates -> physical pixel */
{
    switch (ROT) {
    case 90:  return addr(CV->w - 1 - y, x);
    case 180: return addr(CV->w - 1 - x, CV->h - 1 - y);
    case 270: return addr(y, CV->h - 1 - x);
    default:  return addr(x, y);
    }
}

static void store(unsigned char *q, uint32_t c)
{
    if (CV->bpp == 32) { *(uint32_t *)q = c; return; }
    for (int i = 0; i < CV->bpp / 8; i++) q[i] = (c >> (8 * i)) & 0xFF;
}

void canvas_put(int x, int y, uint32_t c)
{
    unsigned char *q = phys(x, y);
    if (q) store(q, c);
}

void canvas_add(int x, int y, int r, int g, int b)
{
    unsigned char *q = phys(x, y);
    if (!q) return;
    uint32_t px = 0;
    for (int i = 0; i < CV->bpp / 8; i++) px |= (uint32_t)q[i] << (8 * i);
    int cr = (int)((px >> CV->ro) & ((1u << CV->rl) - 1)) << (8 - CV->rl);
    int cg = (int)((px >> CV->go) & ((1u << CV->gl) - 1)) << (8 - CV->gl);
    int cb = (int)((px >> CV->bo) & ((1u << CV->bl) - 1)) << (8 - CV->bl);
    cr += r; cg += g; cb += b;
    store(q, canvas_color(cr > 255 ? 255 : cr, cg > 255 ? 255 : cg, cb > 255 ? 255 : cb));
}

void canvas_blend(int x, int y, int r, int g, int b, int a)
{
    unsigned char *q = phys(x, y);
    if (!q || a <= 0) return;
    uint32_t px = 0;
    for (int i = 0; i < CV->bpp / 8; i++) px |= (uint32_t)q[i] << (8 * i);
    int cr = (int)((px >> CV->ro) & ((1u << CV->rl) - 1)) << (8 - CV->rl);
    int cg = (int)((px >> CV->go) & ((1u << CV->gl) - 1)) << (8 - CV->gl);
    int cb = (int)((px >> CV->bo) & ((1u << CV->bl) - 1)) << (8 - CV->bl);
    cr += (r - cr) * a / 256;
    cg += (g - cg) * a / 256;
    cb += (b - cb) * a / 256;
    store(q, canvas_color(cr, cg, cb));
}
