// Storage tab: free space on each drive, what is using space (donut, pie,
// bars or stacked bar, for the internal drive, the external one or both), the
// largest games and the "not played in 90 days" note. Demo data from the mockup.

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "app.h"
#include "chrome.h"
#include "font.h"
#include "theme.h"

#define DOT "\xC2\xB7"

enum { ID_CHART = 100, ID_DRIVE, ID_BIG0 = 120 };

static const char *const k_chart_names[] = { "Donut", "Pie", "Bars", "Stacked bar" };
static const char *const k_drive_names[] = { "Internal drive", "External drive", "Both drives" };

typedef struct { const char *name; float gb; uint32_t color; } part;

static const part k_internal[] = {
    { "Ghost of Tsushima", 54.3f, SL_HEX(0xe8c877) },     { "God of War", 45.9f, SL_HEX(0x4c8dff) },
    { "Bloodborne", 33.2f, SL_HEX(0xa98be0) },            { "PS1 and PS2 games", 4.9f, SL_HEX(0xb08cd9) },
    { "Apps", 12.6f, SL_HEX(0x7fd6c4) },                  { "Saves", 8.1f, SL_HEX(0xd99ac8) },
    { "Screenshots and videos", 34.7f, SL_HEX(0x6cc7a8) }, { "System", 58.0f, SL_HEX(0x8d9bb3) },
};
static const part k_external[] = {
    { "Red Dead Redemption 2", 121.6f, SL_HEX(0xf08a5d) }, { "The Witcher 3", 47.6f, SL_HEX(0xc9895b) },
    { "Horizon Zero Dawn", 29.8f, SL_HEX(0x5fb3e8) },      { "PSP games", 1.2f, SL_HEX(0xb08cd9) },
};
#define C_FREE SL_HEX(0x1f3260)
#define CAP_INT 862.5f
#define CAP_EXT 1800.0f

typedef struct { part p[16]; int n; float cap, used; } breakdown;

static void build(const sl_app *a, breakdown *b)
{
    b->n = 0;
    b->cap = 0;
    if (a->sto.drive != 1)
    {
        memcpy(b->p + b->n, k_internal, sizeof(k_internal));
        b->n += 8;
        b->cap += CAP_INT;
    }
    if (a->sto.drive != 0)
    {
        memcpy(b->p + b->n, k_external, sizeof(k_external));
        b->n += 4;
        b->cap += CAP_EXT;
    }
    for (int i = 1; i < b->n; i++)     // biggest first, ties keep their order
        for (int j = i; j > 0 && b->p[j].gb > b->p[j - 1].gb; j--)
        {
            part t = b->p[j]; b->p[j] = b->p[j - 1]; b->p[j - 1] = t;
        }
    b->used = 0;
    for (int i = 0; i < b->n; i++)
        b->used += b->p[i].gb;
    b->p[b->n].name = "Free";
    b->p[b->n].gb = b->cap - b->used;
    b->p[b->n].color = C_FREE;
    b->n++;
}

static void fmt_gb(char *out, int n, float v)
{
    if (v >= 1000)
        snprintf(out, (size_t)n, "%.2f TB", v / 1000);
    else
        snprintf(out, (size_t)n, "%.1f GB", v);
}

static void fmt_pct(char *out, int n, float f)
{
    if (f < 0.01f)
        snprintf(out, (size_t)n, "<1%%");
    else
        snprintf(out, (size_t)n, "%d%%", (int)lroundf(f * 100));
}

// Legend swatch; "Free" gets a thin outline so it shows on the panel.
static void swatch(sl_canvas *c, float x, float y, const part *p)
{
    sl_fill_rrect(c, x, y, 14, 14, 4, p->color);
    if (p->color == C_FREE)
        sl_stroke_rrect(c, x, y, 14, 14, 4, 1, SL_C_R1_BORDER);
}

// ---------------------------------------------------------------------------

static void drive_tile(sl_canvas *c, int x, const char *label, float cap, float used, uint32_t fill)
{
    char v[48], free_s[32], u[32], cp[32], sub[80];
    sl_draw_panel(c, x, 213, 440, 140);
    fmt_gb(free_s, sizeof(free_s), cap - used);
    snprintf(v, sizeof(v), "%s free", free_s);
    fmt_gb(u, sizeof(u), used);
    fmt_gb(cp, sizeof(cp), cap);
    snprintf(sub, sizeof(sub), "%s used of %s", u, cp);
    sl_draw_text(c, SL_FONT_REGULAR, 15, x + 23, 228, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, label);
    sl_draw_text(c, SL_FONT_LIGHT, 34, x + 23, 253, SL_ALIGN_LEFT, SL_C_TEXT, v);
    sl_draw_bar(c, x + 23, 306, 394, 8, 4, used / cap, C_FREE, fill);
    sl_draw_text(c, SL_FONT_REGULAR, 14, x + 23, 318, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, sub);
}

