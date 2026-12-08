// Example data, ported from the UI mockup so every screen shows the same
// numbers the mockup does (for each of its three profiles).
//
// The screens only read data through these functions. Reading the tracker's
// sessions.log and the console's databases will replace this file later.

#ifndef SL_UI_DEMO_H
#define SL_UI_DEMO_H

typedef enum { SL_PROFILE_VILLE, SL_PROFILE_GUEST, SL_PROFILE_ALL, SL_PROFILE_COUNT } sl_profile;

#define SL_DAYS 365     // days of history: 8 Dec 2025 (index 0) to Mon 7 Dec 2026 (today, index 364)

typedef struct
{
    int mins;
    int sessions;
    int level;          // 0 to 4, for the play calendar
} sl_day;

// Game keys, in the mockup's order.
typedef enum
{
    G_BB, G_RDR, G_GOW, G_GOT, G_TLOU, G_SMET, G_JAK, G_SPYRO, G_DAX, G_W3, G_HZD, G_MEDIA, G_COUNT
} sl_game_key;

typedef enum { W_INTERNAL, W_EXTERNAL, W_UNINSTALLED, W_RETROARCH, W_SYSTEM } sl_where;

typedef struct
{
    const char *kind, *name;
    int on;
} sl_mod;

typedef struct
{
    const char *name, *at;
} sl_named_at;

typedef struct
{
    sl_game_key key;
    const char *name;
    const char *id;             // "CUSA00900", or "RetroArch · Snes9x"
    sl_where    where;
    const char *ver, *size;
    float       gb;
    const char *dlc, *save;
    const char *tro;            // "31 of 40", "" when the app has no trophies
    const char *first;          // "" when never played
    const char *last_ville, *last_guest;    // NULL when that user never played it
    sl_named_at trophies[3];
    int         trophy_count;
    sl_mod      mods[3];
    int         mod_count;
    int         sys;            // system app
} sl_demo_game;

typedef struct { int m, s; } sl_ms;

const char *sl_profile_name(sl_profile p);          // "Ville", "Guest-2", "All users"
const sl_day *sl_demo_days(sl_profile p);           // SL_DAYS entries
void sl_demo_day_label(int day, char *out, int n);  // "Mon 7 Dec 2026"
const sl_demo_game *sl_demo_games(void);            // G_COUNT entries, by key
const sl_demo_game *sl_demo_game_by_name(const char *name);
// Minutes and sessions per game over the last `range` days (7, 14, 30, 90 or 365).
void sl_demo_breakdown(sl_profile p, int range, sl_ms out[G_COUNT]);
// One play session on a given day: which game, when it started (minutes after
// midnight) and how long it lasted.
typedef struct { sl_game_key game; int start, mins; } sl_session;
// The sessions behind a calendar day, in time order. Returns how many (at most max).
int  sl_demo_day_sessions(sl_profile p, int day, sl_session *out, int max);
int  sl_demo_current_streak(const sl_day *days);
int  sl_demo_longest_streak(const sl_day *days);
const char *sl_demo_last_played(const sl_demo_game *g, sl_profile p);

// Game icon colours (initials, background, text), by game name.
void sl_demo_icon(const char *name, const char **initials, unsigned *bg, unsigned *fg);

// Date helpers. Day numbers count from 1 Jan 1970.
long sl_days_from_civil(int y, int m, int d);
void sl_civil_from_days(long z, int *y, int *m, int *d);
extern const char *const SL_MON[12];
extern const char *const SL_DOW[7];   // Monday first

#endif
