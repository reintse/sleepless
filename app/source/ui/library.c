// Library tab: stat tiles, play calendar, game list (or graph), game details,
// the "Details" popup and the "Game options" panel. Matches the mockup's
// "Library (TV, 1080p)" frame.

#include "app.h"
#include "chrome.h"
#include "font.h"
#include "theme.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

enum
{
    ID_TILE2 = 101, ID_TILE3, ID_TILE4,
    ID_CAL = 110,
    ID_STORAGE = 120, ID_SORT, ID_HIDE_SYS, ID_GRAPH,
    ID_ROW0 = 200,          // + position in the shown list
    ID_POP_RANGE0 = 400, ID_POP_CLOSE = 410,
    ID_OPT_ROW0 = 420, ID_OPT_CLOSE = 430,
};

#define ROW_X 71
#define ROW_W 852
#define ROW_PITCH 68
#define ROWS_TOP 622
#define ROWS_CLIP_TOP 616
#define ROWS_CLIP_BOT 996
#define ROWS_VISIBLE 5

static const char *const k_filters[] = { "All", "Internal", "External", "Uninstalled", "RetroArch" };
static const char *const k_sorts[] = { "Playtime", "Name", "Size" };
static const char *const k_status[] = { "Playing", "Completed", "Shelved", "Abandoned", "Backlog" };
static const int k_ranges[] = { 7, 14, 30, 90, 365 };

#define DOT "\xC2\xB7"

static void range_name(int r, char *out, int n)
{
    if (r == 365)
        snprintf(out, (size_t)n, "12 months");
    else
        snprintf(out, (size_t)n, "%d days", r);
}

// ---------------------------------------------------------------------------
// The games shown, filtered and sorted as the toolbar says

typedef struct
{
    const sl_demo_game *g[G_COUNT];
    int n;
    sl_ms all[G_COUNT];     // all-time playtime per game, for this profile
} shown_list;

static const shown_list *g_sort_ctx;

static int cmp_time(const void *a, const void *b)
{
    const sl_demo_game *x = *(const sl_demo_game *const *)a, *y = *(const sl_demo_game *const *)b;
    int d = g_sort_ctx->all[y->key].m - g_sort_ctx->all[x->key].m;
    return d ? d : (int)x->key - (int)y->key;   // keep the mockup's order on ties
}

static int cmp_name(const void *a, const void *b)
{
    const sl_demo_game *x = *(const sl_demo_game *const *)a, *y = *(const sl_demo_game *const *)b;
    return strcasecmp(x->name, y->name);
}

static int cmp_size(const void *a, const void *b)
{
    const sl_demo_game *x = *(const sl_demo_game *const *)a, *y = *(const sl_demo_game *const *)b;
    if (y->gb != x->gb)
        return y->gb > x->gb ? 1 : -1;
    return (int)x->key - (int)y->key;
}

static void build_list(const sl_app *a, shown_list *L)
{
    static const sl_where where_of[] = { W_INTERNAL, W_INTERNAL, W_EXTERNAL, W_UNINSTALLED, W_RETROARCH };
    sl_demo_breakdown(a->profile, 365, L->all);
    L->n = 0;
    const sl_demo_game *games = sl_demo_games();
    for (int i = 0; i < G_COUNT; i++)
    {
        const sl_demo_game *g = &games[i];
        if (a->lib.filter && g->where != where_of[a->lib.filter])
            continue;
        if (a->lib.hide_sys && g->sys)
            continue;
        L->g[L->n++] = g;
    }
    g_sort_ctx = L;
    qsort(L->g, (size_t)L->n, sizeof(L->g[0]), a->lib.sort == 1 ? cmp_name : a->lib.sort == 2 ? cmp_size : cmp_time);
}

static void badge_of(sl_where w, const char **text, uint32_t *bg, uint32_t *fg)
{
    switch (w)
    {
    case W_EXTERNAL:    *text = "External";    *bg = SL_C_BADGE_EXT_BG; *fg = SL_C_BADGE_EXT_FG; break;
    case W_UNINSTALLED: *text = "Uninstalled"; *bg = SL_C_BADGE_UNI_BG; *fg = SL_C_BADGE_UNI_FG; break;
    case W_RETROARCH:   *text = "RetroArch";   *bg = SL_C_BADGE_RA_BG;  *fg = SL_C_BADGE_RA_FG;  break;
    case W_SYSTEM:      *text = "System";      *bg = SL_RGB(35, 41, 58); *fg = SL_RGB(180, 188, 200); break;
    default:            *text = "Internal";    *bg = SL_C_BADGE_INT_BG; *fg = SL_C_BADGE_INT_FG; break;
    }
}

static const char *short_date(const char *s, char *buf, int n)
{
    if (strcmp(s, "Today") == 0)
        return "today";
    if (strcmp(s, "Yesterday") == 0)
        return "yesterday";
    snprintf(buf, (size_t)n, "%s", s);
    return buf;
}

