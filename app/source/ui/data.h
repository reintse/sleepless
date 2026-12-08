// Everything the screens show: users, games, play sessions, trophies, drives
// and console details.
//
// On the PS4 it is read from the console (data_console.c): the tracker's
// sessions.log, the system app database, each user's trophy database, GoldHEN's
// play statistics and the drives. The desktop preview reads the same files from
// a folder laid out like the console, or falls back to the mockup's example
// data (data_demo.c) so screens can still be checked.
//
// Screens only read through this header. Totals per user, day and game are
// worked out here from the sessions, so every tab agrees.

#ifndef SL_UI_DATA_H
#define SL_UI_DATA_H

#include <stdint.h>

#define SL_DAYS       365       // days in the play calendar, the last one is today
#define SL_MAX_USERS  16
#define SL_MAX_GAMES  600

typedef enum { W_INTERNAL, W_EXTERNAL, W_UNINSTALLED, W_RETROARCH, W_SYSTEM } sl_where;

// What a title is for the filters. Stock system apps and homebrew tools can
// each be hidden from the Library and exports; the user can move any title
// between the three lists (Library, Game options, Type).
typedef enum { K_GAME, K_TOOL, K_SYSTEM } sl_kind;

typedef struct
{
    char     id[32];        // title id (CUSA00900)
    char     name[128];
    sl_where where;
    int      sys;           // system app: left out when "Hide system apps" is on
    int      homebrew;      // installed from a fake package (category gde, or not CUSA/PLAS/PCAS)
    char     ver[16];       // installed version ("01.13"), "" when unknown
    double   bytes;         // installed size, 0 when unknown
    long     installed;     // unix time, 0 when unknown
    long     updated;       // unix time an update was installed, 0 when none seen
    int      addons;        // installed add-ons, -1 when unknown
    int      saves;         // save files, all users
    double   save_bytes;
    int      patches;       // GoldHEN patch file present
    int      cheats;        // GoldHEN cheat files
    char     core[48];      // RetroArch core, or ""
    char     platform[8];   // "PS1", "PS2", "PSP", "SNES"... for classics, or ""
    long     gh_secs;       // GoldHEN's own playtime count for the title (for RetroArch
                            // games: RetroArch's runtime log), -1 when none
    long     gh_launches;   // GoldHEN's launch count, -1 when none
    long     ra_last;       // RetroArch games: last played, from its runtime log
    char     npcomm[16];    // trophy set id from the game's npbind.dat, or ""
    int      trophy_sets;   // trophy sets of any user that belong to this game
    int      hidden;        // hidden from the Library by the user
    int      status;        // Backloggd status chosen by the user, -1 when not set
    sl_kind  kind;          // game, homebrew tool or system app (default, or the user's choice)
    sl_kind  kind_default;  // what sleepless guessed before the user's choice
    char     content_id[40];// UP0002-CUSA00219_00-..., "" when unknown; the first letters give the region
    char     alt_id[32];    // a duplicate merged into this game, for its cover, or ""
    int      merged;        // duplicates merged into this game
} sl_game;

typedef struct
{
    int  game;              // index into games
    int  user;              // index into users, -1 when the user is unknown
    long start;             // unix time
    int  secs;
    int  recovered;         // closed at its last heartbeat after a power loss
    int  live;              // still running now
} sl_session;

enum { SL_GRADE_PLATINUM = 1, SL_GRADE_GOLD = 2, SL_GRADE_SILVER = 3, SL_GRADE_BRONZE = 4 };

typedef struct
{
    int  grade;             // SL_GRADE_*
    int  hidden;
    char name[96];
    char desc[192];
    long when;              // unix time unlocked, 0 when locked
    int  revealed;          // a hidden trophy the user chose to read (Cross)
} sl_trophy;

typedef struct
{
    int  user;
    int  game;              // index into games, -1 when no installed title matches
    char npcomm[16];        // NPWR12345_00
    char name[128];
    int  got, total;
    int  got_grade[5], total_grade[5];      // by SL_GRADE_*
    long last;              // newest unlock, 0 when none
    sl_trophy *list;
    int  count;
} sl_trophy_set;

typedef struct
{
    uint32_t id;
    char     name[32];
} sl_user;

typedef struct
{
    int    known;
    double total, free;     // bytes
} sl_drive;

typedef struct
{
    int  demo;              // 1 when showing the mockup's example data
    char console_name[64];
    char firmware[16];
    char model[32];
    long tracker_seen;      // last heartbeat from the tracker (unix time), 0 when never
    long tracking_since;    // first session, 0 when none
    uint32_t initial_user;  // who opened sleepless, 0 when unknown
    int  goldhen_titles;    // titles with a GoldHEN play count

    sl_user users[SL_MAX_USERS];
    int     user_count;

    sl_game *games;
    int      game_count;

    sl_session *sessions;   // oldest first
    int         session_count;

    sl_trophy_set *trophy_sets;
    int            trophy_set_count;

    sl_drive internal, external, usb;
    char     usb_path[300]; // "/mnt/usb0" when a USB drive is plugged in, else ""
    char     usb_fs[16];
    // What the "External drive" card shows: PS4 extended storage when there
    // is one, otherwise a plain USB drive (exFAT, FAT32 or NTFS).
    sl_drive external_card;
    char     external_name[48];  // "Extended storage", "USB drive (exFAT)", or ""

    long today;             // unix time of local midnight today
    int  retroarch_logs;    // RetroArch play logs found
    char load_log[2048];    // what was read and what failed, for the diagnostics report
} sl_data;

