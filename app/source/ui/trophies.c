// Trophies tab: grade totals, unlocks in a chosen period (with a Details
// popup), the games with trophies, the chosen game's trophy list, and a graph
// of unlocks per month. Read from each user's trophy database.
//
// Cross on a game moves into its trophy list; Circle goes back to the games.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "app.h"
#include "chrome.h"
#include "font.h"
#include "theme.h"

#define DOT "\xC2\xB7"

enum
{
    ID_UNLOCKED = 100, ID_GRAPH, ID_SHOW,
    ID_POP_RANGE0 = 400, ID_POP_CLOSE = 410,
    ID_GAME0 = 1000,        // + position in the shown games
    ID_TRO0 = 3000,         // + position in the shown trophies
};

#define GAMES_TOP 408
#define GAME_PITCH 96
#define GAMES_VISIBLE 6
#define TRO_TOP 443
#define TRO_PITCH 72
#define TRO_VISIBLE 7
#define MAX_SETS 600
#define MAX_TRO 1024

static const char *const k_show[] = { "All", "Unlocked", "Locked" };
static const int k_ranges[] = { 7, 14, 30, 90, 365 };

static const char *const TROPHY =
    "M8 4h8v5a4 4 0 0 1-8 0zM8 6H5a3 3 0 0 0 3 4M16 6h3a3 3 0 0 1-3 4M12 13v4M8 20h8";

// Indexed by SL_GRADE_* (1 platinum .. 4 bronze)
static const uint32_t k_grade_color[5] = { 0, SL_HEX(0xc9d4e6), SL_HEX(0xe8c877), SL_HEX(0xb9c2cf), SL_HEX(0xd09468) };
static const char *const k_grade_name[5] = { "", "Platinum", "Gold", "Silver", "Bronze" };

static void range_name(int r, char *out, int n)
{
    if (r == 365)
        snprintf(out, (size_t)n, "12 months");
    else
        snprintf(out, (size_t)n, "%d days", r);
}

// ---------------------------------------------------------------------------
// The profile's trophy sets, newest unlock first

static int g_sets[MAX_SETS];

static int cmp_set(const void *a, const void *b)
{
    const sl_data *d = sl_data_get();
    const sl_trophy_set *x = &d->trophy_sets[*(const int *)a], *y = &d->trophy_sets[*(const int *)b];
    if (x->last != y->last)
        return y->last > x->last ? 1 : -1;
    return strcasecmp(x->name, y->name);
}

static int build_sets(const sl_app *a)
{
    const sl_data *d = sl_data_get();
    int n = 0;
    for (int i = 0; i < d->trophy_set_count && n < MAX_SETS; i++)
        if (a->profile >= d->user_count || d->trophy_sets[i].user == a->profile)
            g_sets[n++] = i;
    qsort(g_sets, (size_t)n, sizeof(int), cmp_set);
    return n;
}

static const sl_trophy_set *sel_set(sl_app *a, int n)
{
    if (n <= 0)
        return NULL;
    if (a->tro.sel >= n)
        a->tro.sel = n - 1;
    if (a->tro.sel < 0)
        a->tro.sel = 0;
    return &sl_data_get()->trophy_sets[g_sets[a->tro.sel]];
}

// Trophies of a set that the Show filter lets through, in the set's order.
static int build_trophies(const sl_app *a, const sl_trophy_set *t, int *out)
{
    int n = 0;
    if (!t)
        return 0;
    for (int i = 0; i < t->count && n < MAX_TRO; i++)
    {
        int got = t->list[i].when != 0;
        if ((a->tro.show == 1 && !got) || (a->tro.show == 2 && got))
            continue;
        out[n++] = i;
    }
    return n;
}

typedef struct { int set; int n; int g[5]; } set_count;

