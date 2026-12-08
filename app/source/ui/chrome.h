// Pieces every sleepless screen shares: background, top bar, controller hints,
// tiles, badges and game icons.

#ifndef SL_UI_CHROME_H
#define SL_UI_CHROME_H

#include "canvas.h"

typedef enum
{
    SL_TAB_LIBRARY, SL_TAB_ACTIVITY, SL_TAB_TROPHIES,
    SL_TAB_STORAGE, SL_TAB_EXPORT, SL_TAB_SETTINGS, SL_TAB_COUNT
} sl_tab;

typedef enum { SL_HINT_CROSS, SL_HINT_CIRCLE, SL_HINT_TRIANGLE } sl_hint_button;

typedef struct
{
    sl_hint_button button;
    const char    *label;
} sl_hint;

// Page colour and the three background waves.
void sl_draw_background(sl_canvas *c);
// Logo, tabs, user pill and clock.
void sl_draw_top_bar(sl_canvas *c, sl_tab active, const char *user_name, const char *clock);
// Controller hints along the bottom left ("✕ Select", "○ Back", ...).
void sl_draw_hints(sl_canvas *c, const sl_hint *hints, int count);

// Panel with the standard fill, 1 px border and 24 px corners.
void sl_draw_panel(sl_canvas *c, int x, int y, int w, int h);
// Stat tile: label, optional link on the right, big value, optional page dots.
void sl_draw_tile(sl_canvas *c, int x, int y, int w, const char *label, const char *link,
                  const char *value, int dots, int active_dot);
// Rounded pill with centred text; x is the RIGHT edge. Returns its width.
int  sl_draw_badge_right(sl_canvas *c, int right, int y, int h, int font_px, uint32_t bg, uint32_t fg, const char *text);
// Coloured square with the game's initials. tint picks the colour pair; -1 picks one from key.
void sl_draw_game_icon(sl_canvas *c, int x, int y, int size, int radius, int font_px,
                       int tint, const char *key, const char *initials);
// Small down-pointing chevron centred at (cx, cy).
void sl_draw_chevron(sl_canvas *c, float cx, float cy, uint32_t color);

// "195h 40m" style durations.
void sl_format_minutes(char *out, int out_len, int minutes);

#endif