// ---------------------------------------------------------------------------
// Header and calendar

static void draw_header(sl_app *a, sl_ui *ui)
{
    sl_canvas *c = ui->c;
    char line[96], v[32], rn[16], label[48];
    snprintf(line, sizeof(line), "%s " DOT " tracked since 8 Dec 2025", sl_profile_name(a->profile));
    sl_app_page_title(c, "Living Room PS4", line);

    const sl_day *days = sl_demo_days(a->profile);
    int total = 0, sessions = 0, rm = 0, rs = 0;
    for (int i = 0; i < SL_DAYS; i++)
    {
        total += days[i].mins;
        sessions += days[i].sessions;
        if (i >= SL_DAYS - a->lib.range)
        {
            rm += days[i].mins;
            rs += days[i].sessions;
        }
    }
    range_name(a->lib.range, rn, sizeof(rn));

    sl_format_minutes(v, sizeof(v), total);
    sl_draw_tile(c, 56, 213, 440, "Total playtime", NULL, v, 0, 0, 0);

    snprintf(label, sizeof(label), "Playtime, last %s", rn);
    sl_format_minutes(v, sizeof(v), rm);
    sl_draw_tile(c, 512, 213, 440, label, "Details", v, 0, 0, sl_ui_is_focus(ui, ID_TILE2));
    sl_ui_add(ui, ID_TILE2, 512, 213, 440, 108);

    if (a->lib.t3 == 0)
    {
        snprintf(label, sizeof(label), "Total sessions");
        snprintf(v, sizeof(v), "%d", sessions);
    }
    else if (a->lib.t3 == 1)
    {
        snprintf(label, sizeof(label), "Sessions, last %s", rn);
        snprintf(v, sizeof(v), "%d", rs);
    }
    else
    {
        sl_ms all[G_COUNT];
        sl_demo_breakdown(a->profile, 365, all);
        int played = 0;
        for (int i = 0; i < G_COUNT; i++)
            played += all[i].m > 0;
        snprintf(label, sizeof(label), "Games played");
        snprintf(v, sizeof(v), "%d", played);
    }
    sl_draw_tile(c, 968, 213, 440, label, "Switch", v, 3, a->lib.t3, sl_ui_is_focus(ui, ID_TILE3));
    sl_ui_add(ui, ID_TILE3, 968, 213, 440, 108);

    int streak = a->lib.t4 == 0 ? sl_demo_current_streak(days) : sl_demo_longest_streak(days);
    snprintf(v, sizeof(v), "%d day%s", streak, streak == 1 ? "" : "s");
    sl_draw_tile(c, 1424, 213, 440, a->lib.t4 == 0 ? "Current streak" : "Longest streak", "Switch", v, 2, a->lib.t4,
                 sl_ui_is_focus(ui, ID_TILE4));
    sl_ui_add(ui, ID_TILE4, 1424, 213, 440, 108);
}

static const uint32_t k_cal[5] = { SL_C_CAL_0, SL_C_CAL_1, SL_C_CAL_2, SL_C_CAL_3, SL_C_CAL_4 };

static void draw_calendar(sl_app *a, sl_ui *ui)
{
    sl_canvas *c = ui->c;
    const sl_day *days = sl_demo_days(a->profile);
    sl_draw_panel(c, 56, 341, 1808, 188);
    sl_draw_text(c, SL_FONT_SEMIBOLD, 20, 83, 370, SL_ALIGN_LEFT, SL_C_TEXT, "Play calendar");

    char label[48], summary[48], t[16];
    sl_demo_day_label(a->lib.hi, label, sizeof(label));
    if (a->lib.hi == SL_DAYS - 1)
        strncat(label, " (today)", sizeof(label) - strlen(label) - 1);
    const sl_day *h = &days[a->lib.hi];
    if (h->mins)
    {
        sl_format_minutes(t, sizeof(t), h->mins);
        snprintf(summary, sizeof(summary), "%s " DOT " %d session%s", t, h->sessions, h->sessions == 1 ? "" : "s");
    }
    else
        snprintf(summary, sizeof(summary), "No play");
    sl_fill_rrect(c, 83, 408, 230, 65, 16, SL_C_RAISED);
    sl_draw_text(c, SL_FONT_SEMIBOLD, 17, 97, 418, SL_ALIGN_LEFT, SL_C_TEXT, label);
    sl_draw_text(c, SL_FONT_REGULAR, 15, 97, 442, SL_ALIGN_LEFT, SL_C_TEXT_SOFT, summary);

    int w = sl_draw_text(c, SL_FONT_REGULAR, 13, 83, 483, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, "Less");
    int x = 83 + w + 5;
    for (int i = 0; i < 5; i++, x += 19)
        sl_fill_rrect(c, x, 485, 14, 14, 4, k_cal[i]);
    sl_draw_text(c, SL_FONT_REGULAR, 13, x, 483, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, "More");

    for (int i = 0; i < SL_DAYS; i++)
        sl_fill_rrect(c, 345 + (i / 7) * 22, 360 + (i % 7) * 22, 18, 18, 5, k_cal[days[i].level]);
    int hx = 345 + (a->lib.hi / 7) * 22, hy = 360 + (a->lib.hi % 7) * 22;
    if (sl_ui_is_focus(ui, ID_CAL))
    {
        // A dark gap first, so the ring stands out even next to bright days.
        sl_stroke_rrect(c, hx - 3, hy - 3, 24, 24, 7, 3, SL_C_BG);
        sl_draw_focus(c, hx - 6, hy - 6, 30, 30, 10, 3);
    }
    else
        sl_stroke_rrect(c, hx - 2, hy - 2, 22, 22, 7, 1.5f, SL_C_TEXT_MUTED);
    sl_ui_add(ui, ID_CAL, 345, 360, (SL_DAYS / 7 + 1) * 22 - 4, 7 * 22 - 4);
}

