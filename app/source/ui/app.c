// The interface as a whole: top bar, tab switching, dropdown menus and input
// routing to the open screen. See app.h.

#include "app.h"
#include "gowithme.h"
#include "icons.h"
#include "chrome.h"
#include "font.h"
#include "platform.h"
#include "store.h"
#include "theme.h"

#include <stdarg.h>
#include <time.h>
#include <stdio.h>
#include <string.h>

static const char *const k_tab_names[TAB_COUNT] = {
    "Library", "Activity", "Trophies", "Storage", "Export", "Settings"
};

const char *const sl_status_names[SL_STATUS_COUNT] = { "Playing", "Completed", "Shelved", "Abandoned", "Backlog" };

// Saved settings, by name, so new ones can be added without breaking old files.
static const char *const k_toggle_keys[ST_TOGGLE_COUNT] = {
    "per_user", "goldhen_time", "hide_system_apps", "background_waves", "retroarch", "export_sessions", "game_icons",
    "hide_homebrew_tools", "notify_on_start", "diagnostics_usb", "show_region", "gowithme_auto", "gowithme_goldhen",
};
static const int k_toggle_default[ST_TOGGLE_COUNT] = { 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 1, 1, 1 };
static const char *const k_select_keys[SS_SELECT_COUNT] = {
    "ignore_short", "start_tab", "clock", "week_start", "export_first", "notify_title_id", "auto_backup",
};
static const int k_select_default[SS_SELECT_COUNT] = { 1, 0, 0, 0, 0, 0, 0 };
static const int k_select_count[SS_SELECT_COUNT] = { 4, 4, 2, 2, 3, 2, 6 };
static const int k_min_secs[4] = { 0, 60, 120, 300 };

static void apply_options(const sl_app *app)
{
    sl_data_set_options(k_min_secs[app->set.s[SS_MIN_LEN]], app->set.t[ST_GOLDHEN]);
}

static void flag_file(const char *name, int on)
{
    char p[360];
    snprintf(p, sizeof(p), "%s/%s", sl_store_dir(), name);
    if (!on)
        remove(p);
    else
    {
        FILE *f = fopen(p, "w");
        if (f)
            fclose(f);
    }
}

void sl_app_save_settings(sl_app *app)
{
    sl_store_settings_begin();
    for (int i = 0; i < ST_TOGGLE_COUNT; i++)
        sl_store_settings_put(k_toggle_keys[i], app->set.t[i]);
    for (int i = 0; i < SS_SELECT_COUNT; i++)
        sl_store_settings_put(k_select_keys[i], app->set.s[i]);
    const sl_data *d = sl_data_get();
    // The profile is kept by user id, so it survives users being added.
    sl_store_settings_put("profile_user", app->profile < d->user_count ? (int)d->users[app->profile].id : 0);
    sl_store_settings_put("library_sort", app->lib.sort);
    sl_store_settings_put("activity_show", app->act.type);
    sl_store_settings_put("storage_chart", app->sto.chart);
    for (int i = 0; i < 4; i++)
    {
        char key[32];
        snprintf(key, sizeof(key), "export_target_%d", i);
        sl_store_settings_put(key, app->exp.target[i]);
        snprintf(key, sizeof(key), "export_option_%d", i);
        sl_store_settings_put(key, app->exp.opt[i]);
    }
    if (sl_store_settings_end() != 0)
        sl_toast(app, "Settings could not be saved to %s", sl_store_dir());
    // The tracker checks for these files before showing "sleepless is
    // tracking": no_notify turns it off, notify_id shows the title id
    // instead of the game's name.
    flag_file("no_notify", !app->set.t[ST_NOTIFY]);
    flag_file("notify_id", app->set.s[SS_NOTIFY_NAME] == 1);
}

int sl_app_profile_ok(const sl_app *app, int profile)
{
    int all = sl_profile_all();
    if (profile == all)
        return 1;
    return app->set.t[ST_PER_USER] && profile >= 0 && profile < all;
}

