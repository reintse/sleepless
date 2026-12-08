// Shared part of the data layer: storage, totals per profile and formatting.
// See data.h.

#include "data.h"
#include "platform.h"

#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

const char *const SL_MON[12] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
const char *const SL_DOW[7] = { "Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun" };

static sl_data g_data;
static int g_loaded;
static const char *g_root;
static int g_min_secs = 60;
static int g_use_goldhen = 1;

// Per-profile caches, rebuilt when the data is reloaded.
static sl_day g_days[SL_MAX_USERS + 1][SL_DAYS];
static int g_days_ok[SL_MAX_USERS + 1];

// ---------------------------------------------------------------------------
// Dates

long sl_days_from_civil(int y, int m, int d)
{
    y -= m <= 2;
    long era = (y >= 0 ? y : y - 399) / 400;
    long yoe = y - era * 400;
    long doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    long doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}

void sl_civil_from_days(long z, int *y, int *m, int *d)
{
    z += 719468;
    long era = (z >= 0 ? z : z - 146096) / 146097;
    long doe = z - era * 146097;
    long yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    long yy = yoe + era * 400;
    long doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    long mp = (5 * doy + 2) / 153;
    *d = (int)(doy - (153 * mp + 2) / 5 + 1);
    *m = (int)(mp < 10 ? mp + 3 : mp - 9);
    *y = (int)(yy + (*m <= 2));
}

// Local time parts without relying on the C library's time zone handling
// being the same on every platform: localtime() is only used for the offset.
static void local_parts(long t, int *y, int *mo, int *d, int *h, int *mi, int *dow)
{
    time_t tt = (time_t)t;
    struct tm lt;
    struct tm *p = localtime(&tt);
    if (p)
        lt = *p;
    else
        memset(&lt, 0, sizeof(lt));
    *y = lt.tm_year + 1900;
    *mo = lt.tm_mon + 1;
    *d = lt.tm_mday;
    *h = lt.tm_hour;
    *mi = lt.tm_min;
    *dow = (lt.tm_wday + 6) % 7;   // Monday = 0
}

long sl_day_number(long t)
{
    time_t tt = (time_t)t;
    struct tm *lt = localtime(&tt);
    if (!lt)
        return t / 86400;
    return sl_days_from_civil(lt->tm_year + 1900, lt->tm_mon + 1, lt->tm_mday);
}

static long local_midnight(long t)
{
    int y, mo, d, h, mi, dow;
    local_parts(t, &y, &mo, &d, &h, &mi, &dow);
    return t - h * 3600L - mi * 60L - (long)(((time_t)t) % 60);
}

int sl_day_of(long t)
{
    const sl_data *d = sl_data_get();
    if (t <= 0)
        return -1;
    // Count calendar days, not 24-hour blocks, so a summer-time change can't shift them.
    int y1, m1, d1, y2, m2, d2, h, mi, dow;
    local_parts(t, &y1, &m1, &d1, &h, &mi, &dow);
    local_parts(d->today + 12 * 3600L, &y2, &m2, &d2, &h, &mi, &dow);
    long diff = sl_days_from_civil(y2, m2, d2) - sl_days_from_civil(y1, m1, d1);
    if (diff < 0 || diff >= SL_DAYS)
        return -1;
    return SL_DAYS - 1 - (int)diff;
}

static void day_civil(int day, int *y, int *m, int *d, int *dow)
{
    const sl_data *data = sl_data_get();
    int h, mi;
    int ty, tm, td;
    local_parts(data->today + 12 * 3600L, &ty, &tm, &td, &h, &mi, dow);
    long z = sl_days_from_civil(ty, tm, td) - (SL_DAYS - 1 - day);
    sl_civil_from_days(z, y, m, d);
    *dow = (int)(((z % 7) + 7 + 3) % 7);    // 1 Jan 1970 was a Thursday (3 when Monday = 0)
}

int sl_day_dow(int day)
{
    int y, m, d, dow;
    day_civil(day, &y, &m, &d, &dow);
    return dow;
}

