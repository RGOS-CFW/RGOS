/* frontend: what RG OS shows on screen. An animated background with the launcher buttons on top. */
#ifndef FRONTEND_H
#define FRONTEND_H

#include "canvas.h"

/* Set up for this screen: allocates two frame-sized buffers and paints the static
 * sky once. The screen is not touched yet. Returns 0 on success, -1 if out of memory. */
int frontend_init(struct fbi *screen, int rot);

/* Render the frame for time `ms` (any monotonic millisecond clock) and show it.
 * Frames are composed off-screen and copied over in one go, so there is no flicker. */
void frontend_frame(unsigned ms);

#endif
