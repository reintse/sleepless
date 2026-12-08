// Activity tab: what happened on the console (trophies, sessions, milestones,
// installs), or playtime per week as a graph; next milestones; last 14 days by
// user. Matches the mockup's "Activity (TV, 1080p)" frame.

#include "app.h"
#include "chrome.h"
#include "font.h"
#include "theme.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

enum { ID_SHOW = 100, ID_GRAPH, ID_EVENT0 = 120 };

#define DOT "\xC2\xB7"
#define FEED_TOP 282
#define FEED_BOT 986

typedef enum { E_TROPHY, E_SESSION, E_MILESTONE, E_SYSTEM } etype;

typedef struct
{
    const char *grp;
    etype type;
    sl_profile who;     // SL_PROFILE_ALL for console events (installs, updates)
    const char *action, *thing;
    char extra[64];
    const char *at;
    sl_game_key game;   // game to open with Cross
} event;

static const char *const k_types[] = { "Everything", "Trophies", "Play sessions", "Milestones", "Installs and updates" };

static int build_events(const sl_app *a, event *out)
{
    const sl_day *vd = sl_demo_days(SL_PROFILE_VILLE), *gd = sl_demo_days(SL_PROFILE_GUEST);
    char t[16];
    int ysmet = 65, ybb = vd[363].mins - ysmet;
    event all[10];
    memset(all, 0, sizeof(all));
#define E(i, g, ty, w, ac, th, at_, game_) all[i].grp = g; all[i].type = ty; all[i].who = w; all[i].action = ac; \
    all[i].thing = th; all[i].at = at_; all[i].game = game_
    static char streak[32];
    snprintf(streak, sizeof(streak), "%d-day play streak", sl_demo_current_streak(vd));
    E(0, "Today", E_TROPHY, SL_PROFILE_VILLE, "earned", "Yharnam Sunrise", "23:38", G_BB);
    snprintf(all[0].extra, sizeof(all[0].extra), "in Bloodborne");
    E(1, "Today", E_MILESTONE, SL_PROFILE_VILLE, "reached a", streak, "22:00", G_COUNT);
    snprintf(all[1].extra, sizeof(all[1].extra), "(a new best)");
    E(2, "Today", E_SESSION, SL_PROFILE_VILLE, "played", "Bloodborne", "17:58", G_BB);
    sl_format_minutes(t, sizeof(t), vd[364].mins);
    snprintf(all[2].extra, sizeof(all[2].extra), "for %s", t);
    E(3, "Yesterday", E_SESSION, SL_PROFILE_VILLE, "played", "Bloodborne", "22:41", G_BB);
    sl_format_minutes(t, sizeof(t), ybb);
    snprintf(all[3].extra, sizeof(all[3].extra), "for %s", t);
    E(4, "Yesterday", E_SYSTEM, SL_PROFILE_ALL, "", "Bloodborne", "18:03", G_BB);
    snprintf(all[4].extra, sizeof(all[4].extra), "updated to version 1.09");
    E(5, "Yesterday", E_SESSION, SL_PROFILE_VILLE, "played", "Super Metroid (SNES)", "13:20", G_SMET);
    sl_format_minutes(t, sizeof(t), ysmet);
    snprintf(all[5].extra, sizeof(all[5].extra), "for %s", t);
    E(6, "Earlier", E_TROPHY, SL_PROFILE_VILLE, "earned", "Gunslinger", "Fri 4 Dec, 19:02", G_RDR);
    snprintf(all[6].extra, sizeof(all[6].extra), "in Red Dead Redemption 2");
    E(7, "Earlier", E_TROPHY, SL_PROFILE_VILLE, "earned", "Ludwig, the Holy Blade", "Wed 2 Dec, 21:05", G_BB);
    snprintf(all[7].extra, sizeof(all[7].extra), "in Bloodborne");
    E(8, "Earlier", E_SESSION, SL_PROFILE_GUEST, "played", "Super Metroid (SNES)", "Tue 1 Dec, 20:12", G_SMET);
    sl_format_minutes(t, sizeof(t), gd[358].mins);
    snprintf(all[8].extra, sizeof(all[8].extra), "for %s", t);
    E(9, "Earlier", E_SYSTEM, SL_PROFILE_ALL, "", "The Last of Us Remastered", "Tue 1 Dec, 16:20", G_TLOU);
    snprintf(all[9].extra, sizeof(all[9].extra), "was uninstalled. Its history is kept.");
#undef E
    static const etype want[] = { 0, E_TROPHY, E_SESSION, E_MILESTONE, E_SYSTEM };
    int n = 0;
    for (int i = 0; i < 10; i++)
    {
        int who_ok = all[i].who == SL_PROFILE_ALL || a->profile == SL_PROFILE_ALL || all[i].who == a->profile;
        int type_ok = a->act.type == 0 || all[i].type == want[a->act.type];
        if (who_ok && type_ok)
            out[n++] = all[i];
    }
    return n;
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
        if (!grp || strcmp(grp, ev[i].grp) != 0)
        {
            if (grp)
                y += 8;
            items[k].y = y;
            items[k].header = 1;
            items[k].ev = i;
            k++;
            y += 28;
            grp = ev[i].grp;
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
    event ev[10];
    int n = build_events(a, ev);
    feed_item items[24];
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
            int j = 0;
            for (; e->grp[j] && j < 31; j++)
                up[j] = (char)(e->grp[j] >= 'a' && e->grp[j] <= 'z' ? e->grp[j] - 32 : e->grp[j]);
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
        char lead[64] = "";
        if (e->who != SL_PROFILE_ALL)
            snprintf(lead, sizeof(lead), "%s %s ", sl_profile_name(e->who), e->action);
        if (lead[0])
            x += sl_draw_text(c, SL_FONT_REGULAR, 17, x, y + 16, SL_ALIGN_LEFT, SL_C_TEXT, lead);
        x += sl_draw_text(c, SL_FONT_SEMIBOLD, 17, x, y + 16, SL_ALIGN_LEFT, SL_C_TEXT, e->thing);
        x += sl_text_width(SL_FONT_REGULAR, 17, " ");
        sl_draw_text(c, SL_FONT_REGULAR, 17, x, y + 16, SL_ALIGN_LEFT, SL_C_TEXT, e->extra);
        sl_draw_text(c, SL_FONT_REGULAR, 15, 1228, y + 18, SL_ALIGN_RIGHT, SL_C_TEXT_MUTED, e->at);
        if (y >= FEED_TOP && y + 56 <= FEED_BOT)
            sl_ui_add(ui, id, 81, y, 1159, 56);
    }
    sl_canvas_unclip(c);
}

