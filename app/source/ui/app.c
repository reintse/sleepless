// The interface as a whole: top bar, tab switching, dropdown menus and input
// routing to the open screen. See app.h.

#include "app.h"
#include "chrome.h"
#include "font.h"
#include "theme.h"

#include <stdio.h>
#include <string.h>

static const char *const k_tab_names[TAB_COUNT] = {
    "Library", "Activity", "Trophies", "Storage", "Export", "Settings"
};

void sl_app_init(sl_app *app)
{
    memset(app, 0, sizeof(*app));
    app->tab = TAB_LIBRARY;
    app->profile = SL_PROFILE_VILLE;
    app->hour = 23;
    app->minute = 50;

    app->lib.sel = G_BB;
    app->lib.hide_sys = 1;
    app->lib.hi = SL_DAYS - 1;
    app->lib.range = 14;
    static const int status[G_COUNT] = { 0, 0, 1, 2, 1, 0, 1, 2, 4, 4, 4, 0 };
    // Playing, Completed, Shelved, Abandoned, Backlog (as in the mockup)
    memcpy(app->lib.status, status, sizeof(status));

    app->tro.range = 14;

    app->exp.target[0] = app->exp.target[1] = app->exp.target[3] = 1;
    app->exp.opt[0] = app->exp.opt[1] = app->exp.opt[3] = 1;

    int on[] = { ST_PER_USER, ST_REST, ST_HIDE_SYS, ST_MOTION, ST_RETRO, ST_LOG, ST_AUTOSTART, ST_ICONS,
                 ST_CLASSIC, ST_SCAN_OPEN, ST_SCAN_BOOT, ST_SCAN_EXIT };
    for (size_t i = 0; i < sizeof(on) / sizeof(on[0]); i++)
        app->set.t[on[i]] = 1;
    app->set.s[SS_MIN_LEN] = 2;      // 2 minutes
    app->set.s[SS_SCAN_EVERY] = 2;   // 30 minutes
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
        int w = sl_draw_text(c, SL_FONT_REGULAR, 15, x + 30, 1034, SL_ALIGN_LEFT, SL_C_TEXT_SOFT, labels[i]);
        x += 30 + w + 28;
    }
}

void sl_draw_game_icon2(sl_canvas *c, const char *name, float x, float y, float size, float radius, int font_px)
{
    const char *ini;
    unsigned bg, fg;
    sl_demo_icon(name, &ini, &bg, &fg);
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
    if (focus)
        sl_glow_rrect(c, pill_x, 31, pill_w, 50, 25, 18, SL_RGBA(76, 141, 255, 77));
    sl_fill_rrect(c, pill_x, 31, pill_w, 50, 25, SL_C_PANEL);
    sl_stroke_rrect(c, pill_x, 31, pill_w, 50, 25, focus ? 2 : 1, focus ? SL_C_FOCUS : SL_C_PANEL_BORDER);
    static const uint32_t av[SL_PROFILE_COUNT] = { SL_HEX(0x2d5bb0), SL_HEX(0x5a3d8f), SL_HEX(0x2a3a5c) };
    static const char *const ini[SL_PROFILE_COUNT] = { "V", "G", "All" };
    sl_fill_circle(c, pill_x + 25, 56, 18, av[app->profile]);
    if (app->profile == SL_PROFILE_ALL)
        sl_draw_text(c, SL_FONT_BOLD, 13, pill_x + 25, 47, SL_ALIGN_CENTER, SL_C_TEXT_BRIGHT, ini[app->profile]);
    else
        sl_draw_text(c, SL_FONT_BOLD, 17, pill_x + 25, 44, SL_ALIGN_CENTER, SL_C_TEXT_BRIGHT, ini[app->profile]);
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
            sl_stroke_rrect(c, x + 6, iy, w - 12, 46, 13, 2, SL_C_FOCUS);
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
        app->profile = (sl_profile)index;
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

int sl_app_input(sl_app *app, sl_ui *ui, sl_input in)
{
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
            static const char *const names[] = { "Ville", "Guest-2", "All users" };
            sl_menu_open(app, ui, ID_USER, names, 3, app->profile);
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
