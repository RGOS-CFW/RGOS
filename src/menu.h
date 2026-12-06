/* menu: the empty sub-screens (Games, Settings) that open from the launcher.
 * For now each is just a framed panel with a title and a "back" hint. */
#ifndef MENU_H
#define MENU_H

enum { MENU_GAMES, MENU_SETTINGS, MENU_COUNT };

/* Paint the panel frame onto the current canvas. Call once, onto the static background.
 * It stays above the flame band so the flames never paint over it. */
void menu_draw_panel(void);

/* Per-frame drawing on top of the panel. `title` shrinks to fit; `hint` sits at the bottom right. */
void menu_draw_header(const char *title, const char *hint);

/* A vertical list below the title. item(i) gives the text of row i. `sel` is highlighted and
 * `top` is the first visible row. Long text is cut with "...". */
typedef const char *(*menu_item_fn)(int i);
void menu_draw_list(int n, int sel, int top, menu_item_fn item);
int menu_list_rows(void);                  /* how many rows fit in the panel */

/* One centred line of text in the middle of the panel (empty states, errors). */
void menu_draw_message(const char *text);

#endif
