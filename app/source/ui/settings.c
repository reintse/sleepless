// Settings tab: seven categories on the left, their rows on the right. Rows
// are on/off switches, lists of choices, action buttons or plain values.
// Switches that change the interface (background waves, game icons, time
// format, hide system apps) take effect right away.

#include <stdio.h>
#include <string.h>
#include <time.h>

#include "app.h"
#include "chrome.h"
#include "font.h"
#include "store.h"
#include "theme.h"

#define DOT "\xC2\xB7"

enum { ID_CAT0 = 100, ID_ROW0 = 200 };

typedef enum { R_TOGGLE, R_SELECT, R_ACTION, R_INFO } row_kind;

typedef struct
{
    row_kind kind;
    const char *label, *desc;
    int key;                    // ST_* for switches, SS_* for lists, action number for buttons
    const char *value;          // info rows; button text for actions
    int danger;
} row;

enum { A_SCAN = 1, A_BACKUP, A_RESTORE, A_UNHIDE, A_DELETE_ONE, A_DELETE_ALL, A_RELOAD };

#define TOG(k, l, d) { R_TOGGLE, l, d, k, NULL, 0 }
#define SEL(k, l, d) { R_SELECT, l, d, k, NULL, 0 }
#define ACT(k, l, d, b, x) { R_ACTION, l, d, k, b, x }
#define INF(l, d, v) { R_INFO, l, d, 0, v, 0 }

static const char *const k_min_len[] = { "Off", "1 minute", "2 minutes", "5 minutes" };
static const char *const k_start[] = { "Library", "Activity", "Trophies", "Storage" };
static const char *const k_clock[] = { "24-hour", "12-hour" };
static const char *const k_week[] = { "Monday", "Sunday" };
static const char *const k_target[] = { "Backloggd", "HowLongToBeat", "Playnite" };

static const char *const *opts_of(int key, int *n)
{
    switch (key)
    {
    case SS_MIN_LEN:    *n = 4; return k_min_len;
    case SS_START:      *n = 4; return k_start;
    case SS_CLOCK:      *n = 2; return k_clock;
    case SS_WEEK:       *n = 2; return k_week;
    case SS_TARGET:     *n = 3; return k_target;
    default:            *n = 0; return NULL;
    }
}

static const struct { const char *name, *sub; } k_cats[7] = {
    { "Tracking", "What counts as play" },
    { "Display", "Names, dates and looks" },
    { "RetroArch", "Playtime from RetroArch" },
    { "Export", "USB export defaults" },
    { "Background tracker", "The part that watches games" },
    { "Data", "Backups and clean-up" },
    { "About", "Console and app info" },
};

// Text for info rows, rebuilt on every draw.
static char g_tracker[96], g_logs[64], g_since[96], g_read[128], g_hidden[48];

static void fill_info(const sl_app *a)
{
    const sl_data *d = sl_data_get();
    long now = (long)time(NULL);
    if (d->demo)
        snprintf(g_tracker, sizeof(g_tracker), "Example data (desktop preview)");
    else if (d->tracker_seen && now - d->tracker_seen < 90)
        snprintf(g_tracker, sizeof(g_tracker), "Running " DOT " checked in %ld s ago", now - d->tracker_seen);
    else if (d->tracker_seen)
    {
        char when[48];
        sl_date_time_label(d->tracker_seen, a->set.s[SS_CLOCK] == 1, when, sizeof(when));
        snprintf(g_tracker, sizeof(g_tracker), "Not running " DOT " last seen %s", when);
    }
    else
        snprintf(g_tracker, sizeof(g_tracker), "Not running " DOT " never seen");
    if (d->retroarch_logs)
        snprintf(g_logs, sizeof(g_logs), "Found %d game%s", d->retroarch_logs, d->retroarch_logs == 1 ? "" : "s");
    else
        snprintf(g_logs, sizeof(g_logs), "None found");
    char since[32];
    if (d->tracking_since)
    {
        sl_date_label(d->tracking_since, since, sizeof(since));
        snprintf(g_since, sizeof(g_since), "Version %s " DOT " tracking since %s", a->version, since);
    }
    else
        snprintf(g_since, sizeof(g_since), "Version %s " DOT " nothing tracked yet", a->version);
    int installed = 0;
    for (int i = 0; i < d->game_count; i++)
        installed += d->games[i].where == W_INTERNAL || d->games[i].where == W_EXTERNAL;
    snprintf(g_read, sizeof(g_read), "%d titles " DOT " %d sessions " DOT " %d trophy sets " DOT " %d users", installed,
             d->session_count, d->trophy_set_count, d->user_count);
    int hidden = 0;
    for (int i = 0; i < d->game_count; i++)
        hidden += d->games[i].hidden;
    snprintf(g_hidden, sizeof(g_hidden), "Show %d", hidden);
}

