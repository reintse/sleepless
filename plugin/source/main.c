// sleepless tracker: records when games start and stop.
//
// It runs in one of two ways:
//
// Watcher mode (test 0.05 and later): the sleepless app asks GoldHEN to load
// this file into the PS4 home screen process (SceShellCore). module_start
// then starts a thread that checks every few seconds which games are running
// (each running game has a folder in /mnt/sandbox) and logs START and END
// lines for them. This is lost on restart, so sleepless re-arms it once per boot.
//
// Plugin mode (needs GoldHEN's plugin loader, which does not run on every
// setup): GoldHEN loads this plugin into every game listed under [default] in
// /data/GoldHEN/plugins.ini. For each game it:
//   1. appends a START line to /data/sleepless/sessions.log,
//   2. rewrites /data/sleepless/live/<TITLEID>.txt every 30 seconds
//      (a heartbeat, so a session still has an end time if the game crashes
//      or the console loses power),
//   3. appends an END line if GoldHEN unloads the plugin cleanly.
//
// The sleepless app reads these files and turns them into sessions.

#include <Common.h>
#include <stdbool.h>
#include <time.h>
#include <orbis/libkernel.h>
#include <orbis/UserService.h>

#define attr_public        __attribute__((visibility("default")))
#define attr_module_hidden __attribute__((weak)) __attribute__((visibility("hidden")))

#define SL_DIR        "/data/sleepless"
#define SL_LOG        SL_DIR "/sessions.log"
#define SL_LIVE_DIR   SL_DIR "/live"
#define SL_SELF_TITLE "SLPL00001"   // the sleepless app itself is never tracked
#define SL_BEAT_SEC   30
#define SL_TRACE      SL_DIR "/plugin_trace.log"
#define SL_ALIVE      SL_DIR "/watcher_alive.txt"
#define SL_SANDBOX    "/mnt/sandbox"
#define SL_POLL_SEC   10
#define SL_MAX_GAMES  16

// FreeBSD open() flags, used with sceKernelOpen so tracing works even before libc is ready.
#define SL_O_WRONLY 0x0001
#define SL_O_APPEND 0x0008
#define SL_O_CREAT  0x0200
#define SL_O_RDONLY 0x0000
#define SL_O_TRUNC  0x0400
#define SL_O_DIRECTORY 0x20000

// Test builds show a notification when tracking starts, so you can see it works.
#ifndef SL_TEST_NOTIFY
#define SL_TEST_NOTIFY 1
#endif

attr_public const char *g_pluginName    = "sleepless_tracker";
attr_public const char *g_pluginDesc    = "sleepless playtime tracker";
attr_public const char *g_pluginAuth    = "sleepless";
attr_public uint32_t    g_pluginVersion = 0x00000005; // 0.05

static struct proc_info g_proc;
static int32_t          g_user   = -1;
static time_t           g_start  = 0;
static volatile bool    g_run    = false;
static bool             g_active = false;

static void notify(const char *text)
{
    OrbisNotificationRequest req;
    memset(&req, 0, sizeof(req));
    req.type = NotificationRequest;
    req.unk3 = 0;
    req.useIconImageUri = 1;
    req.targetId = -1;
    snprintf(req.message, sizeof(req.message), "%s", text);
    // sleepless's own icon (the one on the home screen). ShellUI can read
    // /user/appmeta, which holds it for every installed app.
    strcpy(req.iconUri, "/user/appmeta/SLPL00001/icon0.png");
    sceKernelSendNotificationRequest(0, &req, sizeof(req), 0);
}

// First sign of life, using no libc at all (no formatting).
static void trace_raw(const char *text)
{
    sceKernelMkdir(SL_DIR, 0777);
    int fd = sceKernelOpen(SL_TRACE, SL_O_WRONLY | SL_O_CREAT | SL_O_APPEND, 0777);
    if (fd < 0)
        return;
    size_t n = 0;
    while (text[n])
        n++;
    sceKernelWrite(fd, text, n);
    sceKernelClose(fd);
}