// Unlocks in the chosen period, per set, most first. Returns how many sets.
static int unlocks_in_range(const sl_app *a, int nsets, set_count *per, int *total)
{
    const sl_data *d = sl_data_get();
    long since = sl_day_start(SL_DAYS - a->tro.range);
    int n = 0;
    *total = 0;
    for (int k = 0; k < nsets; k++)
    {
        const sl_trophy_set *t = &d->trophy_sets[g_sets[k]];
        set_count c;
        memset(&c, 0, sizeof(c));
        c.set = g_sets[k];
        for (int i = 0; i < t->count; i++)
            if (t->list[i].when > 1 && t->list[i].when >= since)
            {
                c.n++;
                c.g[t->list[i].grade]++;
            }
        if (c.n)
        {
            per[n++] = c;
            *total += c.n;
        }
    }
    for (int i = 1; i < n; i++)
        for (int j = i; j > 0 && per[j].n > per[j - 1].n; j--)
        {
            set_count t = per[j]; per[j] = per[j - 1]; per[j - 1] = t;
        }
    return n;
}

// ---------------------------------------------------------------------------
// Drawing

static void draw_tiles(sl_app *a, sl_ui *ui, int nsets)
{
    sl_canvas *c = ui->c;
    const sl_data *d = sl_data_get();
    int got[5] = { 0 };
    for (int k = 0; k < nsets; k++)
        for (int g = 1; g <= 4; g++)
            got[g] += d->trophy_sets[g_sets[k]].got_grade[g];
    for (int i = 0; i < 4; i++)
    {
        int x = 56 + i * 364.75f + 0.5f, y = 213;
        char v[16];
        snprintf(v, sizeof(v), "%d", got[i + 1]);
        sl_draw_panel(c, x, y, 349, 108);
        sl_draw_icon(c, TROPHY, x + 23, y + 34, 40, 24, 1.8f, k_grade_color[i + 1]);
        sl_draw_text(c, SL_FONT_REGULAR, 15, x + 79, y + 18, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, k_grade_name[i + 1]);
        sl_draw_text(c, SL_FONT_LIGHT, 36, x + 79, y + 39, SL_ALIGN_LEFT, SL_C_TEXT, v);
    }
    static set_count per[MAX_SETS];
    int total;
    unlocks_in_range(a, nsets, per, &total);
    char rn[16], label[48], v[16];
    range_name(a->tro.range, rn, sizeof(rn));
    snprintf(label, sizeof(label), "Unlocked, last %s", rn);
    snprintf(v, sizeof(v), "%d", total);
    sl_draw_tile(c, 1515, 213, 349, label, "Details", v, 0, 0, sl_ui_is_focus(ui, ID_UNLOCKED));
    sl_ui_add(ui, ID_UNLOCKED, 1515, 213, 349, 108);
}

