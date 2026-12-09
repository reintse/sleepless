// sleepless 1.02
//
// When you open it, it:
//   1. gets full file access from GoldHEN and tidies up after old test builds,
//      closing any session a power cut left open at its last heartbeat,
//   2. arms the tracker: copies it to /system/sleepless and asks GoldHEN to
//      load it into the PS4 home screen process (SceShellCore), where it
//      watches which games run until the next restart,
//   3. copies diagnostics to a USB drive when arming failed or when
//      "Save diagnostics on start" is on,
//   4. reads the console's games, trophies, play counts and the tracker's
//      sessions, saves each game's cover, and shows the six tabs (ui/).
// See docs/HOW_IT_WORKS.md.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <stdarg.h>
#include <stdint.h>
#include <ctype.h>
#include <time.h>
#include <dirent.h>
#include <unistd.h>
#include <sys/stat.h>
#include <orbis/libkernel.h>

#include "ui_main.h"
#include "ui/data.h"
#include "ui/icons.h"
#include "ui/platform.h"
#include "ui/store.h"

#define SL_VERSION      "1.02"
#define SL_DIR          "/data/sleepless"
#define SL_BACKUP_DIR   SL_DIR "/backup"
#define GH_DIR          "/data/GoldHEN"
#define GH_PLUGIN_DIR   GH_DIR "/plugins"
#define GH_INI          GH_DIR "/plugins.ini"
#define PRX_NAME        "sleepless_tracker.prx"
#define PRX_SRC         "/app0/assets/misc/" PRX_NAME
// After GoldHEN grants full access the app sees the real root, where /app0 does not exist.
#define PRX_SRC_ROOT    "/mnt/sandbox/pfsmnt/SLPL00001-app0/assets/misc/" PRX_NAME
#define CANARY_PRX      "/mnt/sandbox/pfsmnt/SLPL00001-app0/assets/misc/sleepless_canary.prx"
#define CANARY_FILE     "/data/sleepless/canary.txt"
#define PRX_DST         GH_PLUGIN_DIR "/" PRX_NAME
#define INI_LINE        PRX_DST
// System processes only load code from allowed folders; HEN allows /data/self.
#define SELF_DIR        "/data/self/sleepless"
#define PRX_SELF        SELF_DIR "/" PRX_NAME
#define DIAG_NAME       "sleepless-diagnostics"
#define SL_ALIVE        SL_DIR "/watcher_alive.txt"
// Exists only while an arming attempt runs. If it is still there at start, the
// last attempt crashed the PS4, so sleepless does not try again on its own.
#define SL_ARMING       SL_DIR "/arming_in_progress.txt"
#define SL_TRACE_FILE   SL_DIR "/plugin_trace.log"
#define SL_TRACE_PREV   SL_DIR "/plugin_trace_prev.log"
// Exists only while the console's data is being read for the screens.
#define SL_READING      SL_DIR "/reading_console.txt"

// ---------------------------------------------------------------------------
// GoldHEN SDK call, copied from the GoldHEN Plugin SDK (MIT licence).
// Syscall 500 is GoldHEN's command syscall; command 2 grants this app
// full file system access so it can read system folders and write plugins.

struct jailbreak_backup
{
    uint32_t cr_uid;
    uint32_t cr_ruid;
    uint32_t cr_rgid;
    uint32_t cr_groups;
    uint64_t cr_paid;
    uint64_t cr_caps[2];
    void *cr_prison;
    void *fd_cdir;
    void *fd_jdir;
    void *fd_rdir;
};

int sl_syscall(int num, ...);
__asm__(
    ".att_syntax prefix\n"
    ".globl sl_syscall\n"
    "sl_syscall:\n"
    "  movq $0, %rax\n"
    "  movq %rcx, %r10\n"
    "  syscall\n"
    "  jb sl_syscall_err\n"
    "  retq\n"
    "sl_syscall_err:\n"
    "  pushq %rax\n"
    "  callq __error\n"
    "  popq %rcx\n"
    "  movl %ecx, 0(%rax)\n"
    "  movq $0xFFFFFFFFFFFFFFFF, %rax\n"
    "  movq $0xFFFFFFFFFFFFFFFF, %rdx\n"
    "  retq\n");

#define GOLDHEN_SDK_CMD_VERSION          0
#define GOLDHEN_SDK_CMD_JAILBREAK        2
#define GOLDHEN_SDK_CMD_PROCESS_PRX_LOAD 6

struct proc_prx_load
{
    char process_name[32];
    char prx_path[100];
    uint64_t res;
} __attribute__((packed));

// ---------------------------------------------------------------------------
// Report: everything that happens is written here and, at the end, to USB.

static char g_report[64 * 1024];
static size_t g_report_len = 0;