// The data the screens use. Loaded on first use.
const sl_data *sl_data_get(void);
// Reads everything again (after an export, a scan, or a restored backup).
void sl_data_reload(void);
// Folder that stands in for the console's root on the desktop (NULL on the PS4).
void sl_data_set_root(const char *root);
// Sessions shorter than min_secs are left out. With use_goldhen, "All users"
// totals include play GoldHEN counted before the tracker (whichever is more).
// Takes effect on the next load.
void sl_data_set_options(int min_secs, int use_goldhen);
// Whether GoldHEN's older playtime is shown at all (Settings, Tracking).
int sl_goldhen_shown(void);
// Profile of the user who opened sleepless, else "All users".
int  sl_data_initial_profile(void);

// ---------------------------------------------------------------------------
// Profiles: 0 to user_count - 1 are users, user_count is "All users".

int  sl_profile_count(void);
int  sl_profile_all(void);
const char *sl_profile_name(int profile);
void sl_profile_initials(int profile, char *out, int n);

// ---------------------------------------------------------------------------
// Totals worked out from the sessions

typedef struct { int mins, sessions, level; } sl_day;   // level 0 to 4 for the calendar
typedef struct { int m, s; } sl_ms;                     // minutes and sessions

// Per day for the profile; index SL_DAYS - 1 is today.
const sl_day *sl_days(int profile);
// Minutes and sessions per game over the last `range` days. range 0 is all
// time, which includes GoldHEN's earlier count where sl_game_secs does.
void sl_breakdown(int profile, int range, sl_ms *out /* game_count entries */);
// All-time seconds of a game for the profile, and whether GoldHEN's count was used.
long sl_game_secs(int profile, int game, int *from_goldhen);
// First and last play of a game by the profile (0 when never).
void sl_game_played(int profile, int game, long *first, long *last);
int  sl_streak_current(const sl_day *days);
int  sl_streak_longest(const sl_day *days);
// Sessions of a profile on calendar day `day`, oldest first. Returns how many.
int  sl_day_sessions(int profile, int day, const sl_session **out, int max);
// Does the session belong to the profile?
int  sl_session_in(const sl_session *s, int profile);

// Trophy set of a user for a game, or NULL.
const sl_trophy_set *sl_trophies_for(int user, int game);

// ---------------------------------------------------------------------------
// Formatting

void sl_day_label(int day, char *out, int n);           // "Mon 7 Dec 2026"
void sl_date_label(long t, char *out, int n);           // "7 Dec 2026"
void sl_date_time_label(long t, int h12, char *out, int n);  // "7 Dec 2026, 23:38"
void sl_clock_label(long t, int h12, char *out, int n); // "23:38" or "11:38 PM"
void sl_size_label(double bytes, char *out, int n);     // "33.2 GB", "1.60 TB"
void sl_game_icon_colors(const char *name, char *initials, int n, unsigned *bg, unsigned *fg);
// Day number for a unix time (index into sl_days), or -1 outside the calendar.
int  sl_day_of(long t);
// Weekday of a calendar day, Monday = 0.
int  sl_day_dow(int day);
// Local midnight at the start of a calendar day.
long sl_day_start(int day);
// Local year * 12 + month - 1, for grouping by month.
int  sl_month_key(long t);
// "Fri 4 Dec" for a unix time.
void sl_short_day_label(long t, char *out, int n);
// Checks the drives again (a USB drive plugged in or removed).
void sl_data_refresh_drives(void);

// Date helpers. Day numbers count from 1 Jan 1970.
long sl_days_from_civil(int y, int m, int d);
// Local calendar day of a unix time, counted from 1 Jan 1970.
long sl_day_number(long t);
void sl_civil_from_days(long z, int *y, int *m, int *d);
extern const char *const SL_MON[12];
extern const char *const SL_DOW[7];   // Monday first

// Used by the loaders
void sl_data_log(sl_data *d, const char *fmt, ...);
int  sl_data_add_game(sl_data *d, const sl_game *g);
int  sl_data_find_game(const sl_data *d, const char *id);
void sl_data_add_session(sl_data *d, const sl_session *s);
void sl_data_add_trophy_set(sl_data *d, const sl_trophy_set *t);
int  sl_load_console(sl_data *d, const char *root);     // 1 when anything was found
void sl_load_drives(sl_data *d, const char *root);
void sl_load_demo(sl_data *d);
// The user's choices from edits.txt for each title's kind (console only).
void sl_console_apply_kinds(sl_data *d);
// Folds duplicates the user merged into the game they chose (console only).
void sl_console_apply_merges(sl_data *d);
// "Europe", "US and Americas"... from the content id, or NULL when unknown.
const char *sl_region_of(const sl_game *g);
// sleepless's guess: stock system app, homebrew tool or game.
sl_kind sl_kind_guess(const sl_game *g);

#endif
