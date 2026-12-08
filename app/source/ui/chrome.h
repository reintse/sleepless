// Pieces every sleepless screen shares: background, panels, tiles, badges.

#ifndef SL_UI_CHROME_H
#define SL_UI_CHROME_H

#include "canvas.h"

// Page colour and, if waves is set, the three background waves.
void sl_draw_background(sl_canvas *c, int waves);
// Panel with the standard fill, 1 px border and 24 px corners.
void sl_draw_panel(sl_canvas *c, int x, int y, int w, int h);
// Stat tile: label, optional link on the right, big value, optional page dots.
void sl_draw_tile(sl_canvas *c, int x, int y, int w, const char *label, const char *link,
                  const char *value, int dots, int active_dot, int focus);
// Rounded pill with text; x is the RIGHT edge. Returns its width.
int  sl_draw_badge_right(sl_canvas *c, int right, int y, int h, int font_px, uint32_t bg, uint32_t fg, const char *text);
// "195h 40m" style durations.
void sl_format_minutes(char *out, int out_len, int minutes);

#endif