static void report(const char *fmt, ...)
{
    if (g_report_len >= sizeof(g_report) - 1)
        return;
    va_list args;
    va_start(args, fmt);
    int n = vsnprintf(g_report + g_report_len, sizeof(g_report) - g_report_len, fmt, args);
    va_end(args);
    if (n > 0)
        g_report_len += (size_t)n;
    if (g_report_len > sizeof(g_report) - 1)
        g_report_len = sizeof(g_report) - 1;
}

static void notify(const char *fmt, ...)
{
    OrbisNotificationRequest req;
    memset(&req, 0, sizeof(req));
    va_list args;
    va_start(args, fmt);
    vsnprintf(req.message, sizeof(req.message), fmt, args);
    va_end(args);
    req.type = NotificationRequest;
    req.unk3 = 0;
    req.useIconImageUri = 1;
    req.targetId = -1;
    // sleepless's own icon (the one on the home screen). ShellUI can read
    // /user/appmeta, which holds it for every installed app.
    strcpy(req.iconUri, "/user/appmeta/SLPL00001/icon0.png");
    sceKernelSendNotificationRequest(0, &req, sizeof(req), 0);
}

// ---------------------------------------------------------------------------
// Small file helpers.

static int is_dir(const char *path)
{
    struct stat st;
    return stat(path, &st) == 0 && S_ISDIR(st.st_mode);
}

static int file_exists(const char *path)
{
    struct stat st;
    return stat(path, &st) == 0 && S_ISREG(st.st_mode);
}

static long long file_size(const char *path)
{
    struct stat st;
    if (stat(path, &st) != 0)
        return -1;
    return (long long)st.st_size;
}

static void make_dir(const char *path)
{
    sceKernelMkdir(path, 0777);
}

// Makes every folder in a path, like mkdir -p.
static void make_dirs(const char *path)
{
    char tmp[512];
    snprintf(tmp, sizeof(tmp), "%s", path);
    for (char *p = tmp + 1; *p; p++)
    {
        if (*p == '/')
        {
            *p = '\0';
            make_dir(tmp);
            *p = '/';
        }
    }
    make_dir(tmp);
}

// Copies one file. Returns bytes copied, or -1 on failure.
static long long copy_file(const char *src, const char *dst, long long max_bytes)
{
    long long size = file_size(src);
    if (size < 0)
        return -1;
    if (max_bytes > 0 && size > max_bytes)
    {
        report("  skipped (too big, %lld bytes): %s\n", size, src);
        return -1;
    }
    FILE *in = fopen(src, "rb");
    if (!in)
        return -1;
    FILE *out = fopen(dst, "wb");
    if (!out)
    {
        fclose(in);
        return -1;
    }
    static char buf[256 * 1024];
    long long total = 0;
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), in)) > 0)
    {
        if (fwrite(buf, 1, n, out) != n)
        {
            total = -1;
            break;
        }
        total += (long long)n;
    }
    fclose(in);
    fclose(out);
    return total;
}

static char *read_text(const char *path, size_t *len_out)
{
    long long size = file_size(path);
    if (size < 0 || size > 1024 * 1024)
        return NULL;
    FILE *f = fopen(path, "rb");
    if (!f)
        return NULL;
    char *buf = malloc((size_t)size + 1);
    if (!buf)
    {
        fclose(f);
        return NULL;
    }
    size_t n = fread(buf, 1, (size_t)size, f);
    fclose(f);
    buf[n] = '\0';
    if (len_out)
        *len_out = n;
    return buf;
}

static int write_text(const char *path, const char *text, size_t len)
{
    FILE *f = fopen(path, "wb");
    if (!f)
        return -1;
    size_t n = fwrite(text, 1, len, f);
    fclose(f);
    return n == len ? 0 : -1;
}

static int ends_with(const char *s, const char *suffix)
{
    size_t a = strlen(s), b = strlen(suffix);
    return a >= b && strcasecmp(s + a - b, suffix) == 0;
}

static int contains_nocase(const char *s, const char *needle)
{
    size_t n = strlen(needle);
    for (; *s; s++)
        if (strncasecmp(s, needle, n) == 0)
            return 1;
    return 0;
}

// ---------------------------------------------------------------------------
// Step 1: install the tracker plugin.

static unsigned char *g_prx = NULL;
static size_t g_prx_len = 0;

static int load_prx(const char *path)
{
    long long size = file_size(path);
    if (size <= 0 || size > 8 * 1024 * 1024)
        return -1;
    FILE *f = fopen(path, "rb");
    if (!f)
        return -1;
    unsigned char *buf = malloc((size_t)size);
    if (!buf)
    {
        fclose(f);
        return -1;
    }
    size_t n = fread(buf, 1, (size_t)size, f);
    fclose(f);
    if (n != (size_t)size)
    {
        free(buf);
        return -1;
    }
    g_prx = buf;
    g_prx_len = n;
    report("  read plugin from %s (%zu bytes)\n", path, n);
    return 0;
}