static void clamp_state(sl_app *app)
{
    const sl_data *d = sl_data_get();
    if (!sl_app_profile_ok(app, app->profile))
        app->profile = sl_profile_all();
    if (app->lib.sel >= d->game_count)
        app->lib.sel = -1;
    if (app->lib.hi < 0 || app->lib.hi >= SL_DAYS)
        app->lib.hi = SL_DAYS - 1;
}

void sl_app_reload(sl_app *app)
{
    // Keep the selected game by title id across the reload.
    char sel[32] = "";
    const sl_data *d = sl_data_get();
    if (app->lib.sel >= 0 && app->lib.sel < d->game_count)
        snprintf(sel, sizeof(sel), "%s", d->games[app->lib.sel].id);
    uint32_t user = app->profile < d->user_count ? d->users[app->profile].id : 0;
    apply_options(app);
    sl_data_reload();
    sl_icons_forget();
    d = sl_data_get();
    app->lib.sel = sel[0] ? sl_data_find_game(d, sel) : -1;
    app->profile = d->user_count;
    for (int i = 0; i < d->user_count; i++)
        if (d->users[i].id == user && user)
            app->profile = i;
    clamp_state(app);
}

void sl_app_init(sl_app *app, const char *version)
{
    memset(app, 0, sizeof(*app));
    app->version = version ? version : "";
    for (int i = 0; i < ST_TOGGLE_COUNT; i++)
        app->set.t[i] = sl_store_setting(k_toggle_keys[i], k_toggle_default[i]) ? 1 : 0;
    for (int i = 0; i < SS_SELECT_COUNT; i++)
    {
        int v = sl_store_setting(k_select_keys[i], k_select_default[i]);
        app->set.s[i] = v >= 0 && v < k_select_count[i] ? v : k_select_default[i];
    }
    apply_options(app);
    const sl_data *d = sl_data_get();
    // GoldHEN counts every user together, so on a console with several users
    // its older playtime is not sent to one person's profile unless asked.
    if (sl_store_setting("gowithme_goldhen", -1) < 0)
        app->set.t[ST_GWM_GOLDHEN] = d->user_count <= 1;

    app->tab = (sl_tab_id)app->set.s[SS_START];
    app->hour = 23;
    app->minute = 50;
    app->profile = sl_data_initial_profile();
    uint32_t saved = (uint32_t)sl_store_setting("profile_user", -1);
    if (saved != (uint32_t)-1)
    {
        app->profile = d->user_count;
        for (int i = 0; i < d->user_count; i++)
            if (d->users[i].id == saved && saved)
                app->profile = i;
    }

    app->lib.sel = -1;      // the first game in the list
    app->lib.hi = SL_DAYS - 1;
    app->lib.range = 14;
    app->lib.sort = sl_store_setting("library_sort", 0) % 3;
    app->act.type = sl_store_setting("activity_show", 0) % 5;
    app->sto.chart = sl_store_setting("storage_chart", 0) % 4;
    app->tro.range = 14;
    for (int i = 0; i < 4; i++)
    {
        char key[32];
        snprintf(key, sizeof(key), "export_target_%d", i);
        app->exp.target[i] = sl_store_setting(key, i == 0 || i == 3) ? 1 : 0;
        snprintf(key, sizeof(key), "export_option_%d", i);
        app->exp.opt[i] = sl_store_setting(key, i == 0 || i == 1 || i == 3) ? 1 : 0;
    }
    app->exp.opt[3] = app->set.t[ST_LOG];
    clamp_state(app);
}

// Days between automatic backups, by the "Automatic USB backups" choice:
// off, daily, weekly, every 2 weeks, monthly, every 3 months.
static const int k_backup_days[6] = { 0, 1, 7, 14, 30, 91 };

