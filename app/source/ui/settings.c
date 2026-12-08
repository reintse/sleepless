// Settings tab: seven categories on the left, their rows on the right. Rows
// are on/off switches, lists of choices, action buttons or plain values.
// Switches that change the interface (background waves, game icons, time
// format, hide system apps) take effect right away.

#include <stdio.h>
#include <string.h>

#include "app.h"
#include "chrome.h"
#include "font.h"
#include "theme.h"

#define DOT "\xC2\xB7"
#define BULLETS9 "\xE2\x80\xA2\xE2\x80\xA2\xE2\x80\xA2\xE2\x80\xA2\xE2\x80\xA2\xE2\x80\xA2\xE2\x80\xA2\xE2\x80\xA2\xE2\x80\xA2"
#define B2 "\xE2\x80\xA2\xE2\x80\xA2"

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

enum { A_IMPORT_FONT = 1, A_SCAN, A_REINSTALL, A_BACKUP, A_RESTORE, A_DELETE_ONE, A_DELETE_ALL };

#define TOG(k, l, d) { R_TOGGLE, l, d, k, NULL, 0 }
#define SEL(k, l, d) { R_SELECT, l, d, k, NULL, 0 }
#define ACT(k, l, d, b, x) { R_ACTION, l, d, k, b, x }
#define INF(l, d, v) { R_INFO, l, d, 0, v, 0 }

static const char *const k_min_len[] = { "Off", "1 minute", "2 minutes", "5 minutes" };
static const char *const k_start[] = { "Library", "Activity", "Trophies", "Storage" };
static const char *const k_clock[] = { "24-hour", "12-hour" };
static const char *const k_week[] = { "Monday", "Sunday" };
static const char *const k_target[] = { "Backloggd", "HowLongToBeat", "Playnite" };
static const char *const k_scan[] = { "Off", "15 minutes", "30 minutes", "1 hour", "6 hours" };
static const char *const k_fonts[] = { "Default", "NightOwl-Regular.otf" };

static const char *const *opts_of(const sl_app *a, int key, int *n)
{
    switch (key)
    {
    case SS_MIN_LEN:    *n = 4; return k_min_len;
    case SS_START:      *n = 4; return k_start;
    case SS_CLOCK:      *n = 2; return k_clock;
    case SS_WEEK:       *n = 2; return k_week;
    case SS_TARGET:     *n = 3; return k_target;
    case SS_SCAN_EVERY: *n = 5; return k_scan;
    case SS_FONT:       *n = a->set.imported ? 2 : 1; return k_fonts;
    default:            *n = 0; return NULL;
    }
}

static const struct { const char *name, *sub; } k_cats[7] = {
    { "Tracking", "What counts as play" },
    { "Display", "Names, dates and looks" },
    { "RetroArch", "Playtime from RetroArch" },
    { "Export", "USB export defaults" },
    { "Background tracker", "The GoldHEN plugin" },
    { "Data", "Backups and clean-up" },
    { "About", "Console and app info" },
};

