// Trophies tab: grade totals, unlocks in a chosen period (with a Details
// popup), games with progress, the chosen game's trophy list, and a graph of
// unlocks per month. Data is the mockup's demo data.

#include <stdio.h>
#include <string.h>

#include "app.h"
#include "chrome.h"
#include "font.h"
#include "theme.h"

#define DOT "\xC2\xB7"

enum
{
    ID_UNLOCKED = 100, ID_GRAPH, ID_SHOW,
    ID_GAME0 = 120,
    ID_POP_RANGE0 = 400, ID_POP_CLOSE = 410,
};

static const char *const k_show[] = { "All", "Unlocked", "Locked" };
static const int k_ranges[] = { 7, 14, 30, 90, 365 };

static const char *const TROPHY =
    "M8 4h8v5a4 4 0 0 1-8 0zM8 6H5a3 3 0 0 0 3 4M16 6h3a3 3 0 0 1-3 4M12 13v4M8 20h8";

// Grades: platinum, gold, silver, bronze
enum { GR_P, GR_G, GR_S, GR_B };
static const uint32_t k_grade_color[] = { SL_HEX(0xc9d4e6), SL_HEX(0xe8c877), SL_HEX(0xb9c2cf), SL_HEX(0xd09468) };
static const char *const k_grade_name[] = { "Platinum", "Gold", "Silver", "Bronze" };

typedef struct { int g; const char *name, *desc, *when, *iso; } trophy;
typedef struct { const char *name; int got, of; trophy list[6]; } tgame;

#define HID(g) { g, "Hidden trophy", "Keep playing to reveal it", NULL, NULL }

static const tgame k_games[] = {
    { "Bloodborne", 31, 40, {
        { GR_G, "Yharnam Sunrise", "Reach an ending", "7 Dec 2026, 23:38", "2026-12-07" },
        { GR_B, "Ludwig, the Holy Blade", "Defeat a hunter of the old church", "2 Dec 2026, 21:05", "2026-12-02" },
        { GR_G, "Orphan of Kos", "Defeat the final add-on boss", "28 Nov 2026, 00:12", "2026-11-28" },
        { GR_B, "Cleric Beast", "Defeat the Cleric Beast", "10 Dec 2025, 20:47", "2025-12-10" },
        { GR_P, "Bloodborne", "Unlock every other trophy", NULL, NULL },
        HID(GR_G) } },
    { "Red Dead Redemption 2", 38, 52, {
        { GR_S, "Gunslinger", "Earn a gunslinger award", "4 Dec 2026, 19:02", "2026-12-04" },
        { GR_B, "Errand Boy", "Finish an errand chain", "20 Nov 2026, 22:47", "2026-11-20" },
        { GR_G, "Zoologist", "Complete the animal guide", "9 Nov 2026, 18:30", "2026-11-09" },
        HID(GR_B), HID(GR_S), HID(GR_G) } },
    { "God of War", 29, 37, {
        { GR_G, "Father and Son", "Finish the story", "22 Nov 2026, 20:10", "2026-11-22" },
        { GR_B, "Bear Hunter", "Defeat the bear", "15 Nov 2026, 21:44", "2026-11-15" },
        { GR_S, "Muspelheim Champion", "Finish the Muspelheim trials", "11 Nov 2026, 23:02", "2026-11-11" },
        HID(GR_G), HID(GR_B), HID(GR_S) } },
    { "The Last of Us Remastered", 44, 58, {
        { GR_G, "Look for the Light", "Finish the story", "14 Aug 2026, 01:20", "2026-08-14" },
        { GR_S, "Left Behind", "Finish the add-on", "2 Aug 2026, 22:15", "2026-08-02" },
        { GR_B, "Survivor", "Survive the first night", "30 Jul 2026, 20:41", "2026-07-30" },
        HID(GR_B), HID(GR_G), HID(GR_S) } },
    { "Ghost of Tsushima", 6, 52, {
        { GR_B, "The First Step", "Start the journey", "1 Sep 2026, 19:15", "2026-09-01" },
        HID(GR_B), HID(GR_S), HID(GR_G), HID(GR_B), HID(GR_S) } },
};
#define NGAMES 5

