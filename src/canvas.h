/* canvas: tiny framebuffer drawing layer. Frontends draw in "logical" coordinates
 * (the way the user holds the device); this layer maps them onto the physical
 * panel, which may be rotated, and packs colours into the framebuffer format. */
#ifndef CANVAS_H
#define CANVAS_H

#include <stdint.h>

struct fbi {
    unsigned char *p;
    int w, h, bpp, stride;
    int ro, rl, go, gl, bo, bl;          /* colour channel offset / length */
};

void canvas_begin(struct fbi *f, int rot);   /* rot: 0, 90, 180 or 270 */
int canvas_width(void);                      /* logical size */
int canvas_height(void);
uint32_t canvas_color(int r, int g, int b);  /* 0..255 per channel */
void canvas_put(int x, int y, uint32_t c);   /* logical coordinates, clipped */
void canvas_add(int x, int y, int r, int g, int b);   /* add light to what is there (saturates) */
void canvas_blend(int x, int y, int r, int g, int b, int a);   /* mix towards colour, a = 0..256 */

#endif