// ---------------------------------------------------------------------------
// Game list

static void draw_row(sl_app *a, sl_ui *ui, const shown_list *L, int pos, int y)
{
    sl_canvas *c = ui->c;
    const sl_demo_game *g = L->g[pos];
    if (g->key == (sl_game_key)a->lib.sel)
    {
        sl_fill_rrect(c, ROW_X, y, ROW_W, 62, SL_RADIUS_ROW, SL_C_ROW_SELECTED);
        if (sl_ui_is_focus(ui, ID_ROW0 + pos))
            sl_draw_focus(c, ROW_X, y, ROW_W, 62, SL_RADIUS_ROW, 3);
        else
            sl_stroke_rrect(c, ROW_X, y, ROW_W, 62, SL_RADIUS_ROW, 2, SL_C_SELECTED_EDGE);
    }
    int icons = a->set.t[ST_ICONS];
    if (icons)
        sl_draw_game_icon2(c, g->name, ROW_X + 20, y + 9, 44, SL_RADIUS_ICON, 16);
    int tx = icons ? ROW_X + 78 : ROW_X + 20;

    const char *badge;
    uint32_t bg, fg;
    badge_of(g->where, &badge, &bg, &fg);
    int bw = sl_draw_badge_right(c, ROW_X + 696, y + 17, 28, 14, bg, fg, badge);

    char t[32], sub[128], sd[32];
    int m = L->all[g->key].m;
    if (g->sys)
        snprintf(t, sizeof(t), "Not counted");
    else if (m)
        sl_format_minutes(t, sizeof(t), m);
    else
        snprintf(t, sizeof(t), "Not played");
    sl_draw_text(c, SL_FONT_LIGHT, 22, ROW_X + 832, y + 15, SL_ALIGN_RIGHT, SL_C_TEXT, t);

    const char *last = sl_demo_last_played(g, a->profile);
    if (last)
        snprintf(sub, sizeof(sub), "%s " DOT " last played %s", g->id, short_date(last, sd, sizeof(sd)));
    else
        snprintf(sub, sizeof(sub), "%s " DOT " %s", g->id, g->sys ? "system app" : "never played");
    int text_w = ROW_X + 696 - bw - 16 - tx;
    sl_draw_text_fit(c, SL_FONT_SEMIBOLD, 18, tx, y + 8, text_w, SL_C_TEXT, g->name);
    sl_draw_text_fit(c, SL_FONT_REGULAR, 14, tx, y + 34, text_w, SL_C_TEXT_MUTED, sub);
    // Only rows that are wholly visible can take focus.
    if (y + 62 <= ROWS_CLIP_BOT)
        sl_ui_add(ui, ID_ROW0 + pos, ROW_X, y, ROW_W, 62);
}

static void draw_graph(const shown_list *L, sl_canvas *c)
{
    sl_draw_text(c, SL_FONT_REGULAR, 15, 81, 628, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, "Playtime per game, all time");
    int maxm = 1;
    for (int i = 0; i < L->n; i++)
        if (L->all[L->g[i]->key].m > maxm)
            maxm = L->all[L->g[i]->key].m;
    int y = 662;
    for (int i = 0; i < L->n && y < 990; i++)
    {
        int m = L->all[L->g[i]->key].m;
        if (m <= 0)
            continue;
        char t[32];
        sl_format_minutes(t, sizeof(t), m);
        sl_draw_text_fit(c, SL_FONT_REGULAR, 16, 81, y, 250, SL_C_TEXT, L->g[i]->name);
        sl_draw_bar(c, 345, y, 444, 22, 8, (float)m / maxm, SL_C_CAL_0, SL_C_LOGO_BRIGHT);
        sl_draw_text(c, SL_FONT_REGULAR, 17, 913, y - 1, SL_ALIGN_RIGHT, SL_C_TEXT, t);
        y += 36;
    }
}