void sl_app_started(sl_app *app)
{
    sl_gwm_init();
    sl_gwm_state gs;
    sl_gwm_state_get(&gs);
    if (gs.linked && app->set.t[ST_GWM_AUTO])
        sl_gwm_sync(sl_data_get(), app->set.t[ST_GWM_GOLDHEN]);
    int every = k_backup_days[app->set.s[SS_AUTO_BACKUP] % 6];
    const sl_data *d = sl_data_get();
    if (!every || d->demo)
        return;
    // Counted in calendar days, so "daily" means once each day.
    long last = sl_store_last_backup();
    long today = sl_day_number(d->today);
    if (last > 0 && today - sl_day_number(last) < every)
        return;
    char why[200], folder[400];
    int n = sl_backup_write(why, sizeof(why), folder, sizeof(folder));
    if (n >= 0)
    {
        const char *shown = strstr(folder, "/sleepless/");
        sl_toast(app, "Automatic backup: %d file%s saved to USB%s.", n, n == 1 ? "" : "s", shown ? shown : "");
    }
    else if (!d->usb_path[0])
        sl_toast(app, "An automatic backup is due. Plug in a USB drive and open sleepless again.");
    else
        sl_toast(app, "Automatic backup failed: %s", why);
}

int sl_start_game(sl_app *a, int game)
{
    const sl_data *d = sl_data_get();
    if (game < 0 || game >= d->game_count)
        return 0;
    const sl_game *g = &d->games[game];
    if (g->where == W_UNINSTALLED)
    {
        sl_toast(a, "%s is not installed.", g->name);
        return 0;
    }
    if (g->where == W_RETROARCH)
    {
        sl_toast(a, "Open RetroArch to play %s.", g->name);
        return 0;
    }
    int rc = sl_plat_launch(g->id);
    if (rc != 0)
    {
        sl_toast(a, "The console did not start %s (error 0x%08x).", g->name, (unsigned)rc);
        return 0;
    }
    return 1;
}

int sl_app_tick(sl_app *app)
{
    int finished = 0, redraw = sl_gwm_tick(&finished);
    sl_gwm_state gs;
    if (finished)
    {
        sl_gwm_state_get(&gs);
        if (gs.just_linked && gs.linked && gs.job == GWM_IDLE)
            // Linked just now: send everything straight away.
            sl_gwm_sync(sl_data_get(), app->set.t[ST_GWM_GOLDHEN]);
        else if (gs.message[0] && !(app->tab == TAB_SETTINGS && app->set.list == 4))
            sl_toast(app, "gowithme.club: %s", gs.message);
        redraw = 1;
    }
    // The link panel counts down the code's minutes and seconds.
    static long last_second;
    long now = (long)time(NULL);
    if (app->tab == TAB_SETTINGS && app->set.list == 4 && now != last_second)
    {
        last_second = now;
        redraw = 1;
    }
    return redraw;
}

void sl_toast(sl_app *app, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(app->toast, sizeof(app->toast), fmt, ap);
    va_end(ap);
}

void sl_app_clock(const sl_app *app, long t, char *out, int n)
{
    sl_clock_label(t, app->set.s[SS_CLOCK] == 1, out, n);
}

// ---------------------------------------------------------------------------
// Shared drawing

void sl_app_page_title(sl_canvas *c, const char *title, const char *subtitle)
{
    sl_draw_text(c, SL_FONT_LIGHT, 46, SL_MARGIN_X, 104, SL_ALIGN_LEFT, SL_C_TEXT, title);
    sl_draw_text(c, SL_FONT_REGULAR, 16, SL_MARGIN_X, 171, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, subtitle);
}

