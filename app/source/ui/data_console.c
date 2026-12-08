// Reads the console: users, installed games, add-ons, saves, trophies,
// GoldHEN's play counts and patch files, RetroArch runtime logs, drives, and
// the sessions the tracker recorded. See data.h.
//
// Every path starts with `root`: "" on the PS4, a folder laid out like the
// console's on the desktop. What was read, and what wasn't, goes to
// load_log for the diagnostics report.

#include "data.h"
#include "platform.h"
#include "store.h"
#include "../third_party/sqlite3.h"

#include <ctype.h>
#include <dirent.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <time.h>

static char g_root[256];

static void path_of(char *out, size_t n, const char *fmt, ...) __attribute__((format(printf, 3, 4)));

static void path_of(char *out, size_t n, const char *fmt, ...)
{
    int len = snprintf(out, n, "%s", g_root);
    if (len < 0 || (size_t)len >= n)
        len = 0;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(out + len, n - (size_t)len, fmt, ap);
    va_end(ap);
}

static int is_dir(const char *p)
{
    struct stat st;
    return stat(p, &st) == 0 && S_ISDIR(st.st_mode);
}

static int is_file(const char *p)
{
    struct stat st;
    return stat(p, &st) == 0 && S_ISREG(st.st_mode);
}

static char *read_all(const char *p, size_t max)
{
    FILE *f = fopen(p, "rb");
    if (!f)
        return NULL;
    size_t cap = 4096, len = 0;
    char *buf = malloc(cap + 1);
    while (buf)
    {
        size_t got = fread(buf + len, 1, cap - len, f);
        len += got;
        if (got == 0 || len >= max)
            break;
        if (len == cap)
        {
            char *b = realloc(buf, cap * 2 + 1);
            if (!b)
                break;
            buf = b;
            cap *= 2;
        }
    }
    fclose(f);
    if (buf)
        buf[len] = 0;
    return buf;
}

static int is_hex_id(const char *s)
{
    if (strlen(s) != 8)
        return 0;
    for (int i = 0; i < 8; i++)
        if (!isxdigit((unsigned char)s[i]))
            return 0;
    return 1;
}

// "2026-12-08 19:44:08.009" or "2026-12-04T18:11:26.00Z", in UTC.
static long parse_utc(const char *s)
{
    int y, mo, d, h = 0, mi = 0, se = 0;
    if (!s || sscanf(s, "%d-%d-%d%*c%d:%d:%d", &y, &mo, &d, &h, &mi, &se) < 3 || y < 1990)
        return 0;
    return sl_days_from_civil(y, mo, d) * 86400L + h * 3600L + mi * 60L + se;
}

static const char *col_text(sqlite3_stmt *st, int i)
{
    const unsigned char *t = sqlite3_column_text(st, i);
    return t ? (const char *)t : "";
}

static sqlite3 *open_db(sl_data *d, const char *path)
{
    sqlite3 *db = NULL;
    if (!is_file(path))
    {
        sl_data_log(d, "  not found: %s", path);
        return NULL;
    }
    if (sqlite3_open_v2(path, &db, SQLITE_OPEN_READONLY, NULL) != SQLITE_OK)
    {
        sl_data_log(d, "  could not open %s: %s", path, db ? sqlite3_errmsg(db) : "out of memory");
        sqlite3_close(db);
        return NULL;
    }
    return db;
}

static sqlite3_stmt *prepare(sl_data *d, sqlite3 *db, const char *sql)
{
    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) != SQLITE_OK)
    {
        sl_data_log(d, "  query failed (%s): %.80s", sqlite3_errmsg(db), sql);
        return NULL;
    }
    return st;
}

static void init_game(sl_game *g, const char *id, const char *name)
{
    memset(g, 0, sizeof(*g));
    snprintf(g->id, sizeof(g->id), "%s", id);
    snprintf(g->name, sizeof(g->name), "%s", name && name[0] ? name : id);
    g->where = W_UNINSTALLED;
    g->addons = -1;
    g->gh_secs = -1;
    g->gh_launches = -1;
    g->status = -1;
}

// Known or a new uninstalled game for a title id; -1 when full.
static int game_for(sl_data *d, const char *id)
{
    int i = sl_data_find_game(d, id);
    if (i >= 0)
        return i;
    sl_game g;
    char name[128];
    init_game(&g, id, sl_store_title_name(id, name, sizeof(name)) ? name : id);
    g.homebrew = strncmp(id, "CUSA", 4) != 0;
    sl_store_content_id(id, g.content_id, sizeof(g.content_id));
    return sl_data_add_game(d, &g);
}

// ---------------------------------------------------------------------------
// Users

typedef struct { uint32_t id; char name[32]; int sessions, trophies; } user_cand;

static user_cand g_cand[SL_MAX_USERS];
static int g_cand_n;

static int cand_of(uint32_t id, int add)
{
    for (int i = 0; i < g_cand_n; i++)
        if (g_cand[i].id == id)
            return i;
    if (!add || g_cand_n >= SL_MAX_USERS || id == 0)
        return -1;
    memset(&g_cand[g_cand_n], 0, sizeof(g_cand[0]));
    g_cand[g_cand_n].id = id;
    sl_plat_user_name(id, g_cand[g_cand_n].name, sizeof(g_cand[0].name));
    return g_cand_n++;
}