// ---------------------------------------------------------------------------
// Step 2: diagnostics. Lists folders and copies only the files needed to
// build the real app: system databases, trophy data, RetroArch play logs,
// GoldHEN plugin config and the tracker's own log.

static FILE *g_list = NULL;
static int g_list_entries = 0;

static void list_tree(const char *path, int depth, int max_depth)
{
    if (!g_list || g_list_entries > 20000)
        return;
    DIR *d = opendir(path);
    if (!d)
    {
        fprintf(g_list, "%*s[cannot open] %s\n", depth * 2, "", path);
        return;
    }
    struct dirent *e;
    while ((e = readdir(d)) != NULL)
    {
        if (strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0)
            continue;
        char child[768];
        snprintf(child, sizeof(child), "%s/%s", path, e->d_name);
        g_list_entries++;
        if (is_dir(child))
        {
            fprintf(g_list, "%*s%s/\n", depth * 2, "", e->d_name);
            if (depth + 1 < max_depth)
                list_tree(child, depth + 1, max_depth);
        }
        else
        {
            fprintf(g_list, "%*s%s  (%lld bytes)\n", depth * 2, "", e->d_name, file_size(child));
        }
    }
    closedir(d);
}

static void list_section(const char *title, const char *path, int max_depth)
{
    if (!g_list)
        return;
    fprintf(g_list, "\n### %s: %s\n", title, path);
    list_tree(path, 0, max_depth);
}

// Copies files from src (and folders below it) whose names end with one of the
// given extensions. ext_list is a NULL-terminated array; NULL copies everything.
static int copy_matching(const char *src, const char *dst, const char **ext_list, int depth, int max_depth, long long max_bytes)
{
    DIR *d = opendir(src);
    if (!d)
        return 0;
    int copied = 0;
    struct dirent *e;
    while ((e = readdir(d)) != NULL)
    {
        if (strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0)
            continue;
        // The gowithme.club key stays on the console: diagnostics get shared.
        if (strncmp(e->d_name, "gowithme_key", 12) == 0)
            continue;
        char from[768], to[768];
        snprintf(from, sizeof(from), "%s/%s", src, e->d_name);
        snprintf(to, sizeof(to), "%s/%s", dst, e->d_name);
        if (is_dir(from))
        {
            if (depth + 1 < max_depth)
                copied += copy_matching(from, to, ext_list, depth + 1, max_depth, max_bytes);
            continue;
        }
        int match = ext_list == NULL;
        for (int i = 0; ext_list && ext_list[i]; i++)
            if (ends_with(e->d_name, ext_list[i]))
                match = 1;
        if (!match)
            continue;
        make_dirs(dst);
        long long n = copy_file(from, to, max_bytes);
        if (n >= 0)
        {
            report("  copied %s (%lld bytes)\n", from, n);
            copied++;
        }
    }
    closedir(d);
    return copied;
}

static const char *find_usb(char *out, size_t out_len)
{
    for (int i = 0; i < 8; i++)
    {
        char root[32], test[96];
        snprintf(root, sizeof(root), "/mnt/usb%d", i);
        if (!is_dir(root))
            continue;
        snprintf(test, sizeof(test), "%s/.sleepless_write_test", root);
        FILE *f = fopen(test, "w");
        if (!f)
            continue;
        fclose(f);
        unlink(test);
        snprintf(out, out_len, "%s", root);
        return out;
    }
    return NULL;
}

