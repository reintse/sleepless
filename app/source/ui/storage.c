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

typedef struct { char name[128]; float gb; uint32_t color; int game; } part;

#define C_FREE SL_HEX(0x1f3260)
#define MAX_PARTS 24
#define NAMED_GAMES 14   // games shown by name; any smaller ones are counted together

static const uint32_t k_game_colors[NAMED_GAMES] = {
    SL_HEX(0xe8c877), SL_HEX(0x4c8dff), SL_HEX(0xa98be0), SL_HEX(0xf08a5d), SL_HEX(0x5fb3e8),
    SL_HEX(0xc9895b), SL_HEX(0xd99ac8), SL_HEX(0x9cc47a), SL_HEX(0xe86f7a), SL_HEX(0x6fd3a8),
    SL_HEX(0xb7c4e0), SL_HEX(0xf2b25c), SL_HEX(0x7a8cf0), SL_HEX(0xc2e06a),
};

typedef struct { part p[MAX_PARTS + 1]; int n; float cap, used; int known; } breakdown;

static int on_drive(const sl_game *g, int drive)
{
    if (g->where == W_INTERNAL || g->where == W_SYSTEM)
        return drive != 1;
    if (g->where == W_EXTERNAL)
        return drive != 0;
    return 0;
}

// Drives to choose from: 0 internal, 1 external, 2 both (only with an external drive).
static int drive_count(void) { return sl_data_get()->external_card.known ? 3 : 1; }

static void build(const sl_app *a, breakdown *b)
{
    const sl_data *d = sl_data_get();
    int drive = a->sto.drive % drive_count();
    memset(b, 0, sizeof(*b));
    const sl_drive *ext = &d->external_card;     // extended storage, or a USB drive
    b->known = (drive != 1 && d->internal.known) || (drive != 0 && ext->known);
    if (drive != 1 && d->internal.known)
        b->cap += (float)(d->internal.total / 1e9);
    if (drive != 0 && ext->known)
        b->cap += (float)(ext->total / 1e9);
    float used = 0;
    if (drive != 1 && d->internal.known)
        used += (float)((d->internal.total - d->internal.free) / 1e9);
    if (drive != 0 && ext->known)
        used += (float)((ext->total - ext->free) / 1e9);

    // The biggest games by name, then the rest grouped.
    int order[SL_MAX_GAMES], n = 0;
    for (int i = 0; i < d->game_count; i++)
        if (on_drive(&d->games[i], drive) && d->games[i].bytes > 0)
            order[n++] = i;
    for (int i = 1; i < n; i++)
        for (int j = i; j > 0 && d->games[order[j]].bytes > d->games[order[j - 1]].bytes; j--)
        {
            int t = order[j]; order[j] = order[j - 1]; order[j - 1] = t;
        }
    float other_games = 0, apps = 0, known = 0, saves = 0;
    int named = 0, others = 0;
    for (int k = 0; k < n; k++)
    {
        const sl_game *g = &d->games[order[k]];
        float gb = (float)(g->bytes / 1e9);
        known += gb;
        if (g->homebrew || g->sys)
            apps += gb;
        else if (named < NAMED_GAMES)
        {
            part *p = &b->p[b->n++];
            snprintf(p->name, sizeof(p->name), "%s", g->name);
            p->gb = gb;
            p->color = k_game_colors[named];
            p->game = order[k];
            named++;
        }
        else
        {
            other_games += gb;
            others++;
        }
    }
    if (drive != 1)
        for (int i = 0; i < d->game_count; i++)
            saves += (float)(d->games[i].save_bytes / 1e9);
    if (other_games > 0)
    {
        part *p = &b->p[b->n++];
        snprintf(p->name, sizeof(p->name), "%d smaller game%s", others, others == 1 ? "" : "s");
        p->gb = other_games;
        p->color = SL_HEX(0x5d6b85);
        p->game = -1;
    }
    if (apps > 0)
    {
        part *p = &b->p[b->n++];
        snprintf(p->name, sizeof(p->name), "Apps and homebrew");
        p->gb = apps;
        p->color = SL_HEX(0x7fd6c4);
        p->game = -1;
    }
    if (saves > 0.0005f)
    {
        part *p = &b->p[b->n++];
        snprintf(p->name, sizeof(p->name), "Saves");
        p->gb = saves;
        p->color = SL_HEX(0xd99ac8);
        p->game = -1;
        known += saves;
    }
    // What the drive uses beyond the games: system files, captures, add-ons...
    if (b->known && used > known)
    {
        part *p = &b->p[b->n++];
        snprintf(p->name, sizeof(p->name), "%s", drive == 0 ? "System, captures and other"
                                                  : drive == 1 && !d->external.known ? "Files on the drive"
                                                                                      : "System and other files");
        p->gb = used - known;
        p->color = SL_HEX(0x8d9bb3);
        p->game = -1;
    }
    // Order: the named games (already biggest first), then the groups as
    // added (smaller games, apps, saves, system), then free space.
    b->used = b->known ? used : known;
    if (!b->known)
        b->cap = known;
    if (b->known)
    {
        part *p = &b->p[b->n++];
        snprintf(p->name, sizeof(p->name), "Free");
        p->gb = b->cap - b->used > 0 ? b->cap - b->used : 0;
        p->color = C_FREE;
        p->game = -1;
    }
    if (b->cap <= 0)
        b->cap = 1;
}

