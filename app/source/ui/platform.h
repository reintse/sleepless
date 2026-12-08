// What only the console can tell: user names, the console's name, the system
// software version, free space on drives, and starting a game. The desktop
// preview gets stand-ins (see platform.c), so the screens can be checked there.

#ifndef SL_UI_PLATFORM_H
#define SL_UI_PLATFORM_H

#include <stdint.h>

// The user's name, or "" when the console won't say.
void sl_plat_user_name(uint32_t id, char *out, int n);
// The user who opened sleepless, or 0.
uint32_t sl_plat_initial_user(void);
void sl_plat_console_name(char *out, int n);        // "" when unknown
void sl_plat_firmware(char *out, int n);            // "13.02", "" when unknown
// Size and free space of the drive holding `path`. Returns 0 on success.
int  sl_plat_drive_space(const char *path, double *total, double *free_bytes, char *fs_type, int fs_n);
// Starts a game or app. Returns 0 when the console accepted it.
int  sl_plat_launch(const char *title_id);
// What Settings, About shows besides the name and system software.
// Text fields are "" and numbers -1 when the console won't say.
typedef struct
{
    char ip[48];            // "192.168.1.20"
    char mac[24];           // "AA:BB:CC:DD:EE:FF", of the connection in use
    char connection[64];    // "Wired (LAN)", "Wi-Fi (Home)", "Not connected"
    char southbridge[48];   // "Belize B0 (0x20200)"
    int  cpu_temp;          // degrees C
    long uptime;            // seconds since the console started
} sl_sysinfo;
void sl_plat_sysinfo(sl_sysinfo *out);

// Local time. The PS4's C library does not know the console's time zone,
// so the offset comes from the system settings (time zone and summer time).
// Seconds to add to UTC to get local time.
long sl_plat_utc_offset(long t);
// Local date and time parts of a unix time (like localtime()). Returns out.
struct tm;
struct tm *sl_plat_local_tm(long t, struct tm *out);

// The homebrew enabler's version, "GoldHEN v2.4b18.4", or "" when unknown.
// Read from the GoldHEN payload that PPPwn caches on the console.
void sl_plat_goldhen_version(char *out, int n);

// Root of the console's files: "" on the PS4, a folder laid out like the
// console's on the desktop.
const char *sl_plat_root(void);
void sl_plat_set_root(const char *root);

#endif