static int diagnostics(const char *usb)
{
    char base[256], dst[384];
    time_t now = time(NULL);
    struct tm *t = gmtime(&now);
    snprintf(base, sizeof(base), "%s/" DIAG_NAME "/%04d%02d%02d-%02d%02d%02d", usb,
             t->tm_year + 1900, t->tm_mon + 1, t->tm_mday, t->tm_hour, t->tm_min, t->tm_sec);
    make_dirs(base);
    report("\n== Diagnostics ==\n  saving to %s\n", base);

    snprintf(dst, sizeof(dst), "%s/folders.txt", base);
    g_list = fopen(dst, "w");
    g_list_entries = 0;

    const char *db[] = {".db", NULL};
    const char *ini[] = {".ini", ".txt", NULL};
    const char *ra[] = {".lrtl", ".lpl", NULL};

    // Installed games and the system's app database.
    list_section("Installed apps (internal)", "/user/app", 1);
    list_section("Installed apps (external)", "/mnt/ext0/user/app", 1);
    list_section("Patches (internal)", "/user/patch", 1);
    list_section("Add-ons (internal)", "/user/addcont", 2);
    list_section("App metadata", "/user/appmeta", 2);
    list_section("System app database folder", "/system_data/priv/mms", 1);
    snprintf(dst, sizeof(dst), "%s/system_mms", base);
    report("\n  system databases:\n");
    copy_matching("/system_data/priv/mms", dst, db, 0, 1, 200LL * 1024 * 1024);

    // Users: trophy data and save folders (folder names only for saves).
    list_section("Users", "/user/home", 4);
    DIR *home = opendir("/user/home");
    if (home)
    {
        struct dirent *e;
        report("\n  trophy databases:\n");
        while ((e = readdir(home)) != NULL)
        {
            if (e->d_name[0] == '.')
                continue;
            char src[384];
            snprintf(src, sizeof(src), "/user/home/%s/trophy", e->d_name);
            snprintf(dst, sizeof(dst), "%s/users/%s/trophy", base, e->d_name);
            // The database, its journals, and each game's own trophy files
            // (TROPUSR.DAT holds what is unlocked), to compare the two.
            const char *tro[] = {".db", "-journal", "-wal", "-shm", ".DAT", ".dat", NULL};
            copy_matching(src, dst, tro, 0, 4, 100LL * 1024 * 1024);
            list_section("Trophy folder", src, 3);
        }
        closedir(home);
    }

    // RetroArch: look for folders with "retroarch" in their name in /data and /data/self,
    // and keep retroarch.cfg, which says where RetroArch writes its play logs.
    report("\n  RetroArch:\n");
    const char *ra_roots[] = {"/data", "/data/self", NULL};
    const char *cfg[] = {".cfg", NULL};
    for (int r = 0; ra_roots[r]; r++)
    {
        DIR *data = opendir(ra_roots[r]);
        if (!data)
            continue;
        struct dirent *e;
        while ((e = readdir(data)) != NULL)
        {
            if (!contains_nocase(e->d_name, "retroarch"))
                continue;
            char src[384];
            snprintf(src, sizeof(src), "%s/%s", ra_roots[r], e->d_name);
            if (!is_dir(src))
                continue;
            list_section("RetroArch", src, 4);
            snprintf(dst, sizeof(dst), "%s/retroarch%s/%s", base, r ? "_self" : "", e->d_name);
            int n = copy_matching(src, dst, ra, 0, 6, 20LL * 1024 * 1024);
            report("  %d play log files from %s\n", n, src);
            copy_matching(src, dst, cfg, 0, 1, 2LL * 1024 * 1024);
        }
        closedir(data);
    }
    list_section("Top of /data", "/data", 1);
    list_section("/data/self", "/data/self", 4);

    // GoldHEN config and the tracker's own files.
    list_section("GoldHEN", GH_DIR, 2);
    snprintf(dst, sizeof(dst), "%s/goldhen", base);
    report("\n  GoldHEN config:\n");
    copy_matching(GH_DIR, dst, ini, 0, 1, 1024 * 1024);
    // GoldHEN's own per-game stats (they may hold playtime from before sleepless).
    snprintf(dst, sizeof(dst), "%s/goldhen/stats", base);
    report("\n  GoldHEN stats:\n");
    copy_matching(GH_DIR "/stats", dst, ini, 0, 1, 1024 * 1024);
    snprintf(dst, sizeof(dst), "%s/sleepless", base);
    report("\n  tracker files:\n");
    copy_matching(SL_DIR, dst, NULL, 0, 3, 50LL * 1024 * 1024);

    if (g_list)
    {
        fclose(g_list);
        g_list = NULL;
    }

    // The plugin's step-by-step trace, so the report shows how far it got inside games.
    size_t tlen = 0;
    char *trace = read_text(SL_TRACE_FILE, &tlen);
    if (!trace)
        trace = read_text(SL_TRACE_PREV, &tlen);
    report("\n== Plugin trace (newest last) ==\n");
    if (trace)
    {
        const char *start = trace;
        if (tlen > 6000)
            start = trace + tlen - 6000;
        report("%s", start);
        free(trace);
    }
    else
    {
        report("  no trace yet: GoldHEN has not loaded the plugin into any game since it was installed\n");
    }

    snprintf(dst, sizeof(dst), "%s/report.txt", base);
    write_text(dst, g_report, g_report_len);
    return 0;
}


// ---------------------------------------------------------------------------
// Cleanup of files from test builds 0.01-0.11, which tried GoldHEN's plugin
// loader and other folders. Only sleepless's own files and lines are removed.