static void find_users(sl_data *d)
{
    char p[300];
    g_cand_n = 0;
    path_of(p, sizeof(p), "/user/home");
    DIR *dir = opendir(p);
    if (!dir)
    {
        sl_data_log(d, "users: cannot list %s", p);
        return;
    }
    struct dirent *e;
    while ((e = readdir(dir)))
        if (is_hex_id(e->d_name))
            cand_of((uint32_t)strtoul(e->d_name, NULL, 16), 1);
    closedir(dir);
    // Oldest account first, as the PS4 numbers them.
    for (int i = 1; i < g_cand_n; i++)
        for (int j = i; j > 0 && g_cand[j].id < g_cand[j - 1].id; j--)
        {
            user_cand t = g_cand[j]; g_cand[j] = g_cand[j - 1]; g_cand[j - 1] = t;
        }
}

// Keeps users with a name, sessions or trophies. Unnamed ones become "User 2"...
static void finish_users(sl_data *d)
{
    d->user_count = 0;
    for (int i = 0; i < g_cand_n; i++)
    {
        user_cand *c = &g_cand[i];
        if (!c->name[0] && !c->sessions && !c->trophies)
            continue;
        sl_user *u = &d->users[d->user_count++];
        u->id = c->id;
        if (c->name[0])
            snprintf(u->name, sizeof(u->name), "%s", c->name);
        else
            snprintf(u->name, sizeof(u->name), "User %d", d->user_count);
    }
    sl_data_log(d, "users: %d (of %d accounts in /user/home)", d->user_count, g_cand_n);
}

static int user_index(const sl_data *d, uint32_t id)
{
    for (int i = 0; i < d->user_count; i++)
        if (d->users[i].id == id)
            return i;
    return -1;
}

// ---------------------------------------------------------------------------
// Installed games (app.db)

static void read_apps(sl_data *d)
{
    char p[300];
    path_of(p, sizeof(p), "/system_data/priv/mms/app.db");
    sqlite3 *db = open_db(d, p);
    if (!db)
        return;
    int before = d->game_count;
    sqlite3_stmt *tables = prepare(d, db, "SELECT name FROM sqlite_master WHERE type='table' AND name LIKE 'tbl_appbrowse_%'");
    while (tables && sqlite3_step(tables) == SQLITE_ROW)
    {
        char sql[400], table[64];
        snprintf(table, sizeof(table), "%s", col_text(tables, 0));
        int ok = 1;
        for (const char *t = table; *t; t++)
            ok &= isalnum((unsigned char)*t) || *t == '_';
        if (!ok)
            continue;
        snprintf(sql, sizeof(sql),
                 "SELECT titleId, titleName, category, contentSize, installDate, hddLocation, metaDataPath "
                 "FROM %s WHERE category IS NOT NULL", table);
        sqlite3_stmt *st = prepare(d, db, sql);
        while (st && sqlite3_step(st) == SQLITE_ROW)
        {
            const char *id = col_text(st, 0), *cat = col_text(st, 2), *meta = col_text(st, 6);
            if (!id[0] || strlen(id) >= sizeof(((sl_game *)0)->id) || sl_data_find_game(d, id) >= 0)
                continue;
            sl_game g;
            init_game(&g, id, col_text(st, 1));
            g.sys = strncmp(cat, "gdi", 3) == 0 || strncmp(cat, "gda", 3) == 0 ||
                    strncmp(meta, "/system_ex", 10) == 0 || strncmp(id, "NPXS", 4) == 0;
            g.homebrew = !g.sys && (strcmp(cat, "gde") == 0 || strncmp(id, "CUSA", 4) != 0);
            g.bytes = (double)sqlite3_column_int64(st, 3);
            g.installed = parse_utc(col_text(st, 4));
            g.where = sqlite3_column_int(st, 5) != 0 ? W_EXTERNAL : W_INTERNAL;
            if (g.sys)
                g.where = W_SYSTEM;
            g.addons = 0;
            sl_data_add_game(d, &g);
        }
        sqlite3_finalize(st);
    }
    sqlite3_finalize(tables);

    // Versions and update times. APP_VER is the installed patch; VERSION the
    // version on the disc or base package.
    sqlite3_stmt *st = prepare(d, db, "SELECT titleId, key, val FROM tbl_appinfo WHERE key IN ('APP_VER','VERSION','#_mtime','#_size','CONTENT_ID')");
    while (st && sqlite3_step(st) == SQLITE_ROW)
    {
        int i = sl_data_find_game(d, col_text(st, 0));
        if (i < 0)
            continue;
        sl_game *g = &d->games[i];
        const char *key = col_text(st, 1), *val = col_text(st, 2);
        if (strcmp(key, "APP_VER") == 0 && val[0])
            snprintf(g->ver, sizeof(g->ver), "%s", val);
        else if (strcmp(key, "VERSION") == 0 && !g->ver[0] && val[0])
            snprintf(g->ver, sizeof(g->ver), "%s", val);
        else if (strcmp(key, "#_mtime") == 0)
            g->updated = parse_utc(val);
        else if (strcmp(key, "CONTENT_ID") == 0 && strlen(val) >= 7 && strlen(val) < sizeof(g->content_id))
            snprintf(g->content_id, sizeof(g->content_id), "%s", val);
        else if (strcmp(key, "#_size") == 0 && g->bytes <= 0)
            g->bytes = (double)sqlite3_column_int64(st, 2);
    }
    sqlite3_finalize(st);
    // Only a change well after the install counts as an update.
    for (int i = before; i < d->game_count; i++)
    {
        sl_game *g = &d->games[i];
        if (g->updated && g->installed && g->updated < g->installed + 600)
            g->updated = 0;
        if (g->ver[0] == '0' && g->ver[1] && isdigit((unsigned char)g->ver[1]))
            memmove(g->ver, g->ver + 1, strlen(g->ver));   // "01.13" reads as "1.13"
    }
    sqlite3_close(db);
    sl_data_log(d, "app.db: %d installed titles", d->game_count - before);
}

