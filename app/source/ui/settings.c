// Settings tab: seven categories on the left, their rows on the right. Rows
// are on/off switches, lists of choices, action buttons or plain values.
// Switches that change the interface (background waves, game icons, time
// format, hide system apps) take effect right away.

#include <stdio.h>
#include <string.h>
#include <time.h>

#include "app.h"
#include "gowithme.h"
#include "../third_party/qrcodegen/qrcodegen.h"
#include "chrome.h"
#include "font.h"
#include "store.h"
#include "platform.h"
#include "icons.h"
#include <stdlib.h>
#include "theme.h"

#define DOT "\xC2\xB7"

enum { ID_CAT0 = 100, ID_ROW0 = 200, ID_LIST_CLOSE = 590, ID_LIST0 = 600 };
#define LIST_VISIBLE 10

typedef enum { R_TOGGLE, R_SELECT, R_ACTION, R_INFO } row_kind;

typedef struct
{
    row_kind kind;
    const char *label, *desc;
    int key;                    // ST_* for switches, SS_* for lists, action number for buttons
    const char *value;          // info rows; button text for actions
    int danger;
} row;

enum { A_SCAN = 1, A_BACKUP, A_RESTORE, A_UNHIDE, A_DELETE_ONE, A_DELETE_ALL, A_RELOAD, A_LIST_SYS, A_LIST_TOOLS, A_MERGED, A_GWM_LINK, A_GWM_SYNC, A_GWM_UNLINK };

#define TOG(k, l, d) { R_TOGGLE, l, d, k, NULL, 0 }
#define SEL(k, l, d) { R_SELECT, l, d, k, NULL, 0 }
#define ACT(k, l, d, b, x) { R_ACTION, l, d, k, b, x }
#define INF(l, d, v) { R_INFO, l, d, 0, v, 0 }

static const char *const k_min_len[] = { "Off", "1 minute", "2 minutes", "5 minutes" };
static const char *const k_start[] = { "Library", "Activity", "Trophies", "Storage" };
static const char *const k_clock[] = { "24-hour", "12-hour" };
static const char *const k_week[] = { "Monday", "Sunday" };
static const char *const k_target[] = { "Backloggd", "HowLongToBeat", "Playnite" };
static const char *const k_notify_name[] = { "Game name", "Title ID" };
static const char *const k_auto_backup[] = { "Off", "Daily", "Weekly", "Every 2 weeks", "Monthly", "Every 3 months" };

static const char *const *opts_of(int key, int *n)
{
    switch (key)
    {
    case SS_MIN_LEN:    *n = 4; return k_min_len;
    case SS_START:      *n = 4; return k_start;
    case SS_CLOCK:      *n = 2; return k_clock;
    case SS_WEEK:       *n = 2; return k_week;
    case SS_TARGET:     *n = 3; return k_target;
    case SS_NOTIFY_NAME: *n = 2; return k_notify_name;
    case SS_AUTO_BACKUP: *n = 6; return k_auto_backup;
    default:            *n = 0; return NULL;
    }
}

#define CAT_COUNT 8
#define CAT_GWM   6
#define CAT_ABOUT 7

static const struct { const char *name, *sub; } k_cats[CAT_COUNT] = {
    { "Tracking", "What counts as play" },
    { "Display", "Names, dates and looks" },
    { "RetroArch", "Playtime from RetroArch" },
    { "Export", "USB export defaults" },
    { "Background tracker", "The part that watches games" },
    { "Data", "Backups and clean-up" },
    { "gowithme.club", "Sync play to your online profile" },
    { "About", "Console and app info" },
};

// Text for info rows, rebuilt on every draw.
static char g_ip[64], g_mac[32], g_conn[80], g_sb[64], g_temp[24], g_up[48], g_gh[96];
static char g_tracker[96], g_logs[64], g_since[96], g_read[128], g_hidden[48], g_sys_n[32], g_tool_n[32];
static char g_backup_desc[128], g_merged_n[32];
static char g_gwm_status[96], g_gwm_desc[220], g_gwm_gh_desc[160];

