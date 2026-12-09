// See platform.h.

#include "platform.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static char g_root[256];

const char *sl_plat_root(void) { return g_root; }

void sl_plat_set_root(const char *root)
{
    snprintf(g_root, sizeof(g_root), "%s", root ? root : "");
}

struct tm *sl_plat_local_tm(long t, struct tm *out)
{
    // gmtime of the shifted time: the same on the PS4 and the desktop.
    time_t shifted = (time_t)(t + sl_plat_utc_offset(t));
    struct tm *p = gmtime(&shifted);
    if (p)
        *out = *p;
    else
        memset(out, 0, sizeof(*out));
    return out;
}

// "GoldHEN v2.4b18.4" inside a payload file: the version is shown in
// GoldHEN's own boot notification, so the text is in the file.
static int version_in(const char *path, char *out, int n)
{
    FILE *f = fopen(path, "rb");
    if (!f)
        return 0;
    static char buf[4 << 20];
    size_t len = fread(buf, 1, sizeof(buf) - 1, f);
    fclose(f);
    buf[len] = 0;
    static const char key[] = "GoldHEN v";
    for (size_t i = 0; i + sizeof(key) < len; i++)
    {
        if (buf[i] != 'G' || memcmp(buf + i, key, sizeof(key) - 1) != 0)
            continue;
        const char *v = buf + i + sizeof(key) - 1;
        if (v[0] < '0' || v[0] > '9')
            continue;
        int k = 0;
        while (k < 24 && ((v[k] >= '0' && v[k] <= '9') || v[k] == '.' || (v[k] >= 'a' && v[k] <= 'z')))
            k++;
        while (k > 0 && v[k - 1] == '.')
            k--;
        snprintf(out, (size_t)n, "GoldHEN v%.*s", k, v);
        return 1;
    }
    return 0;
}

void sl_plat_goldhen_version(char *out, int n)
{
    static char cached[48];
    static int done;
    if (!done)
    {
        done = 1;
        static const char *const places[] = {
            "/data/GoldHEN/payloads/goldhen.bin",   // PPPwn copies it here on the first start
            "/data/GoldHEN/goldhen.bin",
            "/mnt/usb0/goldhen.bin",
            "/mnt/usb1/goldhen.bin",
        };
        char p[400];
        for (size_t k = 0; k < sizeof(places) / sizeof(places[0]) && !cached[0]; k++)
        {
            snprintf(p, sizeof(p), "%s%s", g_root, places[k]);
            version_in(p, cached, sizeof(cached));
        }
    }
    snprintf(out, (size_t)n, "%s", cached);
}

#ifdef __PS4__

#include <orbis/UserService.h>
#include <orbis/SystemService.h>
#include <orbis/libkernel.h>
#include <orbis/Net.h>
#include <orbis/NetCtl.h>
#include <time.h>
#include <stddef.h>

int sl_syscall(int num, ...);   // main.c
int sysctlbyname(const char *name, void *oldp, size_t *oldlenp, const void *newp, size_t newlen);
int sceKernelGetCpuTemperature(int *temp);
static void net_start(void);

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

// The launch settings the system expects (LncAppParam, 32 bytes, as other
// open source launchers like Itemzflow use it). 0.18 had a shorter struct with
// crash_report and check_flag at the wrong places, so the system read the
// launch flags from past its end; that could reboot the console.
typedef struct
{
    uint32_t size;
    uint32_t user_id;
    uint32_t app_opt;
    uint64_t crash_report;      // 8-byte aligned: starts at byte 16
    uint32_t check_flag;
} launch_param;

_Static_assert(sizeof(launch_param) == 32, "launch_param must match the system's layout");

#define LAUNCH_SKIP_SYSTEM_UPDATE_CHECK 2

// The toolchain header declares this as "void f()", but the real call takes
// (title id, argv, param) and returns an error code, so call it through the
// right type.
typedef int (*launch_fn)(const char *title_id, const char *argv[], launch_param *param);

int sl_plat_launch(const char *title_id)
{
    // The user holding the controller now, like the home screen does.
    int32_t user = -1;
    user_service();
    if (sceUserServiceGetForegroundUser(&user) != 0 || user <= 0)
        user = (int32_t)sl_plat_initial_user();
    if (user <= 0)
        return -2;
    launch_param p;
    memset(&p, 0, sizeof(p));
    p.size = sizeof(p);
    p.user_id = (uint32_t)user;
    p.app_opt = 0;
    p.crash_report = 0;
    p.check_flag = LAUNCH_SKIP_SYSTEM_UPDATE_CHECK;
    launch_fn fn = (launch_fn)(void (*)(void))sceSystemServiceLaunchApp;
    return fn(title_id, NULL, &p);
}

