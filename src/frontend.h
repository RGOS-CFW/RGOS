/* frontend: what RG OS shows on screen. Right now that is only a background. */
#ifndef FRONTEND_H
#define FRONTEND_H

#include "canvas.h"

/* Draw one complete frame. Deterministic: the same size gives the same picture. */
void frontend_draw(struct fbi *f, int rot);

#endif
