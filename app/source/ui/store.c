// See store.h.

#include "store.h"
#include "platform.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>

const char *sl_store_dir(void)
{
    static char dir[300];
    snprintf(dir, sizeof(dir), "%s/data/sleepless", sl_plat_root());
    return dir;
}

static void path(char *out, size_t n, const char *name)
{
    snprintf(out, n, "%s/%s", sl_store_dir(), name);
}

static int append_line(const char *name, const char *line)
{
    char p[360];
    mkdir(sl_store_dir(), 0777);
    path(p, sizeof(p), name);
    FILE *f = fopen(p, "a");
    if (!f)
        return -1;
    int ok = fputs(line, f) >= 0 && fputc('\n', f) != EOF;
    ok &= fclose(f) == 0;
    return ok ? 0 : -1;
}

// ---------------------------------------------------------------------------
// Edits

typedef enum { E_HIDE, E_STATUS, E_KIND, E_DELSESSION, E_DELGAME, E_DELALL } edit_kind;

typedef struct
{
    edit_kind kind;
    char title[32];
    uint32_t user;
    long when;      // session start, or "before" time for deletions
    int value;
} edit;

static edit *g_edits;
static int g_edit_n, g_edit_cap;

static void add_edit(const edit *e)
{
    if (g_edit_n == g_edit_cap)
    {
        int cap = g_edit_cap ? g_edit_cap * 2 : 64;
        edit *p = realloc(g_edits, sizeof(edit) * (size_t)cap);
        if (!p)
            return;
        g_edits = p;
        g_edit_cap = cap;
    }
    g_edits[g_edit_n++] = *e;
}

static int parse_edit(const char *line, edit *e)
{
    char kind[16], a[32] = "", b[32] = "", c[32] = "";
    memset(e, 0, sizeof(*e));
    int n = sscanf(line, "%15[^|]|%31[^|]|%31[^|]|%31[^|\r\n]", kind, a, b, c);
    if (n < 2)
        return 0;
    if (strcmp(kind, "hide") == 0 && n >= 3)
    {
        e->kind = E_HIDE;
        snprintf(e->title, sizeof(e->title), "%s", a);
        e->value = atoi(b);
    }
    else if (strcmp(kind, "status") == 0 && n >= 3)
    {
        e->kind = E_STATUS;
        snprintf(e->title, sizeof(e->title), "%s", a);
        e->value = atoi(b);
    }
    else if (strcmp(kind, "kind") == 0 && n >= 3)
    {
        e->kind = E_KIND;
        snprintf(e->title, sizeof(e->title), "%s", a);
        e->value = atoi(b);
    }
    else if (strcmp(kind, "delsession") == 0 && n >= 4)
    {
        e->kind = E_DELSESSION;
        snprintf(e->title, sizeof(e->title), "%s", a);
        e->user = (uint32_t)strtoul(b, NULL, 16);
        e->when = strtol(c, NULL, 10);
    }
    else if (strcmp(kind, "delgame") == 0 && n >= 4)
    {
        e->kind = E_DELGAME;
        snprintf(e->title, sizeof(e->title), "%s", a);
        e->user = (uint32_t)strtoul(b, NULL, 16);
        e->when = strtol(c, NULL, 10);
    }
    else if (strcmp(kind, "delall") == 0)
    {
        e->kind = E_DELALL;
        e->when = strtol(a, NULL, 10);
    }
    else
        return 0;
    return 1;
}

void sl_store_load_edits(void)
{
    g_edit_n = 0;
    char p[360];
    path(p, sizeof(p), "edits.txt");
    FILE *f = fopen(p, "r");
    if (!f)
        return;
    char line[256];
    edit e;
    while (fgets(line, sizeof(line), f))
        if (parse_edit(line, &e))
            add_edit(&e);
    fclose(f);
}

static int save_edit(const char *line)
{
    edit e;
    if (append_line("edits.txt", line) != 0 || !parse_edit(line, &e))
        return -1;
    add_edit(&e);
    return 0;
}