static void draw_games(sl_app *a, sl_ui *ui, int nsets)
{
    sl_canvas *c = ui->c;
    const sl_data *d = sl_data_get();
    if (nsets == 0)
    {
        char t[120];
        if (a->profile < d->user_count)
            snprintf(t, sizeof(t), "No trophy data found for %s on this console.", sl_profile_name(a->profile));
        else
            snprintf(t, sizeof(t), "No trophy data found on this console.");
        sl_draw_text_wrap(c, SL_FONT_REGULAR, 17, 79, 420, 720, 24, SL_C_TEXT_MUTED, t);
        return;
    }
    if (a->tro.scroll > nsets - GAMES_VISIBLE)
        a->tro.scroll = nsets > GAMES_VISIBLE ? nsets - GAMES_VISIBLE : 0;
    if (a->tro.scroll < 0)
        a->tro.scroll = 0;
    int names = a->profile >= d->user_count && d->user_count > 1;
    sl_canvas_clip(c, 57, 402, 769, 600);
    for (int i = a->tro.scroll; i < nsets && i < a->tro.scroll + GAMES_VISIBLE; i++)
    {
        const sl_trophy_set *g = &d->trophy_sets[g_sets[i]];
        float x = 71, y = GAMES_TOP + GAME_PITCH * (i - a->tro.scroll), w = 741;
        int focus = sl_ui_is_focus(ui, ID_GAME0 + i);
        if (i == a->tro.sel)
        {
            sl_fill_rrect(c, x, y, w, 90, 18, SL_C_ROW_SELECTED);
            if (focus)
                sl_draw_focus(c, x, y, w, 90, 18, 3);
            else
                sl_stroke_rrect(c, x, y, w, 90, 18, 2, SL_C_SELECTED_EDGE);
        }
        int tx = 149;
        if (a->set.t[ST_ICONS])
        {
            sl_game tmp;
            const sl_game *gg = g->game >= 0 && g->game < d->game_count ? &d->games[g->game] : NULL;
            if (!gg)
            {
                memset(&tmp, 0, sizeof(tmp));
                snprintf(tmp.id, sizeof(tmp.id), "%s", g->npcomm);
                snprintf(tmp.name, sizeof(tmp.name), "%s", g->name);
                snprintf(tmp.npcomm, sizeof(tmp.npcomm), "%s", g->npcomm);
                tmp.where = W_UNINSTALLED;
                gg = &tmp;
            }
            sl_draw_game_icon2(c, gg, 91, y + 23, 44, SL_RADIUS_ICON, 16);
        }
        else
            tx = 91;
        int pct = g->total ? (int)(100.0 * g->got / g->total + 0.5) : 0;
        char p[8], sub[160], last[32] = "";
        snprintf(p, sizeof(p), "%d%%", pct);
        if (g->last)
            sl_date_label(g->last, last, sizeof(last));
        snprintf(sub, sizeof(sub), "%d of %d%s%s " DOT " %s%s", g->got, g->total,
                 names && g->user >= 0 ? " " DOT " " : "", names && g->user >= 0 ? d->users[g->user].name : "",
                 g->last ? "last unlocked " : "nothing unlocked yet", last);
        sl_draw_text_fit(c, SL_FONT_SEMIBOLD, 18, tx, y + 14, 720 - tx, SL_C_TEXT, g->name);
        sl_draw_text(c, SL_FONT_LIGHT, 20, 792, y + 12, SL_ALIGN_RIGHT, SL_C_TEXT, p);
        sl_draw_bar(c, tx, y + 46, 792 - tx, 6, 3, pct / 100.0f, SL_C_CAL_0, SL_C_LOGO_BRIGHT);
        sl_draw_text_fit(c, SL_FONT_REGULAR, 14, tx, y + 58, 792 - tx, SL_C_TEXT_MUTED, sub);
        sl_ui_add(ui, ID_GAME0 + i, x, y, w, 90);
    }
    sl_canvas_unclip(c);
    if (nsets > GAMES_VISIBLE)
    {
        char t[48];
        snprintf(t, sizeof(t), "%d to %d of %d", a->tro.scroll + 1, a->tro.scroll + GAMES_VISIBLE, nsets);
        sl_draw_text(c, SL_FONT_REGULAR, 14, 690, 368, SL_ALIGN_RIGHT, SL_C_TEXT_MUTED, t);
    }
}

static void draw_months(sl_canvas *c, int nsets)
{
    const sl_data *d = sl_data_get();
    // The last 12 months, this one last.
    int now = sl_month_key(d->today + 43200);
    int ym[12], m[12] = { 0 }, mmax = 1;
    for (int i = 0; i < 12; i++)
        ym[i] = now - (11 - i);
    for (int s = 0; s < nsets; s++)
    {
        const sl_trophy_set *t = &d->trophy_sets[g_sets[s]];
        for (int i = 0; i < t->count; i++)
        {
            if (t->list[i].when <= 1)
                continue;
            int k = sl_month_key(t->list[i].when) - ym[0];
            if (k >= 0 && k < 12)
                m[k]++;
        }
    }
    for (int i = 0; i < 12; i++)
        if (m[i] > mmax)
            mmax = m[i];
    char title[64];
    snprintf(title, sizeof(title), "Trophies per month, %s %d to %s %d", SL_MON[ym[0] % 12], ym[0] / 12,
             SL_MON[ym[11] % 12], ym[11] / 12);
    sl_draw_text(c, SL_FONT_REGULAR, 15, 71, 413, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, title);
    for (int i = 0; i < 12; i++)
    {
        float cx = 71 + 741.0f / 12 * (i + 0.5f);
        int h = (int)((float)m[i] / mmax * 330 + 0.5f);
        if (h < 4)
            h = 4;
        sl_fill_rrect(c, cx - 22, 969 - h, 44, h, h < 20 ? h / 2.0f : 10, SL_HEX(0xe8c877));
        char v[8];
        snprintf(v, sizeof(v), "%d", m[i]);
        sl_draw_text(c, SL_FONT_REGULAR, 14, cx, 969 - h - 28, SL_ALIGN_CENTER, SL_C_TEXT, v);
        sl_draw_text(c, SL_FONT_REGULAR, 13, cx, 977, SL_ALIGN_CENTER, SL_C_TEXT_MUTED, SL_MON[ym[i] % 12]);
    }
}

