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

void sl_draw_background(sl_canvas *c)
{
    size_t bytes = (size_t)c->w * c->h * 4;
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
// Top bar

static const char *k_tab_names[SL_TAB_COUNT] = {
    "Library", "Activity", "Trophies", "Storage", "Export", "Settings"
};

void sl_draw_chevron(sl_canvas *c, float cx, float cy, uint32_t color)
{
    sl_point pts[3] = { {cx - 4.5f, cy - 2.2f}, {cx, cy + 2.3f}, {cx + 4.5f, cy - 2.2f} };
    sl_stroke_path(c, pts, 3, 1.8f, color);
}

void sl_draw_top_bar(sl_canvas *c, sl_tab active, const char *user_name, const char *clock)
{
    // Logo: three bars, then the wordmark.
    sl_fill_rrect(c, 56 + 3,  39 + 14, 7, 17, 3, SL_C_LOGO_DIM);
    sl_fill_rrect(c, 56 + 13, 39 + 4,  7, 27, 3, SL_C_LOGO_BRIGHT);
    sl_fill_rrect(c, 56 + 23, 39 + 10, 7, 21, 3, SL_C_LOGO_DIM);
    sl_draw_text(c, SL_FONT_LOGO, 28, 102, 40, SL_ALIGN_LEFT, SL_C_TEXT, "sleepless");

    // Tabs: pills with 22 px side padding, 6 px apart.
    int x = 276;
    for (int i = 0; i < SL_TAB_COUNT; i++)
    {
        sl_font_id font = i == (int)active ? SL_FONT_SEMIBOLD : SL_FONT_REGULAR;
        int w = sl_text_width(font, 17, k_tab_names[i]) + 44;
        if (i == (int)active)
        {
            sl_fill_rrect(c, x, 34, w, 44, 22, SL_C_TAB_ACTIVE_BG);
            sl_draw_text(c, font, 17, x + 22, 44, SL_ALIGN_LEFT, SL_C_TEXT_ON_LIGHT, k_tab_names[i]);
        }
        else
            sl_draw_text(c, font, 17, x + 22, 44, SL_ALIGN_LEFT, SL_C_TEXT_SOFT, k_tab_names[i]);
        x += w + 6;
    }

    // Clock, right-aligned to the margin, and the user pill 20 px to its left.
    int clock_w = sl_draw_text(c, SL_FONT_LIGHT, 22, SL_SCREEN_W - SL_MARGIN_X, 40, SL_ALIGN_RIGHT, SL_C_TEXT, clock);
    int name_w = sl_text_width(SL_FONT_REGULAR, 17, user_name);
    int select_w = name_w + 44 > 80 ? name_w + 44 : 80;
    int pill_w = 1 + 6 + 36 + 10 + select_w + 10 + 1;
    int pill_x = SL_SCREEN_W - SL_MARGIN_X - clock_w - 20 - pill_w;
    sl_fill_rrect(c, pill_x, 31, pill_w, 50, 25, SL_C_PANEL);
    sl_stroke_rrect(c, pill_x, 31, pill_w, 50, 25, 1, SL_C_PANEL_BORDER);
    sl_fill_circle(c, pill_x + 7 + 18, 31 + 25, 18, SL_C_AVATAR);
    char initial[8] = {0};
    initial[0] = user_name[0] ? user_name[0] : '?';
    sl_draw_text(c, SL_FONT_BOLD, 17, pill_x + 7 + 18, 44, SL_ALIGN_CENTER, SL_C_TEXT_BRIGHT, initial);
    int sel_x = pill_x + 1 + 6 + 36 + 10;
    sl_draw_text(c, SL_FONT_REGULAR, 17, sel_x, 44, SL_ALIGN_LEFT, SL_C_TEXT, user_name);
    sl_draw_chevron(c, sel_x + select_w - 8, 56, SL_C_TEXT);
}

// ---------------------------------------------------------------------------
// Controller hints

void sl_draw_hints(sl_canvas *c, const sl_hint *hints, int count)
{
    int x = SL_MARGIN_X;
    const int y = 1033;
    for (int i = 0; i < count; i++)
    {
        float cx = x + 11, cy = y + 11;
        sl_fill_circle(c, cx, cy, 10, SL_C_HINT_DISC);
        if (hints[i].button == SL_HINT_CROSS)
        {
            sl_point a[2] = { {x + 7.0f, y + 7.0f}, {x + 15.0f, y + 15.0f} };
            sl_point b[2] = { {x + 15.0f, y + 7.0f}, {x + 7.0f, y + 15.0f} };
            sl_stroke_path(c, a, 2, 2, SL_C_HINT_CROSS);
            sl_stroke_path(c, b, 2, 2, SL_C_HINT_CROSS);
        }
        else if (hints[i].button == SL_HINT_CIRCLE)
            sl_stroke_circle(c, cx, cy, 5, 2, SL_C_HINT_CIRCLE);
        else
        {
            sl_point t[4] = { {x + 11.0f, y + 6.0f}, {x + 16.5f, y + 15.0f}, {x + 5.5f, y + 15.0f}, {x + 11.0f, y + 6.0f} };
            sl_stroke_path(c, t, 4, 2, SL_C_HINT_TRIANGLE);
        }
        int w = sl_draw_text(c, SL_FONT_REGULAR, 15, x + 30, y + 1, SL_ALIGN_LEFT, SL_C_TEXT_SOFT, hints[i].label);
        x += 30 + w + 28;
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
                  const char *value, int dots, int active_dot)
{
    sl_draw_panel(c, x, y, w, 108);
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
    int w = sl_text_width(SL_FONT_SEMIBOLD, font_px, text) + 24;
    sl_fill_rrect(c, right - w, y, w, h, h * 0.5f, bg);
    int lh = sl_line_height(SL_FONT_SEMIBOLD, font_px);
    sl_draw_text(c, SL_FONT_SEMIBOLD, font_px, right - w + 12, y + (h - lh) / 2, SL_ALIGN_LEFT, fg, text);
    return w;
}

// Background and initials colour pairs used for game icons in the mockup.
static const uint32_t k_tints[][2] = {
    { SL_RGB(58, 45, 82),  SL_RGB(215, 200, 240) },  // purple
    { SL_RGB(90, 42, 28),  SL_RGB(244, 195, 168) },  // rust
    { SL_RGB(36, 54, 92),  SL_RGB(185, 208, 245) },  // blue
    { SL_RGB(31, 61, 51),  SL_RGB(168, 224, 200) },  // green
    { SL_RGB(61, 35, 80),  SL_RGB(226, 184, 245) },  // violet
    { SL_RGB(77, 58, 20),  SL_RGB(240, 216, 154) },  // gold
    { SL_RGB(74, 58, 18),  SL_RGB(242, 217, 140) },  // amber
    { SL_RGB(59, 31, 79),  SL_RGB(220, 180, 247) },  // plum
    { SL_RGB(71, 48, 26),  SL_RGB(240, 200, 156) },  // brown
    { SL_RGB(64, 41, 28),  SL_RGB(232, 196, 164) },  // clay
    { SL_RGB(23, 61, 74),  SL_RGB(168, 220, 239) },  // teal
};
#define TINT_COUNT ((int)(sizeof(k_tints) / sizeof(k_tints[0])))

void sl_draw_game_icon(sl_canvas *c, int x, int y, int size, int radius, int font_px,
                       int tint, const char *key, const char *initials)
{
    if (tint < 0 || tint >= TINT_COUNT)
    {
        uint32_t h = 2166136261u;   // FNV-1a of the title ID, so a game keeps its colour
        for (const char *p = key; p && *p; p++)
            h = (h ^ (unsigned char)*p) * 16777619u;
        tint = (int)(h % TINT_COUNT);
    }
    sl_fill_rrect(c, x, y, size, size, radius, k_tints[tint][0]);
    int lh = sl_line_height(SL_FONT_BOLD, font_px);
    sl_draw_text_ls(c, SL_FONT_BOLD, font_px, x + size * 0.5f, y + (size - lh) / 2, SL_ALIGN_CENTER,
                    font_px * 0.02f, k_tints[tint][1], initials);
}

void sl_format_minutes(char *out, int out_len, int minutes)
{
    snprintf(out, (size_t)out_len, "%dh %02dm", minutes / 60, minutes % 60);
}