static int rows_of(const sl_app *a, int cat, row *r)
{
    static const row tracking[] = {
        TOG(ST_PER_USER, "Track each user separately", "Keep playtime apart for every PS4 user"),
        SEL(SS_MIN_LEN, "Ignore short sessions", "Skip launches shorter than this"),
        TOG(ST_REST, "Pause in rest mode", "Stop the clock while the PS4 is in rest mode"),
        TOG(ST_HIDE_SYS, "Hide system apps", "Leave apps like Media Player out of lists and totals"),
        TOG(ST_CLASSIC, "Label PS1, PS2 and PSP games", "Add the console in brackets, like Jak and Daxter (PS2)"),
    };
    static const row display[] = {
        INF("Console name", "Taken from the PS4 system settings", "Living Room PS4"),
        SEL(SS_START, "Start on", "The tab that opens first"),
        SEL(SS_CLOCK, "Time format", "Used for times and dates"),
        SEL(SS_WEEK, "Weeks start on", "For the play calendar"),
        TOG(ST_MOTION, "Background waves", "Turn off for a plainer, darker screen"),
        TOG(ST_ICONS, "Game icons", "Show icons next to games in lists and menus"),
        SEL(SS_FONT, "Font", "The typeface used across sleepless"),
        ACT(A_IMPORT_FONT, "Import font from USB", "Use a TTF, OTF, TTC or WOFF file from a USB drive", "Import", 0),
    };
    static const row retro[] = {
        TOG(ST_RETRO, "Include RetroArch games", "Read playtime from RetroArch play logs"),
        INF("Play logs", "Turn on \"Save runtime log\" in RetroArch to record play", "Found 9 games"),
        TOG(ST_SCAN_OPEN, "Scan when sleepless opens", "Read new play logs every time you open the app"),
        TOG(ST_SCAN_BOOT, "Scan when the PS4 starts", "Done by the background tracker after GoldHEN loads"),
        TOG(ST_SCAN_EXIT, "Scan when RetroArch closes", "Playtime shows up right after you stop playing"),
        SEL(SS_SCAN_EVERY, "Also scan every", "Extra scans while the PS4 is on"),
        ACT(A_SCAN, "Scan now", "Check for new RetroArch play logs right away", "Scan", 0),
    };
    static const row exp[] = {
        SEL(SS_TARGET, "First choice", "Selected first on the Export tab"),
        TOG(ST_LOG, "Include every play session", "Adds a sessions.csv file to each export"),
        INF("Folder on the USB drive", "A new dated folder for each export", "sleepless/date"),
    };
    static const row tracker[] = {
        INF("Status", "Records when games start and stop", "Running " DOT " version 1.0.0"),
        TOG(ST_AUTOSTART, "Start with GoldHEN", "Load the tracker every time GoldHEN starts"),
        ACT(A_REINSTALL, "Reinstall tracker", "Use this if tracking stops after a GoldHEN update", "Reinstall", 0),
    };
    static const row data[] = {
        ACT(A_BACKUP, "Back up to USB", "Save all history to a USB drive", "Back up", 0),
        ACT(A_RESTORE, "Restore from USB", "Bring back history from a backup", "Restore", 0),
        ACT(A_DELETE_ONE, "Delete one game's history", "Choose a game and remove its playtime", "Choose game", 1),
        ACT(A_DELETE_ALL, "Delete all history", "Remove all playtime for every user", "Delete all", 1),
    };
    int reveal = a->set.t[ST_REVEAL];
    const row about[] = {
        INF("Name", NULL, "Living Room PS4"),
        INF("System software", NULL, "13.02"),
        INF("Model", NULL, "CUH-1216A"),
        INF("Southbridge", NULL, "Baikal"),
        INF("Serial number", NULL, reveal ? "MB123456789" : BULLETS9 "89"),
        INF("MAC address (LAN cable)", NULL, reveal ? "70:9E:29:1A:2B:3C" : B2 ":" B2 ":" B2 ":" B2 ":2B:3C"),
        INF("MAC address (Wi-Fi)", NULL, reveal ? "70:9E:29:1A:2B:3D" : B2 ":" B2 ":" B2 ":" B2 ":2B:3D"),
        TOG(ST_REVEAL, "Show private details", "Hidden by default, so they stay safe in screenshots and streams"),
        INF("Homebrew enabler", NULL, "GoldHEN"),
        INF("sleepless", NULL, "Version 1.0.0 " DOT " tracking since 8 Dec 2025"),
    };
    const row *src;
    int n;
    switch (cat)
    {
    case 0: src = tracking; n = 5; break;
    case 1: src = display; n = 8; break;
    case 2: src = retro; n = 7; break;
    case 3: src = exp; n = 3; break;
    case 4: src = tracker; n = 3; break;
    case 5: src = data; n = 4; break;
    default: src = about; n = 10; break;
    }
    memcpy(r, src, sizeof(row) * (size_t)n);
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
            const char *const *o = opts_of(a, w->key, &cnt);
            const char *v = o[a->set.s[w->key] < cnt ? a->set.s[w->key] : 0];
            float sw = sl_text_width(SL_FONT_SEMIBOLD, 16, v) + 62;
            sl_w_select(ui, id, 1815 - sw, y + (h - 46) / 2, sw, 46, NULL, v);
            break;
        }
        case R_ACTION:
            action_button(ui, id, 1815, y + (h - 44) / 2, w->value, w->danger);
            break;
        case R_INFO:
            sl_draw_text(c, SL_FONT_REGULAR, 17, 1815, y + (h - 24) / 2, SL_ALIGN_RIGHT, SL_C_TEXT, w->value);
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

static void run_action(sl_app *a, const row *w)
{
    if (w->key == A_IMPORT_FONT)
    {
        a->set.imported = 1;
        a->set.s[SS_FONT] = 1;
        snprintf(a->set.note, sizeof(a->set.note),
                 "Imported NightOwl-Regular.otf from the USB drive and switched to it. "
                 "Fonts are kept on the PS4, so the USB drive can be removed.");
    }
    else if (w->danger)
        snprintf(a->set.note, sizeof(a->set.note), "%s asks you to confirm before anything is deleted.", w->label);
    else
        snprintf(a->set.note, sizeof(a->set.note),
                 "%s runs on the console. In this test build the button only shows where it lives.", w->label);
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
        if (w->key == ST_HIDE_SYS)
            a->lib.hide_sys = a->set.t[w->key];
        if (w->key == ST_LOG)
            a->exp.opt[3] = a->set.t[w->key];
        return 1;
    case R_SELECT:
    {
        int cnt;
        const char *const *o = opts_of(a, w->key, &cnt);
        sl_menu_open(a, ui, f, o, cnt, a->set.s[w->key]);
        return 1;
    }
    case R_ACTION:
        run_action(a, w);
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
        a->set.s[r[i].key] = index;
}
