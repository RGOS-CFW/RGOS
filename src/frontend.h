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

/* What frontend_input() asks the caller to do (besides -1 = nothing). */
#define ACT_RESTART 2
#define ACT_POWEROFF 3
#define ACT_LAUNCH 4                       /* start the game from frontend_launch_target() */

/* Feed one navigation event (from input.h) to the frontend. Games and Settings open their menu
 * here, IN_BACK closes it again. Returns an ACT_* value when the caller has to act, else -1. */
int frontend_input(int ev);

/* The game chosen by the last ACT_LAUNCH: system and ROM index, as games_argv() wants them. */
void frontend_launch_target(int *system, int *rom);

#endif