void sl_app_hints(sl_canvas *c, const sl_glyph *g, const char *const *labels, int n)
{
    int x = SL_MARGIN_X;
    for (int i = 0; i < n; i++)
    {
        sl_draw_glyph(c, g[i], x, 1033);
        // Pill-shaped buttons (R1, OPTIONS) are wider than the round ones.
        int gw = g[i] == SL_GLYPH_R1 || g[i] == SL_GLYPH_OPTIONS ? 38 : 30;
        int w = sl_draw_text(c, SL_FONT_REGULAR, 15, x + gw, 1034, SL_ALIGN_LEFT, SL_C_TEXT_SOFT, labels[i]);
        x += gw + w + 28;
    }
}

void sl_draw_game_icon2(sl_canvas *c, const sl_game *g, float x, float y, float size, float radius, int font_px)
{
    if (sl_draw_cover(c, g, x, y, size, radius))
        return;
    if (g->alt_id[0])
    {
        // A merged duplicate's cover, when this game has none.
        static sl_game alt;
        alt = *g;
        memcpy(alt.id, g->alt_id, sizeof(alt.id));
        alt.alt_id[0] = 0;
        alt.where = W_INTERNAL;
        if (sl_draw_cover(c, &alt, x, y, size, radius))
            return;
    }
    char ini[8];
    unsigned bg, fg;
    sl_game_icon_colors(g->name, ini, sizeof(ini), &bg, &fg);
    sl_fill_rrect(c, x, y, size, size, radius, SL_HEX(bg));
    int lh = sl_line_height(SL_FONT_BOLD, font_px);
    sl_draw_text_ls(c, SL_FONT_BOLD, font_px, x + size * 0.5f, y + (size - lh) / 2, SL_ALIGN_CENTER,
                    font_px * 0.02f, SL_HEX(fg), ini);
}

static void draw_top_bar(sl_app *app, sl_ui *ui)
{
    sl_canvas *c = ui->c;
    sl_fill_rrect(c, 56 + 3,  39 + 14, 7, 17, 3, SL_C_LOGO_DIM);
    sl_fill_rrect(c, 56 + 13, 39 + 4,  7, 27, 3, SL_C_LOGO_BRIGHT);
    sl_fill_rrect(c, 56 + 23, 39 + 10, 7, 21, 3, SL_C_LOGO_DIM);
    sl_draw_text(c, SL_FONT_LOGO, 28, 102, 40, SL_ALIGN_LEFT, SL_C_TEXT, "sleepless");

    int x = 276;
    for (int i = 0; i < TAB_COUNT; i++)
    {
        int active = i == (int)app->tab, focus = sl_ui_is_focus(ui, ID_TAB0 + i);
        sl_font_id font = active ? SL_FONT_SEMIBOLD : SL_FONT_REGULAR;
        int w = sl_text_width(font, 17, k_tab_names[i]) + 44;
        uint32_t fg = SL_C_TEXT_SOFT;
        if (active)
        {
            sl_fill_rrect(c, x, 34, w, 44, 22, SL_C_TAB_ACTIVE_BG);
            fg = SL_C_TEXT_ON_LIGHT;
        }
        else if (focus)
        {
            sl_fill_rrect(c, x, 34, w, 44, 22, SL_C_HINT_DISC);
            fg = SL_C_TEXT_BRIGHT;
        }
        if (focus)
            sl_draw_focus(c, x - 3, 31, w + 6, 50, 25, 2);
        sl_draw_text(c, font, 17, x + 22, 44, SL_ALIGN_LEFT, fg, k_tab_names[i]);
        sl_ui_add(ui, ID_TAB0 + i, x, 34, w, 44);
        x += w + 6;
    }

    // Clock and the user picker
    char clock[16];
    if (app->set.s[SS_CLOCK] == 1)
        snprintf(clock, sizeof(clock), "%d:%02d %s", (app->hour + 11) % 12 + 1, app->minute, app->hour < 12 ? "AM" : "PM");
    else
        snprintf(clock, sizeof(clock), "%02d:%02d", app->hour, app->minute);
    int clock_w = sl_draw_text(c, SL_FONT_LIGHT, 22, SL_SCREEN_W - SL_MARGIN_X, 40, SL_ALIGN_RIGHT, SL_C_TEXT, clock);
    const char *name = sl_profile_name(app->profile);
    int pill_w = 144;
    int pill_x = SL_SCREEN_W - SL_MARGIN_X - clock_w - 20 - pill_w;
    int focus = sl_ui_is_focus(ui, ID_USER);
    sl_fill_rrect(c, pill_x, 31, pill_w, 50, 25, SL_C_PANEL);
    sl_stroke_rrect(c, pill_x, 31, pill_w, 50, 25, 1, SL_C_PANEL_BORDER);
    if (focus)
        sl_draw_focus_around(c, pill_x, 31, pill_w, 50, 25);
    static const uint32_t av[4] = { SL_HEX(0x2d5bb0), SL_HEX(0x5a3d8f), SL_HEX(0x2f6b5a), SL_HEX(0x7a4a2a) };
    int all = app->profile >= sl_profile_all();
    char ini[8];
    sl_profile_initials(app->profile, ini, sizeof(ini));
    sl_fill_circle(c, pill_x + 25, 56, 18, all ? SL_HEX(0x2a3a5c) : av[app->profile % 4]);
    if (all)
        sl_draw_text(c, SL_FONT_BOLD, 13, pill_x + 25, 47, SL_ALIGN_CENTER, SL_C_TEXT_BRIGHT, ini);
    else
        sl_draw_text(c, SL_FONT_BOLD, 17, pill_x + 25, 44, SL_ALIGN_CENTER, SL_C_TEXT_BRIGHT, ini);
    sl_draw_text_fit(c, SL_FONT_REGULAR, 17, pill_x + 53, 44, 62, SL_C_TEXT, name);
    sl_point chev[3] = { { pill_x + 120.5f, 53.8f }, { pill_x + 125.0f, 58.3f }, { pill_x + 129.5f, 53.8f } };
    sl_stroke_path(c, chev, 3, 1.8f, SL_C_TEXT);
    sl_ui_add(ui, ID_USER, pill_x, 31, pill_w, 50);
}

