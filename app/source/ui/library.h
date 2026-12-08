// The Library screen: header stats, play calendar, game list and game details.
//
// The screen only draws what is in sl_library; filling it from the tracker's
// sessions.log and the console's databases is separate work (see
// library_sample.c for the mockup's data in this shape).

#ifndef SL_UI_LIBRARY_H
#define SL_UI_LIBRARY_H

#include "canvas.h"

typedef enum
{
    SL_PLACE_INTERNAL,
    SL_PLACE_EXTERNAL,
    SL_PLACE_UNINSTALLED,
    SL_PLACE_RETROARCH,
} sl_place;

typedef struct
{
    char text[64];      // "Patch: 60 FPS"
    int  on;
} sl_mod;

typedef struct
{
    char name[64];
    char when[32];      // "7 Dec 2026, 23:38"
} sl_trophy;

#define SL_MAX_MODS     6
#define SL_MAX_TROPHIES 3

typedef struct
{
    char     title_id[16];      // "CUSA00900"
    char     name[96];
    char     initials[4];       // shown on the coloured square until real icons are read
    int      tint;              // icon colour pair; -1 picks one from the title ID
    char     subtitle[96];      // "CUSA00900 · last played today"
    sl_place place;
    int      minutes;           // total playtime; 0 shows "Not played"

    // Details panel
    char version[16];
    char size[16];
    int  sessions;
    char first_played[24];
    char last_played[24];
    char addons[64];
    char saves[32];
    sl_mod    mods[SL_MAX_MODS];
    int       mod_count;
    int       trophies_unlocked, trophies_total;
    sl_trophy trophies[SL_MAX_TROPHIES];     // latest first
    int       trophy_count;
} sl_game;

#define SL_CAL_WEEKS 53
#define SL_CAL_DAYS  (SL_CAL_WEEKS * 7)

typedef struct
{
    char console_name[48];      // "Living Room PS4"
    char user_name[32];         // "Ville"
    char tracked_since[24];     // "8 Dec 2025"
    char clock[8];              // "23:50"

    int total_minutes;
    int last14_minutes;
    int total_sessions;
    int streak_days;

    // One level (0 to 4) per day, week by week (columns), Monday first.
    // Days after today are -1 and not drawn.
    signed char calendar[SL_CAL_DAYS];
    int  today;                 // index into calendar
    char today_label[40];       // "Mon 7 Dec 2026 (today)"
    char today_summary[40];     // "5h 12m · 4 sessions"

    sl_game *games;
    int      game_count;
} sl_library;

// What the user has moved to. Kept apart from the data so the data can be reloaded.
typedef struct
{
    int selected;       // index into games
    int scroll;         // first visible row
} sl_library_view;

typedef enum
{
    SL_INPUT_UP, SL_INPUT_DOWN, SL_INPUT_LEFT, SL_INPUT_RIGHT,
    SL_INPUT_CROSS, SL_INPUT_CIRCLE, SL_INPUT_TRIANGLE, SL_INPUT_SQUARE,
    SL_INPUT_L1, SL_INPUT_R1,
} sl_input;

void sl_library_draw(sl_canvas *c, const sl_library *lib, const sl_library_view *view);
// Returns 1 if the screen needs to be drawn again.
int  sl_library_input(const sl_library *lib, sl_library_view *view, sl_input input);

// The mockup's example data (library_sample.c).
void sl_library_sample(sl_library *lib);

#endif