static void draw_list(sl_app *a, sl_ui *ui, const shown_list *L)
{
    sl_canvas *c = ui->c;
    sl_draw_panel(c, 56, 549, 882, 461);
    sl_w_select(ui, ID_STORAGE, 77, 566, 189, 42, "Storage", k_filters[a->lib.filter]);
    sl_w_select(ui, ID_SORT, 278, 566, 150, 42, "Sort", k_sorts[a->lib.sort]);
    sl_w_check(ui, ID_HIDE_SYS, 440, 577, "Hide system apps", a->lib.hide_sys, 15, SL_C_TEXT_SOFT);
    if (a->lib.graph)
        sl_w_chip(ui, ID_GRAPH, 833, 569, 84, 36, SL_GLYPH_R1, "List", 15);
    else
        sl_w_chip(ui, ID_GRAPH, 817, 569, 100, 36, SL_GLYPH_R1, "Graph", 15);

    if (a->lib.graph)
    {
        draw_graph(L, c);
        return;
    }
    if (L->n == 0)
    {
        sl_draw_text(c, SL_FONT_REGULAR, 17, 81, 640, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, "No games match these filters.");
        return;
    }
    sl_canvas_clip(c, ROW_X - 4, ROWS_CLIP_TOP, ROW_W + 8, ROWS_CLIP_BOT - ROWS_CLIP_TOP);
    for (int i = a->lib.scroll; i < L->n; i++)
    {
        int y = ROWS_TOP + (i - a->lib.scroll) * ROW_PITCH;
        if (y >= ROWS_CLIP_BOT)
            break;
        draw_row(a, ui, L, i, y);
    }
    sl_canvas_unclip(c);
}

// ---------------------------------------------------------------------------
// Details

static void draw_details(sl_app *a, sl_ui *ui, const sl_demo_game *g, const shown_list *L)
{
    sl_canvas *c = ui->c;
    sl_draw_panel(c, 958, 549, 906, 461);
    const int x = 985;
    sl_draw_game_icon2(c, g->name, x, 568, 64, 16, 22);
    sl_draw_text_fit(c, SL_FONT_LIGHT, 28, x + 80, 580, 600, SL_C_TEXT, g->name);
    const char *badge;
    uint32_t bg, fg;
    badge_of(g->where, &badge, &bg, &fg);
    sl_draw_badge_right(c, 1837, 586, 28, 14, bg, fg, badge);

    char sessions[16];
    snprintf(sessions, sizeof(sessions), "%d", L->all[g->key].m ? L->all[g->key].s : 0);
    const char *last = sl_demo_last_played(g, a->profile);
    const char *labels[8] = { "Title ID", "Version", "Size", "Sessions", "First played", "Last played", "Add-ons", "Saves" };
    const char *values[8] = { g->id, g->ver, g->size, sessions, g->first[0] ? g->first : "Never",
                              last ? last : "Never", g->dlc, g->save };
    for (int i = 0; i < 8; i++)
    {
        int cx = x + (i % 4) * 217, cy = 644 + (i / 4) * 50;
        sl_draw_text(c, SL_FONT_REGULAR, 15, cx, cy, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, labels[i]);
        sl_draw_text_fit(c, SL_FONT_SEMIBOLD, 15, cx, cy + 21, 201, SL_C_TEXT, values[i]);
    }

    sl_draw_text(c, SL_FONT_REGULAR, 15, x, 748, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, "Patches, cheats and mods");
    int chip_x = x;
    for (int i = 0; i < (g->mod_count ? g->mod_count : 1); i++)
    {
        char t[96];
        int on = g->mod_count ? g->mods[i].on : 0;
        if (g->mod_count)
            snprintf(t, sizeof(t), "%s: %s " DOT " %s", g->mods[i].kind, g->mods[i].name, on ? "on" : "off");
        else
            snprintf(t, sizeof(t), "None found");
        int w = sl_text_width(SL_FONT_REGULAR, 14, t) + 28;
        if (chip_x + w > 1837)
            break;
        sl_fill_rrect(c, chip_x, 781, w, 32, 16, on ? SL_C_CHIP_ON_BG : SL_C_CHIP_OFF_BG);
        sl_draw_text(c, SL_FONT_REGULAR, 14, chip_x + 14, 787, SL_ALIGN_LEFT, on ? SL_C_CHIP_ON_FG : SL_C_CHIP_OFF_FG, t);
        chip_x += w + 8;
    }

    char tl[64];
    if (g->tro[0] == 0)
        snprintf(tl, sizeof(tl), "No trophies for this app");
    else
        snprintf(tl, sizeof(tl), "Trophies: %s%s", g->tro, g->trophy_count ? " " DOT " latest" : "");
    sl_draw_text(c, SL_FONT_REGULAR, 15, x, 825, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, tl);
    for (int i = 0; i < g->trophy_count; i++)
    {
        int ty = 858 + i * 41;
        sl_fill_rrect(c, x, ty, 852, 35, 14, SL_C_RAISED);
        sl_draw_text_fit(c, SL_FONT_REGULAR, 15, x + 16, ty + 7, 600, SL_C_TEXT, g->trophies[i].name);
        sl_draw_text(c, SL_FONT_REGULAR, 15, x + 836, ty + 7, SL_ALIGN_RIGHT, SL_C_TEXT_MUTED, g->trophies[i].at);
    }
}