static void draw_list(sl_app *a, sl_ui *ui, int nsets)
{
    sl_canvas *c = ui->c;
    sl_draw_panel(c, 847, 341, 1017, 669);
    sl_w_select(ui, ID_SHOW, 1674, 360, 163, 42, "Show", k_show[a->tro.show]);
    const sl_trophy_set *g = sel_set(a, nsets);
    if (!g)
    {
        sl_draw_text(c, SL_FONT_LIGHT, 28, 874, 361, SL_ALIGN_LEFT, SL_C_TEXT, "No trophies yet");
        sl_draw_text(c, SL_FONT_REGULAR, 15, 874, 412, SL_ALIGN_LEFT, SL_C_TEXT_MUTED,
                     "Trophies appear here once a game with trophies has been started.");
        return;
    }
    char line[96];
    snprintf(line, sizeof(line), "%d of %d unlocked " DOT " %d%%", g->got, g->total,
             g->total ? (int)(100.0 * g->got / g->total + 0.5) : 0);
    sl_draw_text_fit(c, SL_FONT_LIGHT, 28, 874, 361, 780, SL_C_TEXT, g->name);
    sl_draw_text(c, SL_FONT_REGULAR, 15, 874, 412, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, line);

    static int idx[MAX_TRO];
    int n = build_trophies(a, g, idx);
    if (a->tro.list_scroll > n - TRO_VISIBLE)
        a->tro.list_scroll = n > TRO_VISIBLE ? n - TRO_VISIBLE : 0;
    if (a->tro.list_scroll < 0)
        a->tro.list_scroll = 0;
    if (n == 0)
    {
        sl_draw_text(c, SL_FONT_REGULAR, 17, 874, TRO_TOP + 6, SL_ALIGN_LEFT, SL_C_TEXT_MUTED,
                     a->tro.show == 1 ? "None unlocked yet." : "All of them are unlocked.");
        return;
    }
    sl_canvas_clip(c, 848, 436, 1015, 572);
    for (int k = a->tro.list_scroll; k < n && k < a->tro.list_scroll + TRO_VISIBLE; k++)
    {
        const sl_trophy *t = &g->list[idx[k]];
        float y = TRO_TOP + (k - a->tro.list_scroll) * TRO_PITCH;
        int got = t->when != 0, focus = sl_ui_is_focus(ui, ID_TRO0 + k);
        float op = got || focus ? 1.0f : 0.75f;
        sl_fill_rrect(c, 874, y, 963, 64, 16, focus ? SL_C_ROW_SELECTED : got ? SL_C_RAISED : sl_fade(SL_RGB(15, 28, 57), op));
        if (focus)
            sl_draw_focus(c, 874, y, 963, 64, 16, 3);
        sl_draw_icon(c, TROPHY, 890, y + 17, 30, 24, 1.8f, sl_fade(got ? k_grade_color[t->grade] : SL_HEX(0x4a5a7a), op));
        int secret = t->hidden && !got && !t->revealed;
        char desc[256], when[48];
        snprintf(desc, sizeof(desc), "%s " DOT " %s", k_grade_name[t->grade],
                 secret ? "Press Cross to reveal it" : t->desc);
        if (t->when > 1)
            sl_date_time_label(t->when, a->set.s[SS_CLOCK] == 1, when, sizeof(when));
        else
            snprintf(when, sizeof(when), "%s", got ? "Unlocked" : "Locked");
        int ww = sl_text_width(SL_FONT_REGULAR, 15, when);
        sl_draw_text_fit(c, SL_FONT_SEMIBOLD, 17, 936, y + 10, 1821 - ww - 30 - 936, sl_fade(SL_C_TEXT, op),
                         secret ? "Hidden trophy" : t->name);
        sl_draw_text_fit(c, SL_FONT_REGULAR, 14, 936, y + 34, 1821 - ww - 30 - 936, sl_fade(SL_C_TEXT_MUTED, op), desc);
        sl_draw_text(c, SL_FONT_REGULAR, 15, 1821, y + 22, SL_ALIGN_RIGHT, sl_fade(SL_C_TEXT_SOFT, op), when);
        sl_ui_add(ui, ID_TRO0 + k, 874, y, 963, 64);
    }
    sl_canvas_unclip(c);
    if (n > TRO_VISIBLE)
    {
        char t[48];
        snprintf(t, sizeof(t), "%d to %d of %d", a->tro.list_scroll + 1, a->tro.list_scroll + TRO_VISIBLE, n);
        sl_draw_text(c, SL_FONT_REGULAR, 14, 1655, 372, SL_ALIGN_RIGHT, SL_C_TEXT_MUTED, t);
    }
}