static void draw_tiles(sl_canvas *c)
{
    float ui = 0, ue = 0;
    for (int i = 0; i < 8; i++) ui += k_internal[i].gb;
    for (int i = 0; i < 4; i++) ue += k_external[i].gb;
    drive_tile(c, 56, "Internal drive", CAP_INT, ui, SL_C_LOGO_BRIGHT);
    drive_tile(c, 512, "External drive", CAP_EXT, ue, SL_HEX(0x7fd6c4));

    sl_draw_panel(c, 968, 213, 440, 140);
    sl_draw_text(c, SL_FONT_REGULAR, 15, 991, 228, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, "Biggest game");
    sl_draw_text_fit(c, SL_FONT_LIGHT, 30, 991, 253, 394, SL_C_TEXT, "Red Dead Redemption 2");
    sl_draw_text(c, SL_FONT_REGULAR, 14, 991, 300, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, "121.6 GB on the external drive");

    sl_draw_panel(c, 1424, 213, 440, 140);
    sl_draw_text(c, SL_FONT_REGULAR, 15, 1447, 228, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, "Games installed");
    sl_draw_text(c, SL_FONT_LIGHT, 34, 1447, 253, SL_ALIGN_LEFT, SL_C_TEXT, "9");
    sl_draw_text(c, SL_FONT_REGULAR, 14, 1447, 306, SL_ALIGN_LEFT, SL_C_TEXT_MUTED,
                 "5 internal " DOT " 4 external, incl. 3 PS1, PS2 and PSP");
}

// Chip with a controller glyph, as the mockup's chart and drive switches.
static float chip(sl_ui *ui, int id, float right, float y, sl_glyph g, const char *text)
{
    sl_canvas *c = ui->c;
    float w = sl_text_width(SL_FONT_REGULAR, 16, text) + 56, x = right - w, h = 36;
    int focus = sl_ui_is_focus(ui, id);
    if (focus)
        sl_glow_rrect(c, x, y, w, h, h / 2, 18, SL_RGBA(76, 141, 255, 77));
    sl_fill_rrect(c, x, y, w, h, h / 2, SL_C_RAISED);
    sl_stroke_rrect(c, x, y, w, h, h / 2, 1, focus ? SL_C_FOCUS : SL_C_RAISED_BORDER);
    sl_draw_glyph(c, g, x + 9, y + 7);
    sl_draw_text(c, SL_FONT_REGULAR, 16, x + 39, y + 7, SL_ALIGN_LEFT, SL_C_TEXT, text);
    sl_ui_add(ui, id, x, y, w, h);
    return x;
}

static void draw_round(sl_app *a, sl_canvas *c, const breakdown *b)
{
    float frac[16];
    uint32_t col[16];
    for (int i = 0; i < b->n; i++)
    {
        frac[i] = b->p[i].gb / b->cap;
        col[i] = b->p[i].color;
    }
    int pie = a->sto.chart == 1;
    sl_fill_ring(c, 285, 718, pie ? 0 : 132, pie ? 190 : 188, b->n, frac, col);
    if (!pie)
    {
        char pct[16], sub[48], cap[24];
        snprintf(pct, sizeof(pct), "%d%%", (int)lroundf(b->used / b->cap * 100));
        fmt_gb(cap, sizeof(cap), b->cap);
        snprintf(sub, sizeof(sub), "used of %s", cap);
        sl_draw_text(c, SL_FONT_LIGHT, 56, 285, 667, SL_ALIGN_CENTER, SL_C_TEXT, pct);
        sl_draw_text(c, SL_FONT_REGULAR, 16, 285, 735, SL_ALIGN_CENTER, SL_C_TEXT_MUTED, sub);
    }
    float y = 718 - (b->n * 32 - 8) / 2.0f;
    for (int i = 0; i < b->n; i++, y += 32)
    {
        char p[16], v[24];
        fmt_pct(p, sizeof(p), b->p[i].gb / b->cap);
        fmt_gb(v, sizeof(v), b->p[i].gb);
        swatch(c, 541, y + 5, &b->p[i]);
        sl_draw_text(c, SL_FONT_REGULAR, 17, 567, y, SL_ALIGN_LEFT, SL_C_TEXT, b->p[i].name);
        sl_draw_text(c, SL_FONT_REGULAR, 17, 978, y, SL_ALIGN_RIGHT, SL_C_TEXT_MUTED, p);
        sl_draw_text(c, SL_FONT_SEMIBOLD, 17, 1091, y, SL_ALIGN_RIGHT, SL_C_TEXT, v);
    }
}