long sl_day_start(int day)
{
    const sl_data *data = sl_data_get();
    // Step back whole days from today's midnight, then fix any summer-time hour.
    long t = data->today - (long)(SL_DAYS - 1 - day) * 86400L;
    int y, mo, d, h, mi, dow;
    local_parts(t, &y, &mo, &d, &h, &mi, &dow);
    if (h >= 12)
        t += (24 - h) * 3600L;
    else
        t -= h * 3600L;
    return t;
}

int sl_month_key(long t)
{
    int y, mo, d, h, mi, dow;
    local_parts(t, &y, &mo, &d, &h, &mi, &dow);
    return y * 12 + mo - 1;
}

void sl_short_day_label(long t, char *out, int n)
{
    int y, mo, d, h, mi, dow;
    local_parts(t, &y, &mo, &d, &h, &mi, &dow);
    snprintf(out, (size_t)n, "%s %d %s", SL_DOW[dow], d, SL_MON[mo - 1]);
}

void sl_day_label(int day, char *out, int n)
{
    int y, m, d, dow;
    day_civil(day, &y, &m, &d, &dow);
    snprintf(out, (size_t)n, "%s %d %s %d", SL_DOW[dow], d, SL_MON[m - 1], y);
}

void sl_date_label(long t, char *out, int n)
{
    int y, mo, d, h, mi, dow;
    local_parts(t, &y, &mo, &d, &h, &mi, &dow);
    snprintf(out, (size_t)n, "%d %s %d", d, SL_MON[mo - 1], y);
}

void sl_clock_label(long t, int h12, char *out, int n)
{
    int y, mo, d, h, mi, dow;
    local_parts(t, &y, &mo, &d, &h, &mi, &dow);
    if (h12)
        snprintf(out, (size_t)n, "%d:%02d %s", (h + 11) % 12 + 1, mi, h < 12 ? "AM" : "PM");
    else
        snprintf(out, (size_t)n, "%02d:%02d", h, mi);
}

void sl_date_time_label(long t, int h12, char *out, int n)
{
    char a[32], b[16];
    sl_date_label(t, a, sizeof(a));
    sl_clock_label(t, h12, b, sizeof(b));
    snprintf(out, (size_t)n, "%s, %s", a, b);
}

void sl_size_label(double bytes, char *out, int n)
{
    double gb = bytes / 1e9;
    if (bytes <= 0)
        snprintf(out, (size_t)n, "Unknown");
    else if (gb >= 1000)
        snprintf(out, (size_t)n, "%.2f TB", gb / 1000);
    else if (gb >= 1)
        snprintf(out, (size_t)n, "%.1f GB", gb);
    else
        snprintf(out, (size_t)n, "%.0f MB", bytes / 1e6 < 1 ? 1 : bytes / 1e6);
}

// ---------------------------------------------------------------------------
// Loading

void sl_data_log(sl_data *d, const char *fmt, ...)
{
    size_t len = strlen(d->load_log);
    if (len + 2 >= sizeof(d->load_log))
        return;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(d->load_log + len, sizeof(d->load_log) - len - 1, fmt, ap);
    va_end(ap);
    len = strlen(d->load_log);
    if (len + 1 < sizeof(d->load_log) && (len == 0 || d->load_log[len - 1] != '\n'))
    {
        d->load_log[len] = '\n';
        d->load_log[len + 1] = 0;
    }
}

const char *sl_region_of(const sl_game *g)
{
    // The first two letters of the content id say which PlayStation Store
    // the game is from. Homebrew packages use IV (or other made-up ones).
    static const struct { const char *code, *name; } k[] = {
        { "UP", "US and Americas" }, { "EP", "Europe" }, { "JP", "Japan" },
        { "HP", "Asia" }, { "KP", "Korea" }, { "IP", "Sony internal" }, { "IV", "Homebrew" },
    };
    const char *c = g->content_id;
    if (strlen(c) < 7 || c[6] != '-')
        return NULL;
    for (size_t i = 0; i < sizeof(k) / sizeof(k[0]); i++)
        if (c[0] == k[i].code[0] && c[1] == k[i].code[1])
            return k[i].name;
    return g->homebrew ? "Homebrew" : NULL;
}