#define MERGE_MAX 64
static char g_mfrom[MERGE_MAX][32], g_minto[MERGE_MAX][32];
static int g_merge_n;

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
    snprintf(g_read, sizeof(g_read), "%d titles " DOT " %d sessions " DOT " %d trophy sets " DOT " %d user%s", installed,
             d->session_count, d->trophy_set_count, d->user_count, d->user_count == 1 ? "" : "s");
    int hidden = 0;
    for (int i = 0; i < d->game_count; i++)
        hidden += d->games[i].hidden;
    snprintf(g_hidden, sizeof(g_hidden), "Show %d", hidden);
    if (a->set.cat == CAT_ABOUT)
    {
        // Asked fresh only while About is shown: the network can change.
        sl_sysinfo si;
        sl_plat_sysinfo(&si);
        snprintf(g_ip, sizeof(g_ip), "%s", si.ip[0] ? si.ip : "Not connected");
        snprintf(g_mac, sizeof(g_mac), "%s", si.mac[0] ? si.mac : "Unknown");
        snprintf(g_conn, sizeof(g_conn), "%s", si.connection[0] ? si.connection : "Unknown");
        snprintf(g_sb, sizeof(g_sb), "%s", si.southbridge[0] ? si.southbridge : "Unknown");
        if (si.cpu_temp > 0)
            snprintf(g_temp, sizeof(g_temp), "%d \xC2\xB0" "C", si.cpu_temp);
        else
            snprintf(g_temp, sizeof(g_temp), "Unknown");
        if (si.uptime >= 0)
        {
            long h = si.uptime / 3600, m = si.uptime / 60 % 60;
            if (h >= 24)
                snprintf(g_up, sizeof(g_up), "%ld d %ld h %ld min", h / 24, h % 24, m);
            else
                snprintf(g_up, sizeof(g_up), "%ld h %ld min", h, m);
        }
        else
            snprintf(g_up, sizeof(g_up), "Unknown");
        char ver[48];
        sl_plat_goldhen_version(ver, sizeof(ver));
        snprintf(g_gh, sizeof(g_gh), "%s " DOT " %d games with play stats", ver[0] ? ver : "GoldHEN", d->goldhen_titles);
    }
    int nsys = 0, ntool = 0;
    for (int i = 0; i < d->game_count; i++)
    {
        nsys += d->games[i].kind == K_SYSTEM;
        ntool += d->games[i].kind == K_TOOL;
    }
    long last = sl_store_last_backup();
    if (last)
    {
        char when[48];
        sl_date_label(last, when, sizeof(when));
        snprintf(g_backup_desc, sizeof(g_backup_desc), "Made when sleepless opens " DOT " last backup %s", when);
    }
    else
        snprintf(g_backup_desc, sizeof(g_backup_desc), "Made when sleepless opens and a USB drive is plugged in");
    g_merge_n = sl_store_merges(g_mfrom, g_minto, MERGE_MAX);
    snprintf(g_merged_n, sizeof(g_merged_n), "Undo (%d)", g_merge_n);
    snprintf(g_sys_n, sizeof(g_sys_n), "Edit (%d)", nsys);
    snprintf(g_tool_n, sizeof(g_tool_n), "Edit (%d)", ntool);

    sl_gwm_state gs;
    sl_gwm_state_get(&gs);
    if (gs.job == GWM_SYNCING)
        snprintf(g_gwm_status, sizeof(g_gwm_status), "Syncing...");
    else if (gs.job == GWM_PAIRING)
        snprintf(g_gwm_status, sizeof(g_gwm_status), "Linking...");
    else if (!gs.linked)
        snprintf(g_gwm_status, sizeof(g_gwm_status), "Not linked");
    else if (gs.last_sync)
    {
        char when[48];
        sl_date_time_label(gs.last_sync, a->set.s[SS_CLOCK] == 1, when, sizeof(when));
        snprintf(g_gwm_status, sizeof(g_gwm_status), "Linked " DOT " synced %s", when);
    }
    else
        snprintf(g_gwm_status, sizeof(g_gwm_status), "Linked " DOT " not synced yet");
    if (gs.message[0])
        snprintf(g_gwm_desc, sizeof(g_gwm_desc), "%s", gs.message);
    else if (gs.linked && gs.profile_url[0])
        snprintf(g_gwm_desc, sizeof(g_gwm_desc), "Profile: %s", gs.profile_url);
    else if (gs.linked)
        snprintf(g_gwm_desc, sizeof(g_gwm_desc), "Sessions go to gowithme.club when sleepless opens");
    else
        snprintf(g_gwm_desc, sizeof(g_gwm_desc), "Puts your PS4 play next to your PS5, Switch, Steam and Xbox play");
    char owner[40] = "";
    uint32_t oid = sl_gwm_owner() ? sl_gwm_owner() : d->initial_user;
    for (int i = 0; i < d->user_count; i++)
        if (d->users[i].id == oid)
            snprintf(owner, sizeof(owner), "%s", d->users[i].name);
    snprintf(g_gwm_gh_desc, sizeof(g_gwm_gh_desc), "GoldHEN counts all users together; it is sent as %s's",
             owner[0] ? owner : "the linking user");
}

static int first_control(const sl_app *a);

// ---------------------------------------------------------------------------
// Editing the system apps and homebrew tools lists

static int g_cand[SL_MAX_GAMES], g_cand_n, g_cand_list;

static int cand_group(const sl_game *g, int list)
{
    if (list == 1)
        return g->kind_default == K_SYSTEM ? 0 : 1;
    return g->homebrew ? 0 : 1;
}

