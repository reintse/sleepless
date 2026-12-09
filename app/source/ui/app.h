// The whole sleepless interface: which tab is open, every screen's state, and
// input handling. ui_main.c (PS4) and tools/ui_preview (desktop) both drive it.

#ifndef SL_UI_APP_H
#define SL_UI_APP_H

#include "canvas.h"
#include "data.h"
#include "ui.h"

typedef enum { TAB_LIBRARY, TAB_ACTIVITY, TAB_TROPHIES, TAB_STORAGE, TAB_EXPORT, TAB_SETTINGS, TAB_COUNT } sl_tab_id;

// Focus ids shared by all screens. Screens use ids from 100 up.
enum
{
    ID_TAB0 = 1,            // ID_TAB0 + tab
    ID_USER = 10,
    ID_MENU0 = 9000,        // dropdown menu options
    ID_CONFIRM_CANCEL = 9100, ID_CONFIRM_OK,
};

#define SL_MENU_MAX 18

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

// Settings with on/off switches.
enum { ST_PER_USER, ST_GOLDHEN, ST_HIDE_SYS, ST_MOTION, ST_RETRO, ST_LOG, ST_ICONS, ST_HIDE_TOOLS, ST_NOTIFY, ST_DIAG, ST_REGION, ST_GWM_AUTO, ST_GWM_GOLDHEN, ST_TOGGLE_COUNT };
// Settings with a list of choices.
enum { SS_MIN_LEN, SS_START, SS_CLOCK, SS_WEEK, SS_TARGET, SS_NOTIFY_NAME, SS_AUTO_BACKUP, SS_SELECT_COUNT };

// Things that ask "Are you sure?" first.
enum
{
    CONFIRM_NONE,
    CONFIRM_DELETE_SESSION,     // arg: index into the data's sessions
    CONFIRM_DELETE_GAME,        // arg: game index
    CONFIRM_DELETE_ALL,
    CONFIRM_RESTORE,
    CONFIRM_MERGE,              // arg: the duplicate's game index, merged into lib.sel
    CONFIRM_GWM_UNLINK,
};

typedef struct
{
    int  open;
    int  action, arg;
    long arg_time;              // session start, to find it again after a reload
    char title[96], text[440], button[40];
    int  return_focus;
} sl_confirm;

#define SL_STATUS_COUNT 5
extern const char *const sl_status_names[SL_STATUS_COUNT];   // Playing, Completed, Shelved, Abandoned, Backlog

typedef struct
{
    sl_tab_id  tab;
    int        profile;                 // 0 .. users - 1, or the user count for "All users"
    int        hour, minute;            // the clock in the top bar
    const char *version;                // "0.16 (test)"
    sl_menu    menu;
    sl_confirm confirm;
    char       toast[200];              // a one-line message above the button hints
    int        tab_focus[TAB_COUNT];    // focus to come back to on each tab

    struct
    {
        int sel;            // selected game (index into the data's games)
        int filter;         // 0 all, 1 internal, 2 external, 3 uninstalled, 4 RetroArch
        int sort;           // 0 playtime, 1 name, 2 size
        int hi;             // highlighted calendar day
        int cal_on;         // calendar chosen with Cross: the d-pad picks a day
        int range;          // 7, 14, 30, 90 or 365
        int pop;            // "Details" popup
        int opt;            // "Game options" panel: 1 actions, 2 the game's sessions (Fix playtime),
                            // 3 pick a duplicate to merge in
        int t3, t4;         // which stat the switchable tiles show
        int graph;
        int scroll;         // first visible row
        int ses_scroll;     // Fix playtime list
        int return_focus;
    } lib;

    struct { int type; int graph; int scroll; } act;

    struct
    {
        int sel;            // index into the shown trophy sets
        int scroll;         // first visible game row
        int show;           // 0 all, 1 unlocked, 2 locked
        int list_scroll;    // first visible trophy row
        int graph, pop, range;
        int return_focus;
    } tro;

    struct { int drive, chart; } sto;

    struct
    {
        int target[4];      // Backloggd, HowLongToBeat, Playnite, Full backup
        int opt[4];         // uninstalled, RetroArch, system apps, session log
        int done;           // files written by the last export, -1 when it failed
        char result[200];
    } exp;

    struct
    {
        int cat;
        char note[220];
        int scroll;         // rows scrolled up when they don't fit
        int t[ST_TOGGLE_COUNT];
        int s[SS_SELECT_COUNT];
        int list;           // list being edited: 0 none, 1 system apps, 2 homebrew tools, 3 merged games,
                            // 4 the gowithme.club link panel
        int list_scroll;
        int list_return;    // focus to go back to
    } set;
} sl_app;

void sl_app_init(sl_app *app, const char *version);
// Once after sl_app_init when sleepless opens: the automatic USB backup and
// the gowithme.club sync.
void sl_app_started(sl_app *app);
// Called a few times a second from the main loop: background work that
// finished (gowithme.club). Returns 1 when the screen should be drawn again.
int  sl_app_tick(sl_app *app);
void sl_app_draw(sl_app *app, sl_ui *ui);
// Returns 1 if the screen needs to be drawn again.
int  sl_app_input(sl_app *app, sl_ui *ui, sl_input in);

// For screens
void sl_app_save_settings(sl_app *app);
// Applies settings that change what is read, and reads the console again.
void sl_app_reload(sl_app *app);
void sl_confirm_open(sl_app *app, sl_ui *ui, int action, int arg, const char *title, const char *text, const char *button);
void sl_toast(sl_app *app, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
// Profiles the user picker offers.
int  sl_app_profile_ok(const sl_app *app, int profile);
// "23:38" or "11:38 PM" as the Time format setting says.
void sl_app_clock(const sl_app *app, long t, char *out, int n);
void sl_menu_open(sl_app *app, sl_ui *ui, int owner, const char *const *opts, int count, int selected);
void sl_app_hints(sl_canvas *c, const sl_glyph *g, const char *const *labels, int n);
void sl_app_page_title(sl_canvas *c, const char *title, const char *subtitle);
// The game's cover, or its initials on a colour when it has none.
void sl_draw_game_icon2(sl_canvas *c, const sl_game *g, float x, float y, float size, float radius, int font_px);

// Screens: draw, handle input (return 1 if handled), apply a dropdown choice.
void sl_library_draw(sl_app *a, sl_ui *ui);
int  sl_library_input(sl_app *a, sl_ui *ui, sl_input in);
void sl_library_pick(sl_app *a, int owner, int index);
// Starts a game (OPTIONS on any game list, or "Start game"). Shows a toast
// when it can't. Returns 1 when the console was asked to start it.
int  sl_start_game(sl_app *a, int game);
// Switches to the Library with this game selected and focused.
void sl_library_show_game(sl_app *a, sl_ui *ui, int game);
void sl_library_confirmed(sl_app *a, sl_ui *ui, int action, int arg, long arg_time);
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
void sl_settings_confirmed(sl_app *a, sl_ui *ui, int action, int arg);

// Writing files (export.c, settings.c): returns how many files were written,
// -1 on failure with a reason in `why`.
int  sl_export_write(const sl_app *a, char *why, int why_n, char *folder, int folder_n);
int  sl_backup_write(char *why, int why_n, char *folder, int folder_n);
int  sl_backup_restore(char *why, int why_n);

#endif