static void fmt_gb(char *out, int n, float v)
{
    if (v >= 1000)
        snprintf(out, (size_t)n, "%.2f TB", v / 1000);
    else if (v >= 1 || v == 0)
        snprintf(out, (size_t)n, "%.1f GB", v);
    else
        snprintf(out, (size_t)n, "%.0f MB", v * 1000 < 1 ? 1 : v * 1000);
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

static void drive_tile(sl_canvas *c, int x, const char *label, const sl_drive *dr, uint32_t fill, const char *none)
{
    char v[48], free_s[32], u[32], cp[32], sub[80];
    sl_draw_panel(c, x, 213, 440, 140);
    sl_draw_text(c, SL_FONT_REGULAR, 15, x + 23, 228, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, label);
    if (!dr->known)
    {
        sl_draw_text(c, SL_FONT_LIGHT, 34, x + 23, 253, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, "Not found");
        sl_draw_text(c, SL_FONT_REGULAR, 14, x + 23, 318, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, none);
        return;
    }
    float cap = (float)(dr->total / 1e9), used = (float)((dr->total - dr->free) / 1e9);
    fmt_gb(free_s, sizeof(free_s), cap - used);
    snprintf(v, sizeof(v), "%s free", free_s);
    fmt_gb(u, sizeof(u), used);
    fmt_gb(cp, sizeof(cp), cap);
    snprintf(sub, sizeof(sub), "%s used of %s", u, cp);
    sl_draw_text(c, SL_FONT_LIGHT, 34, x + 23, 253, SL_ALIGN_LEFT, SL_C_TEXT, v);
    sl_draw_bar(c, x + 23, 306, 394, 8, 4, cap > 0 ? used / cap : 0, C_FREE, fill);
    sl_draw_text(c, SL_FONT_REGULAR, 14, x + 23, 318, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, sub);
}

static int is_game(const sl_game *g)
{
    return !g->sys && !g->homebrew && (g->where == W_INTERNAL || g->where == W_EXTERNAL);
}

static void draw_tiles(sl_canvas *c)
{
    const sl_data *d = sl_data_get();
    drive_tile(c, 56, "Internal drive", &d->internal, SL_C_LOGO_BRIGHT, "The console did not report its size");
    char label[100];
    snprintf(label, sizeof(label), "External drive%s%s", d->external_name[0] ? " " DOT " " : "", d->external_name);
    drive_tile(c, 512, label, &d->external_card, SL_HEX(0x7fd6c4), "No extended storage or USB drive connected");

    int big = -1, games = 0, in = 0, ext = 0, apps = 0;
    for (int i = 0; i < d->game_count; i++)
    {
        const sl_game *g = &d->games[i];
        if (is_game(g))
        {
            games++;
            if (g->where == W_EXTERNAL) ext++; else in++;
            if (big < 0 || g->bytes > d->games[big].bytes)
                big = i;
        }
        else if (g->homebrew && !g->sys && (g->where == W_INTERNAL || g->where == W_EXTERNAL))
            apps++;
    }
    sl_draw_panel(c, 968, 213, 440, 140);
    sl_draw_text(c, SL_FONT_REGULAR, 15, 991, 228, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, "Biggest game");
    if (big >= 0)
    {
        char sz[24], sub[80];
        sl_size_label(d->games[big].bytes, sz, sizeof(sz));
        snprintf(sub, sizeof(sub), "%s on the %s drive", sz, d->games[big].where == W_EXTERNAL ? "external" : "internal");
        sl_draw_text_fit(c, SL_FONT_LIGHT, 30, 991, 253, 394, SL_C_TEXT, d->games[big].name);
        sl_draw_text(c, SL_FONT_REGULAR, 14, 991, 300, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, sub);
    }
    else
        sl_draw_text(c, SL_FONT_LIGHT, 30, 991, 253, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, "None installed");

    char v[16], sub[96];
    snprintf(v, sizeof(v), "%d", games);
    snprintf(sub, sizeof(sub), "%d internal " DOT " %d external " DOT " plus %d app%s", in, ext, apps, apps == 1 ? "" : "s");
    sl_draw_panel(c, 1424, 213, 440, 140);
    sl_draw_text(c, SL_FONT_REGULAR, 15, 1447, 228, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, "Games installed");
    sl_draw_text(c, SL_FONT_LIGHT, 34, 1447, 253, SL_ALIGN_LEFT, SL_C_TEXT, v);
    sl_draw_text_fit(c, SL_FONT_REGULAR, 14, 1447, 306, 394, SL_C_TEXT_MUTED, sub);
}

// Chip with a controller glyph, as the mockup's chart and drive switches.
static float chip(sl_ui *ui, int id, float right, float y, sl_glyph g, const char *text)
{
    sl_canvas *c = ui->c;
    float w = sl_text_width(SL_FONT_REGULAR, 16, text) + 56, x = right - w, h = 36;
    int focus = sl_ui_is_focus(ui, id);
    sl_fill_rrect(c, x, y, w, h, h / 2, SL_C_RAISED);
    sl_stroke_rrect(c, x, y, w, h, h / 2, 1, SL_C_RAISED_BORDER);
    if (focus)
        sl_draw_focus_around(c, x, y, w, h, h / 2);
    sl_draw_glyph(c, g, x + 9, y + 7);
    sl_draw_text(c, SL_FONT_REGULAR, 16, x + 39, y + 7, SL_ALIGN_LEFT, SL_C_TEXT, text);
    sl_ui_add(ui, id, x, y, w, h);
    return x;
}

static void draw_round(sl_app *a, sl_canvas *c, const breakdown *b)
{
    float frac[MAX_PARTS + 1];
    uint32_t col[MAX_PARTS + 1];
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
    // Rows get closer together when there are many, to fit the panel.
    float pitch = b->n <= 14 ? 32 : 532.0f / b->n;
    int px = pitch >= 30 ? 17 : 16;
    float y = 718 - (b->n * pitch - 8) / 2.0f;
    for (int i = 0; i < b->n; i++, y += pitch)
    {
        char p[16], v[24];
        fmt_pct(p, sizeof(p), b->p[i].gb / b->cap);
        fmt_gb(v, sizeof(v), b->p[i].gb);
        swatch(c, 541, y + 5, &b->p[i]);
        sl_draw_text_fit(c, SL_FONT_REGULAR, px, 567, y, 340, SL_C_TEXT, b->p[i].name);
        sl_draw_text(c, SL_FONT_REGULAR, px, 978, y, SL_ALIGN_RIGHT, SL_C_TEXT_MUTED, p);
        sl_draw_text(c, SL_FONT_SEMIBOLD, px, 1091, y, SL_ALIGN_RIGHT, SL_C_TEXT, v);
    }
}

static void draw_bars(sl_canvas *c, const breakdown *b)
{
    float max = 0;
    for (int i = 0; i < b->n; i++)
        if (b->p[i].gb > max)
            max = b->p[i].gb;
    float pitch = b->n <= 12 ? 42 : 536.0f / b->n, bh = pitch - 12, r = bh < 20 ? bh / 2 : 10;
    int px = pitch >= 36 ? 17 : 15;
    float y = 454;
    for (int i = 0; i < b->n; i++, y += pitch)
    {
        char v[24];
        float ty = y + (bh - sl_line_height(SL_FONT_REGULAR, px)) / 2;
        fmt_gb(v, sizeof(v), b->p[i].gb);
        sl_draw_text_fit(c, SL_FONT_REGULAR, px, 85, ty, 226, SL_C_TEXT, b->p[i].name);
        float f = b->p[i].gb / max;
        if (f < 0.01f)
            f = 0.01f;
        sl_fill_rrect(c, 321, y, 654, bh, r, SL_C_CAL_0);
        float w = 654 * f;
        sl_fill_rrect(c, 321, y, w, bh, w < 2 * r ? w / 2 : r, b->p[i].color);
        if (b->p[i].color == C_FREE)
            sl_stroke_rrect(c, 321, y, w, bh, r, 1, SL_C_R1_BORDER);
        sl_draw_text(c, SL_FONT_SEMIBOLD, px, 1091, ty, SL_ALIGN_RIGHT, SL_C_TEXT, v);
    }
}

static void draw_stacked(sl_canvas *c, const breakdown *b)
{
    // Segments share the bar's width (minus 3 px gaps), each at least 4 px.
    float total = 1006 - 3.0f * (b->n - 1), sum = 0;
    for (int i = 0; i < b->n; i++)
        sum += b->p[i].gb;
    float w[MAX_PARTS + 1];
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
        float lx = i % 2 ? 608 : 85, y = 538 + (i / 2) * (b->n <= 24 ? 36 : 30);
        char v[24];
        fmt_gb(v, sizeof(v), b->p[i].gb);
        swatch(c, lx, y + 5, &b->p[i]);
        sl_draw_text_fit(c, SL_FONT_REGULAR, 17, lx + 26, y, 330, SL_C_TEXT, b->p[i].name);
        sl_draw_text(c, SL_FONT_SEMIBOLD, 17, lx + 483, y, SL_ALIGN_RIGHT, SL_C_TEXT, v);
    }
}

