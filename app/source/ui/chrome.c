// Shared screen pieces. Positions are the mockup's, in 1920 x 1080 pixels.

#include "chrome.h"
#include "font.h"
#include "theme.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// ---------------------------------------------------------------------------
// Background

typedef struct { sl_point p0, c1, c2, p3, c4, p5; float width; uint32_t color; } wave;

// SVG "M p0 C c1, c2, p3 S c4, p5"; the S command's first control point is p3 mirrored from c2.
static const wave k_waves[] = {
    { {0, 760}, {380, 640}, {760, 900}, {1180, 760}, {1760, 640}, {1920, 720}, 2.0f, SL_C_CURVE_1 },
    { {0, 800}, {420, 700}, {820, 940}, {1220, 800}, {1780, 690}, {1920, 770}, 1.5f, SL_C_CURVE_2 },
    { {0, 850}, {460, 770}, {860, 990}, {1260, 850}, {1800, 760}, {1920, 830}, 1.0f, SL_C_CURVE_3 },
};

static uint32_t *g_bg_cache;

void sl_draw_background(sl_canvas *c, int waves)
{
    size_t bytes = (size_t)c->w * c->h * 4;
    if (!waves)
    {
        sl_clear(c, SL_C_BG);
        return;
    }
    if (g_bg_cache && c->w == SL_SCREEN_W && c->h == SL_SCREEN_H)
    {
        memcpy(c->px, g_bg_cache, bytes);
        return;
    }
    sl_clear(c, SL_C_BG);
    for (size_t i = 0; i < sizeof(k_waves) / sizeof(k_waves[0]); i++)
    {
        const wave *w = &k_waves[i];
        sl_point mirrored = { 2 * w->p3.x - w->c2.x, 2 * w->p3.y - w->c2.y };
        sl_stroke_bezier(c, w->p0, w->c1, w->c2, w->p3, w->width, w->color);
        sl_stroke_bezier(c, w->p3, mirrored, w->c4, w->p5, w->width, w->color);
    }
    if (c->w == SL_SCREEN_W && c->h == SL_SCREEN_H && !g_bg_cache)
    {
        g_bg_cache = (uint32_t *)malloc(bytes);
        if (g_bg_cache)
            memcpy(g_bg_cache, c->px, bytes);
    }
}

// ---------------------------------------------------------------------------
// Panels, tiles, badges, icons

void sl_draw_panel(sl_canvas *c, int x, int y, int w, int h)
{
    sl_fill_rrect(c, x, y, w, h, SL_RADIUS_PANEL, SL_C_PANEL);
    sl_stroke_rrect(c, x, y, w, h, SL_RADIUS_PANEL, 1, SL_C_PANEL_BORDER);
}

void sl_draw_tile(sl_canvas *c, int x, int y, int w, const char *label, const char *link,
                  const char *value, int dots, int active_dot, int focus)
{
    if (focus)
        sl_glow_rrect(c, x, y, w, 108, SL_RADIUS_PANEL, 18, SL_RGBA(76, 141, 255, 77));
    sl_fill_rrect(c, x, y, w, 108, SL_RADIUS_PANEL, SL_C_PANEL);
    sl_stroke_rrect(c, x, y, w, 108, SL_RADIUS_PANEL, 1, focus ? SL_C_FOCUS : SL_C_PANEL_BORDER);
    sl_draw_text(c, SL_FONT_REGULAR, 15, x + 23, y + 13, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, label);
    if (link)
        sl_draw_text(c, SL_FONT_REGULAR, 14, x + w - 23, y + 14, SL_ALIGN_RIGHT, SL_C_LINK, link);
    sl_draw_text(c, SL_FONT_LIGHT, 36, x + 23, y + 36, SL_ALIGN_LEFT, SL_C_TEXT, value);
    int dx = x + 23;
    for (int i = 0; i < dots; i++)
    {
        int dw = i == active_dot ? 18 : 6;
        sl_fill_rrect(c, dx, y + 89, dw, 6, 3, i == active_dot ? SL_C_FOCUS : SL_C_DOT_IDLE);
        dx += dw + 6;
    }
}

int sl_draw_badge_right(sl_canvas *c, int right, int y, int h, int font_px, uint32_t bg, uint32_t fg, const char *text)
{
    int pad = font_px < 14 ? 10 : 12;
    int w = sl_text_width(SL_FONT_SEMIBOLD, font_px, text) + pad * 2;
    sl_fill_rrect(c, right - w, y, w, h, h * 0.5f, bg);
    int lh = sl_line_height(SL_FONT_SEMIBOLD, font_px);
    sl_draw_text(c, SL_FONT_SEMIBOLD, font_px, right - w + pad, y + (h - lh) / 2, SL_ALIGN_LEFT, fg, text);
    return w;
}

void sl_format_minutes(char *out, int out_len, int minutes)
{
    snprintf(out, (size_t)out_len, "%dh %02dm", minutes / 60, minutes % 60);
}