static void cleanup_old_install(void)
{
    report("\n== Cleanup of earlier test builds ==\n");
    size_t len = 0;
    char *ini = read_text(GH_INI, &len);
    if (ini && strstr(ini, "sleepless_tracker"))
    {
        char *out = malloc(len + 1);
        size_t o = 0;
        if (out)
        {
            for (char *line = ini; *line;)
            {
                char *end = strchr(line, '\n');
                size_t n = end ? (size_t)(end - line + 1) : strlen(line);
                int ours = 0;
                for (size_t i = 0; i + 17 <= n; i++)
                    if (strncmp(line + i, "sleepless_tracker", 17) == 0)
                        ours = 1;
                if (!ours)
                {
                    memcpy(out + o, line, n);
                    o += n;
                }
                line += n;
            }
            out[o] = '\0';
            int w = write_text(GH_INI, out, o);
            report("  removed the tracker line from plugins.ini: %s\n", w == 0 ? "yes" : "NO");
            free(out);
        }
    }
    free(ini);
    static const char *old_files[] = {
        PRX_DST, PRX_SELF, SL_DIR "/first_run_0.09.txt",
    };
    for (size_t i = 0; i < sizeof(old_files) / sizeof(old_files[0]); i++)
        if (file_exists(old_files[i]))
            report("  removed %s: %s\n", old_files[i], unlink(old_files[i]) == 0 ? "yes" : "NO");
    if (is_dir(SELF_DIR))
        report("  removed %s: %s\n", SELF_DIR, rmdir(SELF_DIR) == 0 ? "yes" : "NO");
}

// ---------------------------------------------------------------------------
// Sessions cut short by a restart, crash or power loss. The tracker rewrites
// live/<TITLEID>.txt every 30 seconds; if no tracker is running and such a file
// is left over, the session ended around its last heartbeat.

#define SL_LIVE_DIR SL_DIR "/live"
#define SL_LOG      SL_DIR "/sessions.log"

static void recover_sessions(void)
{
    DIR *d = opendir(SL_LIVE_DIR);
    if (!d)
        return;
    report("\n== Sessions cut short ==\n");
    int found = 0;
    struct dirent *e;
    while ((e = readdir(d)))
    {
        if (!ends_with(e->d_name, ".txt"))
            continue;
        char path[300];
        snprintf(path, sizeof(path), SL_LIVE_DIR "/%s", e->d_name);
        char *t = read_text(path, NULL);
        if (!t)
            continue;
        // titleid|user|start|last
        char title[16] = "";
        unsigned int user = 0;
        long start = 0, last = 0;
        if (sscanf(t, "%15[^|]|%x|%ld|%ld", title, &user, &start, &last) == 4 && last >= start && start > 0)
        {
            char line[160];
            // END|unix time|title id|user id|seconds played|how it ended
            snprintf(line, sizeof(line), "END|%ld|%s|%08x|%ld|recovered\n", last, title, user, last - start);
            FILE *f = fopen(SL_LOG, "a");
            if (f)
            {
                fputs(line, f);
                fclose(f);
            }
            report("  %s: ended about %ld s after it started (last heartbeat)\n", title, last - start);
            found++;
        }
        free(t);
        unlink(path);
    }
    closedir(d);
    if (!found)
        report("  none\n");
}

// ---------------------------------------------------------------------------
// Arming: load the tracker into a system process so it can watch games.

// Seconds since the watcher last wrote its heartbeat, or -1 if there is none.
static long watcher_age(void)
{
    char *t = read_text(SL_ALIVE, NULL);
    if (!t)
        return -1;
    long when = strtol(t, NULL, 10);
    free(t);
    if (when <= 0)
        return -1;
    return (long)time(NULL) - when;
}

static int arm_one(const char *process, const char *path)
{
    struct proc_prx_load args;
    memset(&args, 0, sizeof(args));
    strncpy(args.process_name, process, sizeof(args.process_name) - 1);
    strncpy(args.prx_path, path, sizeof(args.prx_path) - 1);
    char marker[200];
    snprintf(marker, sizeof(marker), "loading %s into %s at %ld\n", path, process, (long)time(NULL));
    write_text(SL_ARMING, marker, strlen(marker));
    int ret = sl_syscall(500, GOLDHEN_SDK_CMD_PROCESS_PRX_LOAD, &args);
    unlink(SL_ARMING);
    report("  load %s into %s: call %d, result %lld (0x%llx)\n", path, process, ret, (long long)(int64_t)args.res, (unsigned long long)args.res);
    if (ret != 0 || (int64_t)args.res < 0)
        return -1;
    // Give the watcher a moment to write its first heartbeat.
    for (int i = 0; i < 15; i++)
    {
        sceKernelUsleep(1000000);
        long age = watcher_age();
        if (age >= 0 && age < 30)
        {
            report("  watcher heartbeat seen after %d s\n", i + 1);
            return 0;
        }
    }
    report("  loaded, but no watcher heartbeat after 15 s\n");
    return -2;
}