int sl_store_session_deleted(const char *title, uint32_t user, long start)
{
    for (int i = 0; i < g_edit_n; i++)
    {
        const edit *e = &g_edits[i];
        switch (e->kind)
        {
        case E_DELSESSION:
            if (strcmp(e->title, title) == 0 && e->user == user && labs(e->when - start) <= 2)
                return 1;
            break;
        case E_DELGAME:
            if (strcmp(e->title, title) == 0 && (e->user == 0 || e->user == user) && start < e->when)
                return 1;
            break;
        case E_DELALL:
            if (start < e->when)
                return 1;
            break;
        default:
            break;
        }
    }
    return 0;
}

static int last_value(edit_kind kind, const char *title, int fallback)
{
    int v = fallback;
    for (int i = 0; i < g_edit_n; i++)
        if (g_edits[i].kind == kind && strcmp(g_edits[i].title, title) == 0)
            v = g_edits[i].value;
    return v;
}

int sl_store_game_hidden(const char *title) { return last_value(E_HIDE, title, 0); }
int sl_store_game_status(const char *title) { return last_value(E_STATUS, title, -1); }
int sl_store_game_kind(const char *title) { return last_value(E_KIND, title, -1); }

int sl_store_set_kind(const char *title, int kind)
{
    char line[96];
    snprintf(line, sizeof(line), "kind|%s|%d", title, kind);
    return save_edit(line);
}

int sl_store_hidden_count(void)
{
    int n = 0;
    for (int i = 0; i < g_edit_n; i++)
    {
        if (g_edits[i].kind != E_HIDE)
            continue;
        // Count each title once, by its latest value.
        int later = 0;
        for (int j = i + 1; j < g_edit_n && !later; j++)
            later = g_edits[j].kind == E_HIDE && strcmp(g_edits[j].title, g_edits[i].title) == 0;
        if (!later && g_edits[i].value)
            n++;
    }
    return n;
}

int sl_store_set_hidden(const char *title, int hidden)
{
    char line[96];
    snprintf(line, sizeof(line), "hide|%s|%d", title, hidden ? 1 : 0);
    return save_edit(line);
}

int sl_store_unhide_all(void)
{
    int rc = 0;
    int n = g_edit_n;
    for (int i = 0; i < n; i++)
        if (g_edits[i].kind == E_HIDE && sl_store_game_hidden(g_edits[i].title))
        {
            char title[32];
            snprintf(title, sizeof(title), "%s", g_edits[i].title);
            rc |= sl_store_set_hidden(title, 0);
        }
    return rc;
}

int sl_store_set_status(const char *title, int status)
{
    char line[96];
    snprintf(line, sizeof(line), "status|%s|%d", title, status);
    return save_edit(line);
}

int sl_store_delete_session(const char *title, uint32_t user, long start)
{
    char line[128];
    snprintf(line, sizeof(line), "delsession|%s|%08x|%ld", title, user, start);
    return save_edit(line);
}

int sl_store_delete_game(const char *title, uint32_t user)
{
    char line[128];
    snprintf(line, sizeof(line), "delgame|%s|%08x|%ld", title, user, (long)time(NULL) + 1);
    return save_edit(line);
}

int sl_store_delete_all(void)
{
    char line[64];
    snprintf(line, sizeof(line), "delall|%ld", (long)time(NULL) + 1);
    return save_edit(line);
}

// ---------------------------------------------------------------------------
// Title names

typedef struct { char id[32]; char name[128]; } title_name;

static title_name *g_titles;
static int g_title_n, g_titles_loaded;

static void load_titles(void)
{
    if (g_titles_loaded)
        return;
    g_titles_loaded = 1;
    g_title_n = 0;
    char p[360];
    path(p, sizeof(p), "titles.txt");
    FILE *f = fopen(p, "r");
    if (!f)
        return;
    char line[256];
    int cap = 0;
    while (fgets(line, sizeof(line), f))
    {
        line[strcspn(line, "\r\n")] = 0;
        char *bar = strchr(line, '|');
        if (!bar || bar == line || !bar[1] || bar - line >= 32)
            continue;
        if (g_title_n == cap)
        {
            cap = cap ? cap * 2 : 128;
            title_name *t = realloc(g_titles, sizeof(title_name) * (size_t)cap);
            if (!t)
                break;
            g_titles = t;
        }
        title_name *t = &g_titles[g_title_n++];
        snprintf(t->id, sizeof(t->id), "%.*s", (int)(bar - line), line);
        snprintf(t->name, sizeof(t->name), "%s", bar + 1);
    }
    fclose(f);
}