#define STEP(text) trace_raw(text "\n")

// Debug trace: one line per step, written with kernel calls only.
static void trace(const char *fmt, ...)
{
    char line[256];
    va_list args;
    va_start(args, fmt);
    int n = vsnprintf(line, sizeof(line) - 1, fmt, args);
    va_end(args);
    if (n < 0)
        return;
    if (n > (int)sizeof(line) - 2)
        n = (int)sizeof(line) - 2;
    line[n++] = '\n';
    sceKernelMkdir(SL_DIR, 0777);
    int fd = sceKernelOpen(SL_TRACE, SL_O_WRONLY | SL_O_CREAT | SL_O_APPEND, 0777);
    if (fd < 0)
        return;
    sceKernelWrite(fd, line, (size_t)n);
    sceKernelClose(fd);
}

// Keeps log fields on one line and free of the '|' separator.
static void clean_field(char *s)
{
    for (; *s; s++)
        if (*s == '|' || *s == '\n' || *s == '\r')
            *s = ' ';
}

static void log_line(const char *fmt, ...)
{
    FILE *f = fopen(SL_LOG, "a");
    if (!f)
        return;
    va_list args;
    va_start(args, fmt);
    vfprintf(f, fmt, args);
    va_end(args);
    fclose(f);
}

static void write_live(void)
{
    char path[128];
    snprintf(path, sizeof(path), SL_LIVE_DIR "/%s.txt", g_proc.titleid);
    FILE *f = fopen(path, "w");
    if (!f)
        return;
    // titleid|user|start|last
    fprintf(f, "%s|%08x|%ld|%ld\n", g_proc.titleid, (uint32_t)g_user, (long)g_start, (long)time(NULL));
    fclose(f);
}

static void *beat_thread(void *arg)
{
    (void)arg;
    while (g_run)
    {
        write_live();
        for (int i = 0; i < SL_BEAT_SEC && g_run; i++)
            sleep(1);
    }
    return NULL;
}


// ---------------------------------------------------------------------------
// Watcher mode

struct sl_dirent
{
    uint32_t d_fileno;
    uint16_t d_reclen;
    uint8_t  d_type;
    uint8_t  d_namlen;
    char     d_name[256];
};

struct sl_game
{
    char    title[16];
    int32_t user;
    time_t  start;
    bool    seen;
};

static struct sl_game g_games[SL_MAX_GAMES];
static volatile bool  g_watch = false;

static int write_file(const char *path, const char *text)
{
    int fd = sceKernelOpen(path, SL_O_WRONLY | SL_O_CREAT | SL_O_TRUNC, 0777);
    if (fd < 0)
        return fd;
    sceKernelWrite(fd, text, strlen(text));
    sceKernelClose(fd);
    return 0;
}

static int append_file(const char *path, const char *text)
{
    int fd = sceKernelOpen(path, SL_O_WRONLY | SL_O_CREAT | SL_O_APPEND, 0777);
    if (fd < 0)
        return fd;
    sceKernelWrite(fd, text, strlen(text));
    sceKernelClose(fd);
    return 0;
}

// True if a watcher wrote its heartbeat in the last 90 seconds.
static bool watcher_alive(void)
{
    char buf[64];
    memset(buf, 0, sizeof(buf));
    int fd = sceKernelOpen(SL_ALIVE, SL_O_RDONLY, 0);
    if (fd < 0)
        return false;
    sceKernelRead(fd, buf, sizeof(buf) - 1);
    sceKernelClose(fd);
    long t = strtol(buf, NULL, 10);
    long now = (long)time(NULL);
    return t > 0 && now - t >= 0 && now - t < 90;
}

