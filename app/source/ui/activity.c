// Activity tab: what happened on the console (trophies, sessions, milestones,
// installs), or playtime per week as a graph; next milestones; last 14 days by
// user. Matches the mockup's "Activity (TV, 1080p)" frame.

#include "app.h"
#include "chrome.h"
#include "font.h"
#include "theme.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { ID_SHOW = 100, ID_GRAPH, ID_EVENT0 = 1000 };

#define DOT "\xC2\xB7"
#define FEED_TOP 282
#define FEED_BOT 986
#define MAX_EVENTS 300

typedef enum { E_TROPHY, E_SESSION, E_MILESTONE, E_SYSTEM } etype;

typedef struct
{
    long t;
    etype type;
    int who;            // user index, -1 for console events (installs, updates)
    const char *action;
    char thing[128];
    char extra[160];
    int game;           // game to open with Cross, -1 for none
} event;

static const char *const k_types[] = { "Everything", "Trophies", "Play sessions", "Milestones", "Installs and updates" };

static event g_all[4096];
static event g_ev[MAX_EVENTS];

static int cmp_event(const void *a, const void *b)
{
    const event *x = a, *y = b;
    return x->t < y->t ? 1 : x->t > y->t ? -1 : 0;
}

static void push(int *n, long t, etype type, int who, const char *action, const char *thing, int game)
{
    if (*n >= (int)(sizeof(g_all) / sizeof(g_all[0])) || t <= 1)
        return;
    event *e = &g_all[(*n)++];
    memset(e, 0, sizeof(*e));
    e->t = t;
    e->type = type;
    e->who = who;
    e->action = action;
    snprintf(e->thing, sizeof(e->thing), "%s", thing);
    e->game = game;
}

static int build_events(const sl_app *a, event *out)
{
    const sl_data *d = sl_data_get();
    int n = 0;
    char t[32];
    // Sessions, and hour milestones as each user's playtime in a game adds up.
    static long acc[SL_MAX_USERS][SL_MAX_GAMES];
    memset(acc, 0, sizeof(acc));
    static const int marks[] = { 10, 25, 50, 100, 250, 500, 1000 };
    for (int i = 0; i < d->session_count; i++)
    {
        const sl_session *s = &d->sessions[i];
        if (!sl_session_in(s, a->profile))
            continue;
        const char *name = d->games[s->game].name;
        push(&n, s->start, E_SESSION, s->user, s->live ? "is playing" : "played", name, s->game);
        if (n)
        {
            sl_format_minutes(t, sizeof(t), (s->secs + 30) / 60);
            snprintf(g_all[n - 1].extra, sizeof(g_all[0].extra), s->live ? "(%s so far)" : "for %s", t);
        }
        if (s->user >= 0 && s->game >= 0 && s->game < SL_MAX_GAMES)
        {
            long before = acc[s->user][s->game], after = before + s->secs;
            acc[s->user][s->game] = after;
            for (size_t k = 0; k < sizeof(marks) / sizeof(marks[0]); k++)
                if (before < marks[k] * 3600L && after >= marks[k] * 3600L)
                {
                    char what[48];
                    snprintf(what, sizeof(what), "%d hours", marks[k]);
                    push(&n, s->start + s->secs, E_MILESTONE, s->user, "reached", what, s->game);
                    snprintf(g_all[n - 1].extra, sizeof(g_all[0].extra), "in %s", name);
                }
        }
    }
    // A play streak that is the user's best so far.
    if (a->profile < d->user_count)
    {
        const sl_day *days = sl_days(a->profile);
        int cur = sl_streak_current(days), best = sl_streak_longest(days);
        if (cur >= 3 && cur == best)
        {
            int last = days[SL_DAYS - 1].sessions ? SL_DAYS - 1 : SL_DAYS - 2;
            char what[48];
            snprintf(what, sizeof(what), "%d-day play streak", cur);
            push(&n, sl_day_start(last) + 1, E_MILESTONE, a->profile, "reached a", what, -1);
            snprintf(g_all[n - 1].extra, sizeof(g_all[0].extra), "(a new best)");
        }
    }
    // Trophies
    for (int i = 0; i < d->trophy_set_count; i++)
    {
        const sl_trophy_set *ts = &d->trophy_sets[i];
        if (a->profile < d->user_count && ts->user != a->profile)
            continue;
        for (int k = 0; k < ts->count; k++)
            if (ts->list[k].when > 1)
            {
                push(&n, ts->list[k].when, E_TROPHY, ts->user, "earned", ts->list[k].name, ts->game);
                snprintf(g_all[n - 1].extra, sizeof(g_all[0].extra), "in %s", ts->name);
            }
    }
    // Installs and updates
    for (int i = 0; i < d->game_count; i++)
    {
        const sl_game *g = &d->games[i];
        if (g->sys || g->where == W_UNINSTALLED || g->where == W_RETROARCH)
            continue;
        if (g->installed)
        {
            push(&n, g->installed, E_SYSTEM, -1, "", g->name, i);
            snprintf(g_all[n - 1].extra, sizeof(g_all[0].extra), "was installed");
        }
        if (g->updated)
        {
            push(&n, g->updated, E_SYSTEM, -1, "", g->name, i);
            if (g->ver[0])
                snprintf(g_all[n - 1].extra, sizeof(g_all[0].extra), "was updated to version %s", g->ver);
            else
                snprintf(g_all[n - 1].extra, sizeof(g_all[0].extra), "was updated");
        }
    }
    qsort(g_all, (size_t)n, sizeof(event), cmp_event);
    static const etype want[] = { 0, E_TROPHY, E_SESSION, E_MILESTONE, E_SYSTEM };
    int k = 0;
    for (int i = 0; i < n && k < MAX_EVENTS; i++)
        if (a->act.type == 0 || g_all[i].type == want[a->act.type])
            out[k++] = g_all[i];
    return k;
}