static void clock_text(const sl_app *a, int mins, char *out, int n)
{
    int h = (mins / 60) % 24, m = mins % 60;
    if (a->set.s[SS_CLOCK] == 1)
        snprintf(out, (size_t)n, "%d:%02d %s", (h + 11) % 12 + 1, m, h < 12 ? "AM" : "PM");
    else
        snprintf(out, (size_t)n, "%02d:%02d", h, m);
}

// While the calendar is highlighted, the details panel shows that day.
static void draw_day(sl_app *a, sl_ui *ui)
{
    sl_canvas *c = ui->c;
    sl_draw_panel(c, 958, 549, 906, 461);
    const int x = 985;
    const sl_day *d = &sl_demo_days(a->profile)[a->lib.hi];
    char label[48], sub[64], t[16];
    sl_demo_day_label(a->lib.hi, label, sizeof(label));
    if (a->lib.hi == SL_DAYS - 1)
        strncat(label, " (today)", sizeof(label) - strlen(label) - 1);
    sl_draw_text(c, SL_FONT_LIGHT, 28, x, 572, SL_ALIGN_LEFT, SL_C_TEXT, label);
    if (!d->mins)
    {
        sl_draw_text(c, SL_FONT_REGULAR, 17, x, 622, SL_ALIGN_LEFT, SL_C_TEXT_MUTED,
                     a->profile == SL_PROFILE_ALL ? "Nobody played on this day." : "No play on this day.");
        return;
    }
    sl_format_minutes(t, sizeof(t), d->mins);
    snprintf(sub, sizeof(sub), "%s played " DOT " %d session%s", t, d->sessions, d->sessions == 1 ? "" : "s");
    sl_draw_text(c, SL_FONT_REGULAR, 16, x, 614, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, sub);

    sl_session ses[16];
    int n = sl_demo_day_sessions(a->profile, a->lib.hi, ses, 16);
    int shown = n > 6 ? 5 : n;
    for (int i = 0; i < shown; i++)
    {
        const sl_demo_game *g = &sl_demo_games()[ses[i].game];
        float y = 652 + i * 52;
        sl_fill_rrect(c, x, y, 852, 44, 14, SL_C_RAISED);
        int tx = x + 14;
        if (a->set.t[ST_ICONS])
        {
            sl_draw_game_icon2(c, g->name, x + 8, y + 6, 32, 9, 12);
            tx = x + 52;
        }
        char from[16], to[16], span[40], len[16];
        clock_text(a, ses[i].start, from, sizeof(from));
        clock_text(a, ses[i].start + ses[i].mins, to, sizeof(to));
        snprintf(span, sizeof(span), "%s \xE2\x80\x93 %s", from, to);
        if (ses[i].mins >= 60)
            snprintf(len, sizeof(len), "%dh %02dm", ses[i].mins / 60, ses[i].mins % 60);
        else
            snprintf(len, sizeof(len), "%dm", ses[i].mins);
        sl_draw_text_fit(c, SL_FONT_SEMIBOLD, 17, tx, y + 10, 420, SL_C_TEXT, g->name);
        sl_draw_text(c, SL_FONT_REGULAR, 15, x + 700, y + 12, SL_ALIGN_RIGHT, SL_C_TEXT_MUTED, span);
        sl_draw_text(c, SL_FONT_SEMIBOLD, 17, x + 836, y + 10, SL_ALIGN_RIGHT, SL_C_TEXT, len);
    }
    if (n > shown)
    {
        char more[48];
        snprintf(more, sizeof(more), "and %d more session%s", n - shown, n - shown == 1 ? "" : "s");
        sl_draw_text(c, SL_FONT_REGULAR, 15, x, 652 + shown * 52 + 6, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, more);
    }
}

// ---------------------------------------------------------------------------
// Popups