// Game folders in /mnt/sandbox look like CUSA11585_000. System apps
// (NPXS...) and sleepless itself are skipped.
static bool game_folder(const char *name, char *title_out)
{
    if (strlen(name) < 9)
        return false;
    for (int i = 0; i < 4; i++)
        if (name[i] < 'A' || name[i] > 'Z')
            return false;
    for (int i = 4; i < 9; i++)
        if (name[i] < '0' || name[i] > '9')
            return false;
    if (name[9] != '\0' && name[9] != '_')
        return false;
    if (strncmp(name, "NPXS", 4) == 0 || strncmp(name, SL_SELF_TITLE, 9) == 0)
        return false;
    memcpy(title_out, name, 9);
    title_out[9] = '\0';
    return true;
}

// Reads up to n - 1 bytes of a file. Returns the length, or -1.
static char g_file_buf[65536];
static int read_small(const char *path, char *buf, int n)
{
    int fd = sceKernelOpen(path, SL_O_RDONLY, 0);
    if (fd < 0)
        return -1;
    int len = 0;
    while (len < n - 1)
    {
        int r = (int)sceKernelRead(fd, buf + len, (size_t)(n - 1 - len));
        if (r <= 0)
            break;
        len += r;
    }
    sceKernelClose(fd);
    buf[len] = 0;
    return len;
}

static uint32_t le32(const unsigned char *p) { return p[0] | p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }

// TITLE from a param.sfo.
static bool sfo_title(const char *path, char *out, int n)
{
    int len = read_small(path, g_file_buf, sizeof(g_file_buf));
    const unsigned char *b = (const unsigned char *)g_file_buf;
    if (len < 20 || memcmp(b, "\0PSF", 4) != 0)
        return false;
    uint32_t keys = le32(b + 8), data = le32(b + 12), count = le32(b + 16);
    for (uint32_t i = 0; i < count && i < 256; i++)
    {
        uint32_t e = 20 + i * 16;
        if (e + 16 > (uint32_t)len)
            break;
        uint32_t key = keys + (b[e] | b[e + 1] << 8);
        uint32_t vlen = le32(b + e + 4), voff = data + le32(b + e + 12);
        if (key + 6 > (uint32_t)len || memcmp(b + key, "TITLE", 6) != 0)
            continue;
        if (voff >= (uint32_t)len || vlen == 0 || voff + vlen > (uint32_t)len)
            return false;
        int k = (int)vlen < n ? (int)vlen : n - 1;
        memcpy(out, b + voff, (size_t)k);
        out[k] = 0;
        for (int j = 0; out[j]; j++)
            if (out[j] == '\n' || out[j] == '\r')
                out[j] = ' ';
        return out[0] != 0;
    }
    return false;
}

// The game's name: from its param.sfo, else from the names sleepless saved
// in titles.txt ("ID|name" lines, newest last).
static bool game_name(const char *title, char *out, int n)
{
    char path[128];
    snprintf(path, sizeof(path), "/system_data/priv/appmeta/%s/param.sfo", title);
    if (sfo_title(path, out, n))
        return true;
    snprintf(path, sizeof(path), "/user/appmeta/%s/param.sfo", title);
    if (sfo_title(path, out, n))
        return true;
    int len = read_small(SL_DIR "/titles.txt", g_file_buf, sizeof(g_file_buf));
    bool found = false;
    size_t tl = strlen(title);
    for (int i = 0; i < len;)
    {
        int end = i;
        while (end < len && g_file_buf[end] != '\n')
            end++;
        if ((size_t)(end - i) > tl + 1 && memcmp(g_file_buf + i, title, tl) == 0 && g_file_buf[i + tl] == '|')
        {
            int k = end - i - (int)tl - 1;
            if (k > n - 1)
                k = n - 1;
            memcpy(out, g_file_buf + i + tl + 1, (size_t)k);
            out[k] = 0;
            if (k > 0 && out[k - 1] == '\r')
                out[k - 1] = 0;
            found = out[0] != 0;
        }
        i = end + 1;
    }
    return found;
}