static const char *group_of(const event *e)
{
    int day = sl_day_of(e->t);
    return day == SL_DAYS - 1 ? "Today" : day == SL_DAYS - 2 ? "Yesterday" : "Earlier";
}

static void time_of(const sl_app *a, const event *e, char *out, int n)
{
    char clock[16];
    sl_app_clock(a, e->t, clock, sizeof(clock));
    int day = sl_day_of(e->t);
    if (day >= SL_DAYS - 2)
        snprintf(out, (size_t)n, "%s", clock);
    else
    {
        char dl[32];
        sl_short_day_label(e->t, dl, sizeof(dl));
        snprintf(out, (size_t)n, "%s, %s", dl, clock);
    }
}

static void draw_event_icon(sl_canvas *c, etype t, float x, float y)
{
    static const uint32_t tint[] = { SL_RGB(58, 48, 20), SL_RGB(22, 41, 90), SL_RGB(15, 58, 58), SL_RGB(35, 41, 58) };
    sl_fill_circle(c, x + 20, y + 20, 20, tint[t]);
    switch (t)
    {
    case E_TROPHY:
        sl_draw_icon(c, "M8 4h8v5a4 4 0 0 1-8 0z", x + 10, y + 10, 20, 24, 2, SL_HEX(0xe8c877));
        sl_draw_icon(c, "M8 6H5a3 3 0 0 0 3 4M16 6h3a3 3 0 0 1-3 4M12 13v4M8 20h8", x + 10, y + 10, 20, 24, 2, SL_HEX(0xe8c877));
        break;
    case E_SESSION:
        sl_draw_icon(c, "M8 5l11 7-11 7z", x + 10, y + 10, 20, 24, 2, SL_HEX(0x9cc4ff));
        break;
    case E_MILESTONE:
        sl_draw_icon(c, "M5 21V4M5 4h11l-2 4 2 4H5", x + 10, y + 10, 20, 24, 2, SL_HEX(0x7fd6c4));
        break;
    default:
        sl_draw_icon(c, "M12 4v11M7 10l5 5 5-5M5 20h14", x + 10, y + 10, 20, 24, 2, SL_HEX(0xc3cbd8));
        break;
    }
}

// Lays out the feed: header and row positions (before scrolling).
typedef struct { float y; int header; int ev; } feed_item;