static void draw_bars(sl_canvas *c, const breakdown *b)
{
    float max = 0;
    for (int i = 0; i < b->n; i++)
        if (b->p[i].gb > max)
            max = b->p[i].gb;
    float y = 454;
    for (int i = 0; i < b->n; i++, y += 42)
    {
        char v[24];
        fmt_gb(v, sizeof(v), b->p[i].gb);
        sl_draw_text_fit(c, SL_FONT_REGULAR, 17, 85, y + 3, 226, SL_C_TEXT, b->p[i].name);
        float f = b->p[i].gb / max;
        if (f < 0.01f)
            f = 0.01f;
        sl_fill_rrect(c, 321, y, 654, 30, 10, SL_C_CAL_0);
        float w = 654 * f;
        sl_fill_rrect(c, 321, y, w, 30, w < 20 ? w / 2 : 10, b->p[i].color);
        if (b->p[i].color == C_FREE)
            sl_stroke_rrect(c, 321, y, w, 30, 10, 1, SL_C_R1_BORDER);
        sl_draw_text(c, SL_FONT_SEMIBOLD, 17, 1091, y + 3, SL_ALIGN_RIGHT, SL_C_TEXT, v);
    }
}

static void draw_stacked(sl_canvas *c, const breakdown *b)
{
    // Segments share the bar's width (minus 3 px gaps), each at least 4 px.
    float total = 1006 - 3.0f * (b->n - 1), sum = 0;
    for (int i = 0; i < b->n; i++)
        sum += b->p[i].gb;
    float w[16];
    for (int i = 0; i < b->n; i++)
    {
        w[i] = b->p[i].gb / sum * total;
        if (w[i] < 4)
            w[i] = 4;
    }
    float x = 85;
    const float r = 12;
    for (int i = 0; i < b->n; i++)
    {
        int first = i == 0, last = i == b->n - 1;
        if (first || last)
        {
            // Round only the outer corners.
            sl_fill_rrect(c, x, 458, w[i], 56, r, b->p[i].color);
            sl_fill_rect(c, (int)(first ? x + r : x), 458, (int)(w[i] - r), 56, b->p[i].color);
        }
        else
            sl_fill_rect(c, (int)lroundf(x), 458, (int)lroundf(x + w[i]) - (int)lroundf(x), 56, b->p[i].color);
        x += w[i] + 3;
    }
    for (int i = 0; i < b->n; i++)
    {
        float lx = i % 2 ? 608 : 85, y = 538 + (i / 2) * 36;
        char v[24];
        fmt_gb(v, sizeof(v), b->p[i].gb);
        swatch(c, lx, y + 5, &b->p[i]);
        sl_draw_text_fit(c, SL_FONT_REGULAR, 17, lx + 26, y, 330, SL_C_TEXT, b->p[i].name);
        sl_draw_text(c, SL_FONT_SEMIBOLD, 17, lx + 483, y, SL_ALIGN_RIGHT, SL_C_TEXT, v);
    }
}

typedef struct { const char *name; int ext; float gb; } big_game;
static const big_game k_big[] = {
    { "Red Dead Redemption 2", 1, 121.6f }, { "Ghost of Tsushima", 0, 54.3f }, { "The Witcher 3", 1, 47.6f },
    { "God of War", 0, 45.9f }, { "Bloodborne", 0, 33.2f }, { "Horizon Zero Dawn", 1, 29.8f },
};