static int32_t current_user(void)
{
    int32_t u = -1;
    if (sceUserServiceGetForegroundUser(&u) < 0)
        u = -1;
    return u;
}

static void game_started(const char *title)
{
    for (int i = 0; i < SL_MAX_GAMES; i++)
    {
        if (g_games[i].title[0] != '\0')
            continue;
        snprintf(g_games[i].title, sizeof(g_games[i].title), "%s", title);
        g_games[i].user = current_user();
        g_games[i].start = time(NULL);
        g_games[i].seen = true;
        char line[160];
        // START|unix time|title id|user id|version|process name
        snprintf(line, sizeof(line), "START|%ld|%s|%08x|-|watcher\n", (long)g_games[i].start, title, (uint32_t)g_games[i].user);
        append_file(SL_LOG, line);
        trace("watcher: %s started, user %08x", title, (uint32_t)g_games[i].user);
#if SL_TEST_NOTIFY
        // Settings, Tracking can turn this off: it leaves the file no_notify.
        int quiet = sceKernelOpen(SL_DIR "/no_notify", SL_O_RDONLY, 0);
        if (quiet >= 0)
            sceKernelClose(quiet);
        else
        {
            // Settings, Tracking, "Name in the notification": notify_id
            // shows the title id, otherwise the game's name when it is found.
            char name[128], msg[200];
            int by_id = sceKernelOpen(SL_DIR "/notify_id", SL_O_RDONLY, 0);
            if (by_id >= 0)
                sceKernelClose(by_id);
            if (by_id >= 0 || !game_name(title, name, sizeof(name)))
                snprintf(name, sizeof(name), "%s", title);
            snprintf(msg, sizeof(msg), "sleepless is tracking %s", name);
            notify(msg);
            trace("watcher: notification sent for %s", title);
        }
#endif
        return;
    }
    trace("watcher: no free slot for %s", title);
}

static void game_ended(struct sl_game *g)
{
    time_t now = time(NULL);
    char line[160];
    // END|unix time|title id|user id|seconds played
    snprintf(line, sizeof(line), "END|%ld|%s|%08x|%ld\n", (long)now, g->title, (uint32_t)g->user, (long)(now - g->start));
    append_file(SL_LOG, line);
    trace("watcher: %s ended after %ld s", g->title, (long)(now - g->start));
    char path[128];
    snprintf(path, sizeof(path), SL_LIVE_DIR "/%s.txt", g->title);
    sceKernelUnlink(path);
    memset(g, 0, sizeof(*g));
}

// One look at /mnt/sandbox. Returns the number of entries read, or a negative error.
static int scan_sandbox(int pass)
{
    int fd = sceKernelOpen(SL_SANDBOX, SL_O_RDONLY | SL_O_DIRECTORY, 0);
    if (fd < 0)
        return fd;
    for (int i = 0; i < SL_MAX_GAMES; i++)
        g_games[i].seen = false;

    char buf[4096];
    int entries = 0;
    char listing[512] = "";
    for (;;)
    {
        int n = sceKernelGetdents(fd, buf, sizeof(buf));
        if (n <= 0)
            break;
        for (int off = 0; off < n;)
        {
            struct sl_dirent *d = (struct sl_dirent *)(buf + off);
            if (d->d_reclen == 0)
                break;
            off += d->d_reclen;
            if (d->d_fileno == 0 || d->d_name[0] == '.')
                continue;
            entries++;
            if (pass < 3 && strlen(listing) + strlen(d->d_name) + 2 < sizeof(listing))
            {
                strcat(listing, d->d_name);
                strcat(listing, " ");
            }
            char title[16];
            if (!game_folder(d->d_name, title))
                continue;
            bool known = false;
            for (int i = 0; i < SL_MAX_GAMES; i++)
                if (strcmp(g_games[i].title, title) == 0)
                {
                    g_games[i].seen = true;
                    known = true;
                }
            if (!known)
                game_started(title);
        }
    }
    sceKernelClose(fd);
    if (pass < 3)
        trace("watcher: pass %d sees: %s", pass, listing);

    for (int i = 0; i < SL_MAX_GAMES; i++)
        if (g_games[i].title[0] != '\0' && !g_games[i].seen)
            game_ended(&g_games[i]);
    return entries;
}