// ---------------------------------------------------------------------------
// Dropdown menu

void sl_menu_open(sl_app *app, sl_ui *ui, int owner, const char *const *opts, int count, int selected)
{
    const sl_hit *h = sl_ui_hit(ui, owner);
    sl_menu *m = &app->menu;
    m->open = 1;
    m->owner = owner;
    m->count = count > SL_MENU_MAX ? SL_MENU_MAX : count;
    for (int i = 0; i < m->count; i++)
        m->opts[i] = opts[i];
    m->selected = selected;
    m->x = h ? h->x : 800;
    m->y = h ? h->y + h->h + 6 : 400;
    m->w = h ? h->w : 200;
    m->return_focus = ui->focus;
    ui->focus = ID_MENU0 + selected;
}

static void draw_menu(sl_app *app, sl_ui *ui)
{
    sl_menu *m = &app->menu;
    sl_canvas *c = ui->c;
    int widest = 0;
    for (int i = 0; i < m->count; i++)
    {
        int w = sl_text_width(SL_FONT_SEMIBOLD, 17, m->opts[i]);
        if (w > widest)
            widest = w;
    }
    float w = m->w > widest + 76 ? m->w : widest + 76;
    float h = 12 + m->count * 46;
    float x = m->x, y = m->y;
    if (x + w > SL_SCREEN_W - 24)
        x = SL_SCREEN_W - 24 - w;
    if (y + h > 1020)
        y = m->y - h - 60;   // open upwards when there is no room below
    sl_draw_shadow(c, x, y, w, h, 18, 16, 40, SL_RGBA(0, 0, 0, 110));
    sl_fill_rrect(c, x, y, w, h, 18, SL_RGB(11, 23, 48));
    sl_stroke_rrect(c, x, y, w, h, 18, 1, SL_C_DOT_IDLE);
    sl_ui_reset_hits(ui);
    for (int i = 0; i < m->count; i++)
    {
        float iy = y + 6 + i * 46;
        int id = ID_MENU0 + i, focus = sl_ui_is_focus(ui, id);
        if (focus)
        {
            sl_fill_rrect(c, x + 6, iy, w - 12, 46, 13, SL_C_ROW_SELECTED);
            sl_draw_focus(c, x + 6, iy, w - 12, 46, 13, 3);
        }
        if (i == m->selected)
            sl_draw_icon(c, "M5 12l5 5 9-10", x + 18, iy + 15, 16, 24, 3, SL_C_FOCUS);
        sl_draw_text(c, i == m->selected ? SL_FONT_SEMIBOLD : SL_FONT_REGULAR, 17, x + 44, iy + 11, SL_ALIGN_LEFT,
                     focus ? SL_C_TEXT_BRIGHT : SL_C_TEXT, m->opts[i]);
        sl_ui_add(ui, id, x + 6, iy, w - 12, 46);
    }
}