static void draw_pop(sl_app *a, sl_ui *ui, int nsets)
{
    sl_canvas *c = ui->c;
    const sl_data *d = sl_data_get();
    static set_count per[MAX_SETS];
    int total;
    int n = unlocks_in_range(a, nsets, per, &total);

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
    range_name(a->tro.range, rn, sizeof(rn));
    snprintf(title, sizeof(title), "Trophies, last %s", rn);
    sl_draw_text(c, SL_FONT_LIGHT, 32, 501, py + 33, SL_ALIGN_LEFT, SL_C_TEXT, title);
    sl_w_chip(ui, ID_POP_CLOSE, 1315, py + 36, 105, 40, SL_GLYPH_CIRCLE, "Close", 16);
    float x = 501;
    for (int i = 0; i < 5; i++)
    {
        char t[16];
        range_name(k_ranges[i], t, sizeof(t));
        x += sl_w_pill(ui, ID_POP_RANGE0 + i, x, py + 99, t, k_ranges[i] == a->tro.range) + 8;
    }
    float y = py + 161;
    if (n == 0)
        sl_draw_text(c, SL_FONT_REGULAR, 18, 501, y, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, "No trophies unlocked in this period.");
    int show = more ? 11 : n;
    for (int i = 0; i < show; i++, y += 40)
    {
        const set_count *p = &per[i];
        char v[32], note[96] = "";
        snprintf(v, sizeof(v), "%d troph%s", p->n, p->n == 1 ? "y" : "ies");
        static const char *const lower[5] = { "", "platinum", "gold", "silver", "bronze" };
        for (int k = 1; k <= 4; k++)
            if (p->g[k])
            {
                size_t l = strlen(note);
                snprintf(note + l, sizeof(note) - l, "%s%d %s", l ? ", " : "", p->g[k], lower[k]);
            }
        sl_draw_text_fit(c, SL_FONT_REGULAR, 18, 501, y, 300, SL_C_TEXT, d->trophy_sets[p->set].name);
        sl_draw_bar(c, 817, y + 5, 290, 14, 7, (float)p->n / per[0].n, SL_C_CAL_0, SL_HEX(0xe8c877));
        sl_draw_text(c, SL_FONT_LIGHT, 20, 1253, y - 2, SL_ALIGN_RIGHT, SL_C_TEXT, v);
        sl_draw_text_fit(c, SL_FONT_REGULAR, 15, 1270, y + 2, 149, SL_C_TEXT_MUTED, note);
    }
    if (more)
    {
        char t[48];
        snprintf(t, sizeof(t), "and %d more game%s", more, more == 1 ? "" : "s");
        sl_draw_text(c, SL_FONT_REGULAR, 16, 501, y + 2, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, t);
    }
    float fy = py + h - 73;
    sl_fill_rect(c, 501, (int)fy, 918, 1, SL_C_PANEL_BORDER);
    char foot[32], tot[32];
    snprintf(foot, sizeof(foot), "%d game%s", n, n == 1 ? "" : "s");
    snprintf(tot, sizeof(tot), "%d troph%s", total, total == 1 ? "y" : "ies");
    sl_draw_text(c, SL_FONT_REGULAR, 18, 501, fy + 15, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, foot);
    sl_draw_text(c, SL_FONT_SEMIBOLD, 18, 1419, fy + 15, SL_ALIGN_RIGHT, SL_C_TEXT, tot);
}

