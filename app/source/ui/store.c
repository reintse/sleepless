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

typedef enum { E_HIDE, E_STATUS, E_KIND, E_DELSESSION, E_DELGAME, E_DELALL, E_MERGE } edit_kind;

typedef struct
{
    edit_kind kind;
    char title[32];
    char into[32];  // merge: the game it was merged into, "" when undone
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
    char kind[16], a[32] = "", b[32] = "", c[32] = "", clean[256];
    memset(e, 0, sizeof(*e));
    // Without the line end, so the last field is clean.
    snprintf(clean, sizeof(clean), "%s", line);
    clean[strcspn(clean, "\r\n")] = 0;
    line = clean;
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
    else if (strcmp(kind, "merge") == 0)
    {
        // merge|FROM|INTO, or merge|FROM| to undo it
        e->kind = E_MERGE;
        snprintf(e->title, sizeof(e->title), "%s", a);
        if (n >= 3)
            snprintf(e->into, sizeof(e->into), "%s", b);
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

// The title and every game it was merged into (A into B, B into C...).
#define CHAIN_MAX 8
static int merge_chain(const char *title, char chain[CHAIN_MAX][32])
{
    int n = 0;
    snprintf(chain[n++], 32, "%s", title);
    while (n < CHAIN_MAX)
    {
        const char *next = sl_store_merged_into(chain[n - 1]);
        if (!next)
            break;
        int seen = 0;
        for (int k = 0; k < n; k++)
            seen |= strcmp(chain[k], next) == 0;
        if (seen)
            break;
        snprintf(chain[n++], 32, "%s", next);
    }
    return n;
}

static int in_chain(const char *title, char chain[CHAIN_MAX][32], int n)
{
    for (int k = 0; k < n; k++)
        if (strcmp(chain[k], title) == 0)
            return 1;
    return 0;
}

int sl_store_session_deleted(const char *title, uint32_t user, long start)
{
    // A session of a merged game is also removed by deletions made on the
    // game it was merged into.
    char chain[CHAIN_MAX][32];
    int cn = merge_chain(title, chain);
    for (int i = 0; i < g_edit_n; i++)
    {
        const edit *e = &g_edits[i];
        switch (e->kind)
        {
        case E_DELSESSION:
            if (in_chain(e->title, chain, cn) && e->user == user && labs(e->when - start) <= 2)
                return 1;
            break;
        case E_DELGAME:
            if (in_chain(e->title, chain, cn) && (e->user == 0 || e->user == user) && start < e->when)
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

const char *sl_store_merged_into(const char *title)
{
    const char *into = NULL;
    for (int i = 0; i < g_edit_n; i++)
        if (g_edits[i].kind == E_MERGE && strcmp(g_edits[i].title, title) == 0)
            into = g_edits[i].into[0] ? g_edits[i].into : NULL;
    return into;
}

int sl_store_set_merge(const char *from, const char *into)
{
    if (strchr(from, '|') || strchr(into, '|') || strcmp(from, into) == 0)
        return -1;
    char line[96];
    snprintf(line, sizeof(line), "merge|%s|%s", from, into);
    return save_edit(line);
}

int sl_store_merges(char from[][32], char into[][32], int max)
{
    int n = 0;
    for (int i = 0; i < g_edit_n && n < max; i++)
    {
        if (g_edits[i].kind != E_MERGE || !g_edits[i].into[0])
            continue;
        // Only the latest edit of each title counts.
        int later = 0;
        for (int j = i + 1; j < g_edit_n && !later; j++)
            later = g_edits[j].kind == E_MERGE && strcmp(g_edits[j].title, g_edits[i].title) == 0;
        if (later)
            continue;
        snprintf(from[n], 32, "%s", g_edits[i].title);
        snprintf(into[n], 32, "%s", g_edits[i].into);
        n++;
    }
    return n;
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
// Title names (titles.txt) and content ids (content_ids.txt): "ID|value"
// lines, newest last, so uninstalled games keep them.

typedef struct { char id[32]; char value[128]; } id_value;
typedef struct { const char *file; id_value *v; int n, cap, loaded; } id_file;

static id_file g_titles = { "titles.txt", NULL, 0, 0, 0 };
static id_file g_cids = { "content_ids.txt", NULL, 0, 0, 0 };

static void load_ids(id_file *t)
{
    if (t->loaded)
        return;
    t->loaded = 1;
    t->n = 0;
    char p[360];
    path(p, sizeof(p), t->file);
    FILE *f = fopen(p, "r");
    if (!f)
        return;
    char line[256];
    while (fgets(line, sizeof(line), f))
    {
        line[strcspn(line, "\r\n")] = 0;
        char *bar = strchr(line, '|');
        if (!bar || bar == line || !bar[1] || bar - line >= 32)
            continue;
        if (t->n == t->cap)
        {
            int cap = t->cap ? t->cap * 2 : 128;
            id_value *v = realloc(t->v, sizeof(id_value) * (size_t)cap);
            if (!v)
                break;
            t->v = v;
            t->cap = cap;
        }
        id_value *e = &t->v[t->n++];
        snprintf(e->id, sizeof(e->id), "%.*s", (int)(bar - line), line);
        snprintf(e->value, sizeof(e->value), "%s", bar + 1);
    }
    fclose(f);
}

static int find_id(id_file *t, const char *id, char *out, int n)
{
    load_ids(t);
    for (int i = t->n - 1; i >= 0; i--)
        if (strcmp(t->v[i].id, id) == 0)
        {
            snprintf(out, (size_t)n, "%s", t->v[i].value);
            return 1;
        }
    return 0;
}

static void remember_id(id_file *t, const char *id, const char *value)
{
    char known[128];
    if (!value[0] || (find_id(t, id, known, sizeof(known)) && strcmp(known, value) == 0))
        return;
    if (strchr(value, '\n') || strchr(id, '|') || strlen(id) >= 32)
        return;
    char line[200];
    snprintf(line, sizeof(line), "%s|%s", id, value);
    if (append_line(t->file, line) == 0)
        t->loaded = 0;   // read again next time
}

int sl_store_title_name(const char *title, char *out, int n) { return find_id(&g_titles, title, out, n); }
int sl_store_content_id(const char *title, char *out, int n) { return find_id(&g_cids, title, out, n); }

void sl_store_remember_titles(const sl_data *d)
{
    for (int i = 0; i < d->game_count; i++)
    {
        const sl_game *g = &d->games[i];
        if (g->sys || g->where == W_UNINSTALLED || g->where == W_RETROARCH)
            continue;
        if (strcmp(g->id, g->name) != 0)
            remember_id(&g_titles, g->id, g->name);
        remember_id(&g_cids, g->id, g->content_id);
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
    g_titles.loaded = 0;
    g_cids.loaded = 0;
    sl_store_load_edits();
}

static long read_time(const char *name)
{
    char p[360];
    path(p, sizeof(p), name);
    FILE *f = fopen(p, "r");
    if (!f)
        return 0;
    long t = 0;
    if (fscanf(f, "%ld", &t) != 1)
        t = 0;
    fclose(f);
    return t;
}

static void write_time(const char *name, long when)
{
    char p[360];
    mkdir(sl_store_dir(), 0777);
    path(p, sizeof(p), name);
    FILE *f = fopen(p, "w");
    if (f)
    {
        fprintf(f, "%ld\n", when);
        fclose(f);
    }
}

long sl_store_last_export(void) { return read_time("last_export.txt"); }
void sl_store_note_export(long when) { write_time("last_export.txt", when); }
long sl_store_last_backup(void) { return read_time("last_backup.txt"); }
void sl_store_note_backup(long when) { write_time("last_backup.txt", when); }