int sl_data_find_game(const sl_data *d, const char *id)
{
    for (int i = 0; i < d->game_count; i++)
        if (strcmp(d->games[i].id, id) == 0)
            return i;
    return -1;
}

int sl_data_add_game(sl_data *d, const sl_game *g)
{
    if (d->game_count >= SL_MAX_GAMES)
        return -1;
    if (!d->games)
        d->games = calloc(SL_MAX_GAMES, sizeof(sl_game));
    if (!d->games)
        return -1;
    d->games[d->game_count] = *g;
    return d->game_count++;
}

void sl_data_add_session(sl_data *d, const sl_session *s)
{
    static int cap;
    if (!s->live && s->secs < g_min_secs)
        return;
    if (d->session_count == 0)
        cap = d->sessions ? cap : 0;
    if (d->session_count >= cap)
    {
        int ncap = cap ? cap * 2 : 1024;
        sl_session *p = realloc(d->sessions, sizeof(sl_session) * (size_t)ncap);
        if (!p)
            return;
        d->sessions = p;
        cap = ncap;
    }
    d->sessions[d->session_count++] = *s;
}

void sl_data_add_trophy_set(sl_data *d, const sl_trophy_set *t)
{
    sl_trophy_set *p = realloc(d->trophy_sets, sizeof(sl_trophy_set) * (size_t)(d->trophy_set_count + 1));
    if (!p)
        return;
    d->trophy_sets = p;
    d->trophy_sets[d->trophy_set_count++] = *t;
}

static void free_data(sl_data *d)
{
    for (int i = 0; i < d->trophy_set_count; i++)
        free(d->trophy_sets[i].list);
    free(d->trophy_sets);
    free(d->sessions);
    free(d->games);
    memset(d, 0, sizeof(*d));
}

// Homebrew that is a utility rather than a game. Title ids of well-known
// tools, then words their names use. The user can change any title's kind.
static const char *const k_tool_ids[] = {
    "APOL00004", "LAPY20006", "LAPY20009", "ITEM00001", "CHTM00777", "SSNE20000", "SLPL00001",
};
static const char *const k_tool_words[] = {
    "tool", "manager", "installer", "xplorer", "explorer", "ftp", "payload", "store", "temperature",
    "debug", "dumper", "backup", "updater", "cheat", "save", "patch", "pkg", "remote", "browser",
    "launcher", "settings", "server", "loader", "enabler", "toolbox", "goldhen", "fan control",
    "itemz", "sleepless",
};

static int has_word(const char *name, const char *word)
{
    size_t n = strlen(word);
    for (const char *p = name; *p; p++)
    {
        size_t i = 0;
        while (i < n && p[i] && tolower((unsigned char)p[i]) == word[i])
            i++;
        if (i == n)
            return 1;
    }
    return 0;
}

sl_kind sl_kind_guess(const sl_game *g)
{
    if (g->sys || g->where == W_SYSTEM)
        return K_SYSTEM;
    if (!g->homebrew || g->where == W_RETROARCH)
        return K_GAME;
    for (size_t i = 0; i < sizeof(k_tool_ids) / sizeof(k_tool_ids[0]); i++)
        if (strcmp(g->id, k_tool_ids[i]) == 0)
            return K_TOOL;
    for (size_t i = 0; i < sizeof(k_tool_words) / sizeof(k_tool_words[0]); i++)
        if (has_word(g->name, k_tool_words[i]))
            return K_TOOL;
    return K_GAME;
}

static int cmp_session(const void *a, const void *b)
{
    const sl_session *x = a, *y = b;
    return x->start < y->start ? -1 : x->start > y->start;
}