static void *watch_thread(void *arg)
{
    (void)arg;
    STEP("watcher: thread running, asking for the current user");
    int32_t u = current_user();
    STEP("watcher: got the current user");
    trace("watcher: user %08x", (uint32_t)u);
    sceKernelMkdir(SL_DIR, 0777);
    sceKernelMkdir(SL_LIVE_DIR, 0777);
    int pass = 0;
    int beat = 0;
    while (g_watch)
    {
        if (pass == 0)
            STEP("watcher: first look at /mnt/sandbox");
        int r = scan_sandbox(pass);
        if (pass == 0)
            STEP("watcher: first look done");
        if (r < 0 && pass < 3)
            trace("watcher: could not open " SL_SANDBOX " (%d)", r);

        char text[160];
        snprintf(text, sizeof(text), "%ld|%d\n", (long)time(NULL), pass);
        write_file(SL_ALIVE, text);

        if (beat <= 0)
        {
            for (int i = 0; i < SL_MAX_GAMES; i++)
            {
                if (g_games[i].title[0] == '\0')
                    continue;
                char path[128];
                snprintf(path, sizeof(path), SL_LIVE_DIR "/%s.txt", g_games[i].title);
                // titleid|user|start|last
                snprintf(text, sizeof(text), "%s|%08x|%ld|%ld\n", g_games[i].title, (uint32_t)g_games[i].user, (long)g_games[i].start, (long)time(NULL));
                write_file(path, text);
            }
            beat = SL_BEAT_SEC / SL_POLL_SEC;
        }
        beat--;
        pass++;
        sceKernelUsleep(SL_POLL_SEC * 1000000);
    }
    return NULL;
}

static void start_watcher(void)
{
    STEP("watcher: checking for an earlier watcher");
    if (watcher_alive())
    {
        trace("watcher: another watcher is already running, not starting a second one");
        return;
    }
    // Claim the heartbeat at once so a second load right after this one backs off.
    STEP("watcher: claiming the heartbeat file");
    char text[64];
    snprintf(text, sizeof(text), "%ld|start\n", (long)time(NULL));
    write_file(SL_ALIVE, text);

    STEP("watcher: heartbeat claimed, creating thread");
    memset(g_games, 0, sizeof(g_games));
    g_watch = true;
    OrbisPthread thread;
    int tr = scePthreadCreate(&thread, NULL, watch_thread, NULL, "sleepless_watch");
    STEP("watcher: thread call returned");
    trace("watcher: thread %s (%d)", tr == 0 ? "created" : "FAILED", tr);
    if (tr != 0)
    {
        g_watch = false;
        sceKernelUnlink(SL_ALIVE);
        return;
    }
    // The sleepless app confirms arming itself, so no second notification here.
}