// Southbridge chips by hw.sce_subsys_subid (from ps4-which-southbridge).
static const struct { uint32_t id; const char *name; } k_southbridges[] = {
    { 0x10100, "Aeolia A0" }, { 0x10200, "Aeolia A1" }, { 0x10300, "Aeolia A2" },
    { 0x20100, "Belize A0" }, { 0x20200, "Belize B0" },
    { 0x30100, "Baikal A0" }, { 0x30200, "Baikal B0" }, { 0x30201, "Baikal B1" },
    { 0x40100, "Belize 2 A0" },
};

void sl_plat_sysinfo(sl_sysinfo *out)
{
    memset(out, 0, sizeof(*out));
    out->cpu_temp = -1;
    out->uptime = -1;

    // Network: the connection in use.
    net_start();
    OrbisNetCtlInfo info;
    memset(&info, 0, sizeof(info));
    if (sceNetCtlGetInfo(ORBIS_NET_CTL_INFO_IP_ADDRESS, &info) == 0 && info.ip_address[0])
    {
        info.ip_address[sizeof(info.ip_address) - 1] = 0;
        snprintf(out->ip, sizeof(out->ip), "%s", info.ip_address);
    }
    memset(&info, 0, sizeof(info));
    if (sceNetCtlGetInfo(ORBIS_NET_CTL_INFO_ETHER_ADDR, &info) == 0)
    {
        const unsigned char *m = (const unsigned char *)info.ether_addr;
        if (m[0] | m[1] | m[2] | m[3] | m[4] | m[5])
            snprintf(out->mac, sizeof(out->mac), "%02X:%02X:%02X:%02X:%02X:%02X", m[0], m[1], m[2], m[3], m[4], m[5]);
    }
    memset(&info, 0, sizeof(info));
    if (sceNetCtlGetInfo(ORBIS_NET_CTL_INFO_DEVICE, &info) == 0)
    {
        if (info.device == 0)
            snprintf(out->connection, sizeof(out->connection), "Wired (LAN)");
        else
        {
            OrbisNetCtlInfo ss;
            memset(&ss, 0, sizeof(ss));
            if (sceNetCtlGetInfo(ORBIS_NET_CTL_INFO_SSID, &ss) == 0 && ss.ssid[0])
            {
                ss.ssid[sizeof(ss.ssid) - 1] = 0;
                snprintf(out->connection, sizeof(out->connection), "Wi-Fi (%s)", ss.ssid);
            }
            else
                snprintf(out->connection, sizeof(out->connection), "Wi-Fi");
        }
    }
    if (!out->ip[0] && !out->connection[0])
        snprintf(out->connection, sizeof(out->connection), "Not connected");

    // Southbridge.
    uint64_t id = 0;
    size_t len = sizeof(id);
    if (sysctlbyname("hw.sce_subsys_subid", &id, &len, NULL, 0) == 0 && len >= 4)
    {
        uint32_t v = (uint32_t)id;
        const char *name = NULL;
        for (size_t i = 0; i < sizeof(k_southbridges) / sizeof(k_southbridges[0]); i++)
            if (k_southbridges[i].id == v)
                name = k_southbridges[i].name;
        if (name)
            snprintf(out->southbridge, sizeof(out->southbridge), "%s (0x%X)", name, v);
        else if (v)
            snprintf(out->southbridge, sizeof(out->southbridge), "Unknown (0x%X)", v);
    }

    int t = 0;
    if (sceKernelGetCpuTemperature(&t) == 0 && t > 0 && t < 150)
        out->cpu_temp = t;

    // Time since the console started (FreeBSD's kern.boottime).
    struct { int64_t sec; int64_t usec; } boot = { 0, 0 };
    len = sizeof(boot);
    if (sysctlbyname("kern.boottime", &boot, &len, NULL, 0) == 0 && boot.sec > 0)
    {
        long up = (long)time(NULL) - (long)boot.sec;
        if (up >= 0 && up < 400L * 86400)
            out->uptime = up;
    }
}