static void load(void)
{
    free_data(&g_data);
    memset(g_days_ok, 0, sizeof(g_days_ok));
    g_loaded = 1;   // loaders may ask for the data while it is being filled in
    g_data.today = local_midnight((long)time(NULL));
#ifdef __PS4__
    sl_load_console(&g_data, "");
#else
    // The desktop preview shows the mockup's example data unless it was given
    // a folder laid out like the console.
    if (g_root)
        sl_load_console(&g_data, g_root);
    else
        sl_load_demo(&g_data);
#endif
    for (int i = 0; i < g_data.game_count; i++)
        g_data.games[i].kind = g_data.games[i].kind_default = sl_kind_guess(&g_data.games[i]);
#ifdef __PS4__
    sl_console_apply_kinds(&g_data);
    sl_console_apply_merges(&g_data);
#else
    if (g_root)
    {
        sl_console_apply_kinds(&g_data);
        sl_console_apply_merges(&g_data);
    }
#endif
    if (g_data.session_count > 1)
        qsort(g_data.sessions, (size_t)g_data.session_count, sizeof(sl_session), cmp_session);
    if (g_data.session_count && !g_data.tracking_since)
        g_data.tracking_since = g_data.sessions[0].start;
}

const sl_data *sl_data_get(void)
{
    if (!g_loaded)
        load();
    return &g_data;
}

void sl_data_reload(void) { g_loaded = 0; }

void sl_data_refresh_drives(void)
{
    sl_data *d = (sl_data *)sl_data_get();
    if (d->demo)
        return;
#ifdef __PS4__
    sl_load_drives(d, "");
#else
    sl_load_drives(d, g_root ? g_root : "");
#endif
}

void sl_data_set_root(const char *root)
{
    g_root = root;
    sl_plat_set_root(root);
    g_loaded = 0;
}

void sl_data_set_options(int min_secs, int use_goldhen)
{
    if (min_secs != g_min_secs)
        g_loaded = 0;
    g_min_secs = min_secs;
    g_use_goldhen = use_goldhen;
}

int sl_data_initial_profile(void)
{
    const sl_data *d = sl_data_get();
    for (int i = 0; i < d->user_count; i++)
        if (d->users[i].id == d->initial_user && d->initial_user)
            return i;
    return d->user_count;
}

// ---------------------------------------------------------------------------
// Profiles

int sl_profile_count(void) { return sl_data_get()->user_count + 1; }
int sl_profile_all(void) { return sl_data_get()->user_count; }

const char *sl_profile_name(int p)
{
    const sl_data *d = sl_data_get();
    if (p >= 0 && p < d->user_count)
        return d->users[p].name;
    return "All users";
}

void sl_profile_initials(int p, char *out, int n)
{
    const sl_data *d = sl_data_get();
    if (p >= 0 && p < d->user_count && d->users[p].name[0])
    {
        // First letter, as UTF-8 (one to four bytes).
        const unsigned char *s = (const unsigned char *)d->users[p].name;
        int len = s[0] < 0x80 ? 1 : s[0] < 0xE0 ? 2 : s[0] < 0xF0 ? 3 : 4;
        if (len >= n)
            len = n - 1;
        memcpy(out, s, (size_t)len);
        out[len] = 0;
        if (len == 1 && out[0] >= 'a' && out[0] <= 'z')
            out[0] = (char)(out[0] - 32);
    }
    else
        snprintf(out, (size_t)n, "All");
}

int sl_session_in(const sl_session *s, int profile)
{
    const sl_data *d = sl_data_get();
    return profile >= d->user_count || s->user == profile;
}

// ---------------------------------------------------------------------------
// Totals

static int level_of(int mins)
{
    return mins == 0 ? 0 : mins < 60 ? 1 : mins < 150 ? 2 : mins < 260 ? 3 : 4;
}