int32_t attr_public plugin_load(int32_t argc, const char *argv[])
{
    (void)argc;
    (void)argv;
    trace("plugin_load: start, time %ld", (long)time(NULL));
    if (watcher_alive())
    {
        trace("plugin_load: the watcher is running, so it tracks this game instead");
        return 0;
    }
    memset(&g_proc, 0, sizeof(g_proc));
    int pi = sys_sdk_proc_info(&g_proc);
    g_proc.titleid[sizeof(g_proc.titleid) - 1] = '\0';
    g_proc.name[sizeof(g_proc.name) - 1] = '\0';
    trace("plugin_load: proc_info returned %d, title '%s', process '%s'", pi, g_proc.titleid, g_proc.name);
    if (pi != 0 || g_proc.titleid[0] == '\0')
    {
        trace("plugin_load: no title id, not tracking");
        return 0;
    }
    if (strncmp(g_proc.titleid, SL_SELF_TITLE, strlen(SL_SELF_TITLE)) == 0)
    {
        trace("plugin_load: this is sleepless itself, not tracking");
        return 0;
    }

    clean_field(g_proc.titleid);
    clean_field(g_proc.version);
    clean_field(g_proc.name);

    int m1 = sceKernelMkdir(SL_DIR, 0777);
    int m2 = sceKernelMkdir(SL_LIVE_DIR, 0777);
    trace("plugin_load: mkdir results %d, %d (already existing is fine)", m1, m2);

    OrbisUserServiceInitializeParams param;
    memset(&param, 0, sizeof(param));
    param.priority = ORBIS_KERNEL_PRIO_FIFO_LOWEST;
    sceUserServiceInitialize(&param); // fails harmlessly if the game already did this
    if (sceUserServiceGetInitialUser(&g_user) < 0)
        g_user = -1;
    trace("plugin_load: user %08x", (uint32_t)g_user);

    g_start = time(NULL);
    g_active = true;
    // START|unix time|title id|user id|version|process name
    log_line("START|%ld|%s|%08x|%s|%s\n", (long)g_start, g_proc.titleid, (uint32_t)g_user, g_proc.version, g_proc.name);

    FILE *probe = fopen(SL_LOG, "a");
    trace("plugin_load: fopen sessions.log %s", probe ? "ok" : "FAILED");
    if (probe)
        fclose(probe);

    g_run = true;
    OrbisPthread thread;
    int tr = scePthreadCreate(&thread, NULL, beat_thread, NULL, "sleepless_beat");
    trace("plugin_load: heartbeat thread %s (%d)", tr == 0 ? "started" : "FAILED", tr);
    if (tr != 0)
    {
        g_run = false;
        write_live();
    }

#if SL_TEST_NOTIFY
    char msg[128];
    snprintf(msg, sizeof(msg), "sleepless is tracking %s", g_proc.titleid);
    notify(msg);
    trace("plugin_load: notification sent");
#endif
    return 0;
}

int32_t attr_public plugin_unload(int32_t argc, const char *argv[])
{
    (void)argc;
    (void)argv;
    trace("plugin_unload: active %d", g_active ? 1 : 0);
    if (!g_active)
        return 0;
    g_run = false;
    time_t now = time(NULL);
    write_live();
    // END|unix time|title id|user id|seconds played
    log_line("END|%ld|%s|%08x|%ld\n", (long)now, g_proc.titleid, (uint32_t)g_user, (long)(now - g_start));
    g_active = false;
    return 0;
}

int32_t attr_module_hidden module_start(int64_t argc, const void *args)
{
    trace_raw("module_start: entered\n");
    struct proc_info me;
    memset(&me, 0, sizeof(me));
    trace_raw("module_start: asking GoldHEN for process info\n");
    int pi = sys_sdk_proc_info(&me);
    trace_raw("module_start: process info returned\n");
    STEP("module_start: formatting the first trace line (uses the C library)");
    me.name[sizeof(me.name) - 1] = '\0';
    me.titleid[sizeof(me.titleid) - 1] = '\0';
    trace("module_start: loaded into '%s' (title '%s', proc_info %d, time %ld)", me.name, me.titleid, pi, (long)time(NULL));
    // Inside a game, GoldHEN's plugin loader calls plugin_load next.
    // Anywhere else, sleepless injected us into a system process: watch from here.
    if (pi == 0 && strcmp(me.name, "eboot.bin") != 0)
        start_watcher();
    STEP("module_start: done");
    return 0;
}

int32_t attr_module_hidden module_stop(int64_t argc, const void *args)
{
    g_watch = false;
    return 0;
}
