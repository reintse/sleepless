// See platform.h.

#include "platform.h"

#include <stdio.h>
#include <string.h>

static char g_root[256];

const char *sl_plat_root(void) { return g_root; }

void sl_plat_set_root(const char *root)
{
    snprintf(g_root, sizeof(g_root), "%s", root ? root : "");
}

#ifdef __PS4__

#include <orbis/UserService.h>
#include <orbis/SystemService.h>
#include <orbis/libkernel.h>

int sl_syscall(int num, ...);   // main.c

// The user service needs starting once; "already started" is fine too.
static void user_service(void)
{
    static int done;
    if (!done)
    {
        sceUserServiceInitialize(NULL);
        done = 1;
    }
}

void sl_plat_user_name(uint32_t id, char *out, int n)
{
    char buf[64] = "";
    user_service();
    if (n <= 0)
        return;
    out[0] = 0;
    if (sceUserServiceGetUserName((int)id, buf, sizeof(buf) - 1) == 0)
    {
        buf[sizeof(buf) - 1] = 0;
        snprintf(out, (size_t)n, "%s", buf);
    }
}

uint32_t sl_plat_initial_user(void)
{
    int id = 0;
    user_service();
    if (sceUserServiceGetInitialUser(&id) != 0)
        return 0;
    return (uint32_t)id;
}

void sl_plat_console_name(char *out, int n)
{
    char buf[80] = "";
    if (n <= 0)
        return;
    out[0] = 0;
    if (sceSystemServiceParamGetString(6 /* system name */, buf, 65) == 0)
    {
        buf[sizeof(buf) - 1] = 0;
        snprintf(out, (size_t)n, "%s", buf);
    }
}

void sl_plat_firmware(char *out, int n)
{
    OrbisKernelSwVersion v;
    memset(&v, 0, sizeof(v));
    if (n <= 0)
        return;
    out[0] = 0;
    if (sceKernelGetSystemSwVersion(&v) != 0)
        return;
    // i_version is 0xMMmmpppp in BCD: 0x13020000 is 13.02.
    uint32_t i = v.i_version;
    int major = (int)((i >> 28) & 0xF) * 10 + (int)((i >> 24) & 0xF);
    int minor = (int)((i >> 20) & 0xF) * 10 + (int)((i >> 16) & 0xF);
    if (major > 0 && major < 100)
        snprintf(out, (size_t)n, "%d.%02d", major, minor);
}

// FreeBSD 9's struct statfs, as the PS4 kernel fills it.
typedef struct
{
    uint32_t version, type;
    uint64_t flags, bsize, iosize, blocks, bfree;
    int64_t  bavail;
    uint64_t files;
    int64_t  ffree;
    uint64_t syncwrites, asyncwrites, syncreads, asyncreads, spare[10];
    uint32_t namemax, owner;
    int32_t  fsid[2];
    char     charspare[80];
    char     fstypename[16];
    char     mntfromname[88];
    char     mntonname[88];
} bsd_statfs;

int sl_plat_drive_space(const char *path, double *total, double *free_bytes, char *fs_type, int fs_n)
{
    static union { bsd_statfs s; char pad[1024]; } u;
    memset(&u, 0, sizeof(u));
    if (sl_syscall(396 /* statfs */, path, &u.s) != 0 || u.s.bsize == 0 || u.s.blocks == 0)
        return -1;
    *total = (double)u.s.blocks * (double)u.s.bsize;
    *free_bytes = (double)(u.s.bavail > 0 ? (uint64_t)u.s.bavail : 0) * (double)u.s.bsize;
    if (fs_type && fs_n > 0)
    {
        u.s.fstypename[15] = 0;
        snprintf(fs_type, (size_t)fs_n, "%s", u.s.fstypename);
    }
    return 0;
}

typedef struct
{
    uint32_t size;
    int32_t  user_id;
    int32_t  app_attr;
    int32_t  enable_crash_report;
    uint64_t check_flag;
} launch_param;

// The toolchain header declares this as "void f()", but the real call takes
// (title id, argv, param) and returns an error code, so call it through the
// right type.
typedef int (*launch_fn)(const char *title_id, const char *argv[], launch_param *param);

int sl_plat_launch(const char *title_id)
{
    launch_param p;
    memset(&p, 0, sizeof(p));
    p.size = sizeof(p);
    p.user_id = (int32_t)sl_plat_initial_user();
    launch_fn fn = (launch_fn)(void (*)(void))sceSystemServiceLaunchApp;
    return fn(title_id, NULL, &p);
}

#else   // desktop preview

#include <stdlib.h>
#include <sys/statvfs.h>

// Stand-ins come from <root>/preview.txt when it exists:
//   user|1bb325a1|Name
//   console|Living Room PS4
//   firmware|13.02
static int preview_value(const char *key, const char *sub, char *out, int n)
{
    char path[320];
    snprintf(path, sizeof(path), "%s/preview.txt", g_root);
    FILE *f = fopen(path, "r");
    if (!f)
        return 0;
    char line[256];
    int found = 0;
    while (!found && fgets(line, sizeof(line), f))
    {
        line[strcspn(line, "\r\n")] = 0;
        size_t kl = strlen(key);
        if (strncmp(line, key, kl) != 0 || line[kl] != '|')
            continue;
        const char *v = line + kl + 1;
        if (sub)
        {
            size_t sl = strlen(sub);
            if (strncmp(v, sub, sl) != 0 || v[sl] != '|')
                continue;
            v += sl + 1;
        }
        snprintf(out, (size_t)n, "%s", v);
        found = 1;
    }
    fclose(f);
    return found;
}

void sl_plat_user_name(uint32_t id, char *out, int n)
{
    char hex[16];
    snprintf(hex, sizeof(hex), "%08x", id);
    if (!preview_value("user", hex, out, n) && n > 0)
        out[0] = 0;
}

uint32_t sl_plat_initial_user(void)
{
    char v[32];
    if (preview_value("initial", NULL, v, sizeof(v)))
        return (uint32_t)strtoul(v, NULL, 16);
    return 0;
}

void sl_plat_console_name(char *out, int n)
{
    if (!preview_value("console", NULL, out, n) && n > 0)
        out[0] = 0;
}

void sl_plat_firmware(char *out, int n)
{
    if (!preview_value("firmware", NULL, out, n) && n > 0)
        out[0] = 0;
}

int sl_plat_drive_space(const char *path, double *total, double *free_bytes, char *fs_type, int fs_n)
{
    struct statvfs s;
    if (statvfs(path, &s) != 0 || s.f_blocks == 0)
        return -1;
    *total = (double)s.f_blocks * (double)s.f_frsize;
    *free_bytes = (double)s.f_bavail * (double)s.f_frsize;
    if (fs_type && fs_n > 0)
        snprintf(fs_type, (size_t)fs_n, "%s", "");
    return 0;
}

int sl_plat_launch(const char *title_id)
{
    (void)title_id;
    return -1;
}

#endif
