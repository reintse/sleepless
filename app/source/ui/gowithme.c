// See gowithme.h. The requests follow gowithme's PS5 tracker
// (github.com/gowithme-club/ps5-playtime-tracker, MIT): plain HTTP, a JSON
// body, the console's key as a Bearer token.
//
//   POST /ingest/v1/pair        {"platform","device","consoleId","profile"} -> {"code","secret","interval"}
//   POST /ingest/v1/pair/poll   {"secret"} -> {"status":"pending"|"paired"}; the secret becomes the key
//   POST /ingest/v1/heartbeat   console name, id, firmware, who is in front of it
//   POST /ingest/v1/sessions    {"sessions":[{account,titleId,title,platform,startedAt,endedAt,seconds}]}
//   POST /ingest/v1/playtimes   {"playtimes":[{account,titleId,title,platform,seconds}]}
//
// The server is idempotent, so sessions near the last sync are simply sent
// again: one that closed late (recovered after a power loss) is not missed.

#include "gowithme.h"

#include "platform.h"
#include "store.h"

#include "../third_party/gowithme/json.h"
#include "../third_party/gowithme/sha256.h"

#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <time.h>

#ifdef __PS4__
int sceKernelUsleep(unsigned int usec);
static void sleep_ms(int ms) { sceKernelUsleep((unsigned)ms * 1000u); }
#else
#include <unistd.h>
static void sleep_ms(int ms) { usleep((useconds_t)ms * 1000u); }
#endif

#ifndef SL_GWM_VERSION
#define SL_GWM_VERSION "preview"
#endif

#define PATH_PAIR       "/ingest/v1/pair"
#define PATH_PAIR_POLL  "/ingest/v1/pair/poll"
#define PATH_HEARTBEAT  "/ingest/v1/heartbeat"
#define PATH_SESSIONS   "/ingest/v1/sessions"
#define PATH_PLAYTIMES  "/ingest/v1/playtimes"

#define PAIR_WINDOW_SEC (20 * 60)   // new codes for this long, then stop until asked again
#define RESEND_SEC      (3 * 86400) // sessions that ended this long before the last sync go again
#define BATCH_ROWS      100
#define MIN_SESSION_SEC 10

// ---------------------------------------------------------------------------
// Settings and saved state

static struct
{
    char host[128];
    int  port;
    char platform[24];
    char pair_page[96];
} g_cfg;

static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static sl_gwm_state g_st;           // guarded by g_lock
static char g_key[160];             // guarded by g_lock
static uint32_t g_owner;
static volatile int g_cancel;       // pairing: stop
static int g_finished;              // a job ended (guarded by g_lock)
static unsigned g_seen_seq = ~0u;
static int g_inited;

static void file_path(char *out, size_t n, const char *name)
{
    snprintf(out, n, "%s/%s", sl_store_dir(), name);
}

static void trim(char *s)
{
    size_t n = strlen(s);
    while (n && (s[n - 1] == '\n' || s[n - 1] == '\r' || s[n - 1] == ' ' || s[n - 1] == '\t'))
        s[--n] = 0;
    char *p = s;
    while (*p == ' ' || *p == '\t')
        p++;
    if (p != s)
        memmove(s, p, strlen(p) + 1);
}