static int rows_of(const sl_app *a, int cat, row *r)
{
    (void)a;
    const sl_data *d = sl_data_get();
    static const row tracking[] = {
        TOG(ST_PER_USER, "Track each user separately", "Keep playtime apart for every PS4 user"),
        SEL(SS_MIN_LEN, "Ignore short sessions", "Leave out launches shorter than this"),
        TOG(ST_GOLDHEN, "Count GoldHEN's earlier playtime", "Use GoldHEN's play count when it is higher (all users, or the only user)"),
        TOG(ST_HIDE_SYS, "Hide system apps", "Leave apps like Media Player out of the Library"),
    };
    const row display[] = {
        INF("Console name", "Taken from the PS4 system settings", d->console_name),
        SEL(SS_START, "Start on", "The tab that opens first"),
        SEL(SS_CLOCK, "Time format", "Used for times and dates"),
        SEL(SS_WEEK, "Weeks start on", "For the play calendar"),
        TOG(ST_MOTION, "Background waves", "Turn off for a plainer, darker screen"),
        TOG(ST_ICONS, "Game icons", "Show game initials next to games in lists"),
    };
    const row retro[] = {
        TOG(ST_RETRO, "Include RetroArch games", "Read playtime from RetroArch's runtime logs"),
        INF("Runtime logs", "Turn on \"Save runtime log\" in RetroArch's settings to record play", g_logs),
        ACT(A_SCAN, "Scan now", "Read RetroArch's logs and everything else again", "Scan", 0),
    };
    static const row exp[] = {
        SEL(SS_TARGET, "First choice", "Picks this site on the Export tab"),
        TOG(ST_LOG, "Include every play session", "Adds a sessions.csv file to each export"),
        INF("Folder on the USB drive", "A new dated folder for each export", "sleepless/date"),
    };
    const row tracker[] = {
        INF("Status", "Records when games start and stop", g_tracker),
        INF("How it starts", "GoldHEN's plugin loader does not run on this console", "Open sleepless once after each restart"),
        ACT(A_RELOAD, "Read the console again", "Picks up games played since sleepless was opened", "Refresh", 0),
    };
    const row data[] = {
        ACT(A_BACKUP, "Back up to USB", "Copies sleepless's files to USB/sleepless/date-backup", "Back up", 0),
        ACT(A_RESTORE, "Restore from USB", "Brings back the newest backup or full export", "Restore", 0),
        ACT(A_UNHIDE, "Hidden games", "Games you hid from the Library", g_hidden, 0),
        ACT(A_DELETE_ONE, "Delete one game's history", "Pick the game in the Library, then Triangle", "Choose game", 1),
        ACT(A_DELETE_ALL, "Delete all history", "Remove all tracked playtime for every user", "Delete all", 1),
    };
    const row about[] = {
        INF("Name", NULL, d->console_name),
        INF("System software", NULL, d->firmware[0] ? d->firmware : "Unknown"),
        INF("Homebrew enabler", NULL, "GoldHEN"),
        INF("sleepless", NULL, g_since),
        INF("Read from this console", NULL, g_read),
    };
    const row *src;
    int n;
    switch (cat)
    {
    case 0: src = tracking; n = 4; break;
    case 1: src = display; n = 6; break;
    case 2: src = retro; n = 3; break;
    case 3: src = exp; n = 3; break;
    case 4: src = tracker; n = 3; break;
    case 5: src = data; n = 5; break;
    default: src = about; n = 5; break;
    }
    memcpy(r, src, sizeof(row) * (size_t)n);
    // An action without anything to do is shown as information.
    for (int i = 0; i < n; i++)
        if (r[i].kind == R_ACTION && r[i].key == A_UNHIDE && strcmp(g_hidden, "Show 0") == 0)
        {
            r[i].kind = R_INFO;
            r[i].value = "None";
        }
    return n;
}

static float row_h(const row *r) { return r->desc ? 76 : 55; }

#define ROWS_TOP 295
#define ROWS_BOT 990