// ---------------------------------------------------------------------------
// The system partition. The PS4 only loads code from trusted places that stay
// mounted; writable folders like /data are refused (0.11), and the sleepless
// package disappears when sleepless closes (0.10). Itemzflow keeps its daemon
// in /system/vsh/app/ITEM00002 for the same reason. sleepless adds one small
// folder, /system/sleepless, and puts the system partition back to read-only.

#define SYS_DIR    "/system/sleepless"
#define SYS_DEVICE "/dev/da0x4.crypt"
#define SL_MNT_RDONLY 0x00000001
#define SL_MNT_UPDATE 0x00010000

struct sl_iovec
{
    void *base;
    size_t len;
};

static int remount_system(int read_only)
{
    static const char *pairs[][2] = {
        {"fstype", "exfatfs"}, {"fspath", "/system"}, {"from", SYS_DEVICE},
        {"large", "yes"}, {"timezone", "static"}, {"async", ""},
        {"ignoreacl", ""}, {"dirmask", "511"}, {"mask", "511"},
    };
    struct sl_iovec iov[18];
    int n = 0;
    for (size_t i = 0; i < sizeof(pairs) / sizeof(pairs[0]); i++)
    {
        iov[n].base = (void *)pairs[i][0];
        iov[n++].len = strlen(pairs[i][0]) + 1;
        iov[n].base = (void *)pairs[i][1];
        iov[n++].len = strlen(pairs[i][1]) + 1;
    }
    int flags = SL_MNT_UPDATE | (read_only ? SL_MNT_RDONLY : 0);
    return sl_syscall(378 /* nmount */, iov, n, flags);
}

// Copies src into /system/sleepless/<name>. Returns 0 on success.
static int copy_to_system(const char *src, const char *name, char *out, size_t out_len)
{
    snprintf(out, out_len, SYS_DIR "/%s", name);
    if (file_exists(out) && file_size(out) == file_size(src))
    {
        report("  %s is already in place\n", out);
        return 0;
    }
    if (!is_dir(SYS_DIR) && mkdir(SYS_DIR, 0777) != 0)
    {
        int rw = remount_system(0);
        report("  made the system partition writable: %s (%d)\n", rw == 0 ? "yes" : "NO", rw);
        if (rw != 0)
            return -1;
        int mk = mkdir(SYS_DIR, 0777);
        report("  created %s: %s\n", SYS_DIR, mk == 0 || is_dir(SYS_DIR) ? "yes" : "NO");
    }
    long long c = copy_file(src, out, 8 * 1024 * 1024);
    if (c <= 0)
    {
        int rw = remount_system(0);
        report("  made the system partition writable: %s (%d)\n", rw == 0 ? "yes" : "NO", rw);
        c = copy_file(src, out, 8 * 1024 * 1024);
    }
    report("  copied %s: %lld bytes\n", out, c);
    return c > 0 ? 0 : -1;
}

// Returns 0 when armed now, 1 when it was already armed, negative on failure.
static int arm_tracker(void)
{
    report("\n== Arming the tracker ==\n");
    if (file_exists(SL_ARMING))
    {
        char *last = read_text(SL_ARMING, NULL);
        report("  the last arming attempt never finished (the PS4 restarted during it):\n  %s\n", last ? last : "?");
        free(last);
        report("  not trying again; the tracker trace below shows how far it got\n");
        return -4;
    }
    long age = watcher_age();
    report("  last watcher heartbeat: %ld s ago (-1 = never)\n", age);
    if (age >= 0 && age < 60)
    {
        report("  already armed since this boot, nothing to do\n");
        return 1;
    }
    // The tracker's log from the last session is kept as plugin_trace_prev.log
    // (for diagnostics), and a new one starts with this session.
    if (file_exists(SL_TRACE_FILE))
    {
        unlink(SL_TRACE_PREV);
        int r = rename(SL_TRACE_FILE, SL_TRACE_PREV);
        report("  kept the tracker log from the last session as plugin_trace_prev.log (%d)\n", r);
    }
    if (!file_exists(PRX_SRC_ROOT) && !file_exists(PRX_SELF) && !file_exists(PRX_DST))
    {
        report("  the tracker file is missing, cannot arm\n");
        return -3;
    }
    // The tracker must load from a trusted place that stays mounted: the system partition.
    char tracker[160];
    char canary[160];
    int c1 = copy_to_system(CANARY_PRX, "sleepless_canary.sprx", canary, sizeof(canary));
    int c2 = c1 == 0 ? copy_to_system(PRX_SRC_ROOT, "sleepless_tracker.sprx", tracker, sizeof(tracker)) : -1;
    int ro = remount_system(1);
    report("  system partition back to read-only: %s (%d)\n", ro == 0 ? "yes" : "no", ro);
    if (c1 != 0 || c2 != 0)
    {
        report("  could not put the files on the system partition; not arming\n");
        return -8;
    }

    // Step 0: the canary into sleepless itself, from the system partition.
    unlink(CANARY_FILE);
    int h = (int)sceKernelLoadStartModule(canary, 0, NULL, 0, NULL, NULL);
    report("  canary into sleepless: 0x%08x, ran: %s\n", (uint32_t)h, file_exists(CANARY_FILE) ? "yes" : "no");
    if (h < 0)
    {
        report("  the PS4 will not load code from the system partition either; not arming\n");
        return -8;
    }

    // Step 1: the canary into the home screen, from the same place.
    unlink(CANARY_FILE);
    struct proc_prx_load args;
    memset(&args, 0, sizeof(args));
    strncpy(args.process_name, "SceShellCore", sizeof(args.process_name) - 1);
    strncpy(args.prx_path, canary, sizeof(args.prx_path) - 1);
    char marker[200];
    snprintf(marker, sizeof(marker), "loading the canary into SceShellCore at %ld\n", (long)time(NULL));
    write_text(SL_ARMING, marker, strlen(marker));
    int cret = sl_syscall(500, GOLDHEN_SDK_CMD_PROCESS_PRX_LOAD, &args);
    unlink(SL_ARMING);
    sceKernelUsleep(1000000);
    int ran = file_exists(CANARY_FILE);
    report("  canary %s into SceShellCore: call %d, result 0x%llx, wrote its file: %s\n", canary, cret, (unsigned long long)args.res, ran ? "yes" : "NO");
    if (cret != 0 || (int64_t)args.res < 0)
        return -5;
    if (!ran)
        return -6;

    // Step 2: the tracker.
    return arm_one("SceShellCore", tracker);
}