// ---------------------------------------------------------------------------
// Every unlock since tracking began: the named ones above plus unnamed
// earlier ones, per month and game (as the mockup generates them).

typedef struct { int game; int g; long day; } unlock;
#define MAX_UNLOCKS 220

static int build_unlocks(unlock *out)
{
    static const struct { int y, m; int game[2]; int count[2]; } fill[] = {
        { 2025, 12, { 0, -1 }, { 7, 0 } },  { 2026, 1, { 0, 1 }, { 5, 3 } },   { 2026, 2, { 0, 1 }, { 4, 4 } },
        { 2026, 3, { 0, 1 }, { 11, 2 } },   { 2026, 4, { 1, -1 }, { 13, 0 } }, { 2026, 5, { 3, 1 }, { 19, 2 } },
        { 2026, 6, { 2, 3 }, { 19, 4 } },   { 2026, 7, { 3, -1 }, { 12, 0 } }, { 2026, 8, { 3, -1 }, { 6, 0 } },
        { 2026, 9, { 4, -1 }, { 5, 0 } },   { 2026, 10, { 2, 1 }, { 4, 11 } }, { 2026, 11, { 2, -1 }, { 3, 0 } },
    };
    static const int cyc[6] = { GR_B, GR_B, GR_S, GR_B, GR_B, GR_G };
    int n = 0;
    for (int i = 0; i < NGAMES; i++)
        for (int j = 0; j < 6; j++)
        {
            const trophy *t = &k_games[i].list[j];
            if (!t->iso)
                continue;
            int y, m, d;
            sscanf(t->iso, "%d-%d-%d", &y, &m, &d);
            out[n].game = i;
            out[n].g = t->g;
            out[n].day = sl_days_from_civil(y, m, d);
            n++;
        }
    for (size_t f = 0; f < sizeof(fill) / sizeof(fill[0]); f++)
    {
        int k = 0;
        for (int p = 0; p < 2; p++)
            for (int j = 0; j < fill[f].count[p]; j++, k++)
            {
                int dd = (fill[f].y == 2025 ? 10 : 1) + (k * 3) % 8;
                out[n].game = fill[f].game[p];
                out[n].g = cyc[k % 6];
                out[n].day = sl_days_from_civil(fill[f].y, fill[f].m, dd);
                n++;
            }
    }
    return n;
}

static long today(void) { return sl_days_from_civil(2026, 12, 7); }

static int mine(const sl_app *a) { return a->profile != SL_PROFILE_GUEST; }

static void range_name(int r, char *out, int n)
{
    if (r == 365)
        snprintf(out, (size_t)n, "12 months");
    else
        snprintf(out, (size_t)n, "%d days", r);
}

typedef struct { int n; int g[4]; } game_count;

// Unlocks in the chosen period, per game, biggest first.
static int unlocks_in_range(const sl_app *a, game_count per[NGAMES], int order[NGAMES], int *total)
{
    memset(per, 0, sizeof(game_count) * NGAMES);
    *total = 0;
    int n = 0;
    if (mine(a))
    {
        unlock u[MAX_UNLOCKS];
        int k = build_unlocks(u);
        for (int i = 0; i < k; i++)
            if (today() - u[i].day < a->tro.range)
            {
                per[u[i].game].n++;
                per[u[i].game].g[u[i].g]++;
                (*total)++;
            }
    }
    // The mockup lists games in the order their first unlock appears, then
    // sorts by count (stable).
    unlock u[MAX_UNLOCKS];
    int k = mine(a) ? build_unlocks(u) : 0;
    int seen[NGAMES] = { 0 };
    for (int i = 0; i < k; i++)
        if (today() - u[i].day < a->tro.range && !seen[u[i].game])
        {
            seen[u[i].game] = 1;
            order[n++] = u[i].game;
        }
    for (int i = 1; i < n; i++)
        for (int j = i; j > 0 && per[order[j]].n > per[order[j - 1]].n; j--)
        {
            int t = order[j]; order[j] = order[j - 1]; order[j - 1] = t;
        }
    return n;
}

// ---------------------------------------------------------------------------
// Drawing