static int layout_feed(const event *ev, int n, feed_item *items)
{
    int k = 0;
    float y = 290;
    const char *grp = NULL;
    for (int i = 0; i < n; i++)
    {
        const char *g = group_of(&ev[i]);
        if (!grp || strcmp(grp, g) != 0)
        {
            if (grp)
                y += 8;
            items[k].y = y;
            items[k].header = 1;
            items[k].ev = i;
            k++;
            y += 28;
            grp = g;
        }
        items[k].y = y;
        items[k].header = 0;
        items[k].ev = i;
        k++;
        y += 62;
    }
    return k;
}

static void draw_feed(sl_app *a, sl_ui *ui)
{
    sl_canvas *c = ui->c;
    event *ev = g_ev;
    int n = build_events(a, ev);
    static feed_item items[MAX_EVENTS * 2];
    int k = layout_feed(ev, n, items);
    if (n == 0)
    {
        sl_draw_text(c, SL_FONT_REGULAR, 17, 87, 300, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, "Nothing to show for this filter.");
        return;
    }
    sl_canvas_clip(c, 57, FEED_TOP, 1207, FEED_BOT - FEED_TOP);
    for (int i = 0; i < k; i++)
    {
        float y = items[i].y - a->act.scroll;
        if (y > FEED_BOT || y + 56 < FEED_TOP)
            continue;
        const event *e = &ev[items[i].ev];
        if (items[i].header)
        {
            char up[32];
            const char *grp = group_of(e);
            int j = 0;
            for (; grp[j] && j < 31; j++)
                up[j] = (char)(grp[j] >= 'a' && grp[j] <= 'z' ? grp[j] - 32 : grp[j]);
            up[j] = 0;
            sl_draw_text_ls(c, SL_FONT_SEMIBOLD, 14, 87, y, SL_ALIGN_LEFT, 1.12f, SL_C_TEXT_MUTED, up);
            continue;
        }
        int id = ID_EVENT0 + items[i].ev, focus = sl_ui_is_focus(ui, id);
        sl_fill_rrect(c, 81, y, 1159, 56, 16, focus ? SL_C_RAISED : SL_RGB(16, 31, 64));
        if (focus)
            sl_draw_focus(c, 81, y, 1159, 56, 16, 2);
        draw_event_icon(c, e->type, 93, y + 8);
        float x = 149;
        char lead[96] = "", at[64];
        time_of(a, e, at, sizeof(at));
        float right = 1228 - sl_text_width(SL_FONT_REGULAR, 15, at) - 24;
        if (e->who >= 0)
            snprintf(lead, sizeof(lead), "%s %s ", sl_profile_name(e->who), e->action);
        else if (e->type != E_SYSTEM)
            snprintf(lead, sizeof(lead), "Someone %s ", e->action);
        if (lead[0])
            x += sl_draw_text(c, SL_FONT_REGULAR, 17, x, y + 16, SL_ALIGN_LEFT, SL_C_TEXT, lead);
        x += sl_draw_text_fit(c, SL_FONT_SEMIBOLD, 17, x, y + 16, right - x, SL_C_TEXT, e->thing);
        x += sl_text_width(SL_FONT_REGULAR, 17, " ");
        if (x < right - 20)
            sl_draw_text_fit(c, SL_FONT_REGULAR, 17, x, y + 16, right - x, SL_C_TEXT, e->extra);
        sl_draw_text(c, SL_FONT_REGULAR, 15, 1228, y + 18, SL_ALIGN_RIGHT, SL_C_TEXT_MUTED, at);
        if (y >= FEED_TOP && y + 56 <= FEED_BOT)
            sl_ui_add(ui, id, 81, y, 1159, 56);
    }
    sl_canvas_unclip(c);
}