static void draw_pop(sl_app *a, sl_ui *ui)
{
    sl_canvas *c = ui->c;
    sl_ms win[G_COUNT];
    sl_demo_breakdown(a->profile, a->lib.range, win);
    int order[G_COUNT], n = 0, total_m = 0, total_s = 0;
    for (int i = 0; i < G_COUNT; i++)
        if (win[i].m > 0)
            order[n++] = i;
    for (int i = 1; i < n; i++)   // biggest first; insertion sort keeps ties in order
        for (int j = i; j > 0 && win[order[j]].m > win[order[j - 1]].m; j--)
        {
            int t = order[j]; order[j] = order[j - 1]; order[j - 1] = t;
        }
    const sl_day *days = sl_demo_days(a->profile);
    for (int i = SL_DAYS - a->lib.range; i < SL_DAYS; i++)
    {
        total_m += days[i].mins;
        total_s += days[i].sessions;
    }

    int rows = n ? n : 1;
    float h = 360 + (rows - 3) * 40.0f;
    float py = (SL_SCREEN_H - h) / 2;
    sl_draw_dim(c, SL_RGBA(3, 8, 20, 184));
    sl_draw_shadow(c, 460, py, 1000, h, 32, 30, 80, SL_RGBA(0, 0, 0, 128));
    sl_fill_rrect(c, 460, py, 1000, h, 32, SL_C_PANEL);
    sl_stroke_rrect(c, 460, py, 1000, h, 32, 1, SL_C_DOT_IDLE);
    sl_ui_reset_hits(ui);

    char rn[16], title[64];
    range_name(a->lib.range, rn, sizeof(rn));
    snprintf(title, sizeof(title), "Played in the last %s", rn);
    sl_draw_text(c, SL_FONT_LIGHT, 32, 501, py + 33, SL_ALIGN_LEFT, SL_C_TEXT, title);
    sl_w_chip(ui, ID_POP_CLOSE, 1315, py + 36, 105, 40, SL_GLYPH_CIRCLE, "Close", 16);
    float x = 501;
    for (int i = 0; i < 5; i++)
    {
        char t[16];
        range_name(k_ranges[i], t, sizeof(t));
        x += sl_w_pill(ui, ID_POP_RANGE0 + i, x, py + 99, t, k_ranges[i] == a->lib.range) + 8;
    }
    float y = py + 161;
    if (n == 0)
        sl_draw_text(c, SL_FONT_REGULAR, 18, 501, y, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, "Nothing played in this period.");
    for (int i = 0; i < n; i++, y += 40)
    {
        const sl_demo_game *g = &sl_demo_games()[order[i]];
        char t[32], note[32];
        sl_format_minutes(t, sizeof(t), win[g->key].m);
        snprintf(note, sizeof(note), "%d session%s", win[g->key].s, win[g->key].s == 1 ? "" : "s");
        sl_draw_text_fit(c, SL_FONT_REGULAR, 18, 501, y, 300, SL_C_TEXT, g->name);
        sl_draw_bar(c, 817, y + 5, 290, 14, 7, (float)win[g->key].m / win[order[0]].m, SL_C_CAL_0, SL_C_LOGO_BRIGHT);
        sl_draw_text(c, SL_FONT_LIGHT, 20, 1253, y - 2, SL_ALIGN_RIGHT, SL_C_TEXT, t);
        sl_draw_text(c, SL_FONT_REGULAR, 15, 1419, y + 2, SL_ALIGN_RIGHT, SL_C_TEXT_MUTED, note);
    }
    float fy = py + h - 73;
    sl_fill_rect(c, 501, (int)fy, 918, 1, SL_C_PANEL_BORDER);
    char foot[64], tot[32];
    snprintf(foot, sizeof(foot), "%d game%s " DOT " %d session%s", n, n == 1 ? "" : "s", total_s, total_s == 1 ? "" : "s");
    sl_format_minutes(tot, sizeof(tot), total_m);
    sl_draw_text(c, SL_FONT_REGULAR, 18, 501, fy + 15, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, foot);
    sl_draw_text(c, SL_FONT_SEMIBOLD, 18, 1419, fy + 15, SL_ALIGN_RIGHT, SL_C_TEXT, tot);
}

typedef struct { char label[64]; const char *sub; int danger, disabled; } opt_row;

static int option_rows(sl_app *a, opt_row rows[5])
{
    const sl_demo_game *g = &sl_demo_games()[a->lib.sel];
    sl_ms all[G_COUNT];
    sl_demo_breakdown(a->profile, 365, all);
    int played = all[g->key].m > 0;
    memset(rows, 0, sizeof(opt_row) * 5);
    snprintf(rows[0].label, sizeof(rows[0].label), "Start game");
    rows[0].sub = g->where == W_UNINSTALLED ? "Not installed" : g->sys ? "Opens the app" : "Opens it from the PS4 home screen";
    rows[0].disabled = g->where == W_UNINSTALLED;
    snprintf(rows[1].label, sizeof(rows[1].label), "Status: %s", g->sys ? "Not set" : k_status[a->lib.status[g->key]]);
    rows[1].sub = "Used for the Backloggd export. Press to change.";
    rows[1].disabled = g->sys;
    snprintf(rows[2].label, sizeof(rows[2].label), "Fix playtime");
    rows[2].sub = "Remove a session that ran by mistake";
    rows[2].disabled = !played;
    snprintf(rows[3].label, sizeof(rows[3].label), "Hide from Library");
    rows[3].sub = "Still counted in totals. Undo in Settings.";
    snprintf(rows[4].label, sizeof(rows[4].label), "Delete this game's history");
    rows[4].sub = "Asks you to confirm first";
    rows[4].danger = 1;
    rows[4].disabled = !played;
    return 5;
}