long sl_plat_utc_offset(long t)
{
    (void)t;
    // Time zone in minutes east of UTC (Helsinki: 120), and 1 while summer
    // time is on, as set in Settings, Date and Time.
    int32_t tz = 0, summer = 0;
    if (sceSystemServiceParamGetInt(ORBIS_SYSTEM_SERVICE_PARAM_ID_TIME_ZONE, &tz) != 0 || tz < -14 * 60 || tz > 14 * 60)
        tz = 0;
    if (sceSystemServiceParamGetInt(ORBIS_SYSTEM_SERVICE_PARAM_ID_SUMMERTIME, &summer) != 0)
        summer = 0;
    return (long)(tz + (summer ? 60 : 0)) * 60L;
}


// ---------------------------------------------------------------------------
// Network: one plain HTTP exchange (gowithme.c), and a stable console id.

#define SL_NET_SOL_SOCKET    0xffff
#define SL_NET_SO_SNDTIMEO   0x1005
#define SL_NET_SO_RCVTIMEO   0x1006

static void net_start(void)
{
    static int started;
    if (!started)
    {
        // "Already started" errors are fine.
        sceNetInit();
        sceNetCtlInit();
        started = 1;
    }
}

// The toolchain declares the resolver without arguments.
typedef int (*resolver_create_fn)(const char *name, int pool, int flags);
typedef int (*resolver_ntoa_fn)(int rid, const char *host, uint32_t *addr, int timeout, int retry, int flags);
typedef int (*resolver_destroy_fn)(int rid);

static int resolve(const char *host, uint32_t *addr)
{
    if (sceNetInetPton(ORBIS_NET_AF_INET, host, addr) == 1)
        return 0;
    static int pool = -1;
    if (pool < 0)
        pool = sceNetPoolCreate("sl_dns", 4 * 1024, 0);
    if (pool < 0)
        return -1;
    int rid = ((resolver_create_fn)sceNetResolverCreate)("sl_dns", pool, 0);
    if (rid < 0)
        return -1;
    int r = ((resolver_ntoa_fn)sceNetResolverStartNtoa)(rid, host, addr, 0, 0, 0);
    ((resolver_destroy_fn)sceNetResolverDestroy)(rid);
    return r < 0 ? -1 : 0;
}

int sl_plat_http(const char *host, int port, const char *req, size_t req_len, char *resp, size_t resp_n)
{
    net_start();
    uint32_t addr = 0;
    if (resolve(host, &addr) != 0)
        return SL_NET_ERR_RESOLVE;
    int s = sceNetSocket("sl_http", ORBIS_NET_AF_INET, ORBIS_NET_SOCK_STREAM, 0);
    if (s < 0)
        return SL_NET_ERR_SOCKET;
    int tmo = 10 * 1000 * 1000;     // microseconds
    sceNetSetsockopt(s, SL_NET_SOL_SOCKET, SL_NET_SO_SNDTIMEO, &tmo, sizeof(tmo));
    sceNetSetsockopt(s, SL_NET_SOL_SOCKET, SL_NET_SO_RCVTIMEO, &tmo, sizeof(tmo));
    struct
    {
        uint8_t  len, family;
        uint16_t port;
        uint32_t addr;
        uint8_t  zero[8];
    } sa;
    memset(&sa, 0, sizeof(sa));
    sa.len = sizeof(sa);
    sa.family = ORBIS_NET_AF_INET;
    sa.port = sceNetHtons((uint16_t)port);
    sa.addr = addr;
    if (sceNetConnect(s, (const OrbisNetSockaddr *)&sa, sizeof(sa)) < 0)
    {
        sceNetSocketClose(s);
        return SL_NET_ERR_CONNECT;
    }
    for (size_t sent = 0; sent < req_len;)
    {
        int n = sceNetSend(s, req + sent, req_len - sent, 0);
        if (n <= 0)
        {
            sceNetSocketClose(s);
            return SL_NET_ERR_SEND;
        }
        sent += (size_t)n;
    }
    size_t got = 0;
    while (got + 1 < resp_n)
    {
        int n = sceNetRecv(s, resp + got, resp_n - 1 - got, 0);
        if (n <= 0)
            break;
        got += (size_t)n;
    }
    resp[got] = 0;
    sceNetSocketClose(s);
    return got ? (int)got : SL_NET_ERR_RECV;
}