static void draw_weeks(sl_app *a, sl_canvas *c)
{
    const sl_day *days = sl_days(a->profile);
    sl_draw_text(c, SL_FONT_REGULAR, 15, 81, 287, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, "Playtime per week, last 12 weeks");
    int m[12], wmax = 1;
    for (int k = 11; k >= 0; k--)
    {
        int end = SL_DAYS - 1 - 7 * k, sum = 0;
        for (int i = end - 6; i <= end; i++)
            sum += days[i].mins;
        m[11 - k] = sum;
        if (sum > wmax)
            wmax = sum;
    }
    for (int i = 0; i < 12; i++)
    {
        int k = 11 - i, start = SL_DAYS - 1 - 7 * k - 6;
        float cx = 81 + 1159.0f / 12 * (i + 0.5f);
        int h = (int)lroundf((float)m[i] / wmax * 360);
        if (h < 4)
            h = 4;
        sl_fill_rrect(c, cx - 28, 967 - h, 56, h, h < 20 ? h / 2.0f : 10, SL_C_LOGO_BRIGHT);
        char v[16], d[32];
        if (m[i] >= 60 || m[i] == 0)
            snprintf(v, sizeof(v), "%dh", (int)lround(m[i] / 60.0));
        else
            snprintf(v, sizeof(v), "%dm", m[i]);
        sl_draw_text(c, SL_FONT_REGULAR, 14, cx, 967 - h - 28, SL_ALIGN_CENTER, SL_C_TEXT, v);
        sl_date_label(sl_day_start(start) + 43200, d, sizeof(d));
        // "7 Dec 2026" becomes "7 Dec"
        char *sp = strrchr(d, ' ');
        if (sp)
            *sp = 0;
        sl_draw_text(c, SL_FONT_REGULAR, 13, cx, 975, SL_ALIGN_CENTER, SL_C_TEXT_MUTED, d);
    }
}

static int next_mark(double hrs)
{
    static const int marks[] = { 10, 25, 50, 100, 250, 500, 1000, 2500 };
    for (size_t i = 0; i < sizeof(marks) / sizeof(marks[0]); i++)
        if (hrs < marks[i])
            return marks[i];
    return ((int)(hrs / 1000) + 1) * 1000;
}

