// Controller focus and the shared controls (buttons, dropdowns, checkboxes,
// toggles, popups) used by every screen.
//
// Screens are drawn from scratch every time something changes. While drawing,
// each control that can take focus registers its id and box with sl_ui_add.
// The d-pad then moves focus to the nearest registered box in that direction,
// and Cross presses whatever has focus.

#ifndef SL_UI_UI_H
#define SL_UI_UI_H

#include "canvas.h"

typedef enum
{
    SL_IN_UP, SL_IN_DOWN, SL_IN_LEFT, SL_IN_RIGHT,
    SL_IN_CROSS, SL_IN_CIRCLE, SL_IN_TRIANGLE, SL_IN_SQUARE,
    SL_IN_L1, SL_IN_R1, SL_IN_L2, SL_IN_R2, SL_IN_OPTIONS,
} sl_input;

#define SL_UI_MAX_HITS 320

typedef struct { int id; float x, y, w, h; } sl_hit;

typedef struct
{
    sl_canvas *c;
    sl_hit hits[SL_UI_MAX_HITS];
    int    nhits;
    int    focus;       // id of the focused control; 0 = none
} sl_ui;

void sl_ui_reset_hits(sl_ui *ui);
void sl_ui_add(sl_ui *ui, int id, float x, float y, float w, float h);
int  sl_ui_has(const sl_ui *ui, int id);
const sl_hit *sl_ui_hit(const sl_ui *ui, int id);
static inline int sl_ui_is_focus(const sl_ui *ui, int id) { return ui->focus == id; }
// Moves focus to the nearest control in that direction. Returns 1 if it moved.
int  sl_ui_move(sl_ui *ui, sl_input dir);
// If the focused id was not drawn, focus `fallback` (or the first control).
void sl_ui_settle(sl_ui *ui, int fallback);

// ---------------------------------------------------------------------------
// Drawing helpers

typedef enum { SL_GLYPH_NONE, SL_GLYPH_CROSS, SL_GLYPH_CIRCLE, SL_GLYPH_TRIANGLE, SL_GLYPH_SQUARE, SL_GLYPH_R1, SL_GLYPH_OPTIONS } sl_glyph;

// Controller button glyph in a 22 px disc (or the R1 key cap, 30 x 22).
void sl_draw_glyph(sl_canvas *c, sl_glyph g, float x, float y);
// The focus look from the mockup: light blue border and a soft glow.
void sl_draw_focus(sl_canvas *c, float x, float y, float w, float h, float r, float t);
// The same highlight drawn 4 px outside a box.
void sl_draw_focus_around(sl_canvas *c, float x, float y, float w, float h, float r);
// Icon from an SVG path ("M8 4h8v5a4 4 0 0 1-8 0z"), drawn with round caps
// and joins. The path is in a box of `view` units, drawn `size` px wide at (x, y).
void sl_draw_icon(sl_canvas *c, const char *path, float x, float y, float size, float view,
                  float stroke, uint32_t color);
// Rounded progress bar: track, then fill of fraction f (0 to 1).
void sl_draw_bar(sl_canvas *c, float x, float y, float w, float h, float r, float f,
                 uint32_t track, uint32_t fill);
// Full-screen dimming behind popups.
void sl_draw_dim(sl_canvas *c, uint32_t color);
// Drop shadow under a box (CSS box-shadow: 0 dy blur color).
void sl_draw_shadow(sl_canvas *c, float x, float y, float w, float h, float r, float dy, float blur, uint32_t color);

// ---------------------------------------------------------------------------
// Controls. Each draws itself and registers id for focus.

// Pill with an optional glyph and a label (the "R1 Graph", "Close", "Donut" chips).
// Returns the width used. w = 0 sizes it to fit.
int  sl_w_chip(sl_ui *ui, int id, float x, float y, float w, float h, sl_glyph g, const char *text, int font_px);
// Pill that is light when on (range pickers like "14 days").
int  sl_w_pill(sl_ui *ui, int id, float x, float y, const char *text, int on);
// "Storage  All ⌄" dropdown. The menu itself is sl_menu (app.c).
void sl_w_select(sl_ui *ui, int id, float x, float y, float w, float h, const char *label, const char *value);
// Checkbox with a label (18 px box).
void sl_w_check(sl_ui *ui, int id, float x, float y, const char *label, int on, int font_px, uint32_t label_color);
// On/off switch (64 x 36).
void sl_w_toggle(sl_ui *ui, int id, float x, float y, int on);

#endif