static void menu_pick(sl_app *app, int index)
{
    int owner = app->menu.owner;
    app->menu.open = 0;
    if (owner == ID_USER)
    {
        // The menu lists the allowed profiles in order.
        int k = 0;
        for (int p = 0; p < sl_profile_count(); p++)
            if (sl_app_profile_ok(app, p) && k++ == index)
                app->profile = p;
        app->tro.sel = app->tro.scroll = app->tro.list_scroll = 0;
        sl_app_save_settings(app);
        return;
    }
    switch (app->tab)
    {
    case TAB_LIBRARY:  sl_library_pick(app, owner, index); break;
    case TAB_ACTIVITY: sl_activity_pick(app, owner, index); break;
    case TAB_TROPHIES: sl_trophies_pick(app, owner, index); break;
    case TAB_SETTINGS: sl_settings_pick(app, owner, index); break;
    default: break;
    }
}

// ---------------------------------------------------------------------------

// ---------------------------------------------------------------------------
// "Are you sure?" dialog and the message line

void sl_confirm_open(sl_app *app, sl_ui *ui, int action, int arg, const char *title, const char *text, const char *button)
{
    sl_confirm *k = &app->confirm;
    k->open = 1;
    k->action = action;
    k->arg = arg;
    k->arg_time = 0;
    snprintf(k->title, sizeof(k->title), "%s", title);
    snprintf(k->text, sizeof(k->text), "%s", text);
    snprintf(k->button, sizeof(k->button), "%s", button);
    k->return_focus = ui->focus;
    ui->focus = ID_CONFIRM_CANCEL;   // the safe choice is highlighted first
}

static void draw_confirm(sl_app *app, sl_ui *ui)
{
    sl_canvas *c = ui->c;
    sl_confirm *k = &app->confirm;
    float w = 900, h = 330, x = (SL_SCREEN_W - w) / 2, y = (SL_SCREEN_H - h) / 2;
    sl_draw_dim(c, SL_RGBA(3, 8, 20, 200));
    sl_draw_shadow(c, x, y, w, h, 32, 30, 80, SL_RGBA(0, 0, 0, 128));
    sl_fill_rrect(c, x, y, w, h, 32, SL_C_PANEL);
    sl_stroke_rrect(c, x, y, w, h, 32, 1, SL_C_DOT_IDLE);
    sl_ui_reset_hits(ui);
    sl_draw_text_fit(c, SL_FONT_LIGHT, 30, x + 41, y + 34, w - 82, SL_C_TEXT, k->title);
    sl_draw_text_wrap(c, SL_FONT_REGULAR, 17, x + 41, y + 92, w - 82, 25, SL_C_TEXT_SOFT, k->text);
    float by = y + h - 86;
    const char *labels[2] = { "Cancel", k->button };
    float right = x + w - 41;
    for (int i = 1; i >= 0; i--)
    {
        int id = i ? ID_CONFIRM_OK : ID_CONFIRM_CANCEL, focus = sl_ui_is_focus(ui, id);
        float bw = sl_text_width(SL_FONT_SEMIBOLD, 17, labels[i]) + 56, bx = right - bw;
        uint32_t fill = i ? SL_RGB(58, 24, 32) : SL_C_RAISED, edge = i ? SL_RGB(106, 42, 54) : SL_C_RAISED_BORDER;
        sl_fill_rrect(c, bx, by, bw, 50, 25, fill);
        sl_stroke_rrect(c, bx, by, bw, 50, 25, 1, edge);
        if (focus)
            sl_draw_focus_around(c, bx, by, bw, 50, 25);
        sl_draw_text(c, SL_FONT_SEMIBOLD, 17, bx + 28, by + 13, SL_ALIGN_LEFT, i ? SL_RGB(240, 160, 168) : SL_C_TEXT, labels[i]);
        sl_ui_add(ui, id, bx, by, bw, 50);
        right = bx - 14;
    }
}