static int cmp_cand(const void *x, const void *y)
{
    const sl_data *d = sl_data_get();
    const sl_game *a = &d->games[*(const int *)x], *b = &d->games[*(const int *)y];
    int ga = cand_group(a, g_cand_list), gb = cand_group(b, g_cand_list);
    if (ga != gb)
        return ga - gb;
    int c = strcmp(a->name, b->name);
    return c ? c : strcmp(a->id, b->id);
}

// Installed titles that can go in the list, in a fixed order: likely ones
// first (stock apps, or homebrew), then the rest by name.
static int build_cands(int list)
{
    const sl_data *d = sl_data_get();
    g_cand_n = 0;
    g_cand_list = list;
    for (int i = 0; i < d->game_count; i++)
    {
        const sl_game *g = &d->games[i];
        if (g->where == W_UNINSTALLED || g->where == W_RETROARCH || g->hidden)
            continue;
        if (g->kind == (list == 1 ? K_TOOL : K_SYSTEM))
            continue;   // in the other list
        g_cand[g_cand_n++] = i;
    }
    qsort(g_cand, (size_t)g_cand_n, sizeof(int), cmp_cand);
    return g_cand_n;
}

// Merged duplicates: each row is one merge, Cross undoes it.
static void merge_names(int k, char *from, int fn, char *into, int in)
{
    const sl_data *d = sl_data_get();
    if (!sl_store_title_name(g_mfrom[k], from, fn))
        snprintf(from, (size_t)fn, "%s", g_mfrom[k]);
    int j = sl_data_find_game(d, g_minto[k]);
    if (j >= 0)
        snprintf(into, (size_t)in, "%s", d->games[j].name);
    else if (!sl_store_title_name(g_minto[k], into, in))
        snprintf(into, (size_t)in, "%s", g_minto[k]);
}

static void draw_merge_panel(sl_app *a, sl_ui *ui)
{
    sl_canvas *c = ui->c;
    int n = g_merge_n = sl_store_merges(g_mfrom, g_minto, MERGE_MAX);
    if (a->set.list_scroll > n - LIST_VISIBLE)
        a->set.list_scroll = n > LIST_VISIBLE ? n - LIST_VISIBLE : 0;
    if (a->set.list_scroll < 0)
        a->set.list_scroll = 0;
    sl_draw_dim(c, SL_RGBA(3, 8, 20, 140));
    sl_glow_rrect(c, 1260, -100, 800, 1280, 0, 80, SL_RGBA(0, 0, 0, 115));
    sl_fill_rect(c, 1260, 0, 660, 1080, SL_RGB(11, 23, 48));
    sl_ui_reset_hits(ui);
    sl_draw_text(c, SL_FONT_REGULAR, 16, 1300, 48, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, "Data");
    sl_draw_text(c, SL_FONT_LIGHT, 32, 1300, 78, SL_ALIGN_LEFT, SL_C_TEXT, "Merged games");
    sl_draw_text_wrap(c, SL_FONT_REGULAR, 15, 1300, 130, 580, 21, SL_C_TEXT_MUTED,
                      "Each duplicate counts as part of the game it was merged into. Press Cross to undo a merge: "
                      "the duplicate comes back with its own sessions.");
    for (int i = a->set.list_scroll, row = 0; i < n && row < LIST_VISIBLE; i++, row++)
    {
        float y = 196 + row * 78;
        int id = ID_LIST0 + row;
        if (sl_ui_is_focus(ui, id))
        {
            sl_fill_rrect(c, 1290, y, 600, 70, 16, SL_C_RAISED);
            sl_draw_focus(c, 1290, y, 600, 70, 16, 2);
        }
        char from[128], into[128], sub[200];
        merge_names(i, from, sizeof(from), into, sizeof(into));
        sl_draw_text_fit(c, SL_FONT_SEMIBOLD, 18, 1310, y + 12, 560, SL_C_TEXT, into);
        if (strcmp(from, g_mfrom[i]) == 0)
            snprintf(sub, sizeof(sub), "Merged in: %s", from);
        else
            snprintf(sub, sizeof(sub), "Merged in: %s (%s)", from, g_mfrom[i]);
        sl_draw_text_fit(c, SL_FONT_REGULAR, 14, 1310, y + 40, 560, SL_C_TEXT_MUTED, sub);
        sl_ui_add(ui, id, 1290, y, 600, 70);
    }
    if (!n)
        sl_draw_text(c, SL_FONT_REGULAR, 17, 1300, 200, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, "No merged games.");
    if (n > LIST_VISIBLE)
    {
        char t[48];
        snprintf(t, sizeof(t), "%d to %d of %d", a->set.list_scroll + 1,
                 a->set.list_scroll + LIST_VISIBLE < n ? a->set.list_scroll + LIST_VISIBLE : n, n);
        sl_draw_text(c, SL_FONT_REGULAR, 15, 1890, 1000, SL_ALIGN_RIGHT, SL_C_TEXT_MUTED, t);
    }
    sl_w_chip(ui, ID_LIST_CLOSE, 1290, 992, 105, 40, SL_GLYPH_CIRCLE, "Close", 16);
}