static void draw_options(sl_app *a, sl_ui *ui)
{
    sl_canvas *c = ui->c;
    sl_draw_dim(c, SL_RGBA(3, 8, 20, 140));
    sl_glow_rrect(c, 1360, -100, 700, 1280, 0, 80, SL_RGBA(0, 0, 0, 115));
    sl_fill_rect(c, 1360, 0, 560, 1080, SL_RGB(11, 23, 48));
    sl_ui_reset_hits(ui);
    sl_draw_text(c, SL_FONT_REGULAR, 16, 1413, 48, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, "Game options");
    sl_draw_text_fit(c, SL_FONT_LIGHT, 32, 1413, 78, 460, SL_C_TEXT, sl_demo_games()[a->lib.sel].name);
    opt_row rows[5];
    int n = option_rows(a, rows);
    for (int i = 0; i < n; i++)
    {
        float y = 148 + i * 83;
        int id = ID_OPT_ROW0 + i;
        if (!rows[i].disabled)
        {
            if (sl_ui_is_focus(ui, id))
            {
                sl_fill_rrect(c, 1393, y, 495, 75, 16, SL_C_RAISED);
                sl_draw_focus(c, 1393, y, 495, 75, 16, 2);
            }
            sl_ui_add(ui, id, 1393, y, 495, 75);
        }
        uint32_t col = rows[i].disabled ? SL_RGB(93, 107, 133) : rows[i].danger ? SL_RGB(240, 160, 168) : SL_C_TEXT;
        sl_draw_text(c, SL_FONT_REGULAR, 18, 1413, y + 14, SL_ALIGN_LEFT, col, rows[i].label);
        sl_draw_text(c, SL_FONT_REGULAR, 14, 1413, y + 41, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, rows[i].sub);
    }
    sl_w_chip(ui, ID_OPT_CLOSE, 1393, 992, 105, 40, SL_GLYPH_CIRCLE, "Close", 16);
}

// ---------------------------------------------------------------------------

void sl_library_draw(sl_app *a, sl_ui *ui)
{
    shown_list L;
    build_list(a, &L);
    // Keep the selection on a game that is shown.
    int found = 0;
    for (int i = 0; i < L.n; i++)
        found |= L.g[i]->key == (sl_game_key)a->lib.sel;
    if (!found && L.n)
        a->lib.sel = L.g[0]->key;
    if (a->lib.scroll > L.n - 1)
        a->lib.scroll = L.n > 0 ? L.n - 1 : 0;

    draw_header(a, ui);
    draw_calendar(a, ui);
    draw_list(a, ui, &L);
    if (sl_ui_is_focus(ui, ID_CAL))
        draw_day(a, ui);
    else
        draw_details(a, ui, &sl_demo_games()[a->lib.sel], &L);

    static const sl_glyph g[] = { SL_GLYPH_CROSS, SL_GLYPH_CIRCLE, SL_GLYPH_TRIANGLE };
    static const char *const labels[] = { "Select", "Back", "Game options" };
    sl_app_hints(ui->c, g, labels, 3);

    if (a->lib.pop)
        draw_pop(a, ui);
    else if (a->lib.opt)
        draw_options(a, ui);
}

static int row_pos_of_sel(const sl_app *a, const shown_list *L)
{
    for (int i = 0; i < L->n; i++)
        if (L->g[i]->key == (sl_game_key)a->lib.sel)
            return i;
    return 0;
}

static void select_pos(sl_app *a, sl_ui *ui, const shown_list *L, int pos)
{
    a->lib.sel = L->g[pos]->key;
    if (pos < a->lib.scroll)
        a->lib.scroll = pos;
    if (pos >= a->lib.scroll + ROWS_VISIBLE)
        a->lib.scroll = pos - ROWS_VISIBLE + 1;
    ui->focus = ID_ROW0 + pos;
}

static int is_toolbar(int f) { return f == ID_STORAGE || f == ID_SORT || f == ID_HIDE_SYS || f == ID_GRAPH; }