void sl_plat_console_key(char *out, int n)
{
    // The console's OpenPSID: the same for every app and user, and it does
    // not change. Only its hash leaves the console (gowithme.c).
    unsigned char id[16];
    memset(id, 0, sizeof(id));
    if (sceKernelGetOpenPsIdForSystem(id) != 0)
    {
        out[0] = 0;
        return;
    }
    int k = 0;
    for (int i = 0; i < 16 && k + 2 < n; i++)
        k += snprintf(out + k, (size_t)(n - k), "%02x", id[i]);
}

#else   // desktop preview

#include <stdlib.h>
#include <sys/statvfs.h>

long sl_plat_utc_offset(long t)
{
    time_t tt = (time_t)t;
    struct tm lt = *localtime(&tt), gt = *gmtime(&tt);
    // Difference of the two readings, in seconds (works without tm_gmtoff).
    long days = (lt.tm_year - gt.tm_year) * 366L + (lt.tm_yday - gt.tm_yday);
    if (lt.tm_year != gt.tm_year)
        days = lt.tm_year > gt.tm_year ? 1 : -1;
    return days * 86400L + (lt.tm_hour - gt.tm_hour) * 3600L + (lt.tm_min - gt.tm_min) * 60L;
}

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
    // preview.txt can set a drive: "drive|/mnt/usb0|total bytes|free bytes|fs"
    size_t rl = strlen(g_root);
    const char *rel = strncmp(path, g_root, rl) == 0 ? path + rl : path;
    char v[128];
    if (preview_value("drive", rel, v, sizeof(v)))
    {
        char fs[16] = "";
        double t = 0, f = 0;
        if (sscanf(v, "%lf|%lf|%15s", &t, &f, fs) < 2)
            return -1;
        *total = t;
        *free_bytes = f;
        if (fs_type && fs_n > 0)
            snprintf(fs_type, (size_t)fs_n, "%s", fs);
        return 0;
    }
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

//   ip|192.168.1.20   mac|...   connection|...   southbridge|...   temp|52   uptime|3600
void sl_plat_sysinfo(sl_sysinfo *out)
{
    char v[64];
    memset(out, 0, sizeof(*out));
    preview_value("ip", NULL, out->ip, sizeof(out->ip));
    preview_value("mac", NULL, out->mac, sizeof(out->mac));
    preview_value("connection", NULL, out->connection, sizeof(out->connection));
    preview_value("southbridge", NULL, out->southbridge, sizeof(out->southbridge));
    out->cpu_temp = preview_value("temp", NULL, v, sizeof(v)) ? atoi(v) : -1;
    out->uptime = preview_value("uptime", NULL, v, sizeof(v)) ? atol(v) : -1;
}


// ---------------------------------------------------------------------------
// Network on the desktop: plain sockets, so the preview can talk to a test
// server (SL_GWM_HOST and SL_GWM_PORT, see gowithme.c).

#include <netdb.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

int sl_plat_http(const char *host, int port, const char *req, size_t req_len, char *resp, size_t resp_n)
{
    struct addrinfo hints, *res = NULL;
    char ps[8];
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    snprintf(ps, sizeof(ps), "%d", port);
    if (getaddrinfo(host, ps, &hints, &res) != 0 || !res)
        return SL_NET_ERR_RESOLVE;
    int s = socket(res->ai_family, res->ai_socktype, res->ai_protocol);
    if (s < 0)
    {
        freeaddrinfo(res);
        return SL_NET_ERR_SOCKET;
    }
    struct timeval tv = { 10, 0 };
    setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    int rc = connect(s, res->ai_addr, res->ai_addrlen);
    freeaddrinfo(res);
    if (rc < 0)
    {
        close(s);
        return SL_NET_ERR_CONNECT;
    }
    for (size_t sent = 0; sent < req_len;)
    {
        ssize_t n = send(s, req + sent, req_len - sent, 0);
        if (n <= 0)
        {
            close(s);
            return SL_NET_ERR_SEND;
        }
        sent += (size_t)n;
    }
    size_t got = 0;
    while (got + 1 < resp_n)
    {
        ssize_t n = recv(s, resp + got, resp_n - 1 - got, 0);
        if (n <= 0)
            break;
        got += (size_t)n;
    }
    resp[got] = 0;
    close(s);
    return got ? (int)got : SL_NET_ERR_RECV;
}

void sl_plat_console_key(char *out, int n)
{
    snprintf(out, (size_t)n, "desktop-preview");
}

#endif