// The gowithme.club link panel: the code, a QR code for phones, and what
// happens next. The code is asked for on a thread of its own (gowithme.c);
// this only shows the state.
static void draw_gwm_panel(sl_app *a, sl_ui *ui)
{
    (void)a;
    sl_canvas *c = ui->c;
    sl_gwm_state gs;
    sl_gwm_state_get(&gs);
    sl_draw_dim(c, SL_RGBA(3, 8, 20, 140));
    sl_glow_rrect(c, 1260, -100, 800, 1280, 0, 80, SL_RGBA(0, 0, 0, 115));
    sl_fill_rect(c, 1260, 0, 660, 1080, SL_RGB(11, 23, 48));
    sl_ui_reset_hits(ui);
    sl_draw_text(c, SL_FONT_REGULAR, 16, 1300, 48, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, "gowithme.club");
    sl_draw_text(c, SL_FONT_LIGHT, 32, 1300, 78, SL_ALIGN_LEFT, SL_C_TEXT, "Link this PS4");
    char t[300];
    float y = 136;
    if (gs.linked)
    {
        sl_draw_text(c, SL_FONT_SEMIBOLD, 26, 1300, y, SL_ALIGN_LEFT, SL_C_TEXT, "Linked!");
        y += 50;
        y += 24 * sl_draw_text_wrap(c, SL_FONT_REGULAR, 17, 1300, y, 580, 24, SL_C_TEXT_SOFT,
                                    gs.job == GWM_SYNCING ? "Your sessions are being sent now. This panel can be closed."
                                    : gs.message[0]       ? gs.message
                                                          : "This PS4 is linked to your profile.");
        y += 20;
        if (gs.profile_url[0])
            sl_draw_text_fit(c, SL_FONT_REGULAR, 16, 1300, y, 580, SL_C_TEXT_MUTED, gs.profile_url);
    }
    else
    {
        snprintf(t, sizeof(t),
                 "On your phone, scan the QR code, or go to %s and enter the code. Sign in with Google, Telegram or "
                 "Discord: a free account is made the first time.",
                 sl_gwm_pair_page());
        y += 22 * sl_draw_text_wrap(c, SL_FONT_REGULAR, 16, 1300, y, 580, 22, SL_C_TEXT_SOFT, t);
        y += 26;
        if (gs.code[0])
        {
            snprintf(t, sizeof(t), "%.3s %.3s", gs.code, gs.code + 3);
            sl_draw_text(c, SL_FONT_SEMIBOLD, 72, 1590, y, SL_ALIGN_CENTER, SL_C_TEXT, t);
            y += 110;
            // QR code: https://<page>?code=123456, dark modules on white.
            static uint8_t qr[qrcodegen_BUFFER_LEN_FOR_VERSION(6)], tmp[qrcodegen_BUFFER_LEN_FOR_VERSION(6)];
            char url[160];
            snprintf(url, sizeof(url), "https://%s?code=%s", sl_gwm_pair_page(), gs.code);
            if (qrcodegen_encodeText(url, tmp, qr, qrcodegen_Ecc_MEDIUM, 1, 6, qrcodegen_Mask_AUTO, true))
            {
                int n = qrcodegen_getSize(qr), quiet = 3, box = 330;
                int m = box / (n + 2 * quiet), size = m * (n + 2 * quiet);
                int x0 = 1590 - size / 2, y0 = (int)y;
                sl_fill_rect(c, x0, y0, size, size, SL_RGB(255, 255, 255));
                for (int yy = 0; yy < n; yy++)
                    for (int xx = 0; xx < n; xx++)
                        if (qrcodegen_getModule(qr, xx, yy))
                            sl_fill_rect(c, x0 + (quiet + xx) * m, y0 + (quiet + yy) * m, m, m, SL_RGB(0, 0, 0));
                y += size + 24;
            }
            long left = gs.code_expires - (long)time(NULL);
            if (left < 0)
                left = 0;
            snprintf(t, sizeof(t), "Waiting for the code " DOT " a new one comes in %ld:%02ld", left / 60, left % 60);
            sl_draw_text(c, SL_FONT_REGULAR, 16, 1590, y, SL_ALIGN_CENTER, SL_C_TEXT_MUTED, t);
            y += 40;
        }
        else if (gs.job == GWM_PAIRING && !gs.message[0])
        {
            sl_draw_text(c, SL_FONT_REGULAR, 18, 1300, y, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, "Asking gowithme.club for a code...");
            y += 40;
        }
        if (gs.message[0])
            sl_draw_text_wrap(c, SL_FONT_REGULAR, 16, 1300, y, 580, 22, gs.error ? SL_RGB(240, 160, 168) : SL_C_TEXT_SOFT,
                              gs.message);
    }
    sl_w_chip(ui, ID_LIST_CLOSE, 1290, 992, 105, 40, SL_GLYPH_CIRCLE, "Close", 16);
}

