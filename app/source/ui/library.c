// Library tab: stat tiles, play calendar, game list (or graph), game details,
// the "Details" popup and the "Game options" panel, from the console's data.

#include "app.h"
#include "chrome.h"
#include "font.h"
#include "platform.h"
#include "store.h"
#include "theme.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

enum
{
    ID_TILE2 = 101, ID_TILE3, ID_TILE4,
    ID_CAL = 110,
    ID_STORAGE = 120, ID_SORT, ID_HIDE_SYS, ID_GRAPH, ID_HIDE_TOOLS,
    ID_POP_RANGE0 = 400, ID_POP_CLOSE = 410,
    ID_OPT_ROW0 = 420, ID_OPT_CLOSE = 430,
    OPT_ROWS = 7,
    ID_SES0 = 440, ID_SES_BACK = 470,
    ID_ROW0 = 1000,         // + position in the shown list
};

#define ROW_X 71
#define ROW_W 852
#define ROW_PITCH 68
#define ROWS_TOP 622
#define ROWS_CLIP_TOP 616
#define ROWS_CLIP_BOT 996
#define ROWS_VISIBLE 5
#define SES_VISIBLE 9
#define SES_MAX 200

static const char *const k_filters[] = { "All", "Internal", "External", "Uninstalled", "RetroArch" };
static const char *const k_sorts[] = { "Playtime", "Name", "Size" };
static const int k_ranges[] = { 7, 14, 30, 90, 365 };

#define DOT "\xC2\xB7"
#define DASH "\xE2\x80\x93"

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
    int g[SL_MAX_GAMES];    // game indexes
    int n;
    sl_ms all[SL_MAX_GAMES];  // all-time playtime per game (by game index), for this profile
} shown_list;

static shown_list g_list;
static const sl_data *g_d;

static int cmp_time(const void *a, const void *b)
{
    int x = *(const int *)a, y = *(const int *)b;
    int d = g_list.all[y].m - g_list.all[x].m;
    return d ? d : strcasecmp(g_d->games[x].name, g_d->games[y].name);
}

static int cmp_name(const void *a, const void *b)
{
    int x = *(const int *)a, y = *(const int *)b;
    int d = strcasecmp(g_d->games[x].name, g_d->games[y].name);
    return d ? d : x - y;
}

static int cmp_size(const void *a, const void *b)
{
    int x = *(const int *)a, y = *(const int *)b;
    double bx = g_d->games[x].bytes, by = g_d->games[y].bytes;
    if (bx != by)
        return by > bx ? 1 : -1;
    return cmp_name(a, b);
}