static void read_addons(sl_data *d)
{
    char p[300];
    path_of(p, sizeof(p), "/system_data/priv/mms/addcont.db");
    sqlite3 *db = open_db(d, p);
    if (!db)
        return;
    int total = 0;
    sqlite3_stmt *st = prepare(d, db, "SELECT title_id, COUNT(*) FROM addcont WHERE status = 0 GROUP BY title_id");
    while (st && sqlite3_step(st) == SQLITE_ROW)
    {
        int i = sl_data_find_game(d, col_text(st, 0));
        if (i >= 0 && d->games[i].where != W_UNINSTALLED)
        {
            d->games[i].addons = sqlite3_column_int(st, 1);
            total += d->games[i].addons;
        }
    }
    sqlite3_finalize(st);
    sqlite3_close(db);
    sl_data_log(d, "addcont.db: %d add-ons for installed games", total);
}

// ---------------------------------------------------------------------------
// Trophy set ids from each game's npbind.dat

static void read_npbind(sl_data *d)
{
    int found = 0;
    for (int i = 0; i < d->game_count; i++)
    {
        sl_game *g = &d->games[i];
        if (g->sys || g->where == W_UNINSTALLED)
            continue;
        char p[300];
        path_of(p, sizeof(p), "/user/appmeta/%s/npbind.dat", g->id);
        if (!is_file(p))
            path_of(p, sizeof(p), "/system_data/priv/appmeta/%s/npbind.dat", g->id);
        FILE *f = fopen(p, "rb");
        if (!f)
            continue;
        unsigned char buf[4096];
        size_t n = fread(buf, 1, sizeof(buf), f);
        fclose(f);
        for (size_t k = 0; k + 12 <= n; k++)
        {
            if (memcmp(buf + k, "NPWR", 4) != 0)
                continue;
            int ok = buf[k + 9] == '_';
            for (int j = 4; j < 9 && ok; j++)
                ok = isdigit(buf[k + j]);
            ok = ok && isdigit(buf[k + 10]) && isdigit(buf[k + 11]);
            if (ok)
            {
                memcpy(g->npcomm, buf + k, 12);
                g->npcomm[12] = 0;
                found++;
                break;
            }
        }
    }
    sl_data_log(d, "npbind.dat: trophy ids for %d games", found);
}

// ---------------------------------------------------------------------------
// GoldHEN

static void read_goldhen(sl_data *d)
{
    char p[300];
    path_of(p, sizeof(p), "/data/GoldHEN/stats");
    DIR *dir = opendir(p);
    if (dir)
    {
        struct dirent *e;
        int n = 0;
        while ((e = readdir(dir)))
        {
            size_t len = strlen(e->d_name);
            if (len < 5 || len > 30 || strcasecmp(e->d_name + len - 4, ".ini") != 0)
                continue;
            char id[32], fp[600];
            snprintf(id, sizeof(id), "%.*s", (int)(len - 4), e->d_name);
            snprintf(fp, sizeof(fp), "%s/%s", p, e->d_name);
            char *t = read_all(fp, 4096);
            if (!t)
                continue;
            long played = -1, starts = -1;
            for (char *line = strtok(t, "\r\n"); line; line = strtok(NULL, "\r\n"))
            {
                char *eq = strchr(line, '=');
                if (!eq)
                    continue;
                long v = strtol(eq + 1, NULL, 10);
                if (strncasecmp(line, "Time_Played", 11) == 0)
                    played = v;
                else if (strncasecmp(line, "Game_Starts", 11) == 0)
                    starts = v;
            }
            free(t);
            if (played < 0)
                continue;
            int gi = game_for(d, id);
            if (gi < 0)
                continue;
            d->games[gi].gh_secs = played;
            d->games[gi].gh_launches = starts;
            n++;
        }
        closedir(dir);
        d->goldhen_titles = n;
        sl_data_log(d, "GoldHEN stats: %d titles", n);
    }
    else
        sl_data_log(d, "GoldHEN stats: no folder");

    // Patch files are named after the title id; cheat files start with it.
    for (int i = 0; i < d->game_count; i++)
    {
        path_of(p, sizeof(p), "/data/GoldHEN/patches/xml/%s.xml", d->games[i].id);
        d->games[i].patches = is_file(p);
    }
    static const char *const cheat_dirs[] = { "json", "shn", "mc4" };
    for (int k = 0; k < 3; k++)
    {
        path_of(p, sizeof(p), "/data/GoldHEN/cheats/%s", cheat_dirs[k]);
        DIR *cd = opendir(p);
        if (!cd)
            continue;
        struct dirent *e;
        while ((e = readdir(cd)))
        {
            char id[16];
            if (strlen(e->d_name) < 10)
                continue;
            snprintf(id, sizeof(id), "%.9s", e->d_name);
            int i = sl_data_find_game(d, id);
            if (i >= 0)
                d->games[i].cheats++;
        }
        closedir(cd);
    }
}