static void draw_list_panel(sl_app *a, sl_ui *ui)
{
    if (a->set.list == 4)
    {
        draw_gwm_panel(a, ui);
        return;
    }
    if (a->set.list == 3)
    {
        draw_merge_panel(a, ui);
        return;
    }
    sl_canvas *c = ui->c;
    const sl_data *d = sl_data_get();
    int list = a->set.list;
    sl_kind in_kind = list == 1 ? K_SYSTEM : K_TOOL;
    int n = build_cands(list);
    if (a->set.list_scroll > n - LIST_VISIBLE)
        a->set.list_scroll = n > LIST_VISIBLE ? n - LIST_VISIBLE : 0;
    if (a->set.list_scroll < 0)
        a->set.list_scroll = 0;

    sl_draw_dim(c, SL_RGBA(3, 8, 20, 140));
    sl_glow_rrect(c, 1260, -100, 800, 1280, 0, 80, SL_RGBA(0, 0, 0, 115));
    sl_fill_rect(c, 1260, 0, 660, 1080, SL_RGB(11, 23, 48));
    sl_ui_reset_hits(ui);
    sl_draw_text(c, SL_FONT_REGULAR, 16, 1300, 48, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, "Filters");
    sl_draw_text(c, SL_FONT_LIGHT, 32, 1300, 78, SL_ALIGN_LEFT, SL_C_TEXT, list == 1 ? "System apps" : "Homebrew tools");
    sl_draw_text_wrap(c, SL_FONT_REGULAR, 15, 1300, 130, 580, 21, SL_C_TEXT_MUTED,
                      list == 1 ? "Ticked apps are hidden by \"Hide system apps\" and left out of exports. "
                                  "Press Cross to add or remove one."
                                : "Ticked apps are hidden by \"Hide tools\" and left out of exports. Add new tools "
                                  "here after you install them. Press Cross to add or remove one.");
    for (int i = a->set.list_scroll, row = 0; i < n && row < LIST_VISIBLE; i++, row++)
    {
        const sl_game *g = &d->games[g_cand[i]];
        float y = 196 + row * 78;
        int id = ID_LIST0 + row, on = g->kind == in_kind;
        if (sl_ui_is_focus(ui, id))
        {
            sl_fill_rrect(c, 1290, y, 600, 70, 16, SL_C_RAISED);
            sl_draw_focus(c, 1290, y, 600, 70, 16, 2);
        }
        if (on)
        {
            sl_fill_rrect(c, 1306, y + 21, 28, 28, 9, SL_C_FOCUS);
            sl_draw_icon(c, "M5 12l5 5 9-10", 1312, y + 27, 16, 24, 3, SL_C_TEXT_ON_LIGHT);
        }
        else
            sl_stroke_rrect(c, 1306, y + 21, 28, 28, 9, 2, SL_C_R1_BORDER);
        int tx = 1348;
        if (a->set.t[ST_ICONS])
        {
            sl_draw_game_icon2(c, g, 1348, y + 13, 44, SL_RADIUS_ICON, 16);
            tx = 1404;
        }
        sl_draw_text_fit(c, SL_FONT_SEMIBOLD, 18, tx, y + 12, 1870 - tx, SL_C_TEXT, g->name);
        char sub[96];
        snprintf(sub, sizeof(sub), "%s%s", g->id,
                 g->kind != g->kind_default ? " " DOT " changed by you" : "");
        sl_draw_text_fit(c, SL_FONT_REGULAR, 14, tx, y + 40, 1870 - tx, SL_C_TEXT_MUTED, sub);
        sl_ui_add(ui, id, 1290, y, 600, 70);
    }
    if (!n)
        sl_draw_text(c, SL_FONT_REGULAR, 17, 1300, 200, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, "No installed apps to show.");
    if (n > LIST_VISIBLE)
    {
        char t[48];
        snprintf(t, sizeof(t), "%d to %d of %d", a->set.list_scroll + 1,
                 a->set.list_scroll + LIST_VISIBLE < n ? a->set.list_scroll + LIST_VISIBLE : n, n);
        sl_draw_text(c, SL_FONT_REGULAR, 15, 1890, 1000, SL_ALIGN_RIGHT, SL_C_TEXT_MUTED, t);
    }
    sl_w_chip(ui, ID_LIST_CLOSE, 1290, 992, 105, 40, SL_GLYPH_CIRCLE, "Close", 16);
}