#define BIG_ROWS 8

static int largest(int *out)
{
    const sl_data *d = sl_data_get();
    int n = 0;
    for (int i = 0; i < d->game_count; i++)
        if (is_game(&d->games[i]) && d->games[i].bytes > 0)
        {
            out[n++] = i;
            for (int j = n - 1; j > 0 && d->games[out[j]].bytes > d->games[out[j - 1]].bytes; j--)
            {
                int t = out[j]; out[j] = out[j - 1]; out[j - 1] = t;
            }
            if (n > BIG_ROWS)
                n = BIG_ROWS;
        }
    return n;
}

static void draw_largest(sl_app *a, sl_ui *ui)
{
    sl_canvas *c = ui->c;
    const sl_data *d = sl_data_get();
    sl_draw_panel(c, 1140, 373, 724, 637);
    sl_draw_text(c, SL_FONT_SEMIBOLD, 22, 1167, 394, SL_ALIGN_LEFT, SL_C_TEXT, "Largest games");
    int big[BIG_ROWS + 1];
    int n = largest(big);
    if (!n)
        sl_draw_text(c, SL_FONT_REGULAR, 17, 1167, 444, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, "No installed games found.");
    for (int i = 0; i < n; i++)
    {
        const sl_game *g = &d->games[big[i]];
        float y = 440 + 52 * i;
        if (sl_ui_is_focus(ui, ID_BIG0 + i))
        {
            sl_fill_rrect(c, 1155, y - 5, 694, 48, 12, SL_C_ROW_SELECTED);
            sl_draw_focus(c, 1155, y - 5, 694, 48, 12, 3);
        }
        int tx = 1167;
        if (a->set.t[ST_ICONS])
        {
            sl_draw_game_icon2(c, g, 1167, y + 1, 36, 9, 12);
            tx = 1211;
        }
        int ext = g->where == W_EXTERNAL;
        int bw = sl_draw_badge_right(c, 1729, y + 1, 24, 13, ext ? SL_C_BADGE_EXT_BG : SL_C_BADGE_INT_BG,
                                     ext ? SL_C_BADGE_EXT_FG : SL_C_BADGE_INT_FG, ext ? "External" : "Internal");
        sl_draw_text_fit(c, SL_FONT_REGULAR, 17, tx, y + 1, 1729 - bw - 14 - tx, SL_C_TEXT, g->name);
        char v[24];
        sl_size_label(g->bytes, v, sizeof(v));
        sl_draw_text(c, SL_FONT_SEMIBOLD, 17, 1837, y + 1, SL_ALIGN_RIGHT, SL_C_TEXT, v);
        sl_draw_bar(c, tx, y + 30, 1837 - tx, 5, 2.5f, (float)(g->bytes / d->games[big[0]].bytes), SL_C_CAL_0,
                    ext ? SL_HEX(0x7fd6c4) : SL_C_LOGO_BRIGHT);
        sl_ui_add(ui, ID_BIG0 + i, 1155, y - 5, 694, 48);
    }

    // Installed games nobody has played for 90 days (or since tracking began,
    // when that is more recent).
    long since = sl_day_start(SL_DAYS - 90);
    int tracked_short = !d->tracking_since || d->tracking_since > since;
    int count = 0, top[3];
    int nt = 0;
    double bytes = 0;
    for (int i = 0; i < d->game_count; i++)
    {
        const sl_game *g = &d->games[i];
        if (!is_game(g))
            continue;
        long first, last;
        sl_game_played(sl_profile_all(), i, &first, &last);
        if (last && last >= since)
            continue;
        count++;
        bytes += g->bytes;
        // Remember the three biggest.
        int k;
        if (nt < 3)
            k = nt++;
        else if (g->bytes > d->games[top[2]].bytes)
            k = 2;
        else
            continue;
        top[k] = i;
        for (int j = k; j > 0 && d->games[top[j]].bytes > d->games[top[j - 1]].bytes; j--)
        {
            int t = top[j]; top[j] = top[j - 1]; top[j - 1] = t;
        }
    }
    char text[400], sz[24], since_s[32] = "";
    if (d->tracking_since)
        sl_date_label(d->tracking_since, since_s, sizeof(since_s));
    sl_size_label(bytes, sz, sizeof(sz));
    if (!count)
        snprintf(text, sizeof(text), "Every installed game has been played recently.");
    else
    {
        int l = snprintf(text, sizeof(text), "%d game%s use%s %s, the biggest being ", count, count == 1 ? "" : "s",
                         count == 1 ? "s" : "", sz);
        for (int k = 0; k < nt && l < (int)sizeof(text); k++)
            l += snprintf(text + l, sizeof(text) - (size_t)l, "%s%s", d->games[top[k]].name,
                          k == nt - 1 ? ". " : k == nt - 2 ? " and " : ", ");
        if (l < (int)sizeof(text))
            snprintf(text + l, sizeof(text) - (size_t)l, "If you uninstall them, their playtime and trophies stay.");
    }
    char title[96];
    if (tracked_short && d->tracking_since)
        snprintf(title, sizeof(title), "Not played since tracking began (%s)", since_s);
    else if (tracked_short)
        snprintf(title, sizeof(title), "Not played since tracking began");
    else
        snprintf(title, sizeof(title), "Not played in 90 days");
    sl_fill_rrect(c, 1167, 873, 670, 116, 18, SL_C_RAISED);
    sl_draw_text_fit(c, SL_FONT_SEMIBOLD, 17, 1185, 885, 634, SL_C_TEXT, title);
    sl_draw_text_wrap(c, SL_FONT_REGULAR, 15, 1185, 911, 634, 21, SL_C_TEXT_SOFT, text);
}

