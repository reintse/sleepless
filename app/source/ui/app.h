// The whole sleepless interface: which tab is open, every screen's state, and
// input handling. ui_main.c (PS4) and tools/ui_preview (desktop) both drive it.

#ifndef SL_UI_APP_H
#define SL_UI_APP_H

#include "canvas.h"
#include "demo.h"
#include "ui.h"

typedef enum { TAB_LIBRARY, TAB_ACTIVITY, TAB_TROPHIES, TAB_STORAGE, TAB_EXPORT, TAB_SETTINGS, TAB_COUNT } sl_tab_id;

// Focus ids shared by all screens. Screens use ids from 100 up.
enum
{
    ID_TAB0 = 1,            // ID_TAB0 + tab
    ID_USER = 10,
    ID_MENU0 = 9000,        // dropdown menu options
};

#define SL_MENU_MAX 12

typedef struct
{
    int open;
    int owner;                          // focus id of the dropdown that opened it
    const char *opts[SL_MENU_MAX];
    int count;
    int selected;                       // the current value's index
    float x, y, w;                      // under the dropdown
    int return_focus;
} sl_menu;

// Settings with on/off switches, as in the mockup's Settings tab.
enum
{
    ST_PER_USER, ST_REST, ST_HIDE_SYS, ST_MOTION, ST_RETRO, ST_LOG, ST_AUTOSTART, ST_ICONS,
    ST_REVEAL, ST_CLASSIC, ST_SCAN_OPEN, ST_SCAN_BOOT, ST_SCAN_EXIT, ST_TOGGLE_COUNT
};
// Settings with a list of choices.
enum { SS_MIN_LEN, SS_START, SS_CLOCK, SS_WEEK, SS_TARGET, SS_SCAN_EVERY, SS_FONT, SS_SELECT_COUNT };

typedef struct
{
    sl_tab_id  tab;
    sl_profile profile;
    int        hour, minute;            // the clock in the top bar
    sl_menu    menu;
    int        tab_focus[TAB_COUNT];    // focus to come back to on each tab

    struct
    {
        int sel;            // selected game key
        int filter;         // 0 all, 1 internal, 2 external, 3 uninstalled, 4 RetroArch
        int sort;           // 0 playtime, 1 name, 2 size
        int hide_sys;
        int hi;             // highlighted calendar day
        int range;          // 7, 14, 30, 90 or 365
        int pop, opt;       // "Details" popup, "Game options" panel
        int t3, t4;         // which stat the switchable tiles show
        int graph;
        int scroll;         // first visible row
        int status[G_COUNT];
        int return_focus;
    } lib;

    struct { int type; int graph; int scroll; } act;

    struct
    {
        int sel;            // index into the trophy games
        int show;           // 0 all, 1 unlocked, 2 locked
        int graph, pop, range;
        int return_focus;
    } tro;

    struct { int drive, chart; } sto;

    struct
    {
        int target[4];      // Backloggd, HowLongToBeat, Playnite, Full backup
        int opt[4];         // uninstalled, RetroArch, system apps, session log
        int done;
    } exp;

    struct
    {
        int cat;
        char note[220];
        int imported;
        int scroll;         // rows scrolled up when they don't fit
        int t[ST_TOGGLE_COUNT];
        int s[SS_SELECT_COUNT];
    } set;
} sl_app;

void sl_app_init(sl_app *app);
void sl_app_draw(sl_app *app, sl_ui *ui);
// Returns 1 if the screen needs to be drawn again.
int  sl_app_input(sl_app *app, sl_ui *ui, sl_input in);

// For screens
void sl_menu_open(sl_app *app, sl_ui *ui, int owner, const char *const *opts, int count, int selected);
void sl_app_hints(sl_canvas *c, const sl_glyph *g, const char *const *labels, int n);
void sl_app_page_title(sl_canvas *c, const char *title, const char *subtitle);
void sl_draw_game_icon2(sl_canvas *c, const char *name, float x, float y, float size, float radius, int font_px);

// Screens: draw, handle input (return 1 if handled), apply a dropdown choice.
void sl_library_draw(sl_app *a, sl_ui *ui);
int  sl_library_input(sl_app *a, sl_ui *ui, sl_input in);
void sl_library_pick(sl_app *a, int owner, int index);
// Switches to the Library with this game selected and focused.
void sl_library_show_game(sl_app *a, sl_ui *ui, int key);
void sl_activity_draw(sl_app *a, sl_ui *ui);
int  sl_activity_input(sl_app *a, sl_ui *ui, sl_input in);
void sl_activity_pick(sl_app *a, int owner, int index);
void sl_trophies_draw(sl_app *a, sl_ui *ui);
int  sl_trophies_input(sl_app *a, sl_ui *ui, sl_input in);
void sl_trophies_pick(sl_app *a, int owner, int index);
void sl_storage_draw(sl_app *a, sl_ui *ui);
int  sl_storage_input(sl_app *a, sl_ui *ui, sl_input in);
void sl_export_draw(sl_app *a, sl_ui *ui);
int  sl_export_input(sl_app *a, sl_ui *ui, sl_input in);
void sl_settings_draw(sl_app *a, sl_ui *ui);
int  sl_settings_input(sl_app *a, sl_ui *ui, sl_input in);
void sl_settings_pick(sl_app *a, int owner, int index);

#endif