static void draw_tiles(sl_app *a, sl_ui *ui)
{
    sl_canvas *c = ui->c;
    static const char *const counts[] = { "3", "41", "118", "402" };
    for (int i = 0; i < 4; i++)
    {
        int x = 56 + i * 364.75f + 0.5f, y = 213;
        sl_draw_panel(c, x, y, 349, 108);
        sl_draw_icon(c, TROPHY, x + 23, y + 34, 40, 24, 1.8f, k_grade_color[i]);
        sl_draw_text(c, SL_FONT_REGULAR, 15, x + 79, y + 18, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, k_grade_name[i]);
        sl_draw_text(c, SL_FONT_LIGHT, 36, x + 79, y + 39, SL_ALIGN_LEFT, SL_C_TEXT, mine(a) ? counts[i] : "0");
    }
    game_count per[NGAMES];
    int order[NGAMES], total;
    unlocks_in_range(a, per, order, &total);
    char rn[16], label[48], v[16];
    range_name(a->tro.range, rn, sizeof(rn));
    snprintf(label, sizeof(label), "Unlocked, last %s", rn);
    snprintf(v, sizeof(v), "%d", total);
    sl_draw_tile(c, 1515, 213, 349, label, "Details", v, 0, 0, sl_ui_is_focus(ui, ID_UNLOCKED));
    sl_ui_add(ui, ID_UNLOCKED, 1515, 213, 349, 108);
}

static void last_unlocked(int game, char *out, int n)
{
    unlock u[MAX_UNLOCKS];
    int k = build_unlocks(u);
    long best = 0;
    for (int i = 0; i < k; i++)
        if (u[i].game == game && u[i].day > best)
            best = u[i].day;
    int y, m, d;
    sl_civil_from_days(best, &y, &m, &d);
    snprintf(out, (size_t)n, "%d %s %d", d, SL_MON[m - 1], y);
}

static void draw_games(sl_app *a, sl_ui *ui)
{
    sl_canvas *c = ui->c;
    if (!mine(a))
    {
        sl_draw_text(c, SL_FONT_REGULAR, 17, 79, 420, SL_ALIGN_LEFT, SL_C_TEXT_MUTED,
                     "Guest-2 has no trophies on this console yet.");
        return;
    }
    for (int i = 0; i < NGAMES; i++)
    {
        const tgame *g = &k_games[i];
        float x = 71, y = 408 + 96 * i, w = 741;
        if (i == a->tro.sel)
        {
            sl_fill_rrect(c, x, y, w, 90, 18, SL_C_ROW_SELECTED);
            if (sl_ui_is_focus(ui, ID_GAME0 + i))
                sl_draw_focus(c, x, y, w, 90, 18, 3);
            else
                sl_stroke_rrect(c, x, y, w, 90, 18, 2, SL_C_SELECTED_EDGE);
        }
        int tx = 149;
        if (a->set.t[ST_ICONS])
            sl_draw_game_icon2(c, g->name, 91, y + 23, 44, SL_RADIUS_ICON, 16);
        else
            tx = 91;
        int pct = (int)(100.0 * g->got / g->of + 0.5);
        char p[8], sub[96], last[24];
        snprintf(p, sizeof(p), "%d%%", pct);
        last_unlocked(i, last, sizeof(last));
        snprintf(sub, sizeof(sub), "%d of %d " DOT " last unlocked %s", g->got, g->of, last);
        sl_draw_text(c, SL_FONT_SEMIBOLD, 18, tx, y + 14, SL_ALIGN_LEFT, SL_C_TEXT, g->name);
        sl_draw_text(c, SL_FONT_LIGHT, 20, 792, y + 12, SL_ALIGN_RIGHT, SL_C_TEXT, p);
        sl_draw_bar(c, tx, y + 46, 792 - tx, 6, 3, pct / 100.0f, SL_C_CAL_0, SL_C_LOGO_BRIGHT);
        sl_draw_text(c, SL_FONT_REGULAR, 14, tx, y + 58, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, sub);
        sl_ui_add(ui, ID_GAME0 + i, x, y, w, 90);
    }
}