// ---------------------------------------------------------------------------
// Saves: /user/home/<user>/savedata/<title>/sdimg_*

static void read_saves(sl_data *d)
{
    int total = 0;
    for (int u = 0; u < g_cand_n; u++)
    {
        char p[300];
        path_of(p, sizeof(p), "/user/home/%08x/savedata", g_cand[u].id);
        DIR *dir = opendir(p);
        if (!dir)
            continue;
        struct dirent *e;
        while ((e = readdir(dir)))
        {
            int gi = e->d_name[0] != '.' ? sl_data_find_game(d, e->d_name) : -1;
            if (gi < 0)
                continue;
            char sp[600];
            snprintf(sp, sizeof(sp), "%s/%s", p, e->d_name);
            DIR *sd = opendir(sp);
            if (!sd)
                continue;
            struct dirent *f;
            while ((f = readdir(sd)))
            {
                if (strncmp(f->d_name, "sdimg_", 6) != 0)
                    continue;
                char fp[900];
                struct stat st;
                snprintf(fp, sizeof(fp), "%s/%s", sp, f->d_name);
                d->games[gi].saves++;
                total++;
                if (stat(fp, &st) == 0)
                    d->games[gi].save_bytes += (double)st.st_size;
            }
            closedir(sd);
        }
        closedir(dir);
    }
    sl_data_log(d, "saves: %d save files", total);
}

// ---------------------------------------------------------------------------
// RetroArch runtime logs: logs/playlogs/<core>/<game>.lrtl, JSON with
// "runtime": "H:MM:SS" and "last_played": "YYYY-MM-DD HH:MM:SS" (local time).

static const char *json_str(const char *t, const char *key, char *out, int n)
{
    const char *k = strstr(t, key);
    if (!k)
        return NULL;
    const char *c = strchr(k + strlen(key), ':');
    const char *q = c ? strchr(c, '"') : NULL;
    const char *e = q ? strchr(q + 1, '"') : NULL;
    if (!e)
        return NULL;
    snprintf(out, (size_t)n, "%.*s", (int)(e - q - 1), q + 1);
    return out;
}

static void read_retroarch(sl_data *d)
{
    static const char *const bases[] = { "/data/retroarch/logs/playlogs", "/data/self/retroarch/logs/playlogs" };
    d->retroarch_logs = 0;
    for (int b = 0; b < 2; b++)
    {
        char p[300];
        path_of(p, sizeof(p), "%s", bases[b]);
        DIR *dir = opendir(p);
        if (!dir)
            continue;
        struct dirent *core;
        while ((core = readdir(dir)))
        {
            if (core->d_name[0] == '.')
                continue;
            char cp[600];
            snprintf(cp, sizeof(cp), "%s/%s", p, core->d_name);
            DIR *cd = opendir(cp);
            if (!cd)
                continue;
            struct dirent *e;
            while ((e = readdir(cd)))
            {
                size_t len = strlen(e->d_name);
                if (len < 6 || strcasecmp(e->d_name + len - 5, ".lrtl") != 0)
                    continue;
                char fp[900], rt[32], lp[32];
                snprintf(fp, sizeof(fp), "%s/%s", cp, e->d_name);
                char *t = read_all(fp, 8192);
                if (!t)
                    continue;
                int h = 0, m = 0, s = 0;
                if (json_str(t, "\"runtime\"", rt, sizeof(rt)) && sscanf(rt, "%d:%d:%d", &h, &m, &s) == 3)
                {
                    // A stable id from the core and file name.
                    char id[32], name[128];
                    unsigned hash = 2166136261u;
                    for (const char *x = core->d_name; *x; x++) hash = (hash ^ (unsigned char)*x) * 16777619u;
                    for (const char *x = e->d_name; *x; x++) hash = (hash ^ (unsigned char)*x) * 16777619u;
                    snprintf(id, sizeof(id), "RA-%08x", hash);
                    snprintf(name, sizeof(name), "%.*s", (int)(len - 5), e->d_name);
                    int gi = sl_data_find_game(d, id);
                    if (gi < 0)
                    {
                        sl_game g;
                        init_game(&g, id, name);
                        g.where = W_RETROARCH;
                        snprintf(g.core, sizeof(g.core), "%.47s", core->d_name);
                        gi = sl_data_add_game(d, &g);
                    }
                    if (gi >= 0)
                    {
                        d->games[gi].gh_secs = h * 3600L + m * 60L + s;
                        if (json_str(t, "\"last_played\"", lp, sizeof(lp)))
                        {
                            int y, mo, dd, hh = 0, mi = 0, se = 0;
                            if (sscanf(lp, "%d-%d-%d %d:%d:%d", &y, &mo, &dd, &hh, &mi, &se) >= 3)
                            {
                                struct tm tmv;
                                memset(&tmv, 0, sizeof(tmv));
                                tmv.tm_year = y - 1900; tmv.tm_mon = mo - 1; tmv.tm_mday = dd;
                                tmv.tm_hour = hh; tmv.tm_min = mi; tmv.tm_sec = se; tmv.tm_isdst = -1;
                                d->games[gi].ra_last = (long)mktime(&tmv);
                            }
                        }
                        d->retroarch_logs++;
                    }
                }
                free(t);
            }
            closedir(cd);
        }
        closedir(dir);
    }
    sl_data_log(d, "RetroArch: %d runtime logs", d->retroarch_logs);
}