int sl_store_title_name(const char *title, char *out, int n)
{
    load_titles();
    for (int i = g_title_n - 1; i >= 0; i--)
        if (strcmp(g_titles[i].id, title) == 0)
        {
            snprintf(out, (size_t)n, "%s", g_titles[i].name);
            return 1;
        }
    return 0;
}

void sl_store_remember_titles(const sl_data *d)
{
    load_titles();
    for (int i = 0; i < d->game_count; i++)
    {
        const sl_game *g = &d->games[i];
        if (g->sys || g->where == W_UNINSTALLED || g->where == W_RETROARCH || strcmp(g->id, g->name) == 0)
            continue;
        char known[128];
        if (sl_store_title_name(g->id, known, sizeof(known)) && strcmp(known, g->name) == 0)
            continue;
        if (strchr(g->name, '\n') || strchr(g->id, '|'))
            continue;
        char line[200];
        snprintf(line, sizeof(line), "%s|%s", g->id, g->name);
        if (append_line("titles.txt", line) == 0)
            g_titles_loaded = 0;   // read again next time
    }
}

// ---------------------------------------------------------------------------
// Settings

typedef struct { char key[32]; int value; } setting;
static setting g_set[96];
static int g_set_n, g_set_loaded;
static setting g_out[96];
static int g_out_n;

static void load_settings(void)
{
    if (g_set_loaded)
        return;
    g_set_loaded = 1;
    g_set_n = 0;
    char p[360];
    path(p, sizeof(p), "settings.txt");
    FILE *f = fopen(p, "r");
    if (!f)
        return;
    char line[128];
    while (g_set_n < 96 && fgets(line, sizeof(line), f))
    {
        char key[32];
        int v;
        if (sscanf(line, "%31[^=]=%d", key, &v) == 2)
        {
            snprintf(g_set[g_set_n].key, sizeof(g_set[0].key), "%s", key);
            g_set[g_set_n].value = v;
            g_set_n++;
        }
    }
    fclose(f);
}

int sl_store_setting(const char *key, int fallback)
{
    load_settings();
    for (int i = 0; i < g_set_n; i++)
        if (strcmp(g_set[i].key, key) == 0)
            return g_set[i].value;
    return fallback;
}

void sl_store_settings_begin(void) { g_out_n = 0; }

void sl_store_settings_put(const char *key, int value)
{
    if (g_out_n >= 96)
        return;
    snprintf(g_out[g_out_n].key, sizeof(g_out[0].key), "%s", key);
    g_out[g_out_n].value = value;
    g_out_n++;
}

int sl_store_settings_end(void)
{
    char p[360], tmp[370];
    mkdir(sl_store_dir(), 0777);
    path(p, sizeof(p), "settings.txt");
    snprintf(tmp, sizeof(tmp), "%s.new", p);
    FILE *f = fopen(tmp, "w");
    if (!f)
        return -1;
    int ok = 1;
    for (int i = 0; i < g_out_n; i++)
        ok &= fprintf(f, "%s=%d\n", g_out[i].key, g_out[i].value) > 0;
    ok &= fclose(f) == 0;
    if (!ok || rename(tmp, p) != 0)
    {
        remove(tmp);
        return -1;
    }
    memcpy(g_set, g_out, sizeof(setting) * (size_t)g_out_n);
    g_set_n = g_out_n;
    g_set_loaded = 1;
    return 0;
}

void sl_store_forget(void)
{
    g_set_loaded = 0;
    g_titles_loaded = 0;
    sl_store_load_edits();
}

long sl_store_last_export(void)
{
    char p[360];
    path(p, sizeof(p), "last_export.txt");
    FILE *f = fopen(p, "r");
    if (!f)
        return 0;
    long t = 0;
    if (fscanf(f, "%ld", &t) != 1)
        t = 0;
    fclose(f);
    return t;
}

void sl_store_note_export(long when)
{
    char p[360];
    mkdir(sl_store_dir(), 0777);
    path(p, sizeof(p), "last_export.txt");
    FILE *f = fopen(p, "w");
    if (f)
    {
        fprintf(f, "%ld\n", when);
        fclose(f);
    }
}