void sl_storage_draw(sl_app *a, sl_ui *ui)
{
    sl_canvas *c = ui->c;
    char sub[128];
    snprintf(sub, sizeof(sub), "Internal and external drives on %s", sl_data_get()->console_name);
    sl_app_page_title(c, "Storage", sub);
    draw_tiles(c);

    sl_draw_panel(c, 56, 373, 1064, 637);
    sl_draw_text(c, SL_FONT_SEMIBOLD, 22, 85, 396, SL_ALIGN_LEFT, SL_C_TEXT, "What's using space");
    float dx = chip(ui, ID_DRIVE, 1090, 394, SL_GLYPH_SQUARE, k_drive_names[a->sto.drive % drive_count()]);
    chip(ui, ID_CHART, dx - 12, 394, SL_GLYPH_TRIANGLE, k_chart_names[a->sto.chart]);

    static breakdown b;
    build(a, &b);
    if (b.n == 0)
        sl_draw_text(c, SL_FONT_REGULAR, 17, 85, 460, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, "Nothing to show for this drive.");
    else if (a->sto.chart <= 1)
        draw_round(a, c, &b);
    else if (a->sto.chart == 2)
        draw_bars(c, &b);
    else
        draw_stacked(c, &b);
    draw_largest(a, ui);

    static const sl_glyph g[] = { SL_GLYPH_CROSS, SL_GLYPH_CIRCLE, SL_GLYPH_TRIANGLE, SL_GLYPH_SQUARE, SL_GLYPH_OPTIONS };
    static const char *const labels[] = { "Open game", "Back", "Chart", "Drive", "Start game" };
    sl_app_hints(c, g, labels, ui->focus >= ID_BIG0 && ui->focus < ID_BIG0 + BIG_ROWS ? 5 : 4);
}