// ---------------------------------------------------------------------------
// Sessions from the tracker

typedef struct { char title[32]; uint32_t user; long start; int secs, recovered, live; } raw_session;

static raw_session *g_raw;
static int g_raw_n, g_raw_cap;

static void add_raw(const raw_session *r)
{
    if (g_raw_n == g_raw_cap)
    {
        int cap = g_raw_cap ? g_raw_cap * 2 : 256;
        raw_session *p = realloc(g_raw, sizeof(raw_session) * (size_t)cap);
        if (!p)
            return;
        g_raw = p;
        g_raw_cap = cap;
    }
    g_raw[g_raw_n++] = *r;
}

static void read_sessions(sl_data *d)
{
    char p[300];
    g_raw_n = 0;
    path_of(p, sizeof(p), "/data/sleepless/sessions.log");
    char *t = read_all(p, 32u << 20);
    int ends = 0, bad = 0;
    // Starts without an end yet, to pair with live heartbeat files.
    typedef struct { char title[32]; uint32_t user; long start; } open_start;
    static open_start open[64];
    int open_n = 0;
    if (t)
    {
        char *save = NULL;
        for (char *line = strtok_r(t, "\r\n", &save); line; line = strtok_r(NULL, "\r\n", &save))
        {
            char kind[8], title[32], user[16];
            long when = 0, secs = 0;
            if (sscanf(line, "%7[^|]|%ld|%31[^|]|%15[^|]|%ld", kind, &when, title, user, &secs) < 4)
            {
                bad++;
                continue;
            }
            if (strcmp(kind, "START") == 0)
            {
                // A new start for the same title replaces an unfinished one.
                int k = 0;
                for (; k < open_n; k++)
                    if (strcmp(open[k].title, title) == 0)
                        break;
                if (k == open_n && open_n < 64)
                    open_n++;
                if (k < 64)
                {
                    snprintf(open[k].title, sizeof(open[k].title), "%s", title);
                    open[k].user = (uint32_t)strtoul(user, NULL, 16);
                    open[k].start = when;
                }
            }
            else if (strcmp(kind, "END") == 0)
            {
                if (secs < 0 || secs > 7 * 86400L || when <= 0)
                {
                    bad++;
                    continue;
                }
                raw_session r;
                memset(&r, 0, sizeof(r));
                snprintf(r.title, sizeof(r.title), "%s", title);
                r.user = (uint32_t)strtoul(user, NULL, 16);
                r.start = when - secs;
                r.secs = (int)secs;
                r.recovered = strstr(line, "|recovered") != NULL;
                add_raw(&r);
                ends++;
                for (int k = 0; k < open_n; k++)
                    if (strcmp(open[k].title, title) == 0)
                    {
                        open[k] = open[--open_n];
                        break;
                    }
            }
        }
        free(t);
        sl_data_log(d, "sessions.log: %d sessions%s", ends, bad ? " (some lines could not be read)" : "");
    }
    else
        sl_data_log(d, "sessions.log: not found (nothing recorded yet)");

    // Games running now: live/<title>.txt is "title|user|start|last heartbeat".
    path_of(p, sizeof(p), "/data/sleepless/live");
    DIR *dir = opendir(p);
    long now = (long)time(NULL);
    if (dir)
    {
        struct dirent *e;
        while ((e = readdir(dir)))
        {
            size_t len = strlen(e->d_name);
            if (len < 5 || strcmp(e->d_name + len - 4, ".txt") != 0)
                continue;
            char fp[700];
            snprintf(fp, sizeof(fp), "%s/%s", p, e->d_name);
            char *lt = read_all(fp, 512);
            if (!lt)
                continue;
            raw_session r;
            memset(&r, 0, sizeof(r));
            unsigned user = 0;
            long start = 0, last = 0;
            if (sscanf(lt, "%31[^|]|%x|%ld|%ld", r.title, &user, &start, &last) == 4 && start > 0 && last >= start)
            {
                r.user = user;
                r.start = start;
                if (now - last < 120)
                {
                    r.live = 1;
                    r.secs = (int)(now - start);
                }
                else
                {
                    r.recovered = 1;
                    r.secs = (int)(last - start);
                }
                // Skip it if the log already has this session's end.
                int dup = 0;
                for (int i = 0; i < g_raw_n && !dup; i++)
                    dup = strcmp(g_raw[i].title, r.title) == 0 && labs(g_raw[i].start - r.start) < 5;
                if (!dup && r.secs >= 0)
                    add_raw(&r);
            }
            free(lt);
        }
        closedir(dir);
    }
    for (int i = 0; i < g_raw_n; i++)
    {
        int c = cand_of(g_raw[i].user, 1);
        if (c >= 0)
            g_cand[c].sessions++;
    }
}