// Draws a pill button; returns its width.
static void action_button(sl_ui *ui, int id, float right, float y, const char *text, int danger)
{
    sl_canvas *c = ui->c;
    float w = sl_text_width(SL_FONT_SEMIBOLD, 16, text) + 42, x = right - w, h = 44;
    int focus = sl_ui_is_focus(ui, id);
    sl_fill_rrect(c, x, y, w, h, h / 2, danger ? SL_RGB(58, 24, 32) : SL_C_RAISED);
    sl_stroke_rrect(c, x, y, w, h, h / 2, 1, danger ? SL_RGB(106, 42, 54) : SL_C_RAISED_BORDER);
    if (focus)
        sl_draw_focus_around(c, x, y, w, h, h / 2);
    sl_draw_text(c, SL_FONT_SEMIBOLD, 16, x + 21, y + 11, SL_ALIGN_LEFT, danger ? SL_RGB(240, 160, 168) : SL_C_TEXT, text);
    sl_ui_add(ui, id, x, y, w, h);
}

// Works out how far the rows must scroll so the focused one (and the note
// under the last row) is in view.
static int scroll_for(const sl_app *a, const sl_ui *ui, const row *r, int n)
{
    int f = ui->focus - ID_ROW0;
    if (f < 0 || f >= n)
        return 0;
    float y = ROWS_TOP, bottom = 0, last = 0;
    for (int i = 0; i < n; i++)
    {
        if (i == f)
            bottom = y + row_h(&r[i]);
        y += row_h(&r[i]) + 10;
    }
    last = y - 10;
    if (a->set.note[0] && f == n - 1)
        bottom = (last + 10 > 942 ? last + 10 : 942) + 45;
    return bottom > ROWS_BOT ? (int)(bottom - ROWS_BOT) : 0;
}

void sl_settings_draw(sl_app *a, sl_ui *ui)
{
    sl_canvas *c = ui->c;
    sl_app_page_title(c, "Settings", "How sleepless tracks and shows your play");

    // Categories
    sl_draw_panel(c, 56, 213, 410, 797);
    for (int i = 0; i < 7; i++)
    {
        float y = 228 + 81 * i;
        if (i == a->set.cat)
        {
            sl_fill_rrect(c, 71, y, 380, 75, 18, SL_C_ROW_SELECTED);
            if (sl_ui_is_focus(ui, ID_CAT0 + i))
                sl_draw_focus(c, 71, y, 380, 75, 18, 3);
            else
                sl_stroke_rrect(c, 71, y, 380, 75, 18, 2, SL_C_SELECTED_EDGE);
        }
        sl_draw_text(c, SL_FONT_SEMIBOLD, 18, 91, y + 14, SL_ALIGN_LEFT, SL_C_TEXT, k_cats[i].name);
        sl_draw_text(c, SL_FONT_REGULAR, 14, 91, y + 41, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, k_cats[i].sub);
        sl_ui_add(ui, ID_CAT0 + i, 71, y, 380, 75);
    }

    // Rows
    fill_info(a);
    sl_draw_panel(c, 486, 213, 1378, 797);
    sl_draw_text(c, SL_FONT_LIGHT, 30, 517, 236, SL_ALIGN_LEFT, SL_C_TEXT, k_cats[a->set.cat].name);
    row r[10];
    int n = rows_of(a, a->set.cat, r);
    a->set.scroll = scroll_for(a, ui, r, n);
    sl_canvas_clip(c, 487, a->set.scroll ? 285 : 214, 1376, a->set.scroll ? 1000 - 285 : 795);
    float y = ROWS_TOP - a->set.scroll;
    for (int i = 0; i < n; i++)
    {
        const row *w = &r[i];
        float h = row_h(w);
        sl_fill_rrect(c, 517, y, 1316, h, 18, SL_RGB(16, 31, 64));
        sl_draw_text(c, SL_FONT_SEMIBOLD, 18, 535, y + 14, SL_ALIGN_LEFT, SL_C_TEXT, w->label);
        if (w->desc)
            sl_draw_text(c, SL_FONT_REGULAR, 15, 535, y + 41, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, w->desc);
        int id = ID_ROW0 + i;
        // The highlight goes around the whole row, so it is easy to spot;
        // the control itself is drawn plain.
        int row_focus = ui->focus == id, saved = ui->focus;
        if (row_focus)
            ui->focus = -1;
        switch (w->kind)
        {
        case R_TOGGLE:
            sl_w_toggle(ui, id, 1751, y + (h - 36) / 2, a->set.t[w->key]);
            break;
        case R_SELECT:
        {
            int cnt;
            const char *const *o = opts_of(w->key, &cnt);
            const char *v = o[a->set.s[w->key] < cnt ? a->set.s[w->key] : 0];
            float sw = sl_text_width(SL_FONT_SEMIBOLD, 16, v) + 62;
            sl_w_select(ui, id, 1815 - sw, y + (h - 46) / 2, sw, 46, NULL, v);
            break;
        }
        case R_ACTION:
            action_button(ui, id, 1815, y + (h - 44) / 2, w->value, w->danger);
            break;
        case R_INFO:
            sl_draw_text(c, SL_FONT_REGULAR, 17, 1815, y + (h - 24) / 2, SL_ALIGN_RIGHT, SL_C_TEXT, w->value ? w->value : "");
            break;
        }
        if (row_focus)
        {
            ui->focus = saved;
            sl_draw_focus(c, 517, y, 1316, h, 18, 3);
        }
        y += h + 10;
    }
    if (a->set.note[0])
    {
        float ny = y > 942 - a->set.scroll ? y : 942 - a->set.scroll;
        sl_fill_rrect(c, 517, ny, 1316, 45, 16, SL_C_RAISED);
        sl_draw_text_fit(c, SL_FONT_REGULAR, 15, 533, ny + 12, 1284, SL_C_TEXT_SOFT, a->set.note);
    }
    sl_canvas_unclip(c);

    static const sl_glyph g[] = { SL_GLYPH_CROSS, SL_GLYPH_CIRCLE };
    static const char *const labels[] = { "Change", "Back" };
    sl_app_hints(c, g, labels, 2);
}