static int list_input(sl_app *a, sl_ui *ui, sl_input in)
{
    if (a->set.list == 4)
    {
        // Only Close here. Closing while a code is shown stops asking for it.
        if (in == SL_IN_CIRCLE || in == SL_IN_TRIANGLE || in == SL_IN_CROSS)
        {
            sl_gwm_state gs;
            sl_gwm_state_get(&gs);
            if (gs.job == GWM_PAIRING)
                sl_gwm_pair_cancel();
            a->set.list = 0;
            ui->focus = first_control(a);
        }
        else
            ui->focus = ID_LIST_CLOSE;
        return 1;
    }
    const sl_data *d = sl_data_get();
    int merges = a->set.list == 3;
    int n = merges ? (g_merge_n = sl_store_merges(g_mfrom, g_minto, MERGE_MAX)) : build_cands(a->set.list), f = ui->focus;
    if (in == SL_IN_CIRCLE || in == SL_IN_TRIANGLE || (in == SL_IN_CROSS && f == ID_LIST_CLOSE))
    {
        a->set.list = 0;
        ui->focus = a->set.list_return;
        return 1;
    }
    if (f >= ID_LIST0 && f < ID_LIST0 + LIST_VISIBLE)
    {
        int i = a->set.list_scroll + f - ID_LIST0;
        if (in == SL_IN_OPTIONS)
        {
            // Start the highlighted app, as in the Library.
            if (!merges && i >= 0 && i < n)
                sl_start_game(a, g_cand[i]);
            return 1;
        }
        if (in == SL_IN_DOWN)
        {
            if (i + 1 >= n)
                ui->focus = ID_LIST_CLOSE;
            else if (f - ID_LIST0 + 1 >= LIST_VISIBLE)
                a->set.list_scroll++;
            else
                ui->focus = f + 1;
            return 1;
        }
        if (in == SL_IN_UP)
        {
            if (f > ID_LIST0)
                ui->focus = f - 1;
            else if (a->set.list_scroll > 0)
                a->set.list_scroll--;
            return 1;
        }
        if (in == SL_IN_CROSS && i >= 0 && i < n && merges)
        {
            char from[128], into[128];
            merge_names(i, from, sizeof(from), into, sizeof(into));
            if (sl_store_set_merge(g_mfrom[i], "") == 0)
            {
                sl_app_reload(a);
                snprintf(a->set.note, sizeof(a->set.note), "%s is a separate game again.", from);
                if (sl_store_merges(g_mfrom, g_minto, MERGE_MAX) == 0)
                {
                    // Nothing left to undo: the row turns into "None".
                    a->set.list = 0;
                    ui->focus = first_control(a);
                }
                else if (i >= n - 1 && f > ID_LIST0)
                    ui->focus = f - 1;
            }
            else
                snprintf(a->set.note, sizeof(a->set.note), "Could not save the change to %s.", sl_store_dir());
            return 1;
        }
        if (in == SL_IN_CROSS && i >= 0 && i < n)
        {
            sl_game *g = (sl_game *)&d->games[g_cand[i]];
            sl_kind in_kind = a->set.list == 1 ? K_SYSTEM : K_TOOL;
            // Out of the list it goes back to what sleepless guessed, or to
            // the games when the guess was this list.
            sl_kind next = g->kind != in_kind ? in_kind : g->kind_default != in_kind ? g->kind_default : K_GAME;
            if (sl_store_set_kind(g->id, (int)next) == 0)
                g->kind = next;
            else
                snprintf(a->set.note, sizeof(a->set.note), "Could not save the change to %s.", sl_store_dir());
            return 1;
        }
        return 1;
    }
    if (f == ID_LIST_CLOSE)
    {
        if (in == SL_IN_UP && n)
        {
            int last = n - 1 - a->set.list_scroll;
            ui->focus = ID_LIST0 + (last < LIST_VISIBLE ? last : LIST_VISIBLE - 1);
        }
        return 1;
    }
    ui->focus = n ? ID_LIST0 : ID_LIST_CLOSE;
    return 1;
}

