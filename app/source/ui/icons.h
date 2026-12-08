// Game covers (icon0.png) for lists and details. See icons.c.

#ifndef SL_UI_ICONS_H
#define SL_UI_ICONS_H

#include "canvas.h"
#include "data.h"

// Draws the game's cover in a rounded square. 0 when it has none.
int  sl_draw_cover(sl_canvas *c, const sl_game *g, float x, float y, float size, float radius);
int  sl_icon_available(const sl_game *g);
// Drops every cover read so far (after the data is read again).
void sl_icons_forget(void);

#endif