static int first_control(const sl_app *a)
{
    row r[10];
    int n = rows_of(a, a->set.cat, r);
    for (int i = 0; i < n; i++)
        if (r[i].kind != R_INFO)
            return ID_ROW0 + i;
    return ID_CAT0 + a->set.cat;
}

static void run_action(sl_app *a, sl_ui *ui, const row *w)
{
    char why[200], folder[400];
    switch (w->key)
    {
    case A_SCAN:
    case A_RELOAD:
    {
        sl_app_reload(a);
        const sl_data *d = sl_data_get();
        snprintf(a->set.note, sizeof(a->set.note), "Read the console again: %d sessions, %d RetroArch logs, %d trophy sets.",
                 d->session_count, d->retroarch_logs, d->trophy_set_count);
        break;
    }
    case A_BACKUP:
    {
        int n = sl_backup_write(why, sizeof(why), folder, sizeof(folder));
        if (n < 0)
            snprintf(a->set.note, sizeof(a->set.note), "%s", why);
        else
        {
            const char *shown = strstr(folder, "/sleepless/");
            snprintf(a->set.note, sizeof(a->set.note), "Backed up %d file%s to USB%s/raw.", n, n == 1 ? "" : "s",
                     shown ? shown : "");
        }
        break;
    }
    case A_RESTORE:
        sl_confirm_open(a, ui, CONFIRM_RESTORE, 0, "Restore from the USB drive?",
                        "sleepless's history, hidden games and settings are replaced with the newest backup on the USB "
                        "drive. The current files are kept in /data/sleepless/backup first, so this can be undone.",
                        "Restore");
        break;
    case A_UNHIDE:
        if (sl_store_unhide_all() == 0)
        {
            sl_app_reload(a);
            snprintf(a->set.note, sizeof(a->set.note), "Hidden games are back in the Library.");
        }
        else
            snprintf(a->set.note, sizeof(a->set.note), "Could not save the change to %s.", sl_store_dir());
        break;
    case A_DELETE_ONE:
        // Done from the game itself, where the right one is easy to pick.
        a->tab_focus[TAB_SETTINGS] = ui->focus;
        a->tab = TAB_LIBRARY;
        ui->focus = ID_TAB0 + TAB_LIBRARY;
        sl_toast(a, "Highlight the game, press Triangle and choose \"Delete this game's history\".");
        break;
    case A_DELETE_ALL:
        sl_confirm_open(a, ui, CONFIRM_DELETE_ALL, 0, "Delete all history?",
                        "Every tracked session of every user stops counting. GoldHEN's own play counts and trophies "
                        "stay. The tracker's log file itself is kept, so a backup made before still has everything.",
                        "Delete all");
        break;
    default:
        break;
    }
}