static const shown_list *build_list(const sl_app *a)
{
    static const sl_where where_of[] = { W_INTERNAL, W_INTERNAL, W_EXTERNAL, W_UNINSTALLED, W_RETROARCH };
    shown_list *L = &g_list;
    g_d = sl_data_get();
    sl_breakdown(a->profile, 0, L->all);
    L->n = 0;
    for (int i = 0; i < g_d->game_count; i++)
    {
        const sl_game *g = &g_d->games[i];
        if (g->hidden)
            continue;
        if (a->lib.filter && g->where != where_of[a->lib.filter])
            continue;
        if (a->set.t[ST_HIDE_SYS] && g->kind == K_SYSTEM)
            continue;
        if (a->set.t[ST_HIDE_TOOLS] && g->kind == K_TOOL)
            continue;
        if (!a->set.t[ST_RETRO] && g->where == W_RETROARCH)
            continue;
        // Uninstalled titles are only worth listing with some history.
        if (g->where == W_UNINSTALLED && L->all[i].m == 0 && L->all[i].s == 0 && !g->trophy_sets)
            continue;
        L->g[L->n++] = i;
    }
    qsort(L->g, (size_t)L->n, sizeof(int), a->lib.sort == 1 ? cmp_name : a->lib.sort == 2 ? cmp_size : cmp_time);
    return L;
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

// "today", "yesterday" or "4 Dec 2026"
static void when_word(long t, char *out, int n)
{
    int day = sl_day_of(t);
    if (day == SL_DAYS - 1)
        snprintf(out, (size_t)n, "today");
    else if (day == SL_DAYS - 2)
        snprintf(out, (size_t)n, "yesterday");
    else
        sl_date_label(t, out, n);
}

// Last time the profile played a game: tracked sessions, else RetroArch's log.
static long last_played(const sl_app *a, int game)
{
    long first, last;
    sl_game_played(a->profile, game, &first, &last);
    const sl_game *g = &sl_data_get()->games[game];
    if (!last && g->where == W_RETROARCH && a->profile >= sl_profile_all())
        last = g->ra_last;
    return last;
}

static void fmt_secs(char *out, int n, long secs)
{
    sl_format_minutes(out, n, (int)((secs + 30) / 60));
}

// ---------------------------------------------------------------------------
// Header and calendar

static void draw_header(sl_app *a, sl_ui *ui)
{
    sl_canvas *c = ui->c;
    const sl_data *d = sl_data_get();
    char line[160], v[32], rn[16], label[48], since[32];
    if (d->tracking_since)
    {
        sl_date_label(d->tracking_since, since, sizeof(since));
        snprintf(line, sizeof(line), "%s " DOT " tracked since %s", sl_profile_name(a->profile), since);
    }
    else
        snprintf(line, sizeof(line), "%s " DOT " the tracker has not recorded any play yet", sl_profile_name(a->profile));
    sl_app_page_title(c, d->console_name, line);

    const sl_day *days = sl_days(a->profile);
    int sessions = 0, rm = 0, rs = 0;
    for (int i = 0; i < SL_DAYS; i++)
    {
        sessions += days[i].sessions;
        if (i >= SL_DAYS - a->lib.range)
        {
            rm += days[i].mins;
            rs += days[i].sessions;
        }
    }
    const shown_list *L = &g_list;
    int total = 0, played = 0;
    for (int i = 0; i < d->game_count; i++)
    {
        total += L->all[i].m;
        played += L->all[i].m > 0;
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
        snprintf(label, sizeof(label), "Sessions tracked");
        snprintf(v, sizeof(v), "%d", sessions);
    }
    else if (a->lib.t3 == 1)
    {
        snprintf(label, sizeof(label), "Sessions, last %s", rn);
        snprintf(v, sizeof(v), "%d", rs);
    }
    else
    {
        snprintf(label, sizeof(label), "Games played");
        snprintf(v, sizeof(v), "%d", played);
    }
    sl_draw_tile(c, 968, 213, 440, label, "Switch", v, 3, a->lib.t3, sl_ui_is_focus(ui, ID_TILE3));
    sl_ui_add(ui, ID_TILE3, 968, 213, 440, 108);

    int streak = a->lib.t4 == 0 ? sl_streak_current(days) : sl_streak_longest(days);
    snprintf(v, sizeof(v), "%d day%s", streak, streak == 1 ? "" : "s");
    sl_draw_tile(c, 1424, 213, 440, a->lib.t4 == 0 ? "Current streak" : "Longest streak", "Switch", v, 2, a->lib.t4,
                 sl_ui_is_focus(ui, ID_TILE4));
    sl_ui_add(ui, ID_TILE4, 1424, 213, 440, 108);
}

static const uint32_t k_cal[5] = { SL_C_CAL_0, SL_C_CAL_1, SL_C_CAL_2, SL_C_CAL_3, SL_C_CAL_4 };

// Days before day 0 in its calendar column, so each row is one weekday.
static int cal_offset(const sl_app *a)
{
    int week_start = a->set.s[SS_WEEK] == 1 ? 6 : 0;    // Sunday or Monday
    return (sl_day_dow(0) - week_start + 7) % 7;
}

static void draw_calendar(sl_app *a, sl_ui *ui)
{
    sl_canvas *c = ui->c;
    const sl_day *days = sl_days(a->profile);
    sl_draw_panel(c, 56, 341, 1808, 188);
    sl_draw_text(c, SL_FONT_SEMIBOLD, 20, 83, 370, SL_ALIGN_LEFT, SL_C_TEXT, "Play calendar");

    char label[48], summary[48], t[16];
    sl_day_label(a->lib.hi, label, sizeof(label));
    if (a->lib.hi == SL_DAYS - 1)
        strncat(label, " (today)", sizeof(label) - strlen(label) - 1);
    const sl_day *h = &days[a->lib.hi];
    if (h->sessions)
    {
        sl_format_minutes(t, sizeof(t), h->mins);
        snprintf(summary, sizeof(summary), "%s " DOT " %d session%s", t, h->sessions, h->sessions == 1 ? "" : "s");
    }
    else
        snprintf(summary, sizeof(summary), "No play");
    sl_fill_rrect(c, 83, 408, 230, 65, 16, SL_C_RAISED);
    sl_draw_text_fit(c, SL_FONT_SEMIBOLD, 17, 97, 418, 206, SL_C_TEXT, label);
    sl_draw_text(c, SL_FONT_REGULAR, 15, 97, 442, SL_ALIGN_LEFT, SL_C_TEXT_SOFT, summary);

    int w = sl_draw_text(c, SL_FONT_REGULAR, 13, 83, 483, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, "Less");
    int x = 83 + w + 5;
    for (int i = 0; i < 5; i++, x += 19)
        sl_fill_rrect(c, x, 485, 14, 14, 4, k_cal[i]);
    sl_draw_text(c, SL_FONT_REGULAR, 13, x, 483, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, "More");

    int off = cal_offset(a);
    for (int i = 0; i < SL_DAYS; i++)
    {
        int k = i + off;
        // A day with only very short play still shows.
        int level = days[i].level ? days[i].level : days[i].sessions ? 1 : 0;
        sl_fill_rrect(c, 345 + (k / 7) * 22, 360 + (k % 7) * 22, 18, 18, 5, k_cal[level]);
    }
    int hk = a->lib.hi + off;
    int hx = 345 + (hk / 7) * 22, hy = 360 + (hk % 7) * 22;
    if (sl_ui_is_focus(ui, ID_CAL) && a->lib.cal_on)
    {
        // A dark gap first, so the ring stands out even next to bright days.
        sl_stroke_rrect(c, hx - 3, hy - 3, 24, 24, 7, 3, SL_C_BG);
        sl_draw_focus(c, hx - 6, hy - 6, 30, 30, 10, 3);
    }
    else if (sl_ui_is_focus(ui, ID_CAL))
        sl_draw_focus(c, 56, 341, 1808, 188, SL_RADIUS_PANEL, 3);   // the whole calendar
    else
        sl_stroke_rrect(c, hx - 2, hy - 2, 22, 22, 7, 1.5f, SL_C_TEXT_MUTED);
    int cols = (SL_DAYS - 1 + off) / 7 + 1;
    sl_ui_add(ui, ID_CAL, 345, 360, cols * 22 - 4, 7 * 22 - 4);
}

// ---------------------------------------------------------------------------
// Game list

static void draw_row(sl_app *a, sl_ui *ui, const shown_list *L, int pos, int y)
{
    sl_canvas *c = ui->c;
    int gi = L->g[pos];
    const sl_game *g = &sl_data_get()->games[gi];
    if (gi == a->lib.sel)
    {
        sl_fill_rrect(c, ROW_X, y, ROW_W, 62, SL_RADIUS_ROW, SL_C_ROW_SELECTED);
        if (sl_ui_is_focus(ui, ID_ROW0 + pos))
            sl_draw_focus(c, ROW_X, y, ROW_W, 62, SL_RADIUS_ROW, 3);
        else
            sl_stroke_rrect(c, ROW_X, y, ROW_W, 62, SL_RADIUS_ROW, 2, SL_C_SELECTED_EDGE);
    }
    int icons = a->set.t[ST_ICONS];
    if (icons)
        sl_draw_game_icon2(c, g, ROW_X + 20, y + 9, 44, SL_RADIUS_ICON, 16);
    int tx = icons ? ROW_X + 78 : ROW_X + 20;

    const char *badge;
    uint32_t bg, fg;
    badge_of(g->where, &badge, &bg, &fg);
    int bw = sl_draw_badge_right(c, ROW_X + 696, y + 17, 28, 14, bg, fg, badge);

    char t[32], sub[160], sd[32];
    int m = L->all[gi].m;
    if (m)
        sl_format_minutes(t, sizeof(t), m);
    else
        snprintf(t, sizeof(t), "Not played");
    sl_draw_text(c, SL_FONT_LIGHT, 22, ROW_X + 832, y + 15, SL_ALIGN_RIGHT, m ? SL_C_TEXT : SL_C_TEXT_MUTED, t);

    long last = last_played(a, gi);
    const char *id = g->where == W_RETROARCH ? g->core : g->id;
    if (last)
    {
        when_word(last, sd, sizeof(sd));
        snprintf(sub, sizeof(sub), "%s " DOT " last played %s", id, sd);
    }
    else if (m)
        snprintf(sub, sizeof(sub), "%s " DOT " counted by %s before tracking", id,
                 g->where == W_RETROARCH ? "RetroArch" : "GoldHEN");
    else
        snprintf(sub, sizeof(sub), "%s " DOT " %s", id, g->kind == K_SYSTEM ? "system app" : g->kind == K_TOOL ? "homebrew tool" : g->trophy_sets && g->where == W_UNINSTALLED ? "trophies only, not installed" : "not played since tracking began");
    int text_w = ROW_X + 696 - bw - 16 - tx;
    sl_draw_text_fit(c, SL_FONT_SEMIBOLD, 18, tx, y + 8, text_w, SL_C_TEXT, g->name);
    sl_draw_text_fit(c, SL_FONT_REGULAR, 14, tx, y + 34, text_w, SL_C_TEXT_MUTED, sub);
    // Only rows that are wholly visible can take focus.
    if (y + 62 <= ROWS_CLIP_BOT)
        sl_ui_add(ui, ID_ROW0 + pos, ROW_X, y, ROW_W, 62);
}

static void draw_graph(const shown_list *L, sl_canvas *c)
{
    const sl_data *d = sl_data_get();
    sl_draw_text(c, SL_FONT_REGULAR, 15, 81, 628, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, "Playtime per game, all time");
    int maxm = 1, any = 0;
    for (int i = 0; i < L->n; i++)
        if (L->all[L->g[i]].m > maxm)
            maxm = L->all[L->g[i]].m;
    // Biggest first, whatever the list's sort.
    int order[SL_MAX_GAMES], n = 0;
    for (int i = 0; i < L->n; i++)
        if (L->all[L->g[i]].m > 0)
            order[n++] = L->g[i];
    for (int i = 1; i < n; i++)
        for (int j = i; j > 0 && L->all[order[j]].m > L->all[order[j - 1]].m; j--)
        {
            int t = order[j]; order[j] = order[j - 1]; order[j - 1] = t;
        }
    int y = 662;
    for (int i = 0; i < n && y < 990; i++, y += 36)
    {
        int m = L->all[order[i]].m;
        char t[32];
        sl_format_minutes(t, sizeof(t), m);
        sl_draw_text_fit(c, SL_FONT_REGULAR, 16, 81, y, 250, SL_C_TEXT, d->games[order[i]].name);
        sl_draw_bar(c, 345, y, 444, 22, 8, (float)m / maxm, SL_C_CAL_0, SL_C_LOGO_BRIGHT);
        sl_draw_text(c, SL_FONT_REGULAR, 17, 913, y - 1, SL_ALIGN_RIGHT, SL_C_TEXT, t);
        any = 1;
    }
    if (!any)
        sl_draw_text(c, SL_FONT_REGULAR, 17, 81, 662, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, "No playtime to show yet.");
}

static void draw_list(sl_app *a, sl_ui *ui, const shown_list *L)
{
    sl_canvas *c = ui->c;
    sl_draw_panel(c, 56, 549, 882, 461);
    sl_w_select(ui, ID_STORAGE, 77, 566, 189, 42, "Storage", k_filters[a->lib.filter]);
    sl_w_select(ui, ID_SORT, 278, 566, 150, 42, "Sort", k_sorts[a->lib.sort]);
    sl_w_check(ui, ID_HIDE_SYS, 440, 577, "Hide system apps", a->set.t[ST_HIDE_SYS], 15, SL_C_TEXT_SOFT);
    sl_w_check(ui, ID_HIDE_TOOLS, 626, 577, "Hide tools", a->set.t[ST_HIDE_TOOLS], 15, SL_C_TEXT_SOFT);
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
    if (L->n > ROWS_VISIBLE)
    {
        // Scroll position, as a thin bar at the right edge.
        float track = ROWS_CLIP_BOT - ROWS_CLIP_TOP - 8, h = track * ROWS_VISIBLE / L->n;
        if (h < 24)
            h = 24;
        float y = ROWS_CLIP_TOP + 4 + (track - h) * a->lib.scroll / (L->n - ROWS_VISIBLE);
        sl_fill_rrect(c, ROW_X + ROW_W + 2, y, 4, h, 2, SL_C_RAISED_BORDER);
    }
}

// ---------------------------------------------------------------------------
// Details

// The trophy set to show for a game: the profile's, or for "All users" the
// one with the most unlocked.
static const sl_trophy_set *set_for(const sl_app *a, int game)
{
    const sl_data *d = sl_data_get();
    if (a->profile < d->user_count)
        return sl_trophies_for(a->profile, game);
    const sl_trophy_set *best = NULL;
    for (int i = 0; i < d->trophy_set_count; i++)
        if (d->trophy_sets[i].game == game && (!best || d->trophy_sets[i].got > best->got))
            best = &d->trophy_sets[i];
    return best;
}

static void chip(sl_canvas *c, float *x, float y, const char *text, int on)
{
    int w = sl_text_width(SL_FONT_REGULAR, 14, text) + 28;
    if (*x + w > 1837)
        return;
    sl_fill_rrect(c, *x, y, w, 32, 16, on ? SL_C_CHIP_ON_BG : SL_C_CHIP_OFF_BG);
    sl_draw_text(c, SL_FONT_REGULAR, 14, *x + 14, y + 6, SL_ALIGN_LEFT, on ? SL_C_CHIP_ON_FG : SL_C_CHIP_OFF_FG, text);
    *x += w + 8;
}

static void draw_details(sl_app *a, sl_ui *ui, int gi, const shown_list *L)
{
    sl_canvas *c = ui->c;
    const sl_data *d = sl_data_get();
    sl_draw_panel(c, 958, 549, 906, 461);
    const int x = 985;
    if (gi < 0 || gi >= d->game_count)
    {
        sl_draw_text(c, SL_FONT_REGULAR, 17, x, 580, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, "No game selected.");
        return;
    }
    const sl_game *g = &d->games[gi];
    sl_draw_game_icon2(c, g, x, 568, 64, 16, 22);
    sl_draw_text_fit(c, SL_FONT_LIGHT, 28, x + 80, 580, 600, SL_C_TEXT, g->name);
    const char *badge;
    uint32_t bg, fg;
    badge_of(g->where, &badge, &bg, &fg);
    sl_draw_badge_right(c, 1837, 586, 28, 14, bg, fg, badge);

    char id[64], ver[32], size[32], sessions[16], first_s[40], last_s[40], addons[32], saves[48];
    long first, last;
    sl_game_played(a->profile, gi, &first, &last);
    if (g->where == W_RETROARCH)
        snprintf(id, sizeof(id), "RetroArch " DOT " %s", g->core);
    else
    {
        const char *region = a->set.t[ST_REGION] ? sl_region_of(g) : NULL;
        if (region)
            snprintf(id, sizeof(id), "%s " DOT " %s", g->id, region);
        else
            snprintf(id, sizeof(id), "%s", g->id);
    }
    int installed = g->where != W_UNINSTALLED && g->where != W_RETROARCH;
    snprintf(ver, sizeof(ver), "%s", !installed ? "Not installed" : g->ver[0] ? g->ver : "Unknown");
    if (!installed)
        snprintf(size, sizeof(size), "%s", g->where == W_RETROARCH ? "In RetroArch" : "Not installed");
    else
        sl_size_label(g->bytes, size, sizeof(size));
    snprintf(sessions, sizeof(sessions), "%d", L->all[gi].s);
    if (first)
        sl_date_label(first, first_s, sizeof(first_s));
    else
        snprintf(first_s, sizeof(first_s), "Not tracked yet");
    if (!last && g->where == W_RETROARCH)
        last = g->ra_last;
    if (last)
    {
        char clock[16];
        when_word(last, last_s, sizeof(last_s));
        if (last_s[0] == 't' || last_s[0] == 'y')
            last_s[0] = (char)(last_s[0] - 32);
        sl_app_clock(a, last, clock, sizeof(clock));
        size_t l = strlen(last_s);
        snprintf(last_s + l, sizeof(last_s) - l, ", %s", clock);
    }
    else
        snprintf(last_s, sizeof(last_s), "Not tracked yet");
    if (g->addons < 0)
        snprintf(addons, sizeof(addons), "%s", installed ? "Unknown" : "None installed");
    else if (g->addons == 0)
        snprintf(addons, sizeof(addons), "None");
    else
        snprintf(addons, sizeof(addons), "%d installed", g->addons);
    if (g->saves)
    {
        char sb[24];
        sl_size_label(g->save_bytes, sb, sizeof(sb));
        snprintf(saves, sizeof(saves), "%d " DOT " %s", g->saves, sb);
    }
    else
        snprintf(saves, sizeof(saves), "None found");

    const char *labels[8] = { a->set.t[ST_REGION] && g->where != W_RETROARCH ? "Title ID and region" : "Title ID", "Version", "Size", "Sessions", "First played", "Last played", "Add-ons", "Saves" };
    const char *values[8] = { id, ver, size, sessions, first_s, last_s, addons, saves };
    for (int i = 0; i < 8; i++)
    {
        int cx = x + (i % 4) * 217, cy = 644 + (i / 4) * 50;
        sl_draw_text(c, SL_FONT_REGULAR, 15, cx, cy, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, labels[i]);
        sl_draw_text_fit(c, SL_FONT_SEMIBOLD, 15, cx, cy + 21, 201, SL_C_TEXT, values[i]);
    }

    sl_draw_text(c, SL_FONT_REGULAR, 15, x, 748, SL_ALIGN_LEFT, SL_C_TEXT_MUTED,
                 g->where == W_RETROARCH ? "RetroArch" : "GoldHEN");
    float chip_x = x;
    char t[96], m[32];
    int any = 0;
    if (g->gh_secs >= 0 && (g->where == W_RETROARCH || sl_goldhen_shown()))
    {
        fmt_secs(m, sizeof(m), g->gh_secs);
        if (g->where == W_RETROARCH)
            snprintf(t, sizeof(t), "Runtime log: %s", m);
        else if (g->gh_launches > 0)
            snprintf(t, sizeof(t), "Play count: %s over %ld launch%s", m, g->gh_launches, g->gh_launches == 1 ? "" : "es");
        else
            snprintf(t, sizeof(t), "Play count: %s", m);
        chip(c, &chip_x, 781, t, 1);
        any = 1;
    }
    if (g->patches)
    {
        chip(c, &chip_x, 781, "Patch file found", 1);
        any = 1;
    }
    if (g->cheats)
    {
        snprintf(t, sizeof(t), "%d cheat file%s", g->cheats, g->cheats == 1 ? "" : "s");
        chip(c, &chip_x, 781, t, 1);
        any = 1;
    }
    if (!any)
        chip(c, &chip_x, 781, g->where == W_RETROARCH ? "No runtime log" : "No play count, patches or cheats", 0);

    const sl_trophy_set *ts = set_for(a, gi);
    char tl[96];
    if (!ts)
        snprintf(tl, sizeof(tl), "%s", g->npcomm[0] ? "Trophies: none unlocked on this console yet" : "No trophies found for this app");
    else
        snprintf(tl, sizeof(tl), "Trophies: %d of %d%s", ts->got, ts->total, ts->got ? " " DOT " latest" : "");
    sl_draw_text(c, SL_FONT_REGULAR, 15, x, 825, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, tl);
    if (ts)
    {
        // The three newest unlocks.
        int shown[3], n = 0;
        for (int k = 0; k < 3; k++)
        {
            int best = -1;
            for (int i = 0; i < ts->count; i++)
            {
                int used = 0;
                for (int j = 0; j < n; j++)
                    used |= shown[j] == i;
                if (!used && ts->list[i].when && (best < 0 || ts->list[i].when > ts->list[best].when))
                    best = i;
            }
            if (best < 0)
                break;
            shown[n++] = best;
        }
        for (int i = 0; i < n; i++)
        {
            const sl_trophy *tr = &ts->list[shown[i]];
            int ty = 858 + i * 41;
            char when[48] = "";
            if (tr->when > 1)
                sl_date_time_label(tr->when, a->set.s[SS_CLOCK] == 1, when, sizeof(when));
            sl_fill_rrect(c, x, ty, 852, 35, 14, SL_C_RAISED);
            sl_draw_text_fit(c, SL_FONT_REGULAR, 15, x + 16, ty + 7, 600, SL_C_TEXT, tr->name);
            sl_draw_text(c, SL_FONT_REGULAR, 15, x + 836, ty + 7, SL_ALIGN_RIGHT, SL_C_TEXT_MUTED, when);
        }
    }
}

// While the calendar is highlighted, the details panel shows that day.
static void draw_day(sl_app *a, sl_ui *ui)
{
    sl_canvas *c = ui->c;
    const sl_data *data = sl_data_get();
    sl_draw_panel(c, 958, 549, 906, 461);
    const int x = 985;
    const sl_day *d = &sl_days(a->profile)[a->lib.hi];
    char label[48], sub[64], t[16];
    sl_day_label(a->lib.hi, label, sizeof(label));
    if (a->lib.hi == SL_DAYS - 1)
        strncat(label, " (today)", sizeof(label) - strlen(label) - 1);
    sl_draw_text(c, SL_FONT_LIGHT, 28, x, 572, SL_ALIGN_LEFT, SL_C_TEXT, label);
    if (!d->sessions)
    {
        sl_draw_text(c, SL_FONT_REGULAR, 17, x, 622, SL_ALIGN_LEFT, SL_C_TEXT_MUTED,
                     a->profile >= sl_profile_all() ? "Nobody played on this day." : "No play on this day.");
        return;
    }
    sl_format_minutes(t, sizeof(t), d->mins);
    snprintf(sub, sizeof(sub), "%s played " DOT " %d session%s", t, d->sessions, d->sessions == 1 ? "" : "s");
    sl_draw_text(c, SL_FONT_REGULAR, 16, x, 614, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, sub);

    const sl_session *ses[64];
    int n = sl_day_sessions(a->profile, a->lib.hi, ses, 64);
    int shown = n > 6 ? 5 : n;
    int all = a->profile >= sl_profile_all() && data->user_count > 1;
    for (int i = 0; i < shown; i++)
    {
        const sl_session *s = ses[i];
        const sl_game *g = &data->games[s->game];
        float y = 652 + i * 52;
        sl_fill_rrect(c, x, y, 852, 44, 14, SL_C_RAISED);
        int tx = x + 14;
        if (a->set.t[ST_ICONS])
        {
            sl_draw_game_icon2(c, g, x + 8, y + 6, 32, 9, 12);
            tx = x + 52;
        }
        char from[16], to[16], span[48], len[16], name[160];
        sl_app_clock(a, s->start, from, sizeof(from));
        if (s->live)
            snprintf(span, sizeof(span), "%s " DASH " playing now", from);
        else
        {
            sl_app_clock(a, s->start + s->secs, to, sizeof(to));
            snprintf(span, sizeof(span), "%s " DASH " %s", from, to);
        }
        int mins = (s->secs + 30) / 60;
        if (mins >= 60)
            snprintf(len, sizeof(len), "%dh %02dm", mins / 60, mins % 60);
        else if (mins > 0)
            snprintf(len, sizeof(len), "%dm", mins);
        else
            snprintf(len, sizeof(len), "<1m");
        if (all && s->user >= 0)
            snprintf(name, sizeof(name), "%s " DOT " %s", g->name, data->users[s->user].name);
        else
            snprintf(name, sizeof(name), "%s", g->name);
        sl_draw_text_fit(c, SL_FONT_SEMIBOLD, 17, tx, y + 10, x + 470 - tx, SL_C_TEXT, name);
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
    const sl_data *d = sl_data_get();
    static sl_ms win[SL_MAX_GAMES];
    sl_breakdown(a->profile, a->lib.range, win);
    static int order[SL_MAX_GAMES];
    int n = 0, total_m = 0, total_s = 0;
    for (int i = 0; i < d->game_count; i++)
        if (win[i].s > 0)
            order[n++] = i;
    for (int i = 1; i < n; i++)   // biggest first; insertion sort keeps ties in order
        for (int j = i; j > 0 && win[order[j]].m > win[order[j - 1]].m; j--)
        {
            int t = order[j]; order[j] = order[j - 1]; order[j - 1] = t;
        }
    const sl_day *days = sl_days(a->profile);
    for (int i = SL_DAYS - a->lib.range; i < SL_DAYS; i++)
    {
        total_m += days[i].mins;
        total_s += days[i].sessions;
    }
    int more = n > 12 ? n - 11 : 0;
    int rows = more ? 12 : n ? n : 1;
    float h = 360 + (rows - 3) * 40.0f;
    if (h < 300)
        h = 300;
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
    int show = more ? 11 : n;
    for (int i = 0; i < show; i++, y += 40)
    {
        int gi = order[i];
        char t[32], note[32];
        sl_format_minutes(t, sizeof(t), win[gi].m);
        snprintf(note, sizeof(note), "%d session%s", win[gi].s, win[gi].s == 1 ? "" : "s");
        sl_draw_text_fit(c, SL_FONT_REGULAR, 18, 501, y, 300, SL_C_TEXT, d->games[gi].name);
        int top = win[order[0]].m > 0 ? win[order[0]].m : 1;
        sl_draw_bar(c, 817, y + 5, 290, 14, 7, (float)win[gi].m / top, SL_C_CAL_0, SL_C_LOGO_BRIGHT);
        sl_draw_text(c, SL_FONT_LIGHT, 20, 1253, y - 2, SL_ALIGN_RIGHT, SL_C_TEXT, t);
        sl_draw_text(c, SL_FONT_REGULAR, 15, 1419, y + 2, SL_ALIGN_RIGHT, SL_C_TEXT_MUTED, note);
    }
    if (more)
    {
        char t[48];
        snprintf(t, sizeof(t), "and %d more game%s", more, more == 1 ? "" : "s");
        sl_draw_text(c, SL_FONT_REGULAR, 16, 501, y + 2, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, t);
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

static const char *const k_kind_names[3] = { "Game", "Homebrew tool", "System app" };

static int option_rows(sl_app *a, opt_row rows[OPT_ROWS])
{
    const sl_data *d = sl_data_get();
    const sl_game *g = &d->games[a->lib.sel];
    int played = g_list.all[a->lib.sel].s > 0;
    memset(rows, 0, sizeof(opt_row) * OPT_ROWS);
    snprintf(rows[0].label, sizeof(rows[0].label), "Start game");
    rows[0].sub = g->where == W_UNINSTALLED ? "Not installed" : g->where == W_RETROARCH ? "Open RetroArch to play it"
                                                                                      : "Closes sleepless and starts it";
    rows[0].disabled = g->where == W_UNINSTALLED || g->where == W_RETROARCH;
    snprintf(rows[1].label, sizeof(rows[1].label), "Status: %s",
             g->status >= 0 && g->status < SL_STATUS_COUNT ? sl_status_names[g->status] : "Not set");
    rows[1].sub = "Used for the Backloggd export. Press to change.";
    snprintf(rows[2].label, sizeof(rows[2].label), "Type: %s", k_kind_names[g->kind]);
    rows[2].sub = g->kind == K_GAME ? "Press to file it under homebrew tools or system apps"
                : g->kind == K_TOOL ? "Hidden with \"Hide tools\". Press to change."
                                    : "Hidden with \"Hide system apps\". Press to change.";
    snprintf(rows[3].label, sizeof(rows[3].label), "Fix playtime");
    rows[3].sub = played ? "Remove a session that ran by mistake" : "No tracked sessions to fix";
    rows[3].disabled = !played;
    snprintf(rows[4].label, sizeof(rows[4].label), "Hide from Library");
    rows[4].sub = "Still counted in totals. Undo in Settings, Data.";
    snprintf(rows[5].label, sizeof(rows[5].label), "Merge a duplicate into this game");
    rows[5].sub = g->merged ? "Has merged games. Undo in Settings, Data." : "Same game listed twice? Pick the other one.";
    snprintf(rows[6].label, sizeof(rows[6].label), "Delete this game's history");
    rows[6].sub = played ? "Asks you to confirm first" : "No tracked sessions to delete";
    rows[6].danger = 1;
    rows[6].disabled = !played;
    return OPT_ROWS;
}

// The profile's sessions of the selected game, newest first.
static int game_sessions(const sl_app *a, int *out, int max)
{
    const sl_data *d = sl_data_get();
    int n = 0;
    for (int i = d->session_count - 1; i >= 0 && n < max; i--)
        if (d->sessions[i].game == a->lib.sel && sl_session_in(&d->sessions[i], a->profile) && !d->sessions[i].live)
            out[n++] = i;
    return n;
}

static void draw_panel_frame(sl_canvas *c, sl_ui *ui, const char *kicker, const char *title)
{
    sl_draw_dim(c, SL_RGBA(3, 8, 20, 140));
    sl_glow_rrect(c, 1360, -100, 700, 1280, 0, 80, SL_RGBA(0, 0, 0, 115));
    sl_fill_rect(c, 1360, 0, 560, 1080, SL_RGB(11, 23, 48));
    sl_ui_reset_hits(ui);
    sl_draw_text(c, SL_FONT_REGULAR, 16, 1413, 48, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, kicker);
    sl_draw_text_fit(c, SL_FONT_LIGHT, 32, 1413, 78, 460, SL_C_TEXT, title);
}

static void draw_options(sl_app *a, sl_ui *ui)
{
    sl_canvas *c = ui->c;
    draw_panel_frame(c, ui, "Game options", sl_data_get()->games[a->lib.sel].name);
    opt_row rows[OPT_ROWS];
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
// Merging a duplicate: the other titles, likely duplicates first.

static int g_merge[SL_MAX_GAMES], g_merge_n, g_merge_into;

// Lower-case letters and digits only, so "Bully: Scholarship Edition" and
// "BULLY SCHOLARSHIP EDITION" compare equal.
static void squash(const char *in, char *out, int n)
{
    int k = 0;
    for (; *in && k < n - 1; in++)
    {
        char ch = *in;
        if (ch >= 'A' && ch <= 'Z')
            ch = (char)(ch - 'A' + 'a');
        if ((ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') || (unsigned char)ch >= 0x80)
            out[k++] = ch;
    }
    out[k] = 0;
}

static int likely_duplicate(const sl_game *a, const sl_game *b)
{
    if (a->npcomm[0] && strcmp(a->npcomm, b->npcomm) == 0)
        return 1;
    char x[128], y[128];
    squash(a->name, x, sizeof(x));
    squash(b->name, y, sizeof(y));
    size_t lx = strlen(x), ly = strlen(y);
    if (lx < 4 || ly < 4)
        return 0;
    // One name starts with the other ("Bully" and "Bully Scholarship Edition").
    return strncmp(x, y, lx < ly ? lx : ly) == 0;
}

static int cmp_merge(const void *p, const void *q)
{
    const sl_data *d = sl_data_get();
    const sl_game *into = &d->games[g_merge_into];
    const sl_game *a = &d->games[*(const int *)p], *b = &d->games[*(const int *)q];
    int la = likely_duplicate(into, a), lb = likely_duplicate(into, b);
    if (la != lb)
        return lb - la;
    int c = strcasecmp(a->name, b->name);
    return c ? c : strcmp(a->id, b->id);
}

static int merge_cands(const sl_app *a)
{
    const sl_data *d = sl_data_get();
    g_merge_n = 0;
    g_merge_into = a->lib.sel;
    if (a->lib.sel < 0 || a->lib.sel >= d->game_count)
        return 0;
    for (int i = 0; i < d->game_count; i++)
        if (i != a->lib.sel && d->games[i].where != W_RETROARCH && d->games[i].where != W_SYSTEM)
            g_merge[g_merge_n++] = i;
    qsort(g_merge, (size_t)g_merge_n, sizeof(int), cmp_merge);
    return g_merge_n;
}

static void draw_merge(sl_app *a, sl_ui *ui)
{
    sl_canvas *c = ui->c;
    const sl_data *d = sl_data_get();
    draw_panel_frame(c, ui, "Merge: pick the duplicate of", d->games[a->lib.sel].name);
    int n = merge_cands(a);
    if (a->lib.ses_scroll > n - 1)
        a->lib.ses_scroll = n > 0 ? n - 1 : 0;
    const sl_game *into = &d->games[a->lib.sel];
    for (int i = a->lib.ses_scroll, row = 0; i < n && row < SES_VISIBLE; i++, row++)
    {
        const sl_game *g = &d->games[g_merge[i]];
        float y = 148 + row * 88;
        int id = ID_SES0 + row;
        if (sl_ui_is_focus(ui, id))
        {
            sl_fill_rrect(c, 1393, y, 495, 80, 16, SL_C_RAISED);
            sl_draw_focus(c, 1393, y, 495, 80, 16, 2);
        }
        float tx = 1413;
        if (a->set.t[ST_ICONS])
        {
            sl_draw_game_icon2(c, g, 1413, y + 16, 48, SL_RADIUS_ICON, 17);
            tx = 1475;
        }
        const char *where = g->where == W_UNINSTALLED ? "not installed" : g->where == W_EXTERNAL ? "external drive" : "installed";
        char sub[128];
        snprintf(sub, sizeof(sub), "%s " DOT " %s%s", g->id, where, likely_duplicate(into, g) ? " " DOT " likely duplicate" : "");
        sl_draw_text_fit(c, SL_FONT_REGULAR, 18, tx, y + 14, 1868 - tx, SL_C_TEXT, g->name);
        sl_draw_text_fit(c, SL_FONT_REGULAR, 14, tx, y + 43, 1868 - tx, SL_C_TEXT_MUTED, sub);
        sl_ui_add(ui, id, 1393, y, 495, 80);
    }
    if (!n)
        sl_draw_text(c, SL_FONT_REGULAR, 17, 1413, 160, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, "No other games to merge.");
    if (n > SES_VISIBLE)
    {
        char t[48];
        snprintf(t, sizeof(t), "%d to %d of %d", a->lib.ses_scroll + 1,
                 a->lib.ses_scroll + SES_VISIBLE < n ? a->lib.ses_scroll + SES_VISIBLE : n, n);
        sl_draw_text(c, SL_FONT_REGULAR, 15, 1888, 1000, SL_ALIGN_RIGHT, SL_C_TEXT_MUTED, t);
    }
    sl_w_chip(ui, ID_SES_BACK, 1393, 992, 105, 40, SL_GLYPH_CIRCLE, "Back", 16);
}

static void draw_sessions(sl_app *a, sl_ui *ui)
{
    sl_canvas *c = ui->c;
    const sl_data *d = sl_data_get();
    draw_panel_frame(c, ui, "Fix playtime: pick a session to remove", d->games[a->lib.sel].name);
    static int idx[SES_MAX];
    int n = game_sessions(a, idx, SES_MAX);
    if (a->lib.ses_scroll > n - 1)
        a->lib.ses_scroll = n > 0 ? n - 1 : 0;
    int all = a->profile >= sl_profile_all() && d->user_count > 1;
    for (int i = a->lib.ses_scroll, row = 0; i < n && row < SES_VISIBLE; i++, row++)
    {
        const sl_session *s = &d->sessions[idx[i]];
        float y = 148 + row * 88;
        int id = ID_SES0 + (i - a->lib.ses_scroll);
        if (sl_ui_is_focus(ui, id))
        {
            sl_fill_rrect(c, 1393, y, 495, 80, 16, SL_C_RAISED);
            sl_draw_focus(c, 1393, y, 495, 80, 16, 2);
        }
        char day[32], from[16], to[16], len[16], line[96], sub[96];
        sl_short_day_label(s->start, day, sizeof(day));
        sl_app_clock(a, s->start, from, sizeof(from));
        sl_app_clock(a, s->start + s->secs, to, sizeof(to));
        fmt_secs(len, sizeof(len), s->secs);
        snprintf(line, sizeof(line), "%s, %s " DASH " %s", day, from, to);
        snprintf(sub, sizeof(sub), "%s%s%s%s", len, s->recovered ? " " DOT " ended by power loss" : "",
                 all && s->user >= 0 ? " " DOT " " : "", all && s->user >= 0 ? d->users[s->user].name : "");
        sl_draw_text(c, SL_FONT_REGULAR, 18, 1413, y + 14, SL_ALIGN_LEFT, SL_C_TEXT, line);
        sl_draw_text_fit(c, SL_FONT_REGULAR, 14, 1413, y + 43, 455, SL_C_TEXT_MUTED, sub);
        sl_ui_add(ui, id, 1393, y, 495, 80);
    }
    if (n > SES_VISIBLE)
    {
        char t[48];
        snprintf(t, sizeof(t), "%d to %d of %d", a->lib.ses_scroll + 1,
                 a->lib.ses_scroll + SES_VISIBLE < n ? a->lib.ses_scroll + SES_VISIBLE : n, n);
        sl_draw_text(c, SL_FONT_REGULAR, 15, 1888, 1000, SL_ALIGN_RIGHT, SL_C_TEXT_MUTED, t);
    }
    sl_w_chip(ui, ID_SES_BACK, 1393, 992, 105, 40, SL_GLYPH_CIRCLE, "Back", 16);
}

// ---------------------------------------------------------------------------

void sl_library_draw(sl_app *a, sl_ui *ui)
{
    const sl_data *d = sl_data_get();
    const shown_list *L = build_list(a);
    // Keep the selection on a game that is shown.
    int found = 0;
    for (int i = 0; i < L->n; i++)
        found |= L->g[i] == a->lib.sel;
    if (!found && L->n && !a->lib.opt)
        a->lib.sel = L->g[0];
    if (a->lib.scroll > L->n - ROWS_VISIBLE)
        a->lib.scroll = L->n > ROWS_VISIBLE ? L->n - ROWS_VISIBLE : 0;
    if (a->lib.scroll < 0)
        a->lib.scroll = 0;

    draw_header(a, ui);
    draw_calendar(a, ui);
    draw_list(a, ui, L);
    if (!sl_ui_is_focus(ui, ID_CAL))
        a->lib.cal_on = 0;
    if (a->lib.cal_on)
        draw_day(a, ui);
    else
        draw_details(a, ui, L->n ? a->lib.sel : -1, L);

    if (sl_ui_is_focus(ui, ID_CAL))
    {
        static const sl_glyph g[] = { SL_GLYPH_CROSS, SL_GLYPH_CIRCLE }, g_on[] = { SL_GLYPH_CIRCLE };
        static const char *const on[] = { "Done with days" };
        static const char *const off[] = { "Choose a day", "Back" };
        if (a->lib.cal_on)
            sl_app_hints(ui->c, g_on, on, 1);
        else
            sl_app_hints(ui->c, g, off, 2);
    }
    else
    {
        static const sl_glyph g[] = { SL_GLYPH_CROSS, SL_GLYPH_CIRCLE, SL_GLYPH_TRIANGLE, SL_GLYPH_OPTIONS };
        static const char *const labels[] = { "Select", "Back", "Game options", "Start game" };
        int on_game = ui->focus >= ID_ROW0 && ui->focus < ID_ROW0 + SL_MAX_GAMES;
        sl_app_hints(ui->c, g, labels, on_game ? 4 : 3);
    }

    if (a->lib.pop)
        draw_pop(a, ui);
    else if (a->lib.opt == 1 && a->lib.sel >= 0 && a->lib.sel < d->game_count)
        draw_options(a, ui);
    else if (a->lib.opt == 2 && a->lib.sel >= 0 && a->lib.sel < d->game_count)
        draw_sessions(a, ui);
    else if (a->lib.opt == 3 && a->lib.sel >= 0 && a->lib.sel < d->game_count)
        draw_merge(a, ui);
    else
        a->lib.opt = 0;
}

static int row_pos_of_sel(const sl_app *a, const shown_list *L)
{
    for (int i = 0; i < L->n; i++)
        if (L->g[i] == a->lib.sel)
            return i;
    return 0;
}

static void select_pos(sl_app *a, sl_ui *ui, const shown_list *L, int pos)
{
    a->lib.sel = L->g[pos];
    if (pos < a->lib.scroll)
        a->lib.scroll = pos;
    if (pos >= a->lib.scroll + ROWS_VISIBLE)
        a->lib.scroll = pos - ROWS_VISIBLE + 1;
    ui->focus = ID_ROW0 + pos;
}

static int is_toolbar(int f) { return f == ID_STORAGE || f == ID_SORT || f == ID_HIDE_SYS || f == ID_HIDE_TOOLS || f == ID_GRAPH; }

static void close_panel(sl_app *a, sl_ui *ui)
{
    a->lib.opt = 0;
    ui->focus = a->lib.return_focus;
}

static void run_option(sl_app *a, sl_ui *ui, int row)
{
    const sl_data *d = sl_data_get();
    const sl_game *g = &d->games[a->lib.sel];
    switch (row)
    {
    case 0:
        sl_start_game(a, a->lib.sel);
        close_panel(a, ui);
        break;
    case 1:
    {
        int next = g->status + 1 >= SL_STATUS_COUNT ? -1 : g->status + 1;
        if (sl_store_set_status(g->id, next) == 0)
            ((sl_game *)g)->status = next;
        else
            sl_toast(a, "Could not save the status to %s.", sl_store_dir());
        break;
    }
    case 2:
    {
        sl_kind next = (sl_kind)((g->kind + 1) % 3);
        if (sl_store_set_kind(g->id, (int)next) == 0)
            ((sl_game *)g)->kind = next;
        else
            sl_toast(a, "Could not save the type to %s.", sl_store_dir());
        break;
    }
    case 3:
        a->lib.opt = 2;
        a->lib.ses_scroll = 0;
        ui->focus = ID_SES0;
        break;
    case 4:
    {
        char name[128];
        snprintf(name, sizeof(name), "%s", g->name);
        if (sl_store_set_hidden(g->id, 1) == 0)
        {
            sl_app_reload(a);
            sl_toast(a, "%s is hidden. Show it again in Settings, Data.", name);
        }
        else
            sl_toast(a, "Could not save that to %s.", sl_store_dir());
        close_panel(a, ui);
        break;
    }
    case 5:
        a->lib.opt = 3;
        a->lib.ses_scroll = 0;
        ui->focus = merge_cands(a) ? ID_SES0 : ID_SES_BACK;
        break;
    case 6:
    {
        char text[420];
        int all = a->profile >= sl_profile_all();
        snprintf(text, sizeof(text),
                 "This removes every tracked session of %s%s%s. GoldHEN's own play count and your trophies "
                 "stay. sleepless keeps the original log, so a backup made before still has them.",
                 g->name, all ? " for all users" : " for ", all ? "" : sl_profile_name(a->profile));
        close_panel(a, ui);
        sl_confirm_open(a, ui, CONFIRM_DELETE_GAME, a->lib.sel, "Delete this game's history?", text, "Delete history");
        break;
    }
    default:
        break;
    }
}

void sl_library_confirmed(sl_app *a, sl_ui *ui, int action, int arg, long arg_time)
{
    const sl_data *d = sl_data_get();
    (void)ui;
    if (action == CONFIRM_DELETE_SESSION)
    {
        if (arg < 0 || arg >= d->session_count || d->sessions[arg].start != arg_time)
        {
            sl_toast(a, "That session is no longer there. Nothing was removed.");
            return;
        }
        const sl_session *s = &d->sessions[arg];
        uint32_t uid = s->user >= 0 ? d->users[s->user].id : 0;
        if (sl_store_delete_session(d->games[s->game].id, uid, s->start) != 0)
        {
            sl_toast(a, "Could not save the change to %s.", sl_store_dir());
            return;
        }
        sl_app_reload(a);
        sl_toast(a, "Session removed.");
    }
    else if (action == CONFIRM_MERGE)
    {
        if (arg < 0 || arg >= d->game_count || a->lib.sel < 0 || a->lib.sel >= d->game_count || arg == a->lib.sel)
            return;
        int f = arg, t = a->lib.sel;
        // Keep the installed copy as the game, so it can still be started
        // and its size and version show.
        if (d->games[t].where == W_UNINSTALLED && d->games[f].where != W_UNINSTALLED)
        {
            f = a->lib.sel;
            t = arg;
        }
        char from[128], into[128], into_id[32];
        snprintf(from, sizeof(from), "%s", d->games[f].name);
        snprintf(into, sizeof(into), "%s", d->games[t].name);
        snprintf(into_id, sizeof(into_id), "%s", d->games[t].id);
        if (sl_store_set_merge(d->games[f].id, into_id) != 0)
        {
            sl_toast(a, "Could not save the change to %s.", sl_store_dir());
            return;
        }
        sl_app_reload(a);
        a->lib.sel = sl_data_find_game(sl_data_get(), into_id);
        sl_toast(a, "%s is now part of %s. Undo in Settings, Data, Merged games.", from, into);
    }
    else if (action == CONFIRM_DELETE_GAME)
    {
        if (arg < 0 || arg >= d->game_count)
            return;
        uint32_t uid = a->profile < d->user_count ? d->users[a->profile].id : 0;
        char name[128];
        snprintf(name, sizeof(name), "%s", d->games[arg].name);
        if (sl_store_delete_game(d->games[arg].id, uid) != 0)
        {
            sl_toast(a, "Could not save the change to %s.", sl_store_dir());
            return;
        }
        sl_app_reload(a);
        sl_toast(a, "Deleted the tracked history of %s.", name);
    }
}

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
    if (a->lib.opt && (a->lib.sel < 0 || a->lib.sel >= sl_data_get()->game_count))
        a->lib.opt = 0;
    if (a->lib.opt == 3)
    {
        int n = merge_cands(a), f = ui->focus;
        if (in == SL_IN_CIRCLE || (in == SL_IN_CROSS && f == ID_SES_BACK))
        {
            a->lib.opt = 1;
            ui->focus = ID_OPT_ROW0 + 5;
            return 1;
        }
        if (f >= ID_SES0 && f < ID_SES0 + SES_VISIBLE)
        {
            int i = a->lib.ses_scroll + f - ID_SES0;
            if (in == SL_IN_DOWN)
            {
                if (i + 1 >= n)
                    ui->focus = ID_SES_BACK;
                else if (f - ID_SES0 + 1 >= SES_VISIBLE)
                    a->lib.ses_scroll++;
                else
                    ui->focus = f + 1;
                return 1;
            }
            if (in == SL_IN_UP)
            {
                if (f > ID_SES0)
                    ui->focus = f - 1;
                else if (a->lib.ses_scroll > 0)
                    a->lib.ses_scroll--;
                return 1;
            }
            if (in == SL_IN_CROSS && i >= 0 && i < n)
            {
                const sl_data *d = sl_data_get();
                const sl_game *from = &d->games[g_merge[i]], *into = &d->games[a->lib.sel];
                char text[440];
                snprintf(text, sizeof(text),
                         "%.100s (%s) is folded into %.100s (%s): its sessions, play counts and trophies count as one game, "
                         "and it leaves the list. Nothing is deleted, and Settings, Data, \"Merged games\" undoes it.",
                         from->name, from->id, into->name, into->id);
                a->lib.opt = 0;
                ui->focus = a->lib.return_focus;
                sl_confirm_open(a, ui, CONFIRM_MERGE, g_merge[i], "Merge these games?", text, "Merge");
                return 1;
            }
            return 1;
        }
        if (in == SL_IN_UP && f == ID_SES_BACK && n)
        {
            int last = n - a->lib.ses_scroll - 1;
            ui->focus = ID_SES0 + (last < SES_VISIBLE - 1 ? last : SES_VISIBLE - 1);
            return 1;
        }
        if (in <= SL_IN_RIGHT)
            sl_ui_move(ui, in);
        return 1;
    }
    if (a->lib.opt == 2)
    {
        static int idx[SES_MAX];
        int n = game_sessions(a, idx, SES_MAX);
        int f = ui->focus;
        if (in == SL_IN_CIRCLE || (in == SL_IN_CROSS && f == ID_SES_BACK))
        {
            a->lib.opt = 1;
            ui->focus = ID_OPT_ROW0 + 3;
            return 1;
        }
        if (f >= ID_SES0 && f < ID_SES0 + SES_VISIBLE)
        {
            int i = a->lib.ses_scroll + f - ID_SES0;
            if (in == SL_IN_DOWN && i + 1 < n)
            {
                if (f - ID_SES0 + 1 >= SES_VISIBLE)
                    a->lib.ses_scroll++;
                else
                    ui->focus = f + 1;
                return 1;
            }
            if (in == SL_IN_DOWN)
            {
                ui->focus = ID_SES_BACK;
                return 1;
            }
            if (in == SL_IN_UP)
            {
                if (f > ID_SES0)
                    ui->focus = f - 1;
                else if (a->lib.ses_scroll > 0)
                    a->lib.ses_scroll--;
                return 1;
            }
            if (in == SL_IN_CROSS && i < n)
            {
                const sl_data *d = sl_data_get();
                const sl_session *s = &d->sessions[idx[i]];
                char day[32], from[16], len[16], text[300];
                sl_short_day_label(s->start, day, sizeof(day));
                sl_app_clock(a, s->start, from, sizeof(from));
                fmt_secs(len, sizeof(len), s->secs);
                snprintf(text, sizeof(text), "The %s session of %s on %s at %s will no longer count anywhere in sleepless.",
                         len, d->games[s->game].name, day, from);
                sl_confirm_open(a, ui, CONFIRM_DELETE_SESSION, idx[i], "Remove this session?", text, "Remove");
                a->confirm.arg_time = s->start;
                return 1;
            }
        }
        if (in == SL_IN_UP && f == ID_SES_BACK && n)
        {
            int last = n - a->lib.ses_scroll - 1;
            ui->focus = ID_SES0 + (last < SES_VISIBLE - 1 ? last : SES_VISIBLE - 1);
            return 1;
        }
        if (in <= SL_IN_RIGHT)
            sl_ui_move(ui, in);
        return 1;
    }
    if (a->lib.opt)
    {
        if (in == SL_IN_OPTIONS)
        {
            run_option(a, ui, 0);
            return 1;
        }
        if (in == SL_IN_CIRCLE || in == SL_IN_TRIANGLE || (in == SL_IN_CROSS && ui->focus == ID_OPT_CLOSE))
        {
            close_panel(a, ui);
            return 1;
        }
        if (in == SL_IN_CROSS && ui->focus >= ID_OPT_ROW0 && ui->focus < ID_OPT_ROW0 + OPT_ROWS)
            run_option(a, ui, ui->focus - ID_OPT_ROW0);
        else if (in <= SL_IN_RIGHT)
            sl_ui_move(ui, in);
        return 1;
    }

    const shown_list *L = build_list(a);
    int f = ui->focus;

    if (in == SL_IN_R1)
    {
        a->lib.graph = !a->lib.graph;
        return 1;
    }
    if (in == SL_IN_OPTIONS)
    {
        // Same as Triangle, "Start game", for the highlighted game.
        if (f >= ID_ROW0 && f < ID_ROW0 + L->n)
            sl_start_game(a, L->g[f - ID_ROW0]);
        return 1;
    }
    if (in == SL_IN_TRIANGLE)
    {
        if (!L->n)
            return 1;
        a->lib.opt = 1;
        a->lib.return_focus = f;
        ui->focus = ID_OPT_ROW0;
        return 1;
    }

    // Calendar: first the whole calendar has focus. Cross chooses it, then the
    // d-pad moves between days (staying inside the calendar) until Circle.
    if (f == ID_CAL && !a->lib.cal_on)
    {
        if (in == SL_IN_CROSS)
        {
            a->lib.cal_on = 1;
            a->lib.hi = SL_DAYS - 1;
            return 1;
        }
        if (in == SL_IN_DOWN)
        {
            ui->focus = ID_STORAGE;
            return 1;
        }
        return 0;
    }
    if (f == ID_CAL && in == SL_IN_CIRCLE)
    {
        a->lib.cal_on = 0;
        return 1;
    }
    if (f == ID_CAL && in == SL_IN_CROSS)
        return 1;
    if (f == ID_CAL && in <= SL_IN_RIGHT)
    {
        int hi = a->lib.hi, row = (hi + cal_offset(a)) % 7, next = hi;
        if (in == SL_IN_UP && row > 0 && hi > 0) next = hi - 1;
        if (in == SL_IN_DOWN && row < 6 && hi + 1 < SL_DAYS) next = hi + 1;
        if (in == SL_IN_LEFT && hi - 7 >= 0) next = hi - 7;
        if (in == SL_IN_RIGHT && hi + 7 < SL_DAYS) next = hi + 7;
        a->lib.hi = next;
        return 1;
    }

    // Game list: moving selects; the list scrolls to keep the selection whole.
    if (f >= ID_ROW0 && f < ID_ROW0 + SL_MAX_GAMES && (in == SL_IN_UP || in == SL_IN_DOWN))
    {
        int pos = f - ID_ROW0;
        if (in == SL_IN_DOWN && pos + 1 < L->n)
            select_pos(a, ui, L, pos + 1);
        else if (in == SL_IN_UP && pos > 0)
            select_pos(a, ui, L, pos - 1);
        else if (in == SL_IN_UP)
            ui->focus = ID_STORAGE;
        return 1;
    }
    if (in == SL_IN_DOWN && is_toolbar(f))
    {
        if (!a->lib.graph && L->n)
            select_pos(a, ui, L, row_pos_of_sel(a, L));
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
    case ID_HIDE_SYS:
        a->set.t[ST_HIDE_SYS] = !a->set.t[ST_HIDE_SYS];
        sl_app_save_settings(a);
        return 1;
    case ID_HIDE_TOOLS:
        a->set.t[ST_HIDE_TOOLS] = !a->set.t[ST_HIDE_TOOLS];
        sl_app_save_settings(a);
        return 1;
    case ID_GRAPH: a->lib.graph = !a->lib.graph; return 1;
    case ID_STORAGE: sl_menu_open(a, ui, f, k_filters, 5, a->lib.filter); return 1;
    case ID_SORT: sl_menu_open(a, ui, f, k_sorts, 3, a->lib.sort); return 1;
    default:
        if (f >= ID_ROW0 && f < ID_ROW0 + SL_MAX_GAMES)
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
    {
        a->lib.sort = index;
        sl_app_save_settings(a);
    }
    a->lib.scroll = 0;
}

void sl_library_show_game(sl_app *a, sl_ui *ui, int game)
{
    const sl_data *d = sl_data_get();
    if (game < 0 || game >= d->game_count)
        return;
    const sl_game *g = &d->games[game];
    a->lib.sel = game;
    a->lib.filter = 0;
    a->lib.graph = 0;
    a->tab = TAB_LIBRARY;
    if (g->kind == K_SYSTEM && a->set.t[ST_HIDE_SYS])
        a->set.t[ST_HIDE_SYS] = 0;
    if (g->kind == K_TOOL && a->set.t[ST_HIDE_TOOLS])
        a->set.t[ST_HIDE_TOOLS] = 0;
    if (g->where == W_RETROARCH)
        a->set.t[ST_RETRO] = 1;
    const shown_list *L = build_list(a);
    for (int i = 0; i < L->n; i++)
        if (L->g[i] == game)
        {
            a->lib.scroll = 0;
            select_pos(a, ui, L, i);
            return;
        }
    ui->focus = ID_TAB0 + TAB_LIBRARY;
    sl_toast(a, g->hidden ? "%s is hidden from the Library. Show it again in Settings, Data."
                          : "%s has no history to show in the Library.", g->name);
}
