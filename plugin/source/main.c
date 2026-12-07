// Sleepless tracker: a GoldHEN plugin that records when games start and stop.
//
// GoldHEN loads this plugin into every game listed under [default] in
// /data/GoldHEN/plugins.ini. For each game it:
//   1. appends a START line to /data/sleepless/sessions.log,
//   2. rewrites /data/sleepless/live/<TITLEID>.txt every 30 seconds
//      (a heartbeat, so a session still has an end time if the game crashes
//      or the console loses power),
//   3. appends an END line if GoldHEN unloads the plugin cleanly.
//
// The Sleepless app reads these files and turns them into sessions.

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
#define SL_SELF_TITLE "SLPL00001"   // the Sleepless app itself is never tracked
#define SL_BEAT_SEC   30

// Test builds show a notification when tracking starts, so you can see it works.
#ifndef SL_TEST_NOTIFY
#define SL_TEST_NOTIFY 1
#endif

attr_public const char *g_pluginName    = "sleepless_tracker";
attr_public const char *g_pluginDesc    = "Sleepless playtime tracker";
attr_public const char *g_pluginAuth    = "Sleepless";
attr_public uint32_t    g_pluginVersion = 0x00000001; // 0.01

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
    strcpy(req.iconUri, "cxml://psnotification/tex_icon_system");
    sceKernelSendNotificationRequest(0, &req, sizeof(req), 0);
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

int32_t attr_public plugin_load(int32_t argc, const char *argv[])
{
    (void)argc;
    (void)argv;
    memset(&g_proc, 0, sizeof(g_proc));
    if (sys_sdk_proc_info(&g_proc) != 0 || g_proc.titleid[0] == '\0')
        return 0;
    if (strncmp(g_proc.titleid, SL_SELF_TITLE, strlen(SL_SELF_TITLE)) == 0)
        return 0;

    clean_field(g_proc.titleid);
    clean_field(g_proc.version);
    clean_field(g_proc.name);

    sceKernelMkdir(SL_DIR, 0777);
    sceKernelMkdir(SL_LIVE_DIR, 0777);

    OrbisUserServiceInitializeParams param;
    memset(&param, 0, sizeof(param));
    param.priority = ORBIS_KERNEL_PRIO_FIFO_LOWEST;
    sceUserServiceInitialize(&param); // fails harmlessly if the game already did this
    if (sceUserServiceGetInitialUser(&g_user) < 0)
        g_user = -1;

    g_start = time(NULL);
    g_active = true;
    // START|unix time|title id|user id|version|process name
    log_line("START|%ld|%s|%08x|%s|%s\n", (long)g_start, g_proc.titleid, (uint32_t)g_user, g_proc.version, g_proc.name);

    g_run = true;
    OrbisPthread thread;
    if (scePthreadCreate(&thread, NULL, beat_thread, NULL, "sleepless_beat") != 0)
    {
        g_run = false;
        write_live();
    }

#if SL_TEST_NOTIFY
    char msg[128];
    snprintf(msg, sizeof(msg), "Sleepless is tracking %s", g_proc.titleid);
    notify(msg);
#endif
    return 0;
}

int32_t attr_public plugin_unload(int32_t argc, const char *argv[])
{
    (void)argc;
    (void)argv;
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
    return 0;
}

int32_t attr_module_hidden module_stop(int64_t argc, const void *args)
{
    return 0;
}