static int rows_of(const sl_app *a, int cat, row *r)
{
    (void)a;
    const sl_data *d = sl_data_get();
    static const row tracking[] = {
        TOG(ST_PER_USER, "Track each user separately", "Keep playtime apart for every PS4 user"),
        SEL(SS_MIN_LEN, "Ignore short sessions", "Leave out launches shorter than this"),
        TOG(ST_NOTIFY, "Notify when tracking starts", "Shows \"sleepless is tracking\" when a game opens"),
        SEL(SS_NOTIFY_NAME, "Name in the notification", "The game's name, or its title ID like CUSA12345"),
        TOG(ST_GOLDHEN, "Show GoldHEN's older playtime", "Off: only time the sleepless tracker recorded is shown anywhere"),
        TOG(ST_HIDE_SYS, "Hide system apps", "Leave stock apps like Media Player out of the Library"),
        ACT(A_LIST_SYS, "System apps list", "Choose which apps count as stock system apps", g_sys_n, 0),
        TOG(ST_HIDE_TOOLS, "Hide homebrew tools", "Leave tools like Apollo or PS4-Xplorer out of the Library"),
        ACT(A_LIST_TOOLS, "Homebrew tools list", "Add tools here as you install them", g_tool_n, 0),
    };
    const row display[] = {
        INF("Console name", "Taken from the PS4 system settings", d->console_name),
        SEL(SS_START, "Start on", "The tab that opens first"),
        SEL(SS_CLOCK, "Time format", "Used for times and dates"),
        SEL(SS_WEEK, "Weeks start on", "For the play calendar"),
        TOG(ST_MOTION, "Background waves", "Turn off for a plainer, darker screen"),
        TOG(ST_ICONS, "Game icons", "Show each game's cover (or its initials) next to it in lists"),
        TOG(ST_REGION, "Show game region", "Adds the region (Europe, US, Japan...) to the title ID in game details"),
    };
    const row retro[] = {
        TOG(ST_RETRO, "Include RetroArch games", "Read playtime from RetroArch's runtime logs"),
        INF("Runtime logs", "In RetroArch: Settings, Saving, \"Save Runtime Log (Per Core)\"", g_logs),
        ACT(A_SCAN, "Scan now", "Read RetroArch's logs and everything else again", "Scan", 0),
    };
    static const row exp[] = {
        SEL(SS_TARGET, "First choice", "Picks this site on the Export tab"),
        TOG(ST_LOG, "Include every play session", "Adds a sessions.csv file to each export"),
        INF("Folder on the USB drive", "A new dated folder for each export", "sleepless/date"),
    };
    const row tracker[] = {
        INF("Status", "Records when games start and stop", g_tracker),
        INF("How it starts", "It runs until the console restarts or turns off", "Open sleepless once after each restart"),
        ACT(A_RELOAD, "Read the console again", "Picks up games played since sleepless was opened", "Refresh", 0),
    };
    const row data[] = {
        ACT(A_BACKUP, "Back up to USB", "Copies sleepless's files to USB/sleepless/date-backup", "Back up", 0),
        { R_SELECT, "Automatic USB backups", g_backup_desc, SS_AUTO_BACKUP, NULL, 0 },
        ACT(A_RESTORE, "Restore from USB", "Brings back the newest backup or full export", "Restore", 0),
        ACT(A_UNHIDE, "Hidden games", "Games you hid from the Library", g_hidden, 0),
        ACT(A_MERGED, "Merged games", "Duplicates you merged in the Library. Press to undo one.", g_merged_n, 0),
        ACT(A_DELETE_ONE, "Delete one game's history", "Pick the game in the Library, then Triangle", "Choose game", 1),
        TOG(ST_DIAG, "Save diagnostics on start", "Copies a report to a USB drive each time sleepless opens"),
        ACT(A_DELETE_ALL, "Delete all history", "Remove all tracked playtime for every user", "Delete all", 1),
    };
    const row gwm_off[] = {
        INF("Status", g_gwm_desc, g_gwm_status),
        ACT(A_GWM_LINK, "Link this PS4", "Shows a code to enter on gowithme.club with your phone", "Link", 0),
        TOG(ST_GWM_GOLDHEN, "Include GoldHEN's older playtime", g_gwm_gh_desc),
        INF("What is sent", "Game IDs and names, session times, PS4 user names, console name, firmware, a hashed console ID", ""),
    };
    const row gwm_on[] = {
        INF("Status", g_gwm_desc, g_gwm_status),
        ACT(A_GWM_SYNC, "Sync now", "Sends the sessions played since the last sync", "Sync", 0),
        TOG(ST_GWM_AUTO, "Sync when sleepless opens", "Open sleepless after each restart and your profile stays up to date"),
        TOG(ST_GWM_GOLDHEN, "Include GoldHEN's older playtime", g_gwm_gh_desc),
        INF("What is sent", "Game IDs and names, session times, PS4 user names, console name, firmware, a hashed console ID", ""),
        ACT(A_GWM_UNLINK, "Unlink this PS4", "Forgets the key on this console. Remove it on gowithme.club too.", "Unlink", 1),
    };
    sl_gwm_state gs;
    sl_gwm_state_get(&gs);
    const row about[] = {
        INF("Console name", NULL, d->console_name),
        INF("System software", NULL, d->firmware[0] ? d->firmware : "Unknown"),
        INF("Southbridge", NULL, g_sb),
        INF("IP address", NULL, g_ip),
        INF("MAC address (connection in use)", NULL, g_mac),
        INF("Connection", NULL, g_conn),
        INF("CPU temperature", NULL, g_temp),
        INF("Time since the console started", NULL, g_up),
        INF("Homebrew enabler", NULL, g_gh),
        INF("sleepless", g_read, g_since),
    };
    const row *src;
    int n;
    switch (cat)
    {
    case 0: src = tracking; n = 9; break;
    case 1: src = display; n = 7; break;
    case 2: src = retro; n = 3; break;
    case 3: src = exp; n = 3; break;
    case 4: src = tracker; n = 3; break;
    case 5: src = data; n = 8; break;
    case CAT_GWM:
        if (gs.linked)
        {
            src = gwm_on;
            n = 6;
        }
        else
        {
            src = gwm_off;
            n = 4;
        }
        break;
    default: src = about; n = 10; break;
    }
    memcpy(r, src, sizeof(row) * (size_t)n);
    // An action without anything to do is shown as information.
    for (int i = 0; i < n; i++)
        if (r[i].kind == R_ACTION && r[i].key == A_UNHIDE && strcmp(g_hidden, "Show 0") == 0)
        {
            r[i].kind = R_INFO;
            r[i].value = "None";
        }
        else if (r[i].kind == R_ACTION && r[i].key == A_MERGED && g_merge_n == 0)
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
    for (int i = 0; i < CAT_COUNT; i++)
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
    if (a->set.note[0] && (y > 942 - a->set.scroll ? y : 942 - a->set.scroll) + 45 > ROWS_BOT + 10)
    {
        // Below the visible rows: show it as a toast instead.
        sl_toast(a, "%s", a->set.note);
        a->set.note[0] = 0;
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
    static const sl_glyph lg[] = { SL_GLYPH_CROSS, SL_GLYPH_CIRCLE, SL_GLYPH_OPTIONS };
    static const char *const list_labels[] = { "Add or remove", "Close", "Start" };
    static const char *const merge_labels[] = { "Undo merge", "Close" };
    static const sl_glyph cg[] = { SL_GLYPH_CIRCLE };
    static const char *const close_labels[] = { "Close" };
    if (a->set.list == 4)
        sl_app_hints(c, cg, close_labels, 1);
    else if (a->set.list == 3)
        sl_app_hints(c, g, merge_labels, 2);
    else if (a->set.list)
        sl_app_hints(c, lg, list_labels, ui->focus >= ID_LIST0 && ui->focus < ID_LIST0 + LIST_VISIBLE ? 3 : 2);
    else
        sl_app_hints(c, g, labels, 2);
    if (a->set.list)
        draw_list_panel(a, ui);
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
    case A_LIST_SYS:
    case A_LIST_TOOLS:
        a->set.list = w->key == A_LIST_SYS ? 1 : 2;
        a->set.list_scroll = 0;
        a->set.list_return = ui->focus;
        ui->focus = build_cands(a->set.list) ? ID_LIST0 : ID_LIST_CLOSE;
        break;
    case A_MERGED:
        a->set.list = 3;
        a->set.list_scroll = 0;
        a->set.list_return = ui->focus;
        ui->focus = sl_store_merges(g_mfrom, g_minto, MERGE_MAX) ? ID_LIST0 : ID_LIST_CLOSE;
        break;
    case A_GWM_LINK:
    {
        const sl_data *d = sl_data_get();
        if (d->demo)
        {
            snprintf(a->set.note, sizeof(a->set.note), "Linking works on the PS4 (or with SL_ROOT set in the preview).");
            break;
        }
        sl_gwm_pair_start(d, d->initial_user);
        a->set.list = 4;
        a->set.list_scroll = 0;
        a->set.list_return = ui->focus;
        ui->focus = ID_LIST_CLOSE;
        break;
    }
    case A_GWM_SYNC:
        if (sl_gwm_sync(sl_data_get(), a->set.t[ST_GWM_GOLDHEN]) != 0)
            snprintf(a->set.note, sizeof(a->set.note), "A sync is already running.");
        break;
    case A_GWM_UNLINK:
        sl_confirm_open(a, ui, CONFIRM_GWM_UNLINK, 0, "Unlink this PS4?",
                        "sleepless stops sending play to gowithme.club and forgets this console's key. What was sent "
                        "stays on your profile. To remove the console there too, open your gowithme.club settings.",
                        "Unlink");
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

void sl_settings_confirmed(sl_app *a, sl_ui *ui, int action, int arg)
{
    (void)ui;
    (void)arg;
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
    else if (action == CONFIRM_GWM_UNLINK)
    {
        sl_gwm_unlink();
        ui->focus = first_control(a);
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
            sl_app_save_settings(a);   // the tracker's notification files follow the restored settings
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
    if (a->set.list)
        return list_input(a, ui, in);
    int f = ui->focus;
    row r[10];
    int n = rows_of(a, a->set.cat, r);

    // Categories: moving picks the category, as in the Library's game list.
    if (f >= ID_CAT0 && f < ID_CAT0 + CAT_COUNT)
    {
        int i = f - ID_CAT0;
        if ((in == SL_IN_UP && i > 0) || (in == SL_IN_DOWN && i < CAT_COUNT - 1))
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