static void draw_toast(sl_app *app, sl_canvas *c)
{
    if (!app->toast[0])
        return;
    int w = sl_text_width(SL_FONT_REGULAR, 16, app->toast) + 40;
    if (w > 1100)
        w = 1100;
    float x = SL_SCREEN_W - SL_MARGIN_X - w, y = 1020;
    sl_fill_rrect(c, x, y, w, 44, 22, SL_RGB(28, 52, 98));
    sl_stroke_rrect(c, x, y, w, 44, 22, 1, SL_C_RAISED_BORDER);
    sl_draw_text_fit(c, SL_FONT_REGULAR, 16, x + 20, y + 11, w - 40, SL_C_TEXT, app->toast);
}

static void confirmed(sl_app *app, sl_ui *ui)
{
    sl_confirm k = app->confirm;
    app->confirm.open = 0;
    ui->focus = k.return_focus;
    switch (k.action)
    {
    case CONFIRM_DELETE_SESSION:
    case CONFIRM_DELETE_GAME:
    case CONFIRM_MERGE:
        sl_library_confirmed(app, ui, k.action, k.arg, k.arg_time);
        break;
    case CONFIRM_DELETE_ALL:
    case CONFIRM_RESTORE:
    case CONFIRM_GWM_UNLINK:
        sl_settings_confirmed(app, ui, k.action, k.arg);
        break;
    default:
        break;
    }
}

void sl_app_draw(sl_app *app, sl_ui *ui)
{
    sl_canvas *c = ui->c;
    sl_ui_reset_hits(ui);
    sl_draw_background(c, app->set.t[ST_MOTION]);
    draw_top_bar(app, ui);
    int fallback = ui->focus;
    switch (app->tab)
    {
    case TAB_LIBRARY:  sl_library_draw(app, ui); break;
    case TAB_ACTIVITY: sl_activity_draw(app, ui); break;
    case TAB_TROPHIES: sl_trophies_draw(app, ui); break;
    case TAB_STORAGE:  sl_storage_draw(app, ui); break;
    case TAB_EXPORT:   sl_export_draw(app, ui); break;
    case TAB_SETTINGS: sl_settings_draw(app, ui); break;
    default: break;
    }
    if (app->menu.open)
        draw_menu(app, ui);
    if (app->confirm.open)
        draw_confirm(app, ui);
    else
        draw_toast(app, c);
    (void)fallback;
    sl_ui_settle(ui, ID_TAB0 + app->tab);
}

static void switch_tab(sl_app *app, sl_ui *ui, int tab, int keep_focus_on_tab)
{
    if (tab < 0 || tab >= TAB_COUNT || tab == (int)app->tab)
        return;
    app->tab_focus[app->tab] = ui->focus;
    app->tab = (sl_tab_id)tab;
    ui->focus = keep_focus_on_tab ? ID_TAB0 + tab : app->tab_focus[tab];
    if (!keep_focus_on_tab && ui->focus == 0)
        ui->focus = ID_TAB0 + tab;
}