// ---------------------------------------------------------------------------
// Probes: work out why GoldHEN cannot load the tracker into a system process.

static void header(const char *label, const char *path)
{
    unsigned char h[16];
    memset(h, 0, sizeof(h));
    FILE *f = fopen(path, "rb");
    if (!f)
    {
        report("    %s: cannot open %s\n", label, path);
        return;
    }
    size_t n = fread(h, 1, sizeof(h), f);
    fclose(f);
    report("    %s (%lld bytes): ", label, file_size(path));
    for (size_t i = 0; i < n; i++)
        report("%02x ", h[i]);
    report("\n");
}

static void arm_probes(const char *usb_dir)
{
    report("\n== Arming probes ==\n");
    report("  1. sleepless loads the tracker from inside its own package:\n");
    int h = (int)sceKernelLoadStartModule(PRX_SRC_ROOT, 0, NULL, 0, NULL, NULL);
    report("    %s: 0x%08x\n", PRX_SRC_ROOT, (uint32_t)h);

    report("  2. sleepless loads a known-good library copied to /data/self:\n");
    const char *good = "/mnt/sandbox/pfsmnt/SLPL00001-app0/sce_module/libSceFios2.prx";
    const char *copy = SELF_DIR "/sl_probe.prx";
    long long c = copy_file(good, copy, 4 * 1024 * 1024);
    report("    copied %lld bytes\n", c);
    h = (int)sceKernelLoadStartModule(copy, 0, NULL, 0, NULL, NULL);
    report("    %s: 0x%08x\n", copy, (uint32_t)h);

    report("  3. file headers:\n");
    header("tracker", PRX_SRC_ROOT);
    header("libSceFios2", good);
    header("libc", "/mnt/sandbox/pfsmnt/SLPL00001-app0/sce_module/libc.prx");
    DIR *d = opendir("/data/self/retroarch/cores");
    if (d)
    {
        struct dirent *e;
        int shown = 0;
        while ((e = readdir(d)) && shown < 2)
        {
            if (e->d_name[0] == '.')
                continue;
            char path[300];
            snprintf(path, sizeof(path), "/data/self/retroarch/cores/%s", e->d_name);
            header(e->d_name, path);
            shown++;
        }
        closedir(d);
    }
    else
        report("    no /data/self/retroarch/cores folder\n");
    (void)usb_dir;
}

// ---------------------------------------------------------------------------

static int g_probe = 0;
static int armed_result = 0;