int sl_library_input(sl_app *a, sl_ui *ui, sl_input in)
{
    if (a->lib.pop)
    {
        if (in == SL_IN_CIRCLE || (in == SL_IN_CROSS && ui->focus == ID_POP_CLOSE))
        {
            a->lib.pop = 0;
            ui->focus = a->lib.return_focus;
            return 1;
        }
        if (in == SL_IN_CROSS && ui->focus >= ID_POP_RANGE0 && ui->focus < ID_POP_RANGE0 + 5)
            a->lib.range = k_ranges[ui->focus - ID_POP_RANGE0];
        else if (in <= SL_IN_RIGHT)
            sl_ui_move(ui, in);
        return 1;   // the popup takes every button
    }
    if (a->lib.opt)
    {
        if (in == SL_IN_CIRCLE || in == SL_IN_TRIANGLE || (in == SL_IN_CROSS && ui->focus == ID_OPT_CLOSE))
        {
            a->lib.opt = 0;
            ui->focus = a->lib.return_focus;
            return 1;
        }
        if (in == SL_IN_CROSS && ui->focus >= ID_OPT_ROW0 && ui->focus < ID_OPT_ROW0 + 5)
        {
            if (ui->focus - ID_OPT_ROW0 == 1)
                a->lib.status[a->lib.sel] = (a->lib.status[a->lib.sel] + 1) % 5;
            else
            {
                // The other actions only show where they live, as in the mockup.
                a->lib.opt = 0;
                ui->focus = a->lib.return_focus;
            }
        }
        else if (in <= SL_IN_RIGHT)
            sl_ui_move(ui, in);
        return 1;
    }

    shown_list L;
    build_list(a, &L);
    int f = ui->focus;

    if (in == SL_IN_R1)
    {
        a->lib.graph = !a->lib.graph;
        return 1;
    }
    if (in == SL_IN_TRIANGLE)
    {
        a->lib.opt = 1;
        a->lib.return_focus = f;
        ui->focus = ID_OPT_ROW0;
        return 1;
    }

    // Calendar: the d-pad moves the highlighted day until it reaches an edge.
    if (f == ID_CAL && in <= SL_IN_RIGHT)
    {
        int hi = a->lib.hi, row = hi % 7, next = hi;
        if (in == SL_IN_UP && row > 0) next = hi - 1;
        if (in == SL_IN_DOWN && row < 6 && hi + 1 < SL_DAYS) next = hi + 1;
        if (in == SL_IN_LEFT && hi - 7 >= 0) next = hi - 7;
        if (in == SL_IN_RIGHT && hi + 7 < SL_DAYS) next = hi + 7;
        if (next != hi)
        {
            a->lib.hi = next;
            return 1;
        }
        if (in == SL_IN_DOWN)
        {
            ui->focus = ID_STORAGE;
            return 1;
        }
        return 0;
    }

    // Game list: moving selects; the list scrolls to keep the selection whole.
    if (f >= ID_ROW0 && f < ID_ROW0 + G_COUNT && (in == SL_IN_UP || in == SL_IN_DOWN))
    {
        int pos = f - ID_ROW0;
        if (in == SL_IN_DOWN && pos + 1 < L.n)
            select_pos(a, ui, &L, pos + 1);
        else if (in == SL_IN_UP && pos > 0)
            select_pos(a, ui, &L, pos - 1);
        else if (in == SL_IN_UP)
            ui->focus = ID_STORAGE;
        return 1;
    }
    if (in == SL_IN_DOWN && is_toolbar(f))
    {
        if (!a->lib.graph && L.n)
            select_pos(a, ui, &L, row_pos_of_sel(a, &L));
        return 1;
    }
    if (in == SL_IN_UP && is_toolbar(f))
    {
        ui->focus = ID_CAL;
        return 1;
    }

    if (in != SL_IN_CROSS)
        return 0;
    switch (f)
    {
    case ID_TILE2:
        a->lib.pop = 1;
        a->lib.return_focus = f;
        for (int i = 0; i < 5; i++)
            if (k_ranges[i] == a->lib.range)
                ui->focus = ID_POP_RANGE0 + i;
        return 1;
    case ID_TILE3: a->lib.t3 = (a->lib.t3 + 1) % 3; return 1;
    case ID_TILE4: a->lib.t4 = (a->lib.t4 + 1) % 2; return 1;
    case ID_HIDE_SYS: a->lib.hide_sys = !a->lib.hide_sys; return 1;
    case ID_GRAPH: a->lib.graph = !a->lib.graph; return 1;
    case ID_STORAGE: sl_menu_open(a, ui, f, k_filters, 5, a->lib.filter); return 1;
    case ID_SORT: sl_menu_open(a, ui, f, k_sorts, 3, a->lib.sort); return 1;
    default:
        if (f >= ID_ROW0 && f < ID_ROW0 + G_COUNT)
        {
            // Cross on a game opens its options.
            a->lib.opt = 1;
            a->lib.return_focus = f;
            ui->focus = ID_OPT_ROW0;
            return 1;
        }
        return 0;
    }
}

void sl_library_pick(sl_app *a, int owner, int index)
{
    if (owner == ID_STORAGE)
        a->lib.filter = index;
    else if (owner == ID_SORT)
        a->lib.sort = index;
    a->lib.scroll = 0;
}

void sl_library_show_game(sl_app *a, sl_ui *ui, int key)
{
    a->lib.sel = key;
    a->lib.filter = 0;
    a->lib.graph = 0;
    if (sl_demo_games()[key].sys)
        a->lib.hide_sys = 0;
    a->tab = TAB_LIBRARY;
    shown_list L;
    build_list(a, &L);
    for (int i = 0; i < L.n; i++)
        if (L.g[i]->key == (sl_game_key)key)
        {
            a->lib.scroll = 0;
            select_pos(a, ui, &L, i);
        }
}