static int in_list(int f) { return f >= ID_TRO0 && f < ID_TRO0 + MAX_TRO; }

void sl_trophies_draw(sl_app *a, sl_ui *ui)
{
    sl_canvas *c = ui->c;
    int nsets = build_sets(a);
    char sub[96];
    snprintf(sub, sizeof(sub), "%s " DOT " read from this console's trophy database", sl_profile_name(a->profile));
    sl_app_page_title(c, "Trophies", sub);
    draw_tiles(a, ui, nsets);

    sl_draw_panel(c, 56, 341, 771, 669);
    sl_draw_text(c, SL_FONT_SEMIBOLD, 20, 77, 362, SL_ALIGN_LEFT, SL_C_TEXT, "Games");
    if (a->tro.graph)
        sl_w_chip(ui, ID_GRAPH, 722, 358, 84, 36, SL_GLYPH_R1, "List", 15);
    else
        sl_w_chip(ui, ID_GRAPH, 706, 358, 100, 36, SL_GLYPH_R1, "Graph", 15);
    if (a->tro.graph)
        draw_months(c, nsets);
    else
        draw_games(a, ui, nsets);
    draw_list(a, ui, nsets);

    static const sl_glyph g[] = { SL_GLYPH_CROSS, SL_GLYPH_CIRCLE, SL_GLYPH_OPTIONS };
    static const char *const game_labels[] = { "Show its trophies", "Back", "Start game" };
    static const char *const list_labels[] = { "Reveal or hide", "Back to games" };
    if (in_list(ui->focus))
    {
        // "Reveal" only means something on a hidden trophy that is still locked.
        static int idx[MAX_TRO];
        const sl_trophy_set *gs = sel_set(a, nsets);
        int n = build_trophies(a, gs, idx), k = ui->focus - ID_TRO0;
        int secret = gs && k >= 0 && k < n && gs->list[idx[k]].hidden && !gs->list[idx[k]].when;
        if (secret)
            sl_app_hints(c, g, list_labels, 2);
        else
            sl_app_hints(c, g + 1, list_labels + 1, 1);
    }
    else
        sl_app_hints(c, g, game_labels, ui->focus >= ID_GAME0 && ui->focus < ID_GAME0 + nsets ? 3 : 2);

    if (a->tro.pop)
        draw_pop(a, ui, nsets);
}

static void select_game(sl_app *a, sl_ui *ui, int i)
{
    if (i != a->tro.sel)
        a->tro.list_scroll = 0;
    a->tro.sel = i;
    if (i < a->tro.scroll)
        a->tro.scroll = i;
    if (i >= a->tro.scroll + GAMES_VISIBLE)
        a->tro.scroll = i - GAMES_VISIBLE + 1;
    ui->focus = ID_GAME0 + i;
}

// Moves into the chosen game's trophy list. Returns 0 when it is empty.
static int enter_list(sl_app *a, sl_ui *ui, int nsets)
{
    static int idx[MAX_TRO];
    int n = build_trophies(a, sel_set(a, nsets), idx);
    if (n == 0)
        return 0;
    if (a->tro.list_scroll >= n)
        a->tro.list_scroll = 0;
    ui->focus = ID_TRO0 + a->tro.list_scroll;
    return 1;
}