// Appends a line to gowithme_log.txt (kept short). Never holds the key.
static void log_line(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static void log_line(const char *fmt, ...)
{
    char p[400];
    file_path(p, sizeof(p), "gowithme_log.txt");
    struct stat st;
    if (stat(p, &st) == 0 && st.st_size > 64 * 1024)
    {
        char old[420];
        snprintf(old, sizeof(old), "%s.old", p);
        remove(old);
        rename(p, old);
    }
    FILE *f = fopen(p, "a");
    if (!f)
        return;
    time_t now = time(NULL);
    struct tm tm;
    gmtime_r(&now, &tm);
    fprintf(f, "%04d-%02d-%02d %02d:%02d:%02dZ ", tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday, tm.tm_hour, tm.tm_min,
            tm.tm_sec);
    va_list ap;
    va_start(ap, fmt);
    vfprintf(f, fmt, ap);
    va_end(ap);
    fputc('\n', f);
    fclose(f);
}

static void load_cfg(void)
{
    snprintf(g_cfg.host, sizeof(g_cfg.host), "gowithme.club");
    g_cfg.port = 80;
    // gowithme.club keeps a platform name for every source; "ps5-cfw" is
    // their PS5 tracker's. Until the site names one for jailbroken PS4s, this
    // is the one asked for (see docs/GOWITHME.md); gowithme.cfg can change it.
    snprintf(g_cfg.platform, sizeof(g_cfg.platform), "ps4-cfw");
    snprintf(g_cfg.pair_page, sizeof(g_cfg.pair_page), "gowithme.club/ps5");

    char p[400], line[256];
    file_path(p, sizeof(p), "gowithme.cfg");
    FILE *f = fopen(p, "r");
    if (f)
    {
        while (fgets(line, sizeof(line), f))
        {
            char *eq = strchr(line, '=');
            if (line[0] == '#' || !eq)
                continue;
            *eq = 0;
            char *k = line, *v = eq + 1;
            trim(k);
            trim(v);
            if (!strcmp(k, "host") && v[0])
                snprintf(g_cfg.host, sizeof(g_cfg.host), "%s", v);
            else if (!strcmp(k, "port") && atoi(v) > 0 && atoi(v) < 65536)
                g_cfg.port = atoi(v);
            else if (!strcmp(k, "platform") && v[0])
                snprintf(g_cfg.platform, sizeof(g_cfg.platform), "%s", v);
            else if (!strcmp(k, "pair_url") && v[0])
                snprintf(g_cfg.pair_page, sizeof(g_cfg.pair_page), "%s", v);
        }
        fclose(f);
    }
#ifndef __PS4__
    // Desktop preview: a test server (tools/gowithme_mock.py).
    if (getenv("SL_GWM_HOST"))
        snprintf(g_cfg.host, sizeof(g_cfg.host), "%s", getenv("SL_GWM_HOST"));
    if (getenv("SL_GWM_PORT"))
        g_cfg.port = atoi(getenv("SL_GWM_PORT"));
#endif
}

// gowithme.txt: what was synced. gowithme_key.txt: the key alone.
static void save_state_locked(void)
{
    char p[400], tmp[420];
    file_path(p, sizeof(p), "gowithme.txt");
    snprintf(tmp, sizeof(tmp), "%s.tmp", p);
    mkdir(sl_store_dir(), 0777);
    FILE *f = fopen(tmp, "w");
    if (!f)
        return;
    fprintf(f, "owner=%u\nlast_sync=%ld\nlast_sent=%d\nsynced_through=%ld\nprofile_url=%s\n", (unsigned)g_owner,
            g_st.last_sync, g_st.last_sent, g_st.synced_through, g_st.profile_url);
    fclose(f);
    rename(tmp, p);
}

static int save_key(const char *key)
{
    char p[400], tmp[420];
    file_path(p, sizeof(p), "gowithme_key.txt");
    if (!key || !key[0])
        return remove(p) == 0 ? 0 : -1;
    snprintf(tmp, sizeof(tmp), "%s.tmp", p);
    mkdir(sl_store_dir(), 0777);
    FILE *f = fopen(tmp, "w");
    if (!f)
        return -1;
    int ok = fprintf(f, "%s\n", key) > 0;
    ok &= fclose(f) == 0;
    return ok && rename(tmp, p) == 0 ? 0 : -1;
}

static void load_state(void)
{
    char p[400], line[300];
    file_path(p, sizeof(p), "gowithme.txt");
    FILE *f = fopen(p, "r");
    if (f)
    {
        while (fgets(line, sizeof(line), f))
        {
            char *eq = strchr(line, '=');
            if (!eq)
                continue;
            *eq = 0;
            char *v = eq + 1;
            trim(v);
            if (!strcmp(line, "owner"))
                g_owner = (uint32_t)strtoul(v, NULL, 10);
            else if (!strcmp(line, "last_sync"))
                g_st.last_sync = atol(v);
            else if (!strcmp(line, "last_sent"))
                g_st.last_sent = atoi(v);
            else if (!strcmp(line, "synced_through"))
                g_st.synced_through = atol(v);
            else if (!strcmp(line, "profile_url"))
                snprintf(g_st.profile_url, sizeof(g_st.profile_url), "%s", v);
        }
        fclose(f);
    }
    g_key[0] = 0;
    file_path(p, sizeof(p), "gowithme_key.txt");
    f = fopen(p, "r");
    if (f)
    {
        if (fgets(g_key, sizeof(g_key), f))
            trim(g_key);
        fclose(f);
    }
    g_st.linked = g_key[0] != 0;
}

void sl_gwm_init(void)
{
    pthread_mutex_lock(&g_lock);
    if (!g_inited)
    {
        memset(&g_st, 0, sizeof(g_st));
        load_cfg();
        load_state();
        g_inited = 1;
    }
    pthread_mutex_unlock(&g_lock);
}

void sl_gwm_state_get(sl_gwm_state *out)
{
    sl_gwm_init();
    pthread_mutex_lock(&g_lock);
    *out = g_st;
    pthread_mutex_unlock(&g_lock);
}

const char *sl_gwm_pair_page(void) { sl_gwm_init(); return g_cfg.pair_page; }
const char *sl_gwm_platform(void) { sl_gwm_init(); return g_cfg.platform; }
uint32_t sl_gwm_owner(void) { sl_gwm_init(); return g_owner; }

static void set_message(int error, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
static void set_message(int error, const char *fmt, ...)
{
    pthread_mutex_lock(&g_lock);
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(g_st.message, sizeof(g_st.message), fmt, ap);
    va_end(ap);
    g_st.error = error;
    g_st.seq++;
    pthread_mutex_unlock(&g_lock);
}

// ---------------------------------------------------------------------------
// HTTP

static long g_clock_offset;     // server time minus console time, when they differ by more than 2 minutes

static long days_from_civil(int y, int m, int d)
{
    y -= m <= 2;
    long era = (y >= 0 ? y : y - 399) / 400;
    long yoe = y - era * 400;
    long doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    long doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}

// "Date: Wed, 09 Dec 2026 10:15:09 GMT" -> unix time, 0 when not there.
static long header_date(const char *resp)
{
    static const char *const mons = "JanFebMarAprMayJunJulAugSepOctNovDec";
    const char *end = strstr(resp, "\r\n\r\n");
    for (const char *p = resp; p && (!end || p < end); p = strstr(p, "\r\n"))
    {
        if (*p == '\r')
            p += 2;
        if (strncasecmp(p, "Date:", 5) != 0)
            continue;
        char mon[4] = "";
        int d, y, hh, mm, ss;
        const char *comma = strchr(p, ',');
        if (!comma || sscanf(comma + 1, " %d %3s %d %d:%d:%d", &d, mon, &y, &hh, &mm, &ss) != 6)
            return 0;
        const char *m = strstr(mons, mon);
        if (!m || mon[0] == 0)
            return 0;
        return days_from_civil(y, (int)(m - mons) / 3 + 1, d) * 86400L + hh * 3600L + mm * 60L + ss;
    }
    return 0;
}

// Joins the pieces of a "Transfer-Encoding: chunked" body in place.
static void unchunk(char *body)
{
    char *in = body, *out = body;
    for (;;)
    {
        char *endp;
        long n = strtol(in, &endp, 16);
        if (endp == in || n <= 0)
            break;
        char *data = strstr(endp, "\r\n");
        if (!data)
            break;
        data += 2;
        if ((long)strlen(data) < n)
            n = (long)strlen(data);
        memmove(out, data, (size_t)n);
        out += n;
        in = data + n;
        if (in[0] == '\r' && in[1] == '\n')
            in += 2;
    }
    *out = 0;
}

static char g_resp[16 * 1024];

// POSTs body to path. Returns the HTTP status or SL_NET_ERR_*; the answer's
// body is left in g_resp.
static int post(const char *path, const char *body, size_t len, int with_key)
{
    char head[768], auth[200] = "", hostport[160];
    char key[160];
    pthread_mutex_lock(&g_lock);
    snprintf(key, sizeof(key), "%s", g_key);
    pthread_mutex_unlock(&g_lock);
    if (with_key && key[0])
        snprintf(auth, sizeof(auth), "Authorization: Bearer %s\r\n", key);
    if (g_cfg.port != 80)
        snprintf(hostport, sizeof(hostport), "%s:%d", g_cfg.host, g_cfg.port);
    else
        snprintf(hostport, sizeof(hostport), "%s", g_cfg.host);
    int hl = snprintf(head, sizeof(head),
                      "POST %s HTTP/1.1\r\nHost: %s\r\n%sUser-Agent: sleepless-ps4/" SL_GWM_VERSION
                      "\r\nX-Client-Version: " SL_GWM_VERSION
                      "\r\nContent-Type: application/json\r\nContent-Length: %zu\r\nConnection: close\r\n\r\n",
                      path, hostport, auth, len);
    size_t total = (size_t)hl + len;
    char *req = malloc(total);
    if (!req)
        return SL_NET_ERR_SEND;
    memcpy(req, head, (size_t)hl);
    memcpy(req + hl, body, len);
    int got = sl_plat_http(g_cfg.host, g_cfg.port, req, total, g_resp, sizeof(g_resp));
    free(req);
    if (got < 0)
    {
        g_resp[0] = 0;
        return got;
    }
    int code = 0;
    if (strncmp(g_resp, "HTTP/", 5) != 0 || sscanf(strchr(g_resp, ' ') ? strchr(g_resp, ' ') : "", " %d", &code) != 1)
        code = SL_NET_ERR_RECV;
    long server = header_date(g_resp);
    if (server)
    {
        long off = server - (long)time(NULL);
        g_clock_offset = off > 120 || off < -120 ? off : 0;
    }
    char *b = strstr(g_resp, "\r\n\r\n");
    int chunked = 0;
    for (char *h = g_resp; b && h < b; h++)
        if ((*h == 'T' || *h == 't') && strncasecmp(h, "Transfer-Encoding: chunked", 26) == 0)
            chunked = 1;
    if (b)
        memmove(g_resp, b + 4, strlen(b + 4) + 1);
    else
        g_resp[0] = 0;
    if (chunked)
        unchunk(g_resp);
    return code;
}

static const char *net_problem(int code)
{
    switch (code)
    {
    case SL_NET_ERR_RESOLVE: return "Could not find gowithme.club. Is the PS4 online?";
    case SL_NET_ERR_CONNECT: return "Could not connect to gowithme.club. Is the PS4 online?";
    case SL_NET_ERR_SOCKET:
    case SL_NET_ERR_SEND:
    case SL_NET_ERR_RECV: return "The connection to gowithme.club broke off.";
    default: return NULL;
    }
}

static void iso(char out[24], long t)
{
    time_t tt = (time_t)(t + g_clock_offset);
    struct tm tm;
    gmtime_r(&tt, &tm);
    snprintf(out, 24, "%04d-%02d-%02dT%02d:%02d:%02dZ", tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday, tm.tm_hour,
             tm.tm_min, tm.tm_sec);
}

// ---------------------------------------------------------------------------
// What a job needs, copied from the data on the main thread

typedef struct
{
    char account[40];
    char id[32];
    char title[128];
    long start, end;
} rec;

typedef struct
{
    char device[64], console_id[72], firmware[16], owner_name[40];
    rec *sessions;
    int  session_n;
    rec *totals;        // GoldHEN: end holds the seconds
    int  total_n;
    long newest_end;
} job;

static int g_running;           // guarded by g_lock

static void console_id(char out[72])
{
    char key[64];
    sl_plat_console_key(key, sizeof(key));
    if (!key[0])
    {
        out[0] = 0;
        return;
    }
    char text[128];
    int n = snprintf(text, sizeof(text), "sleepless/ps4-console/v1:%s", key);
    uint8_t h[GWM_SHA256_LEN];
    gwm_sha256((const uint8_t *)text, (size_t)n, h);
    for (int i = 0; i < 16; i++)    // 32 hex digits are plenty
        snprintf(out + i * 2, 3, "%02x", h[i]);
}

static void user_name(const sl_data *d, uint32_t id, char *out, int n)
{
    for (int i = 0; i < d->user_count; i++)
        if (d->users[i].id == id && d->users[i].name[0])
        {
            snprintf(out, (size_t)n, "%s", d->users[i].name);
            return;
        }
    char t[32] = "";
    if (id)
        sl_plat_user_name(id, t, sizeof(t));
    if (t[0])
        snprintf(out, (size_t)n, "%s", t);
    else
        snprintf(out, (size_t)n, "%u", (unsigned)id);
}

static int title_id_ok(const char *s)
{
    for (int i = 0; i < 4; i++)
        if (s[i] < 'A' || s[i] > 'Z')
            return 0;
    for (int i = 4; i < 9; i++)
        if (s[i] < '0' || s[i] > '9')
            return 0;
    return s[9] == 0;
}

// Games only: no system apps, homebrew tools, homebrew or RetroArch.
static int game_sendable(const sl_game *g)
{
    return g->kind == K_GAME && !g->homebrew && strncmp(g->id, "NPXS", 4) != 0 && g->where != W_RETROARCH && g->where != W_SYSTEM && title_id_ok(g->id);
}

static job *job_new(const sl_data *d)
{
    job *j = calloc(1, sizeof(job));
    if (!j)
        return NULL;
    snprintf(j->device, sizeof(j->device), "%s", d->console_name);
    snprintf(j->firmware, sizeof(j->firmware), "%s", d->firmware);
    console_id(j->console_id);
    uint32_t owner = g_owner ? g_owner : d->initial_user;
    if (owner)
        user_name(d, owner, j->owner_name, sizeof(j->owner_name));
    return j;
}

static void job_free(job *j)
{
    if (!j)
        return;
    free(j->sessions);
    free(j->totals);
    free(j);
}

// ---------------------------------------------------------------------------
// Pairing

static void *pair_thread(void *arg)
{
    job *j = arg;
    char body[512], secret[128], code[8];
    long window_end = 0;
    log_line("pairing: start (platform %s, host %s:%d)", g_cfg.platform, g_cfg.host, g_cfg.port);
    while (!g_cancel)
    {
        long now = (long)time(NULL);
        if (window_end && now >= window_end)
        {
            set_message(1, "No code was entered for 20 minutes. Press Link to get a new one.");
            break;
        }
        char *p = body, *end = body + sizeof(body);
        p = gwm_lit(p, end, "{");
        p = gwm_json_kv(p, end, "platform", g_cfg.platform);
        if (j->device[0])
        {
            p = gwm_lit(p, end, ",");
            p = gwm_json_kv(p, end, "device", j->device);
        }
        if (j->console_id[0])
        {
            p = gwm_lit(p, end, ",");
            p = gwm_json_kv(p, end, "consoleId", j->console_id);
        }
        if (j->owner_name[0])
        {
            p = gwm_lit(p, end, ",");
            p = gwm_json_kv(p, end, "profile", j->owner_name);
        }
        p = gwm_lit(p, end, "}");
        int rc = post(PATH_PAIR, body, (size_t)(p - body), 0);
        int64_t interval = 0;
        if (rc != 200 || !gwm_json_get_str(g_resp, "code", code, sizeof(code)) || strlen(code) != 6 ||
            !gwm_json_get_str(g_resp, "secret", secret, sizeof(secret)) || !secret[0])
        {
            log_line("pairing: no code (%d) %.120s", rc, g_resp);
            if (rc == 400 || rc == 403 || rc == 422)
            {
                set_message(1, "gowithme.club did not accept this console (platform \"%s\", answer %d). It may not take PS4s yet.",
                            g_cfg.platform, rc);
                break;
            }
            const char *why = net_problem(rc);
            if (why)
                set_message(1, "%s Trying again in 15 seconds.", why);
            else
                set_message(1, "gowithme.club answered %d. Trying again in 15 seconds.", rc);
            for (int i = 0; i < 150 && !g_cancel; i++)
                sleep_ms(100);
            if (!window_end)
                window_end = (long)time(NULL) + PAIR_WINDOW_SEC;
            continue;
        }
        if (!gwm_json_get_i64(g_resp, "interval", &interval) || interval < 2 || interval > 60)
            interval = 5;
        if (!window_end)
            window_end = now + PAIR_WINDOW_SEC;
        log_line("pairing: got a code, asking every %d s", (int)interval);
        pthread_mutex_lock(&g_lock);
        snprintf(g_st.code, sizeof(g_st.code), "%s", code);
        g_st.code_expires = now + 600;
        g_st.message[0] = 0;
        g_st.error = 0;
        g_st.seq++;
        pthread_mutex_unlock(&g_lock);

        int restart = 0, paired = 0;
        while (!g_cancel && !restart && !paired)
        {
            for (int i = 0; i < interval * 10 && !g_cancel; i++)
                sleep_ms(100);
            if (g_cancel)
                break;
            char *q = body;
            q = gwm_lit(q, body + sizeof(body), "{");
            q = gwm_json_kv(q, body + sizeof(body), "secret", secret);
            q = gwm_lit(q, body + sizeof(body), "}");
            rc = post(PATH_PAIR_POLL, body, (size_t)(q - body), 0);
            if (rc == 404 || rc == 410 || (long)time(NULL) > now + 600)
            {
                log_line("pairing: code expired (%d)", rc);
                restart = 1;
                break;
            }
            if (rc != 200)
                continue;   // still valid; ask again
            char status[16] = "", key[160] = "";
            gwm_json_get_str(g_resp, "status", status, sizeof(status));
            if (strcmp(status, "paired") != 0)
                continue;
            if (!gwm_json_get_str(g_resp, "token", key, sizeof(key)) || !key[0])
                snprintf(key, sizeof(key), "%s", secret);
            if (save_key(key) != 0)
            {
                log_line("pairing: linked, but the key could not be saved");
                set_message(1, "Linked, but the key could not be saved in %s.", sl_store_dir());
                g_cancel = 1;
                break;
            }
            pthread_mutex_lock(&g_lock);
            snprintf(g_key, sizeof(g_key), "%s", key);
            g_st.linked = 1;
            g_st.just_linked = 1;
            g_st.code[0] = 0;
            g_st.last_sync = 0;
            g_st.synced_through = 0;
            snprintf(g_st.message, sizeof(g_st.message), "Linked. Sending your sessions...");
            g_st.error = 0;
            g_st.seq++;
            save_state_locked();
            pthread_mutex_unlock(&g_lock);
            log_line("pairing: linked");
            paired = 1;
        }
        if (paired)
            break;
    }
    pthread_mutex_lock(&g_lock);
    g_st.code[0] = 0;
    g_st.job = GWM_IDLE;
    g_running = 0;
    g_finished = 1;
    g_st.seq++;
    pthread_mutex_unlock(&g_lock);
    job_free(j);
    return NULL;
}

static int start_thread(void *(*fn)(void *), job *j, sl_gwm_job kind)
{
    pthread_mutex_lock(&g_lock);
    if (g_running)
    {
        pthread_mutex_unlock(&g_lock);
        job_free(j);
        return -1;
    }
    g_running = 1;
    g_st.job = kind;
    g_st.seq++;
    pthread_mutex_unlock(&g_lock);
    pthread_t t;
    if (pthread_create(&t, NULL, fn, j) != 0)
    {
        pthread_mutex_lock(&g_lock);
        g_running = 0;
        g_st.job = GWM_IDLE;
        g_st.seq++;
        pthread_mutex_unlock(&g_lock);
        job_free(j);
        set_message(1, "Could not start the network thread.");
        return -1;
    }
    pthread_detach(t);
    return 0;
}

void sl_gwm_pair_start(const sl_data *d, uint32_t owner)
{
    sl_gwm_init();
    g_cancel = 0;
    pthread_mutex_lock(&g_lock);
    if (owner)
        g_owner = owner;
    g_st.message[0] = 0;
    g_st.error = 0;
    pthread_mutex_unlock(&g_lock);
    job *j = job_new(d);
    if (!j)
        return;
    start_thread(pair_thread, j, GWM_PAIRING);
}

void sl_gwm_pair_cancel(void)
{
    g_cancel = 1;
}

// ---------------------------------------------------------------------------
// Syncing

static int cmp_rec(const void *a, const void *b)
{
    long x = ((const rec *)a)->end, y = ((const rec *)b)->end;
    return x < y ? -1 : x > y;
}

static void *sync_thread(void *arg)
{
    job *j = arg;
    const size_t cap = 96 * 1024;
    char *body = malloc(cap);
    int sent = 0, ok = 1, problem = 0;
    char why[200] = "";
    if (!body)
        goto done;

    // Heartbeat: names the console and who is in front of it; the answer
    // names the profile.
    {
        char now[24], *p = body, *end = body + cap;
        iso(now, (long)time(NULL));
        p = gwm_lit(p, end, "{");
        p = gwm_json_kv(p, end, "sentAt", now);
        if (j->device[0])
        {
            p = gwm_lit(p, end, ",");
            p = gwm_json_kv(p, end, "deviceName", j->device);
        }
        if (j->console_id[0])
        {
            p = gwm_lit(p, end, ",");
            p = gwm_json_kv(p, end, "consoleId", j->console_id);
        }
        if (j->firmware[0])
        {
            p = gwm_lit(p, end, ",\"system\":{");
            p = gwm_json_kv(p, end, "firmware", j->firmware);
            p = gwm_lit(p, end, "}");
        }
        if (j->owner_name[0])
        {
            p = gwm_lit(p, end, ",");
            p = gwm_json_kv(p, end, "foregroundAccount", j->owner_name);
        }
        p = gwm_lit(p, end, ",\"current\":[]}");
        int rc = post(PATH_HEARTBEAT, body, (size_t)(p - body), 1);
        log_line("heartbeat -> %d", rc);
        if (rc == 401)
        {
            problem = 401;
            goto done;
        }
        if (rc < 0)
        {
            snprintf(why, sizeof(why), "%s", net_problem(rc));
            ok = 0;
            goto done;
        }
        char url[160];
        if (rc == 200 && gwm_json_get_str(g_resp, "profileUrl", url, sizeof(url)) && strncmp(url, "https://", 8) == 0)
        {
            pthread_mutex_lock(&g_lock);
            snprintf(g_st.profile_url, sizeof(g_st.profile_url), "%s", url);
            g_st.seq++;
            pthread_mutex_unlock(&g_lock);
        }
    }

    // Sessions, oldest first, in batches.
    for (int from = 0; from < j->session_n && ok;)
    {
        char *p = body, *end = body + cap;
        int n = 0;
        p = gwm_lit(p, end, "{\"sessions\":[");
        for (; from < j->session_n && n < BATCH_ROWS && (size_t)(end - p) > 2000; from++, n++)
        {
            const rec *r = &j->sessions[from];
            char a[24], b[24];
            iso(a, r->start);
            iso(b, r->end);
            if (n)
                p = gwm_lit(p, end, ",");
            p = gwm_lit(p, end, "{");
            p = gwm_json_kv(p, end, "account", r->account);
            p = gwm_lit(p, end, ",");
            p = gwm_json_kv(p, end, "titleId", r->id);
            p = gwm_lit(p, end, ",");
            p = gwm_json_kv(p, end, "title", r->title);
            p = gwm_lit(p, end, ",");
            p = gwm_json_kv(p, end, "platform", g_cfg.platform);
            p = gwm_lit(p, end, ",");
            p = gwm_json_kv(p, end, "startedAt", a);
            p = gwm_lit(p, end, ",");
            p = gwm_json_kv(p, end, "endedAt", b);
            p = gwm_lit(p, end, ",\"seconds\":");
            p = gwm_i64(p, end, r->end - r->start);
            p = gwm_lit(p, end, "}");
        }
        p = gwm_lit(p, end, "]}");
        int rc = post(PATH_SESSIONS, body, (size_t)(p - body), 1);
        log_line("sessions: %d -> %d %.160s", n, rc, rc == 200 ? "" : g_resp);
        if (rc == 200)
            sent += n;
        else if (rc == 401)
        {
            problem = 401;
            goto done;
        }
        else if (rc == 400 || rc == 413 || rc == 422)
        {
            // These rows will not get better by sending them again.
            snprintf(why, sizeof(why), "gowithme.club refused %d session%s (answer %d).", n, n == 1 ? "" : "s", rc);
        }
        else
        {
            const char *w = net_problem(rc);
            if (w)
                snprintf(why, sizeof(why), "%s", w);
            else
                snprintf(why, sizeof(why), "gowithme.club answered %d. Try again later.", rc);
            ok = 0;
        }
    }

    // GoldHEN's older playtime.
    for (int from = 0; from < j->total_n && ok;)
    {
        char *p = body, *end = body + cap;
        int n = 0;
        p = gwm_lit(p, end, "{\"playtimes\":[");
        for (; from < j->total_n && n < 200 && (size_t)(end - p) > 2000; from++, n++)
        {
            const rec *r = &j->totals[from];
            if (n)
                p = gwm_lit(p, end, ",");
            p = gwm_lit(p, end, "{");
            p = gwm_json_kv(p, end, "account", r->account);
            p = gwm_lit(p, end, ",");
            p = gwm_json_kv(p, end, "titleId", r->id);
            p = gwm_lit(p, end, ",");
            p = gwm_json_kv(p, end, "title", r->title);
            p = gwm_lit(p, end, ",");
            p = gwm_json_kv(p, end, "platform", g_cfg.platform);
            p = gwm_lit(p, end, ",\"seconds\":");
            p = gwm_i64(p, end, r->end);
            p = gwm_lit(p, end, "}");
        }
        p = gwm_lit(p, end, "]}");
        int rc = post(PATH_PLAYTIMES, body, (size_t)(p - body), 1);
        log_line("playtimes: %d -> %d", n, rc);
        if (rc == 401)
        {
            problem = 401;
            goto done;
        }
        if (rc != 200)
            break;  // not essential: the next sync tries again
    }

done:
    free(body);
    pthread_mutex_lock(&g_lock);
    if (problem == 401)
    {
        // The key was removed on the site.
        g_key[0] = 0;
        g_st.linked = 0;
        snprintf(g_st.message, sizeof(g_st.message),
                 "gowithme.club no longer knows this console. Link it again to keep syncing.");
        g_st.error = 1;
        pthread_mutex_unlock(&g_lock);
        save_key("");
        pthread_mutex_lock(&g_lock);
    }
    else if (ok)
    {
        g_st.last_sync = (long)time(NULL);
        g_st.last_sent = sent;
        if (j->newest_end > g_st.synced_through)
            g_st.synced_through = j->newest_end;
        if (why[0])
            snprintf(g_st.message, sizeof(g_st.message), "%s", why);
        else if (sent)
            snprintf(g_st.message, sizeof(g_st.message), "Sent %d session%s.", sent, sent == 1 ? "" : "s");
        else
            snprintf(g_st.message, sizeof(g_st.message), "Up to date: no new sessions to send.");
        g_st.error = why[0] != 0;
        save_state_locked();
    }
    else
    {
        snprintf(g_st.message, sizeof(g_st.message), "%s%s", why[0] ? why : "Sync failed.",
                 sent ? " Some sessions were sent; the rest go next time." : " Nothing was lost: it tries again next time.");
        g_st.error = 1;
    }
    g_st.just_linked = 0;
    g_st.job = GWM_IDLE;
    g_running = 0;
    g_finished = 1;
    g_st.seq++;
    pthread_mutex_unlock(&g_lock);
    job_free(j);
    return NULL;
}

int sl_gwm_sync(const sl_data *d, int goldhen)
{
    sl_gwm_init();
    pthread_mutex_lock(&g_lock);
    int can = g_st.linked && !g_running;
    long through = g_st.synced_through;
    pthread_mutex_unlock(&g_lock);
    if (!can || d->demo)
        return -1;
    job *j = job_new(d);
    if (!j)
        return -1;
    long cutoff = through ? through - RESEND_SEC : 0;
    j->sessions = calloc((size_t)(d->session_count ? d->session_count : 1), sizeof(rec));
    for (int i = 0; j->sessions && i < d->session_count; i++)
    {
        const sl_session *s = &d->sessions[i];
        long e = s->start + s->secs;
        if (s->live || s->user < 0 || s->user >= d->user_count || s->secs < MIN_SESSION_SEC || e <= cutoff)
            continue;
        if (s->game < 0 || s->game >= d->game_count || !game_sendable(&d->games[s->game]))
            continue;
        const sl_game *g = &d->games[s->game];
        rec *r = &j->sessions[j->session_n++];
        user_name(d, d->users[s->user].id, r->account, sizeof(r->account));
        snprintf(r->id, sizeof(r->id), "%s", g->id);
        snprintf(r->title, sizeof(r->title), "%s", g->name);
        r->start = s->start;
        r->end = e;
        if (e > j->newest_end)
            j->newest_end = e;
    }
    if (j->session_n > 1)
        qsort(j->sessions, (size_t)j->session_n, sizeof(rec), cmp_rec);
    if (goldhen && j->owner_name[0])
    {
        j->totals = calloc((size_t)(d->game_count ? d->game_count : 1), sizeof(rec));
        for (int i = 0; j->totals && i < d->game_count; i++)
        {
            const sl_game *g = &d->games[i];
            if (g->gh_secs < 60 || !game_sendable(g))
                continue;
            rec *r = &j->totals[j->total_n++];
            snprintf(r->account, sizeof(r->account), "%s", j->owner_name);
            snprintf(r->id, sizeof(r->id), "%s", g->id);
            snprintf(r->title, sizeof(r->title), "%s", g->name);
            r->end = g->gh_secs;
        }
    }
    log_line("sync: %d sessions, %d GoldHEN totals", j->session_n, j->total_n);
    pthread_mutex_lock(&g_lock);
    g_st.message[0] = 0;
    g_st.error = 0;
    pthread_mutex_unlock(&g_lock);
    return start_thread(sync_thread, j, GWM_SYNCING);
}

void sl_gwm_unlink(void)
{
    sl_gwm_init();
    g_cancel = 1;
    save_key("");
    pthread_mutex_lock(&g_lock);
    g_key[0] = 0;
    g_st.linked = 0;
    g_st.last_sync = 0;
    g_st.last_sent = 0;
    g_st.synced_through = 0;
    g_st.profile_url[0] = 0;
    snprintf(g_st.message, sizeof(g_st.message), "Unlinked. Remove the console in your gowithme.club settings too.");
    g_st.error = 0;
    g_st.seq++;
    save_state_locked();
    pthread_mutex_unlock(&g_lock);
    log_line("unlinked");
}

int sl_gwm_tick(int *finished)
{
    *finished = 0;
    if (!g_inited)
        return 0;
    pthread_mutex_lock(&g_lock);
    unsigned seq = g_st.seq;
    if (g_finished)
    {
        *finished = 1;
        g_finished = 0;
    }
    pthread_mutex_unlock(&g_lock);
    if (seq == g_seen_seq)
        return *finished;
    g_seen_seq = seq;
    return 1;
}