const sl_day *sl_days(int profile)
{
    const sl_data *d = sl_data_get();
    if (profile < 0 || profile > d->user_count)
        profile = d->user_count;
    if (!g_days_ok[profile])
    {
        sl_day *out = g_days[profile];
        memset(out, 0, sizeof(g_days[0]));
        // Seconds per day first, so short sessions add up before rounding.
        static long secs[SL_DAYS];
        memset(secs, 0, sizeof(secs));
        for (int i = 0; i < d->session_count; i++)
        {
            const sl_session *s = &d->sessions[i];
            if (!sl_session_in(s, profile))
                continue;
            int day = sl_day_of(s->start);
            if (day < 0)
                continue;
            secs[day] += s->secs;
            out[day].sessions++;
        }
        for (int i = 0; i < SL_DAYS; i++)
        {
            out[i].mins = (int)((secs[i] + 30) / 60);
            out[i].level = level_of(out[i].mins);
        }
        g_days_ok[profile] = 1;
    }
    return g_days[profile];
}

// GoldHEN counts play per title for the whole console, so it is credited to
// "All users", and to a user only when they are the console's only user.
int sl_goldhen_shown(void)
{
    return g_use_goldhen;
}

static int goldhen_counts(const sl_data *d, int profile)
{
    return g_use_goldhen && (profile >= d->user_count || d->user_count == 1);
}

void sl_breakdown(int profile, int range, sl_ms *out)
{
    const sl_data *d = sl_data_get();
    memset(out, 0, sizeof(sl_ms) * (size_t)d->game_count);
    long *secs = calloc((size_t)d->game_count + 1, sizeof(long));
    if (!secs)
        return;
    for (int i = 0; i < d->session_count; i++)
    {
        const sl_session *s = &d->sessions[i];
        if (!sl_session_in(s, profile) || s->game < 0 || s->game >= d->game_count)
            continue;
        if (range > 0)
        {
            int day = sl_day_of(s->start);
            if (day < 0 || day < SL_DAYS - range)
                continue;
        }
        secs[s->game] += s->secs;
        out[s->game].s++;
    }
    for (int g = 0; g < d->game_count; g++)
    {
        long v = secs[g];
        if (range <= 0 && goldhen_counts(d, profile) && d->games[g].gh_secs > v)
            v = d->games[g].gh_secs;
        out[g].m = (int)((v + 30) / 60);
    }
    free(secs);
}

long sl_game_secs(int profile, int game, int *from_goldhen)
{
    const sl_data *d = sl_data_get();
    long v = 0;
    if (from_goldhen)
        *from_goldhen = 0;
    if (game < 0 || game >= d->game_count)
        return 0;
    for (int i = 0; i < d->session_count; i++)
        if (d->sessions[i].game == game && sl_session_in(&d->sessions[i], profile))
            v += d->sessions[i].secs;
    if (goldhen_counts(d, profile) && d->games[game].gh_secs > v)
    {
        v = d->games[game].gh_secs;
        if (from_goldhen)
            *from_goldhen = 1;
    }
    return v;
}

void sl_game_played(int profile, int game, long *first, long *last)
{
    const sl_data *d = sl_data_get();
    *first = *last = 0;
    for (int i = 0; i < d->session_count; i++)
    {
        const sl_session *s = &d->sessions[i];
        if (s->game != game || !sl_session_in(s, profile))
            continue;
        if (!*first || s->start < *first)
            *first = s->start;
        long end = s->start + s->secs;
        if (end > *last)
            *last = end;
    }
}

int sl_streak_current(const sl_day *days)
{
    int n = 0;
    // Today still counts as part of the streak before anything is played.
    int i = SL_DAYS - 1;
    if (days[i].mins == 0)
        i--;
    for (; i >= 0 && days[i].mins > 0; i--)
        n++;
    return n;
}

int sl_streak_longest(const sl_day *days)
{
    int best = 0, run = 0;
    for (int i = 0; i < SL_DAYS; i++)
    {
        run = days[i].mins > 0 ? run + 1 : 0;
        if (run > best)
            best = run;
    }
    return best;
}

int sl_day_sessions(int profile, int day, const sl_session **out, int max)
{
    const sl_data *d = sl_data_get();
    int n = 0;
    for (int i = 0; i < d->session_count && n < max; i++)
    {
        const sl_session *s = &d->sessions[i];
        if (sl_session_in(s, profile) && sl_day_of(s->start) == day)
            out[n++] = s;
    }
    return n;
}