static void draw_side(sl_app *a, sl_canvas *c)
{
    const sl_data *d = sl_data_get();
    const sl_day *days = sl_days(a->profile);
    static sl_ms all[SL_MAX_GAMES];
    sl_breakdown(a->profile, 0, all);
    int now = sl_streak_current(days);

    typedef struct { char label[160], left[48]; float f; } goal;
    goal goals[4];
    int ng = 0;
    int top[2] = { -1, -1 };
    for (int i = 0; i < d->game_count; i++)
    {
        if (all[i].m <= 0 || d->games[i].sys)
            continue;
        if (top[0] < 0 || all[i].m > all[top[0]].m)
        {
            top[1] = top[0];
            top[0] = i;
        }
        else if (top[1] < 0 || all[i].m > all[top[1]].m)
            top[1] = i;
    }
    for (int k = 0; k < 2; k++)
    {
        if (top[k] < 0)
            continue;
        double hrs = all[top[k]].m / 60.0;
        int target = next_mark(hrs);
        char t[16];
        sl_format_minutes(t, sizeof(t), target * 60 - all[top[k]].m);
        snprintf(goals[ng].label, sizeof(goals[ng].label), "%s: %d hours", d->games[top[k]].name, target);
        snprintf(goals[ng].left, sizeof(goals[ng].left), "%s to go", t);
        goals[ng].f = (float)(hrs / target);
        ng++;
    }
    int sgoal = now < 7 ? 7 : now < 14 ? 14 : now < 30 ? 30 : ((now / 30) + 1) * 30;
    if (now > 0)
    {
        snprintf(goals[ng].label, sizeof(goals[ng].label), "Play streak: %d days", sgoal);
        snprintf(goals[ng].left, sizeof(goals[ng].left), "%d day%s to go", sgoal - now, sgoal - now == 1 ? "" : "s");
        goals[ng].f = (float)now / sgoal;
    }
    else
    {
        snprintf(goals[ng].label, sizeof(goals[ng].label), "Play streak");
        snprintf(goals[ng].left, sizeof(goals[ng].left), "Play today to start one");
        goals[ng].f = 0;
    }
    ng++;
    // The trophy set closest to done.
    const sl_trophy_set *best = NULL;
    for (int i = 0; i < d->trophy_set_count; i++)
    {
        const sl_trophy_set *t = &d->trophy_sets[i];
        if ((a->profile < d->user_count && t->user != a->profile) || t->got == 0 || t->got >= t->total || !t->total)
            continue;
        if (!best || (double)t->got / t->total > (double)best->got / best->total)
            best = t;
    }
    if (best)
    {
        int left = best->total - best->got;
        snprintf(goals[ng].label, sizeof(goals[ng].label), "%s: every trophy", best->name);
        snprintf(goals[ng].left, sizeof(goals[ng].left), "%d troph%s to go", left, left == 1 ? "y" : "ies");
        goals[ng].f = (float)best->got / best->total;
        ng++;
    }

    int h1 = 74 + 50 * ng;
    sl_draw_panel(c, 1285, 213, 579, h1);
    sl_draw_text(c, SL_FONT_SEMIBOLD, 22, 1310, 234, SL_ALIGN_LEFT, SL_C_TEXT, "Next milestones");
    for (int i = 0; i < ng; i++)
    {
        float y = 280 + 50 * i;
        int lw = sl_text_width(SL_FONT_REGULAR, 16, goals[i].left);
        sl_draw_text_fit(c, SL_FONT_REGULAR, 16, 1310, y, 1839 - lw - 16 - 1310, SL_C_TEXT, goals[i].label);
        sl_draw_text(c, SL_FONT_REGULAR, 16, 1839, y, SL_ALIGN_RIGHT, SL_C_TEXT_MUTED, goals[i].left);
        float f = roundf(fminf(goals[i].f, 1.0f) * 100) / 100;
        sl_draw_bar(c, 1310, y + 28, 529, 8, 4, f, SL_C_RAISED, SL_HEX(0x7fd6c4));
    }

    // Last 14 days, every user, most play first.
    int um[SL_MAX_USERS], order[SL_MAX_USERS], nu = d->user_count;
    for (int p = 0; p < nu; p++)
    {
        const sl_day *ud = sl_days(p);
        um[p] = 0;
        for (int i = SL_DAYS - 14; i < SL_DAYS; i++)
            um[p] += ud[i].mins;
        order[p] = p;
    }
    for (int i = 1; i < nu; i++)
        for (int j = i; j > 0 && um[order[j]] > um[order[j - 1]]; j--)
        {
            int t = order[j]; order[j] = order[j - 1]; order[j - 1] = t;
        }
    int rows = nu < 6 ? nu : 6;
    int y2 = 213 + h1 + 20;
    sl_draw_panel(c, 1285, y2, 579, 74 + 46 * (rows ? rows : 1));
    sl_draw_text(c, SL_FONT_SEMIBOLD, 22, 1310, y2 + 21, SL_ALIGN_LEFT, SL_C_TEXT, "Last 14 days by user");
    if (!rows)
        sl_draw_text(c, SL_FONT_REGULAR, 17, 1310, y2 + 71, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, "No users found.");
    int umax = 1;
    for (int p = 0; p < nu; p++)
        if (um[p] > umax)
            umax = um[p];
    static const uint32_t av[4] = { SL_HEX(0x2d5bb0), SL_HEX(0x5a3d8f), SL_HEX(0x2f6b5a), SL_HEX(0x7a4a2a) };
    static const uint32_t col[4] = { SL_HEX(0x4c8dff), SL_HEX(0xa98be0), SL_HEX(0x6fcfa8), SL_HEX(0xe0a070) };
    for (int r = 0; r < rows; r++)
    {
        int p = order[r];
        float y = y2 + 67 + 46 * r;
        char ini[8];
        sl_profile_initials(p, ini, sizeof(ini));
        sl_fill_circle(c, 1326, y + 16, 16, av[p % 4]);
        sl_draw_text(c, SL_FONT_BOLD, 15, 1326, y + 6, SL_ALIGN_CENTER, SL_C_TEXT, ini);
        sl_draw_text_fit(c, SL_FONT_REGULAR, 17, 1356, y + 4, 84, SL_C_TEXT, sl_profile_name(p));
        float f = roundf((float)um[p] / umax * 100) / 100;
        sl_draw_bar(c, 1450, y + 11, 295, 10, 5, f, SL_C_RAISED, col[p % 4]);
        char t[16];
        sl_format_minutes(t, sizeof(t), um[p]);
        sl_draw_text(c, SL_FONT_REGULAR, 17, 1839, y + 4, SL_ALIGN_RIGHT, SL_C_TEXT, t);
    }
}