static void add_sessions(sl_data *d)
{
    int dropped = 0;
    for (int i = 0; i < g_raw_n; i++)
    {
        raw_session *r = &g_raw[i];
        if (sl_store_session_deleted(r->title, r->user, r->start))
        {
            dropped++;
            continue;
        }
        int gi = game_for(d, r->title);
        if (gi < 0)
            continue;
        sl_session s;
        memset(&s, 0, sizeof(s));
        s.game = gi;
        s.user = user_index(d, r->user);
        s.start = r->start;
        s.secs = r->secs;
        s.recovered = r->recovered;
        s.live = r->live;
        sl_data_add_session(d, &s);
    }
    if (dropped)
        sl_data_log(d, "  %d sessions left out (deleted in sleepless)", dropped);
    free(g_raw);
    g_raw = NULL;
    g_raw_n = g_raw_cap = 0;
}

// ---------------------------------------------------------------------------
// Trophies: /user/home/<user>/trophy/db/trophy_local.db

static void simple_name(const char *in, char *out, int n)
{
    int k = 0;
    for (const unsigned char *s = (const unsigned char *)in; *s && k < n - 1; s++)
        if (isalnum(*s))
            out[k++] = (char)tolower(*s);
    out[k] = 0;
}

static int game_for_trophies(const sl_data *d, const char *npcomm, const char *name)
{
    for (int i = 0; i < d->game_count; i++)
        if (d->games[i].npcomm[0] && strcmp(d->games[i].npcomm, npcomm) == 0)
            return i;
    char a[128], b[128];
    simple_name(name, a, sizeof(a));
    if (!a[0])
        return -1;
    for (int i = 0; i < d->game_count; i++)
    {
        if (d->games[i].sys || d->games[i].where == W_RETROARCH)
            continue;
        simple_name(d->games[i].name, b, sizeof(b));
        if (strcmp(a, b) == 0)
            return i;
    }
    return -1;
}

static void read_trophies(sl_data *d)
{
    int sets = 0, unlocked = 0;
    for (int u = 0; u < g_cand_n; u++)
    {
        char p[300];
        path_of(p, sizeof(p), "/user/home/%08x/trophy/db/trophy_local.db", g_cand[u].id);
        if (!is_file(p))
            continue;
        sqlite3 *db = open_db(d, p);
        if (!db)
            continue;
        g_cand[u].trophies = 1;
        sqlite3_stmt *st = prepare(d, db,
            "SELECT id, trophy_title_id, title, trophy_num, unlocked_trophy_num, "
            "platinum_num, gold_num, silver_num, bronze_num, "
            "unlocked_platinum_num, unlocked_gold_num, unlocked_silver_num, unlocked_bronze_num, time_last_unlocked "
            "FROM tbl_trophy_title");
        while (st && sqlite3_step(st) == SQLITE_ROW)
        {
            sl_trophy_set t;
            memset(&t, 0, sizeof(t));
            t.user = u;     // candidate index for now, changed to the user index below
            int row_id = sqlite3_column_int(st, 0);
            snprintf(t.npcomm, sizeof(t.npcomm), "%s", col_text(st, 1));
            snprintf(t.name, sizeof(t.name), "%s", col_text(st, 2));
            t.total = sqlite3_column_int(st, 3);
            t.got = sqlite3_column_int(st, 4);
            for (int k = 0; k < 4; k++)
            {
                t.total_grade[k + 1] = sqlite3_column_int(st, 5 + k);
                t.got_grade[k + 1] = sqlite3_column_int(st, 9 + k);
            }
            t.last = parse_utc(col_text(st, 13));
            t.game = game_for_trophies(d, t.npcomm, t.name);
            if (t.game < 0 && t.npcomm[0] && t.name[0])
            {
                // A game that is no longer installed: list it by its trophy set,
                // so it still shows in the Library with its trophies.
                sl_game g;
                init_game(&g, t.npcomm, t.name);
                snprintf(g.npcomm, sizeof(g.npcomm), "%s", t.npcomm);
                g.where = W_UNINSTALLED;
                t.game = sl_data_add_game(d, &g);
            }
            if (t.game >= 0)
            {
                d->games[t.game].trophy_sets++;
                if (!d->games[t.game].npcomm[0])
                    snprintf(d->games[t.game].npcomm, sizeof(d->games[t.game].npcomm), "%s", t.npcomm);
            }

            sqlite3_stmt *fl = prepare(d, db,
                "SELECT grade, hidden, unlocked, time_unlocked, time_unlocked_uc, title, description "
                "FROM tbl_trophy_flag WHERE title_id = ? ORDER BY trophyid");
            if (fl)
            {
                sqlite3_bind_int(fl, 1, row_id);
                int cap = 0;
                while (sqlite3_step(fl) == SQLITE_ROW)
                {
                    if (t.count == cap)
                    {
                        cap = cap ? cap * 2 : 64;
                        sl_trophy *nl = realloc(t.list, sizeof(sl_trophy) * (size_t)cap);
                        if (!nl)
                            break;
                        t.list = nl;
                    }
                    sl_trophy *tr = &t.list[t.count++];
                    memset(tr, 0, sizeof(*tr));
                    tr->grade = sqlite3_column_int(fl, 0);
                    if (tr->grade < 1 || tr->grade > 4)
                        tr->grade = SL_GRADE_BRONZE;
                    tr->hidden = sqlite3_column_int(fl, 1);
                    if (sqlite3_column_int(fl, 2))
                    {
                        tr->when = parse_utc(col_text(fl, 3));
                        if (!tr->when)
                            tr->when = parse_utc(col_text(fl, 4));
                        if (!tr->when)
                            tr->when = 1;   // unlocked, time unknown
                        unlocked++;
                    }
                    snprintf(tr->name, sizeof(tr->name), "%s", col_text(fl, 5));
                    snprintf(tr->desc, sizeof(tr->desc), "%s", col_text(fl, 6));
                }
                sqlite3_finalize(fl);
            }
            sl_data_add_trophy_set(d, &t);
            sets++;
        }
        sqlite3_finalize(st);
        sqlite3_close(db);
    }
    sl_data_log(d, "trophies: %d sets, %d unlocked", sets, unlocked);
}