const sl_trophy_set *sl_trophies_for(int user, int game)
{
    const sl_data *d = sl_data_get();
    for (int i = 0; i < d->trophy_set_count; i++)
        if (d->trophy_sets[i].user == user && d->trophy_sets[i].game == game)
            return &d->trophy_sets[i];
    return NULL;
}

// ---------------------------------------------------------------------------
// Game icons: initials on a colour picked from the name, so each game keeps
// its colour. The mockup's games keep the mockup's colours.

typedef struct { const char *name, *initials; unsigned bg, fg; } icon;
static const icon k_icons[] = {
    { "Bloodborne", "Bb", 0x3a2d52, 0xd7c8f0 },
    { "Red Dead Redemption 2", "RD", 0x5a2a1c, 0xf4c3a8 },
    { "God of War", "GW", 0x24365c, 0xb9d0f5 },
    { "Ghost of Tsushima", "GT", 0x4d3a14, 0xf0d89a },
    { "The Last of Us Remastered", "LU", 0x1f3d33, 0xa8e0c8 },
    { "Super Metroid (SNES)", "SM", 0x3d2350, 0xe2b8f5 },
    { "The Witcher 3", "W3", 0x40291c, 0xe8c4a4 },
    { "Horizon Zero Dawn", "HZ", 0x173d4a, 0xa8dcef },
    { "Media Player", "MP", 0x2a3142, 0xc3cbd8 },
    { "Jak and Daxter (PS2)", "JD", 0x4a3a12, 0xf2d98c },
    { "Spyro the Dragon (PS1)", "Sp", 0x3b1f4f, 0xdcb4f7 },
    { "Daxter (PSP)", "Dx", 0x47301a, 0xf0c89c },
};
static const unsigned k_palette[][2] = {
    { 0x3a2d52, 0xd7c8f0 }, { 0x5a2a1c, 0xf4c3a8 }, { 0x24365c, 0xb9d0f5 }, { 0x4d3a14, 0xf0d89a },
    { 0x1f3d33, 0xa8e0c8 }, { 0x3d2350, 0xe2b8f5 }, { 0x40291c, 0xe8c4a4 }, { 0x173d4a, 0xa8dcef },
    { 0x4a3a12, 0xf2d98c }, { 0x47301a, 0xf0c89c },
};

static int is_word_char(unsigned char ch) { return (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9'); }

void sl_game_icon_colors(const char *name, char *initials, int n, unsigned *bg, unsigned *fg)
{
    for (size_t i = 0; i < sizeof(k_icons) / sizeof(k_icons[0]); i++)
        if (strcmp(k_icons[i].name, name) == 0)
        {
            snprintf(initials, (size_t)n, "%s", k_icons[i].initials);
            *bg = k_icons[i].bg;
            *fg = k_icons[i].fg;
            return;
        }
    // Two letters: the first letters of the first two words (skipping "The"),
    // or the first two letters of a one-word name.
    const char *p = name;
    if (strncmp(p, "The ", 4) == 0 && p[4])
        p += 4;
    char a = 0, b = 0;
    int word = 0;
    for (const unsigned char *s = (const unsigned char *)p; *s && !b; s++)
    {
        if (is_word_char(*s) && !word)
        {
            if (!a) a = (char)*s;
            else b = (char)*s;
        }
        word = is_word_char(*s);
    }
    if (a && !b)
        for (const unsigned char *s = (const unsigned char *)p; *s; s++)
            if (is_word_char(*s) && (char)*s != a) { b = (char)*s; break; }
    if (!a)
        a = '?';
    if (a >= 'a' && a <= 'z') a = (char)(a - 32);
    snprintf(initials, (size_t)n, b ? "%c%c" : "%c", a, b);
    unsigned h = 5381;
    for (const unsigned char *s = (const unsigned char *)name; *s; s++)
        h = h * 33 + *s;
    size_t k = h % (sizeof(k_palette) / sizeof(k_palette[0]));
    *bg = k_palette[k][0];
    *fg = k_palette[k][1];
}