static int screen_input(sl_app *app, sl_ui *ui, sl_input in)
{
    switch (app->tab)
    {
    case TAB_LIBRARY:  return sl_library_input(app, ui, in);
    case TAB_ACTIVITY: return sl_activity_input(app, ui, in);
    case TAB_TROPHIES: return sl_trophies_input(app, ui, in);
    case TAB_STORAGE:  return sl_storage_input(app, ui, in);
    case TAB_EXPORT:   return sl_export_input(app, ui, in);
    case TAB_SETTINGS: return sl_settings_input(app, ui, in);
    default:           return 0;
    }
}

static int app_input(sl_app *app, sl_ui *ui, sl_input in)
{
    if (app->confirm.open)
    {
        if (in == SL_IN_CIRCLE || (in == SL_IN_CROSS && ui->focus == ID_CONFIRM_CANCEL))
        {
            app->confirm.open = 0;
            ui->focus = app->confirm.return_focus;
        }
        else if (in == SL_IN_CROSS && ui->focus == ID_CONFIRM_OK)
            confirmed(app, ui);
        else if (in <= SL_IN_RIGHT)
            sl_ui_move(ui, in);
        return 1;
    }
    if (app->menu.open)
    {
        if (in == SL_IN_CIRCLE)
        {
            app->menu.open = 0;
            ui->focus = app->menu.return_focus;
            return 1;
        }
        if (in == SL_IN_CROSS && ui->focus >= ID_MENU0 && ui->focus < ID_MENU0 + app->menu.count)
        {
            int ret = app->menu.return_focus;
            menu_pick(app, ui->focus - ID_MENU0);
            ui->focus = ret;
            return 1;
        }
        if (in == SL_IN_UP || in == SL_IN_DOWN)
            return sl_ui_move(ui, in);
        return 0;
    }

    if (screen_input(app, ui, in))
        return 1;

    switch (in)
    {
    case SL_IN_UP: case SL_IN_DOWN: case SL_IN_LEFT: case SL_IN_RIGHT:
        return sl_ui_move(ui, in);
    case SL_IN_L2:
        switch_tab(app, ui, ((int)app->tab + TAB_COUNT - 1) % TAB_COUNT, 0);
        return 1;
    case SL_IN_R2:
        switch_tab(app, ui, ((int)app->tab + 1) % TAB_COUNT, 0);
        return 1;
    case SL_IN_CROSS:
        if (ui->focus >= ID_TAB0 && ui->focus < ID_TAB0 + TAB_COUNT)
        {
            switch_tab(app, ui, ui->focus - ID_TAB0, 1);
            return 1;
        }
        if (ui->focus == ID_USER)
        {
            const char *names[SL_MENU_MAX];
            int n = 0, cur = 0;
            for (int p = 0; p < sl_profile_count() && n < SL_MENU_MAX; p++)
                if (sl_app_profile_ok(app, p))
                {
                    if (p == app->profile)
                        cur = n;
                    names[n++] = sl_profile_name(p);
                }
            sl_menu_open(app, ui, ID_USER, names, n, cur);
            return 1;
        }
        return 0;
    case SL_IN_CIRCLE:
        // Back: up to this screen's tab in the top bar.
        if (ui->focus != ID_TAB0 + (int)app->tab)
        {
            ui->focus = ID_TAB0 + app->tab;
            return 1;
        }
        return 0;
    default:
        return 0;
    }
}

int sl_app_input(sl_app *app, sl_ui *ui, sl_input in)
{
    // A message stays until the next button press; redraw to clear it.
    int had_toast = app->toast[0] != 0;
    app->toast[0] = 0;
    int changed = app_input(app, ui, in);
    return changed || had_toast;
}