// ---------------------------------------------------------------------------
// Drives

// A drive's size is believed only when it is real: an empty mount point
// (such as /mnt/ext0 with no extended storage) reports a tiny size, and a
// folder on the internal drive reports the internal drive's size.
static int real_drive(const sl_data *d, const sl_drive *dr)
{
    if (!dr->known || dr->total < 1e9 || dr->free > dr->total)
        return 0;
    if (d->internal.known && dr->total == d->internal.total && dr->free == d->internal.free)
        return 0;
    return 1;
}

static void fs_name(const char *fs, char *out, size_t n)
{
    if (strstr(fs, "exfat"))
        snprintf(out, n, "exFAT");
    else if (strstr(fs, "msdos") || strstr(fs, "fat"))
        snprintf(out, n, "FAT32");
    else if (strstr(fs, "ntfs"))
        snprintf(out, n, "NTFS");
    else if (strstr(fs, "ufs"))
        snprintf(out, n, "PS4 format");
    else
        snprintf(out, n, "%s", fs);
}

static void read_drives(sl_data *d)
{
    char p[300], fs[16] = "";
    path_of(p, sizeof(p), "/user");
    d->internal.known = sl_plat_drive_space(p, &d->internal.total, &d->internal.free, NULL, 0) == 0;
    path_of(p, sizeof(p), "/mnt/ext0");
    d->external.known = is_dir(p) && sl_plat_drive_space(p, &d->external.total, &d->external.free, fs, sizeof(fs)) == 0;
    if (d->external.known)
        sl_data_log(d, "  /mnt/ext0: %.0f bytes, %.0f free, %s", d->external.total, d->external.free, fs);
    d->external.known = real_drive(d, &d->external);
    d->usb_path[0] = 0;
    d->usb.known = 0;
    memset(&d->external_card, 0, sizeof(d->external_card));
    d->external_name[0] = 0;
    for (int i = 0; i < 8; i++)
    {
        sl_drive u;
        memset(&u, 0, sizeof(u));
        path_of(p, sizeof(p), "/mnt/usb%d", i);
        if (!is_dir(p) || sl_plat_drive_space(p, &u.total, &u.free, fs, sizeof(fs)) != 0)
            continue;
        u.known = 1;
        sl_data_log(d, "  /mnt/usb%d: %.0f bytes, %.0f free, %s", i, u.total, u.free, fs);
        if (!d->usb.known)
        {
            d->usb = u;
            snprintf(d->usb_path, sizeof(d->usb_path), "%s", p);
            snprintf(d->usb_fs, sizeof(d->usb_fs), "%s", fs);
        }
        if (!d->external.known && !d->external_card.known && real_drive(d, &u))
        {
            char f[16];
            fs_name(fs, f, sizeof(f));
            d->external_card = u;
            snprintf(d->external_name, sizeof(d->external_name), "USB drive (%s)", f);
        }
    }
    if (d->external.known)
    {
        d->external_card = d->external;
        snprintf(d->external_name, sizeof(d->external_name), "Extended storage");
    }
    sl_data_log(d, "drives: internal %s, external %s, USB %s", d->internal.known ? "read" : "unknown",
                d->external.known ? "read" : "none", d->usb_path[0] ? d->usb_path : "none");
}

void sl_load_drives(sl_data *d, const char *root)
{
    snprintf(g_root, sizeof(g_root), "%s", root ? root : "");
    read_drives(d);
}

// ---------------------------------------------------------------------------