static void draw_months(sl_app *a, sl_canvas *c)
{
    sl_draw_text(c, SL_FONT_REGULAR, 15, 71, 413, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, "Trophies per month, 2026");
    int m[12] = { 0 }, mmax = 1;
    if (mine(a))
    {
        unlock u[MAX_UNLOCKS];
        int k = build_unlocks(u);
        for (int i = 0; i < k; i++)
        {
            int y, mo, d;
            sl_civil_from_days(u[i].day, &y, &mo, &d);
            if (y == 2026)
                m[mo - 1]++;
        }
    }
    for (int i = 0; i < 12; i++)
        if (m[i] > mmax)
            mmax = m[i];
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
        sl_draw_text(c, SL_FONT_REGULAR, 13, cx, 977, SL_ALIGN_CENTER, SL_C_TEXT_MUTED, SL_MON[i]);
    }
}

static void draw_list(sl_app *a, sl_ui *ui)
{
    sl_canvas *c = ui->c;
    sl_draw_panel(c, 847, 341, 1017, 669);
    sl_w_select(ui, ID_SHOW, 1674, 360, 163, 42, "Show", k_show[a->tro.show]);
    if (!mine(a))
    {
        sl_draw_text(c, SL_FONT_LIGHT, 28, 874, 361, SL_ALIGN_LEFT, SL_C_TEXT, "No trophies yet");
        sl_draw_text(c, SL_FONT_REGULAR, 15, 874, 412, SL_ALIGN_LEFT, SL_C_TEXT_MUTED,
                     "Trophies appear here once they are unlocked.");
        return;
    }
    const tgame *g = &k_games[a->tro.sel];
    char line[64];
    snprintf(line, sizeof(line), "%d of %d unlocked " DOT " %d%%", g->got, g->of, (int)(100.0 * g->got / g->of + 0.5));
    sl_draw_text_fit(c, SL_FONT_LIGHT, 28, 874, 361, 780, SL_C_TEXT, g->name);
    sl_draw_text(c, SL_FONT_REGULAR, 15, 874, 412, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, line);
    float y = 443;
    for (int i = 0; i < 6; i++)
    {
        const trophy *t = &g->list[i];
        int got = t->when != NULL;
        if ((a->tro.show == 1 && !got) || (a->tro.show == 2 && got))
            continue;
        float op = got ? 1.0f : 0.75f;
        sl_fill_rrect(c, 874, y, 963, 64, 16, got ? SL_C_RAISED : sl_fade(SL_RGB(15, 28, 57), op));
        sl_draw_icon(c, TROPHY, 890, y + 17, 30, 24, 1.8f, sl_fade(got ? k_grade_color[t->g] : SL_HEX(0x4a5a7a), op));
        char desc[96];
        snprintf(desc, sizeof(desc), "%s " DOT " %s", k_grade_name[t->g], t->desc);
        sl_draw_text(c, SL_FONT_SEMIBOLD, 17, 936, y + 10, SL_ALIGN_LEFT, sl_fade(SL_C_TEXT, op), t->name);
        sl_draw_text(c, SL_FONT_REGULAR, 14, 936, y + 34, SL_ALIGN_LEFT, sl_fade(SL_C_TEXT_MUTED, op), desc);
        sl_draw_text(c, SL_FONT_REGULAR, 15, 1821, y + 22, SL_ALIGN_RIGHT, sl_fade(SL_C_TEXT_SOFT, op),
                     got ? t->when : "Locked");
        y += 72;
    }
}