static void draw_weeks(sl_app *a, sl_canvas *c)
{
    const sl_day *days = sl_demo_days(a->profile);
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
        char v[16], d[16];
        snprintf(v, sizeof(v), "%dh", (int)lround(m[i] / 60.0));
        sl_draw_text(c, SL_FONT_REGULAR, 14, cx, 967 - h - 28, SL_ALIGN_CENTER, SL_C_TEXT, v);
        int y, mo, dd;
        sl_civil_from_days(sl_days_from_civil(2025, 12, 8) + start, &y, &mo, &dd);
        snprintf(d, sizeof(d), "%d %s", dd, SL_MON[mo - 1]);
        sl_draw_text(c, SL_FONT_REGULAR, 13, cx, 975, SL_ALIGN_CENTER, SL_C_TEXT_MUTED, d);
    }
}

static void draw_side(sl_app *a, sl_canvas *c)
{
    const sl_day *days = sl_demo_days(a->profile);
    sl_ms all[G_COUNT];
    sl_demo_breakdown(a->profile, 365, all);
    int now = sl_demo_current_streak(days);

    typedef struct { char label[64], left[32]; float f; } goal;
    goal goals[4];
    int ng = 0;
    int top[2] = { -1, -1 };
    for (int i = 0; i < G_COUNT; i++)
    {
        if (all[i].m <= 0)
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
        int target = ((int)floor(hrs / 50) + 1) * 50;
        char t[16];
        sl_format_minutes(t, sizeof(t), target * 60 - all[top[k]].m);
        snprintf(goals[ng].label, sizeof(goals[ng].label), "%s: %d hours", sl_demo_games()[top[k]].name, target);
        snprintf(goals[ng].left, sizeof(goals[ng].left), "%s to go", t);
        goals[ng].f = (float)(hrs / target);
        ng++;
    }
    int sgoal = now < 7 ? 7 : now < 14 ? 14 : 30;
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
    if (a->profile != SL_PROFILE_GUEST)
    {
        snprintf(goals[ng].label, sizeof(goals[ng].label), "Bloodborne platinum");
        snprintf(goals[ng].left, sizeof(goals[ng].left), "9 trophies to go");
        goals[ng].f = 31.0f / 40;
        ng++;
    }

    int h1 = 74 + 50 * ng;
    sl_draw_panel(c, 1285, 213, 579, h1);
    sl_draw_text(c, SL_FONT_SEMIBOLD, 22, 1310, 234, SL_ALIGN_LEFT, SL_C_TEXT, "Next milestones");
    for (int i = 0; i < ng; i++)
    {
        float y = 280 + 50 * i;
        sl_draw_text_fit(c, SL_FONT_REGULAR, 16, 1310, y, 380, SL_C_TEXT, goals[i].label);
        sl_draw_text(c, SL_FONT_REGULAR, 16, 1839, y, SL_ALIGN_RIGHT, SL_C_TEXT_MUTED, goals[i].left);
        // Rounded to whole percent, as the mockup's CSS width is.
        float f = roundf(fminf(goals[i].f, 1.0f) * 100) / 100;
        sl_draw_bar(c, 1310, y + 28, 529, 8, 4, f, SL_C_RAISED, SL_HEX(0x7fd6c4));
    }

    int y2 = 213 + h1 + 20;
    sl_draw_panel(c, 1285, y2, 579, 166);
    sl_draw_text(c, SL_FONT_SEMIBOLD, 22, 1310, y2 + 21, SL_ALIGN_LEFT, SL_C_TEXT, "Last 14 days by user");
    int um[2] = { 0, 0 };
    for (int p = 0; p < 2; p++)
    {
        const sl_day *d = sl_demo_days((sl_profile)p);
        for (int i = SL_DAYS - 14; i < SL_DAYS; i++)
            um[p] += d[i].mins;
    }
    int umax = um[0] > um[1] ? um[0] : um[1];
    if (umax < 1)
        umax = 1;
    static const uint32_t av[2] = { SL_HEX(0x2d5bb0), SL_HEX(0x5a3d8f) }, col[2] = { SL_HEX(0x4c8dff), SL_HEX(0xa98be0) };
    for (int p = 0; p < 2; p++)
    {
        float y = y2 + 67 + 46 * p;
        sl_fill_circle(c, 1326, y + 16, 16, av[p]);
        sl_draw_text(c, SL_FONT_BOLD, 15, 1326, y + 6, SL_ALIGN_CENTER, SL_C_TEXT, p ? "G" : "V");
        sl_draw_text(c, SL_FONT_REGULAR, 17, 1356, y + 4, SL_ALIGN_LEFT, SL_C_TEXT, sl_profile_name((sl_profile)p));
        float f = roundf((float)um[p] / umax * 100) / 100;
        sl_draw_bar(c, 1450, y + 11, 295, 10, 5, f, SL_C_RAISED, col[p]);
        char t[16];
        sl_format_minutes(t, sizeof(t), um[p]);
        sl_draw_text(c, SL_FONT_REGULAR, 17, 1839, y + 4, SL_ALIGN_RIGHT, SL_C_TEXT, t);
    }
}

void sl_activity_draw(sl_app *a, sl_ui *ui)
{
    sl_canvas *c = ui->c;
    char sub[96];
    snprintf(sub, sizeof(sub), "What happened on Living Room PS4 " DOT " %s",
             a->profile == SL_PROFILE_ALL ? "all users" : sl_profile_name(a->profile));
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
    static const sl_glyph g[] = { SL_GLYPH_CROSS, SL_GLYPH_CIRCLE };
    static const char *const labels[] = { "Open game", "Back" };
    sl_app_hints(c, g, labels, 2);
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
    if (f >= ID_EVENT0 && f < ID_EVENT0 + 10 && (in == SL_IN_UP || in == SL_IN_DOWN))
    {
        event ev[10];
        int n = build_events(a, ev);
        feed_item items[24];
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
    if (f >= ID_EVENT0 && f < ID_EVENT0 + 10)
    {
        event ev[10];
        int n = build_events(a, ev), i = f - ID_EVENT0;
        if (i < n && ev[i].game < G_COUNT)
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
    }
}