void sl_activity_draw(sl_app *a, sl_ui *ui)
{
    sl_canvas *c = ui->c;
    char sub[96];
    snprintf(sub, sizeof(sub), "What happened on %s " DOT " %s", sl_data_get()->console_name,
             a->profile >= sl_profile_all() ? "all users" : sl_profile_name(a->profile));
    sl_app_page_title(c, "Activity", sub);
    sl_draw_panel(c, 56, 213, 1209, 797);
    sl_w_select(ui, ID_SHOW, 81, 230, 235, 42, "Show", k_types[a->act.type]);
    if (a->act.graph)
        sl_w_chip(ui, ID_GRAPH, 1156, 233, 84, 36, SL_GLYPH_R1, "List", 15);
    else
        sl_w_chip(ui, ID_GRAPH, 1140, 233, 100, 36, SL_GLYPH_R1, "Graph", 15);
    if (a->act.graph)
        draw_weeks(a, c);
    else
        draw_feed(a, ui);
    draw_side(a, c);
    static const sl_glyph g[] = { SL_GLYPH_CROSS, SL_GLYPH_CIRCLE, SL_GLYPH_OPTIONS };
    static const char *const labels[] = { "Open game", "Back", "Start game" };
    sl_app_hints(c, g, labels, ui->focus >= ID_EVENT0 && ui->focus < ID_EVENT0 + MAX_EVENTS ? 3 : 2);
}

int sl_activity_input(sl_app *a, sl_ui *ui, sl_input in)
{
    int f = ui->focus;
    if (in == SL_IN_R1)
    {
        a->act.graph = !a->act.graph;
        a->act.scroll = 0;
        return 1;
    }
    if (in == SL_IN_OPTIONS)
    {
        // Start the highlighted game, as in the Library.
        if (f >= ID_EVENT0 && f < ID_EVENT0 + MAX_EVENTS)
        {
            int n = build_events(a, g_ev), i = f - ID_EVENT0;
            if (i < n && g_ev[i].game >= 0)
                sl_start_game(a, g_ev[i].game);
        }
        return 1;
    }
    if (f >= ID_EVENT0 && f < ID_EVENT0 + MAX_EVENTS && (in == SL_IN_UP || in == SL_IN_DOWN))
    {
        event *ev = g_ev;
        int n = build_events(a, ev);
        static feed_item items[MAX_EVENTS * 2];
        int k = layout_feed(ev, n, items);
        int cur = f - ID_EVENT0, next = cur + (in == SL_IN_DOWN ? 1 : -1);
        if (next < 0)
        {
            a->act.scroll = 0;
            ui->focus = ID_SHOW;
            return 1;
        }
        if (next >= n)
            return 1;
        for (int i = 0; i < k; i++)
            if (!items[i].header && items[i].ev == next)
            {
                // Scroll so the row is whole; show its group header when going up.
                float top = items[i].y - (i > 0 && items[i - 1].header ? 28 : 0);
                if (top - a->act.scroll < FEED_TOP + 8)
                    a->act.scroll = (int)(top - FEED_TOP - 8);
                if (items[i].y + 56 - a->act.scroll > FEED_BOT)
                    a->act.scroll = (int)(items[i].y + 56 - FEED_BOT);
                if (a->act.scroll < 0)
                    a->act.scroll = 0;
            }
        ui->focus = ID_EVENT0 + next;
        return 1;
    }
    if (in != SL_IN_CROSS)
        return 0;
    if (f == ID_SHOW)
    {
        sl_menu_open(a, ui, f, k_types, 5, a->act.type);
        return 1;
    }
    if (f == ID_GRAPH)
    {
        a->act.graph = !a->act.graph;
        a->act.scroll = 0;
        return 1;
    }
    if (f >= ID_EVENT0 && f < ID_EVENT0 + MAX_EVENTS)
    {
        event *ev = g_ev;
        int n = build_events(a, ev), i = f - ID_EVENT0;
        if (i < n && ev[i].game >= 0)
        {
            // "Open game": show it in the Library.
            a->tab_focus[TAB_ACTIVITY] = f;
            sl_library_show_game(a, ui, ev[i].game);
            return 1;
        }
        return 1;
    }
    return 0;
}

void sl_activity_pick(sl_app *a, int owner, int index)
{
    if (owner == ID_SHOW)
    {
        a->act.type = index;
        a->act.scroll = 0;
        sl_app_save_settings(a);
    }
}