void sl_settings_confirmed(sl_app *a, sl_ui *ui, int action)
{
    (void)ui;
    if (action == CONFIRM_DELETE_ALL)
    {
        if (sl_store_delete_all() == 0)
        {
            sl_app_reload(a);
            snprintf(a->set.note, sizeof(a->set.note), "All tracked history was deleted. New play is still recorded.");
        }
        else
            snprintf(a->set.note, sizeof(a->set.note), "Could not save the change to %s.", sl_store_dir());
    }
    else if (action == CONFIRM_RESTORE)
    {
        char why[200];
        int n = sl_backup_restore(why, sizeof(why));
        if (n < 0)
            snprintf(a->set.note, sizeof(a->set.note), "%s", why);
        else
        {
            // Settings may have changed too: start over with the restored files.
            const char *version = a->version;
            sl_store_forget();
            sl_app_init(a, version);
            sl_app_reload(a);
            a->tab = TAB_SETTINGS;
            a->set.cat = 5;
            ui->focus = ID_CAT0 + 5;
            snprintf(a->set.note, sizeof(a->set.note), "Restored %d file%s from the USB drive.", n, n == 1 ? "" : "s");
        }
    }
}

int sl_settings_input(sl_app *a, sl_ui *ui, sl_input in)
{
    int f = ui->focus;
    row r[10];
    int n = rows_of(a, a->set.cat, r);

    // Categories: moving picks the category, as in the Library's game list.
    if (f >= ID_CAT0 && f < ID_CAT0 + 7)
    {
        int i = f - ID_CAT0;
        if ((in == SL_IN_UP && i > 0) || (in == SL_IN_DOWN && i < 6))
        {
            a->set.cat = i + (in == SL_IN_DOWN ? 1 : -1);
            a->set.note[0] = 0;
            ui->focus = ID_CAT0 + a->set.cat;
            return 1;
        }
        if (in == SL_IN_RIGHT || in == SL_IN_CROSS)
        {
            ui->focus = first_control(a);
            return 1;
        }
        return in == SL_IN_DOWN;   // stay on the last category
    }
    if (f < ID_ROW0 || f >= ID_ROW0 + n)
        return 0;
    int i = f - ID_ROW0;

    if (in == SL_IN_LEFT)
    {
        ui->focus = ID_CAT0 + a->set.cat;
        return 1;
    }
    if (in == SL_IN_UP || in == SL_IN_DOWN)
    {
        // Next row with something to change; info rows are skipped.
        int d = in == SL_IN_DOWN ? 1 : -1;
        for (int k = i + d; k >= 0 && k < n; k += d)
            if (r[k].kind != R_INFO)
            {
                ui->focus = ID_ROW0 + k;
                return 1;
            }
        if (in == SL_IN_UP)
            ui->focus = ID_TAB0 + a->tab;
        return 1;
    }
    if (in != SL_IN_CROSS)
        return 0;
    const row *w = &r[i];
    switch (w->kind)
    {
    case R_TOGGLE:
        a->set.t[w->key] ^= 1;
        if (w->key == ST_LOG)
            a->exp.opt[3] = a->set.t[w->key];
        if (w->key == ST_PER_USER && !sl_app_profile_ok(a, a->profile))
            a->profile = sl_profile_all();
        if (w->key == ST_GOLDHEN)
            sl_app_reload(a);
        sl_app_save_settings(a);
        return 1;
    case R_SELECT:
    {
        int cnt;
        const char *const *o = opts_of(w->key, &cnt);
        sl_menu_open(a, ui, f, o, cnt, a->set.s[w->key]);
        return 1;
    }
    case R_ACTION:
        a->set.note[0] = 0;
        run_action(a, ui, w);
        return 1;
    default:
        return 0;
    }
}

void sl_settings_pick(sl_app *a, int owner, int index)
{
    row r[10];
    int n = rows_of(a, a->set.cat, r), i = owner - ID_ROW0;
    if (i >= 0 && i < n && r[i].kind == R_SELECT)
    {
        a->set.s[r[i].key] = index;
        if (r[i].key == SS_MIN_LEN)
            sl_app_reload(a);
        if (r[i].key == SS_TARGET)
            for (int k = 0; k < 3; k++)
                a->exp.target[k] = k == index;
        sl_app_save_settings(a);
    }
}