int sl_storage_input(sl_app *a, sl_ui *ui, sl_input in)
{
    int f = ui->focus;
    if (in == SL_IN_TRIANGLE || (in == SL_IN_CROSS && f == ID_CHART))
    {
        a->sto.chart = (a->sto.chart + 1) % 4;
        sl_app_save_settings(a);
        return 1;
    }
    if (in == SL_IN_SQUARE || (in == SL_IN_CROSS && f == ID_DRIVE))
    {
        if (drive_count() == 1)
            sl_toast(a, "No external drive found. Extended storage or a USB drive shows up here when connected.");
        a->sto.drive = (a->sto.drive % drive_count() + 1) % drive_count();
        return 1;
    }
    if (in == SL_IN_OPTIONS)
    {
        // Start the highlighted game, as in the Library.
        if (f >= ID_BIG0 && f < ID_BIG0 + BIG_ROWS)
        {
            int big[BIG_ROWS + 1];
            int n = largest(big), i = f - ID_BIG0;
            if (i < n)
                sl_start_game(a, big[i]);
        }
        return 1;
    }
    if (in == SL_IN_CROSS && f >= ID_BIG0 && f < ID_BIG0 + BIG_ROWS)
    {
        // "Open game": show it in the Library.
        int big[BIG_ROWS + 1];
        int n = largest(big), i = f - ID_BIG0;
        if (i < n)
        {
            a->tab_focus[TAB_STORAGE] = f;
            sl_library_show_game(a, ui, big[i]);
        }
        return 1;
    }
    return 0;
}