static void draw_pop(sl_app *a, sl_ui *ui)
{
    sl_canvas *c = ui->c;
    game_count per[NGAMES];
    int order[NGAMES], total;
    int n = unlocks_in_range(a, per, order, &total);

    int rows = n ? n : 1;
    float h = 360 + (rows - 3) * 40.0f;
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
    for (int i = 0; i < n; i++, y += 40)
    {
        const game_count *p = &per[order[i]];
        char v[32], note[96] = "";
        snprintf(v, sizeof(v), "%d troph%s", p->n, p->n == 1 ? "y" : "ies");
        static const char *const lower[] = { "platinum", "gold", "silver", "bronze" };
        for (int k = 0; k < 4; k++)
            if (p->g[k])
            {
                size_t l = strlen(note);
                snprintf(note + l, sizeof(note) - l, "%s%d %s", l ? ", " : "", p->g[k], lower[k]);
            }
        sl_draw_text_fit(c, SL_FONT_REGULAR, 18, 501, y, 300, SL_C_TEXT, k_games[order[i]].name);
        sl_draw_bar(c, 817, y + 5, 290, 14, 7, (float)p->n / per[order[0]].n, SL_C_CAL_0, SL_HEX(0xe8c877));
        sl_draw_text(c, SL_FONT_LIGHT, 20, 1253, y - 2, SL_ALIGN_RIGHT, SL_C_TEXT, v);
        sl_draw_text(c, SL_FONT_REGULAR, 15, 1419, y + 2, SL_ALIGN_RIGHT, SL_C_TEXT_MUTED, note);
    }
    float fy = py + h - 73;
    sl_fill_rect(c, 501, (int)fy, 918, 1, SL_C_PANEL_BORDER);
    char foot[32], tot[32];
    snprintf(foot, sizeof(foot), "%d game%s", n, n == 1 ? "" : "s");
    snprintf(tot, sizeof(tot), "%d troph%s", total, total == 1 ? "y" : "ies");
    sl_draw_text(c, SL_FONT_REGULAR, 18, 501, fy + 15, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, foot);
    sl_draw_text(c, SL_FONT_SEMIBOLD, 18, 1419, fy + 15, SL_ALIGN_RIGHT, SL_C_TEXT, tot);
}

void sl_trophies_draw(sl_app *a, sl_ui *ui)
{
    sl_canvas *c = ui->c;
    char sub[96];
    snprintf(sub, sizeof(sub), "%s " DOT " read from this console", sl_profile_name(a->profile));
    sl_app_page_title(c, "Trophies", sub);
    draw_tiles(a, ui);

    sl_draw_panel(c, 56, 341, 771, 669);
    sl_draw_text(c, SL_FONT_SEMIBOLD, 20, 77, 362, SL_ALIGN_LEFT, SL_C_TEXT, "Games");
    if (a->tro.graph)
        sl_w_chip(ui, ID_GRAPH, 722, 358, 84, 36, SL_GLYPH_R1, "List", 15);
    else
        sl_w_chip(ui, ID_GRAPH, 706, 358, 100, 36, SL_GLYPH_R1, "Graph", 15);
    if (a->tro.graph)
        draw_months(a, c);
    else
        draw_games(a, ui);
    draw_list(a, ui);

    static const sl_glyph g[] = { SL_GLYPH_CROSS, SL_GLYPH_CIRCLE };
    static const char *const labels[] = { "Select game", "Back" };
    sl_app_hints(c, g, labels, 2);

    if (a->tro.pop)
        draw_pop(a, ui);
}

int sl_trophies_input(sl_app *a, sl_ui *ui, sl_input in)
{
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
    if (in == SL_IN_R1)
    {
        a->tro.graph = !a->tro.graph;
        return 1;
    }
    // Game list: moving selects, as in the Library.
    if (f >= ID_GAME0 && f < ID_GAME0 + NGAMES && (in == SL_IN_UP || in == SL_IN_DOWN))
    {
        int i = f - ID_GAME0 + (in == SL_IN_DOWN ? 1 : -1);
        if (i >= 0 && i < NGAMES)
        {
            a->tro.sel = i;
            ui->focus = ID_GAME0 + i;
        }
        else if (i < 0)
            ui->focus = ID_GRAPH;
        return 1;
    }
    if (f == ID_GRAPH && in == SL_IN_DOWN && !a->tro.graph && mine(a))
    {
        ui->focus = ID_GAME0 + a->tro.sel;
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
    if (f >= ID_GAME0 && f < ID_GAME0 + NGAMES)
    {
        a->tro.sel = f - ID_GAME0;
        return 1;
    }
    return 0;
}

void sl_trophies_pick(sl_app *a, int owner, int index)
{
    if (owner == ID_SHOW)
        a->tro.show = index;
}
