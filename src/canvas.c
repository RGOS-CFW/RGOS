#include "canvas.h"

#include <stddef.h>

static struct fbi *CV;
static int ROT;

void canvas_begin(struct fbi *f, int rot)
{
    CV = f;
    ROT = rot;
}

int canvas_width(void)  { return (ROT == 90 || ROT == 270) ? CV->h : CV->w; }
int canvas_height(void) { return (ROT == 90 || ROT == 270) ? CV->w : CV->h; }

uint32_t canvas_color(int r, int g, int b)
{
    uint32_t c = ((uint32_t)(r >> (8 - CV->rl)) << CV->ro) |
                 ((uint32_t)(g >> (8 - CV->gl)) << CV->go) |
                 ((uint32_t)(b >> (8 - CV->bl)) << CV->bo);
    if (CV->bpp == 32) {      /* alpha/padding bits fully on: the display engine treats alpha 0 as transparent */
        uint32_t m = (((1u << CV->rl) - 1) << CV->ro) | (((1u << CV->gl) - 1) << CV->go) |
                     (((1u << CV->bl) - 1) << CV->bo);
        c |= ~m;
    }
    return c;
}

static void put(int px, int py, uint32_t c)
{
    if (px < 0 || py < 0 || px >= CV->w || py >= CV->h) return;
    unsigned char *q = CV->p + (size_t)py * CV->stride + (size_t)px * (CV->bpp / 8);
    for (int i = 0; i < CV->bpp / 8; i++) q[i] = (c >> (8 * i)) & 0xFF;
}

/* logical (rotated) coordinates -> physical pixel */
void canvas_put(int x, int y, uint32_t c)
{
    switch (ROT) {
    case 90:  put(CV->w - 1 - y, x, c); break;
    case 180: put(CV->w - 1 - x, CV->h - 1 - y, c); break;
    case 270: put(y, CV->h - 1 - x, c); break;
    default:  put(x, y, c);
    }
}