int sl_load_console(sl_data *d, const char *root)
{
    snprintf(g_root, sizeof(g_root), "%s", root ? root : "");
    sl_store_load_edits();
    sl_plat_console_name(d->console_name, sizeof(d->console_name));
    if (!d->console_name[0])
        snprintf(d->console_name, sizeof(d->console_name), "PS4");
    sl_plat_firmware(d->firmware, sizeof(d->firmware));
    d->initial_user = sl_plat_initial_user();

    char p[300];
    path_of(p, sizeof(p), "/data/sleepless/watcher_alive.txt");
    char *alive = read_all(p, 64);
    if (alive)
    {
        d->tracker_seen = strtol(alive, NULL, 10);
        free(alive);
    }

    sl_data_log(d, "Reading the console (%s)", g_root[0] ? g_root : "/");
    find_users(d);
    if (d->initial_user)
        cand_of(d->initial_user, 1);
    read_apps(d);
    read_addons(d);
    read_npbind(d);
    read_sessions(d);
    read_goldhen(d);
    read_retroarch(d);
    read_trophies(d);
    finish_users(d);
    for (int i = 0; i < d->trophy_set_count; i++)
    {
        int c = d->trophy_sets[i].user;
        d->trophy_sets[i].user = c >= 0 && c < g_cand_n ? user_index(d, g_cand[c].id) : -1;
    }
    add_sessions(d);
    read_saves(d);
    read_drives(d);

    for (int i = 0; i < d->game_count; i++)
    {
        d->games[i].hidden = sl_store_game_hidden(d->games[i].id);
        d->games[i].status = sl_store_game_status(d->games[i].id);
    }
    sl_store_remember_titles(d);
    return d->game_count > 0 || d->session_count > 0;
}

void sl_console_apply_kinds(sl_data *d)
{
    for (int i = 0; i < d->game_count; i++)
    {
        int k = sl_store_game_kind(d->games[i].id);
        if (k >= K_GAME && k <= K_SYSTEM)
            d->games[i].kind = (sl_kind)k;
    }
}

// ---------------------------------------------------------------------------
// Merged duplicates

void sl_console_apply_merges(sl_data *d)
{
    int n = d->game_count;
    if (n < 2)
        return;
    int *to = malloc(sizeof(int) * (size_t)n);
    if (!to)
        return;
    int any = 0;
    for (int i = 0; i < n; i++)
    {
        // Follow A into B into C, at most 8 steps, never back to the start.
        int cur = i;
        for (int hop = 0; hop < 8; hop++)
        {
            const char *next = sl_store_merged_into(d->games[cur].id);
            int j = next ? sl_data_find_game(d, next) : -1;
            if (j < 0 || j == i)
                break;
            cur = j;
        }
        to[i] = cur;
        any |= cur != i;
    }
    if (!any)
    {
        free(to);
        return;
    }
    // Two games merged into each other: only one of them goes.
    for (int i = 0; i < n; i++)
        if (to[i] != i && to[to[i]] != to[i])
            to[i] = i;

    for (int i = 0; i < n; i++)
    {
        if (to[i] == i)
            continue;
        sl_game *from = &d->games[i], *into = &d->games[to[i]];
        if (from->gh_secs >= 0)
            into->gh_secs = (into->gh_secs > 0 ? into->gh_secs : 0) + from->gh_secs;
        if (from->gh_launches >= 0)
            into->gh_launches = (into->gh_launches > 0 ? into->gh_launches : 0) + from->gh_launches;
        if (from->ra_last > into->ra_last)
            into->ra_last = from->ra_last;
        // Same-sized fields of two different games: plain copies.
        if (!into->npcomm[0])
            memcpy(into->npcomm, from->npcomm, sizeof(into->npcomm));
        if (!into->content_id[0])
            memcpy(into->content_id, from->content_id, sizeof(into->content_id));
        if (strcmp(into->name, into->id) == 0 && strcmp(from->name, from->id) != 0)
            memcpy(into->name, from->name, sizeof(into->name));
        if (!into->alt_id[0])
            memcpy(into->alt_id, from->id, sizeof(into->alt_id));
        into->trophy_sets += from->trophy_sets;
        into->merged += 1 + from->merged;
        if (into->status < 0)
            into->status = from->status;
    }
    // New positions once the merged games are taken out.
    int *pos = malloc(sizeof(int) * (size_t)n);
    if (!pos)
    {
        free(to);
        return;
    }
    int k = 0;
    for (int i = 0; i < n; i++)
        pos[i] = to[i] == i ? k++ : -1;
    for (int i = 0; i < d->session_count; i++)
    {
        int g = d->sessions[i].game;
        if (g >= 0 && g < n)
            d->sessions[i].game = pos[to[g]];
    }
    for (int i = 0; i < d->trophy_set_count; i++)
    {
        int g = d->trophy_sets[i].game;
        if (g >= 0 && g < n)
            d->trophy_sets[i].game = pos[to[g]];
    }
    for (int i = 0; i < n; i++)
        if (pos[i] >= 0 && pos[i] != i)
            d->games[pos[i]] = d->games[i];
    sl_data_log(d, "merged %d duplicate titles", n - k);
    d->game_count = k;
    free(pos);
    free(to);
}
