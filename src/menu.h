/* menu: the empty sub-screens (Games, Settings) that open from the launcher.
 * For now each is just a framed panel with a title and a "back" hint. */
#ifndef MENU_H
#define MENU_H

enum { MENU_GAMES, MENU_SETTINGS, MENU_COUNT };

/* Paint the panel frame onto the current canvas. Call once, onto the static background.
 * It stays above the flame band so the flames never paint over it. */
void menu_draw_panel(void);

/* Per-frame text on top of the panel: the title of menu `m` and the back hint. */
void menu_draw_text(int m);

#endif