static void draw_largest(sl_app *a, sl_ui *ui)
{
    sl_canvas *c = ui->c;
    sl_draw_panel(c, 1140, 373, 724, 637);
    sl_draw_text(c, SL_FONT_SEMIBOLD, 22, 1167, 394, SL_ALIGN_LEFT, SL_C_TEXT, "Largest games");
    for (int i = 0; i < 6; i++)
    {
        const big_game *g = &k_big[i];
        float y = 444 + 68 * i;
        if (sl_ui_is_focus(ui, ID_BIG0 + i))
        {
            sl_glow_rrect(c, 1155, y - 8, 694, 60, 14, 18, SL_C_FOCUS_GLOW);
            sl_fill_rrect(c, 1155, y - 8, 694, 60, 14, SL_C_ROW_SELECTED);
            sl_stroke_rrect(c, 1155, y - 8, 694, 60, 14, 2, SL_C_FOCUS);
        }
        int tx = 1167;
        if (a->set.t[ST_ICONS])
        {
            sl_draw_game_icon2(c, g->name, 1167, y, 32, 9, 12);
            tx = 1211;
        }
        sl_draw_text(c, SL_FONT_REGULAR, 17, tx, y + 4, SL_ALIGN_LEFT, SL_C_TEXT, g->name);
        sl_draw_badge_right(c, 1729, y + 4, 24, 13, g->ext ? SL_C_BADGE_EXT_BG : SL_C_BADGE_INT_BG,
                            g->ext ? SL_C_BADGE_EXT_FG : SL_C_BADGE_INT_FG, g->ext ? "External" : "Internal");
        char v[24];
        fmt_gb(v, sizeof(v), g->gb);
        sl_draw_text(c, SL_FONT_SEMIBOLD, 17, 1837, y + 4, SL_ALIGN_RIGHT, SL_C_TEXT, v);
        sl_draw_bar(c, 1167, y + 38, 670, 6, 3, g->gb / 121.6f, SL_C_CAL_0,
                    g->ext ? SL_HEX(0x7fd6c4) : SL_C_LOGO_BRIGHT);
        sl_ui_add(ui, ID_BIG0 + i, 1155, y - 8, 694, 60);
    }
    sl_fill_rrect(c, 1167, 893, 670, 96, 18, SL_C_RAISED);
    sl_draw_text(c, SL_FONT_SEMIBOLD, 17, 1185, 907, SL_ALIGN_LEFT, SL_C_TEXT, "Not played in 90 days");
    sl_draw_text_wrap(c, SL_FONT_REGULAR, 15, 1185, 933, 634, 21, SL_C_TEXT_SOFT,
                      "6 games use 137.8 GB, the biggest being Ghost of Tsushima, The Witcher 3 and "
                      "Horizon Zero Dawn. If you uninstall them, their playtime and trophies stay.");
}

void sl_storage_draw(sl_app *a, sl_ui *ui)
{
    sl_canvas *c = ui->c;
    sl_app_page_title(c, "Storage", "Internal and external drives on Living Room PS4");
    draw_tiles(c);

    sl_draw_panel(c, 56, 373, 1064, 637);
    sl_draw_text(c, SL_FONT_SEMIBOLD, 22, 85, 396, SL_ALIGN_LEFT, SL_C_TEXT, "What's using space");
    float dx = chip(ui, ID_DRIVE, 1090, 394, SL_GLYPH_SQUARE, k_drive_names[a->sto.drive]);
    chip(ui, ID_CHART, dx - 12, 394, SL_GLYPH_TRIANGLE, k_chart_names[a->sto.chart]);

    breakdown b;
    build(a, &b);
    if (a->sto.chart <= 1)
        draw_round(a, c, &b);
    else if (a->sto.chart == 2)
        draw_bars(c, &b);
    else
        draw_stacked(c, &b);
    draw_largest(a, ui);

    static const sl_glyph g[] = { SL_GLYPH_CROSS, SL_GLYPH_CIRCLE, SL_GLYPH_TRIANGLE, SL_GLYPH_SQUARE };
    static const char *const labels[] = { "Open game", "Back", "Chart", "Drive" };
    sl_app_hints(c, g, labels, 4);
}

int sl_storage_input(sl_app *a, sl_ui *ui, sl_input in)
{
    int f = ui->focus;
    if (in == SL_IN_TRIANGLE || (in == SL_IN_CROSS && f == ID_CHART))
    {
        a->sto.chart = (a->sto.chart + 1) % 4;
        return 1;
    }
    if (in == SL_IN_SQUARE || (in == SL_IN_CROSS && f == ID_DRIVE))
    {
        a->sto.drive = (a->sto.drive + 1) % 3;
        return 1;
    }
    if (in == SL_IN_CROSS && f >= ID_BIG0 && f < ID_BIG0 + 6)
    {
        // "Open game": show it in the Library.
        const sl_demo_game *g = sl_demo_game_by_name(k_big[f - ID_BIG0].name);
        if (g)
        {
            a->tab_focus[TAB_STORAGE] = f;
            sl_library_show_game(a, ui, g->key);
        }
        return 1;
    }
    return 0;
}