int sl_trophies_input(sl_app *a, sl_ui *ui, sl_input in)
{
    int nsets = build_sets(a);
    if (a->tro.pop)
    {
        if (in == SL_IN_CIRCLE || (in == SL_IN_CROSS && ui->focus == ID_POP_CLOSE))
        {
            a->tro.pop = 0;
            ui->focus = a->tro.return_focus;
            return 1;
        }
        if (in == SL_IN_CROSS && ui->focus >= ID_POP_RANGE0 && ui->focus < ID_POP_RANGE0 + 5)
            a->tro.range = k_ranges[ui->focus - ID_POP_RANGE0];
        else if (in <= SL_IN_RIGHT)
            sl_ui_move(ui, in);
        return 1;
    }
    int f = ui->focus;
    if (in == SL_IN_OPTIONS)
    {
        // Start the highlighted game, as in the Library.
        if (f >= ID_GAME0 && f < ID_GAME0 + nsets)
        {
            const sl_trophy_set *t = &sl_data_get()->trophy_sets[g_sets[f - ID_GAME0]];
            if (t->game >= 0)
                sl_start_game(a, t->game);
            else
                sl_toast(a, "%s is not installed.", t->name);
        }
        return 1;
    }
    if (in == SL_IN_R1)
    {
        a->tro.graph = !a->tro.graph;
        if (a->tro.graph && f >= ID_GAME0 && f < ID_GAME0 + MAX_SETS)
            ui->focus = ID_GRAPH;
        return 1;
    }

    // Trophy list
    if (in_list(f))
    {
        static int idx[MAX_TRO];
        int n = build_trophies(a, sel_set(a, nsets), idx), k = f - ID_TRO0;
        if (in == SL_IN_CIRCLE || in == SL_IN_LEFT)
        {
            if (a->tro.graph)
                ui->focus = ID_GRAPH;
            else
                select_game(a, ui, a->tro.sel);
            return 1;
        }
        if (in == SL_IN_DOWN)
        {
            if (k + 1 < n)
            {
                ui->focus = f + 1;
                if (k + 1 >= a->tro.list_scroll + TRO_VISIBLE)
                    a->tro.list_scroll = k + 2 - TRO_VISIBLE;
            }
            return 1;
        }
        if (in == SL_IN_UP)
        {
            if (k > 0)
            {
                ui->focus = f - 1;
                if (k - 1 < a->tro.list_scroll)
                    a->tro.list_scroll = k - 1;
            }
            else
                ui->focus = ID_SHOW;
            return 1;
        }
        if (in == SL_IN_CROSS && k >= 0 && k < n)
        {
            // Hidden trophies: Cross shows (or hides again) the name and description.
            const sl_trophy_set *g = sel_set(a, nsets);
            sl_trophy *t = g ? (sl_trophy *)&g->list[idx[k]] : NULL;
            if (t && t->hidden && !t->when)
                t->revealed = !t->revealed;
            return 1;
        }
        return in == SL_IN_RIGHT;
    }

    // Games: moving selects, as in the Library.
    if (f >= ID_GAME0 && f < ID_GAME0 + MAX_SETS)
    {
        int i = f - ID_GAME0;
        if (in == SL_IN_UP || in == SL_IN_DOWN)
        {
            int next = i + (in == SL_IN_DOWN ? 1 : -1);
            if (next >= 0 && next < nsets)
                select_game(a, ui, next);
            else if (next < 0)
                ui->focus = ID_GRAPH;
            return 1;
        }
        if (in == SL_IN_CROSS || in == SL_IN_RIGHT)
        {
            a->tro.sel = i;
            if (!enter_list(a, ui, nsets) && in == SL_IN_CROSS)
                sl_toast(a, a->tro.show == 1 ? "No trophies unlocked in this game yet." : "Nothing to show with this filter.");
            return 1;
        }
    }
    if (f == ID_GRAPH && in == SL_IN_DOWN && !a->tro.graph && nsets)
    {
        select_game(a, ui, a->tro.sel < nsets ? a->tro.sel : 0);
        return 1;
    }
    if (f == ID_SHOW && in == SL_IN_DOWN)
    {
        if (!enter_list(a, ui, nsets))
            return 1;
        return 1;
    }
    if (f == ID_SHOW && in == SL_IN_LEFT && nsets && !a->tro.graph)
    {
        select_game(a, ui, a->tro.sel);
        return 1;
    }
    if (in != SL_IN_CROSS)
        return 0;
    if (f == ID_UNLOCKED)
    {
        a->tro.pop = 1;
        a->tro.return_focus = f;
        for (int i = 0; i < 5; i++)
            if (k_ranges[i] == a->tro.range)
                ui->focus = ID_POP_RANGE0 + i;
        return 1;
    }
    if (f == ID_GRAPH)
    {
        a->tro.graph = !a->tro.graph;
        return 1;
    }
    if (f == ID_SHOW)
    {
        sl_menu_open(a, ui, f, k_show, 3, a->tro.show);
        return 1;
    }
    return 0;
}

void sl_trophies_pick(sl_app *a, int owner, int index)
{
    if (owner == ID_SHOW)
    {
        a->tro.show = index;
        a->tro.list_scroll = 0;
    }
}