int main(void)
{
    report("sleepless %s\n", SL_VERSION);

    // Read the plugin while /app0 still works (before full access changes the root).
    report("\n== Plugin file ==\n");
    if (load_prx(PRX_SRC) != 0)
        report("  could not read %s yet, will try the full path after access is granted\n", PRX_SRC);

    int gh_ver = sl_syscall(500, GOLDHEN_SDK_CMD_VERSION, NULL);
    if (gh_ver == -1)
        report("GoldHEN SDK version: not reported\n");
    else
        report("GoldHEN SDK version: 0x%08x\n", (uint32_t)gh_ver);

    struct jailbreak_backup jb;
    memset(&jb, 0, sizeof(jb));
    int jb_ret = sl_syscall(500, GOLDHEN_SDK_CMD_JAILBREAK, &jb);
    report("Full file access: %s (%d)\n", jb_ret == 0 ? "yes" : "NO", jb_ret);
    if (jb_ret != 0)
    {
        notify("sleepless could not get file access from GoldHEN (error %d). Is GoldHEN running?", jb_ret);
    }

    {
        // For Settings, About: the GoldHEN version and the console's time zone.
        char ghv[48];
        sl_plat_goldhen_version(ghv, sizeof(ghv));
        report("GoldHEN version: %s (payload cached: %s)\n", ghv[0] ? ghv : "not found",
               file_exists("/data/GoldHEN/payloads/goldhen.bin") ? "yes" : "no");
        report("Time zone offset: %ld minutes\n", sl_plat_utc_offset((long)time(NULL)) / 60);
    }

    make_dirs(SL_DIR);
    if (file_exists(SL_READING))
    {
        report("\nLast time sleepless closed while reading the console's data for the screens.\n");
        notify("Last time sleepless stopped while reading your games and trophies. Details are in the USB report.");
        unlink(SL_READING);
    }
    cleanup_old_install();
    if (watcher_age() < 0 || watcher_age() >= 60)
        recover_sessions();
    {
        int armed = arm_tracker();
        armed_result = armed;
        if (armed == 1)
            notify("sleepless is already tracking since this restart.");
        else if (armed == 0)
            notify("sleepless is tracking your games until the next restart.");
        else if (armed == -2)
            notify("Tracker loaded but did not report in. Details are in the USB report.");
        else if (armed == -5)
            notify("The home screen would not load the canary. Details are in the USB report.");
        else if (armed == -6)
            notify("The canary loaded but could not write its file. Details are in the USB report.");
        else if (armed == -8)
            notify("The tracker could not be placed on the system partition, so it was not armed. Details are in the USB report.");
        else if (armed == -4)
            notify("The last arming attempt restarted the PS4, so sleepless did not try again. Collecting the crash log...");
        else
        {
            notify("Arming the tracker failed (%d). Running checks, this takes a few seconds...", armed);
            g_probe = 1;
        }
    }

    // Diagnostics go to a USB drive only when something went wrong while
    // arming, or when "Save diagnostics on start" is on (Settings, Data).
    int want_diag = (armed_result != 0 && armed_result != 1) || sl_store_setting("diagnostics_usb", 0);
    report("Diagnostics to USB: %s\n", want_diag ? "yes" : "no (not needed)");
    char usb[32];
    int usb_ok = find_usb(usb, sizeof(usb)) != NULL;
    if (usb_ok && want_diag)
    {
        if (g_probe)
        {
            char dir[128];
            snprintf(dir, sizeof(dir), "%s/" DIAG_NAME, usb);
            make_dirs(dir);
            arm_probes(dir);
        }
        notify("Copying diagnostics to the USB drive...");
        diagnostics(usb);
        notify("Diagnostics saved to the USB drive, in the " DIAG_NAME " folder.");
    }
    else if (want_diag)
    {
        if (g_probe)
            arm_probes(NULL);
        report("\nNo writable USB drive found. Diagnostics skipped.\n");
        write_text(SL_DIR "/last_report.txt", g_report, g_report_len);
        notify("No USB drive found, so no diagnostics were saved. Plug one in and open sleepless again.");
    }
    write_text(SL_DIR "/last_report.txt", g_report, g_report_len);

    // Read what the screens show (after the diagnostics, so they are saved even
    // if this goes wrong). A marker file tells the next start if it crashed.
    {
        write_text(SL_READING, "reading\n", 8);
        const sl_data *d = sl_data_get();
        report("\n== Data for the screens ==\n%s", d->load_log);
        write_text(SL_DIR "/data_read.txt", d->load_log, strlen(d->load_log));
        if (usb_ok && want_diag)
        {
            char p[128];
            snprintf(p, sizeof(p), "%s/" DIAG_NAME "/data_read.txt", usb);
            write_text(p, d->load_log, strlen(d->load_log));
        }
        // Keep a copy of every installed game's cover, for after it is uninstalled.
        sl_icons_cache_installed(d);
        unlink(SL_READING);
        write_text(SL_DIR "/last_report.txt", g_report, g_report_len);
    }

    // Show the Library screen (example data for now). If the window cannot be
    // set up, stay open quietly until closed with the PS button, as before.
    int ui = sl_ui_run(SL_VERSION);
    report("\nScreen could not start (%d)\n", ui);
    write_text(SL_DIR "/last_report.txt", g_report, g_report_len);
    for (;;)
        sceKernelUsleep(1000000);
    return 0;
}
