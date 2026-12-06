/* font: chunky 5x7 pixel font, A-Z, 0-9 and . , - ' ! ? : ( ) & + / _ (lower case is drawn as upper case; anything else is blank). */
#ifndef FONT_H
#define FONT_H

int font_width(const char *s, int scale);                      /* pixels wide */
int font_height(int scale);
void font_draw(int x, int y, const char *s, int scale, int r, int g, int b);   /* top-left, solid */

#endif
