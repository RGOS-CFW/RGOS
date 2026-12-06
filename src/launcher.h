/* launcher: the row of four menu buttons (Games, Settings, Restart, Power Off). */
#ifndef LAUNCHER_H
#define LAUNCHER_H

#define LAUNCHER_BUTTONS 4

/* Paint the buttons onto the current canvas. Call once, onto the static background. */
void launcher_draw(void);

/* Where button i (0..3) is, in logical pixels. For hit-testing / selection later. */
void launcher_button_rect(int i, int *x, int *y, int *w, int *h);

/* Draw the selection highlight (pulsing ember rim + glow) around button `sel` onto the current
 * canvas. Called every frame on top of the flames. `ms` drives the pulse; `pressed` (0..256)
 * flashes the button brighter right after it was activated. */
void launcher_draw_selection(int sel, unsigned ms, int pressed);

#endif
