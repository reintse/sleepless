// Export tab: the USB drive, what to include, which sites to export for, the
// files that will be written, and the Export button, which writes them to
// USB/sleepless/<date>/. Also the backup and restore used by Settings.

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>

#include "app.h"
#include "chrome.h"
#include "font.h"
#include "platform.h"
#include "store.h"
#include "theme.h"

#define DOT "\xC2\xB7"

enum { ID_OPT0 = 100, ID_TARGET0 = 110, ID_RUN = 120 };

static const char *const USB_ICON = "M7 11a2 2 0 0 1 2-2h6a2 2 0 0 1 2 2v9a2 2 0 0 1-2 2h-6a2 2 0 0 1-2-2zM9 9V3h6v6M10.5 5.5h.01M13.5 5.5h.01";

static const struct { const char *name, *tag, *desc; } k_targets[4] = {
    { "Backloggd", "Best match", "Your games, status, playtime and play dates as a CSV file" },
    { "HowLongToBeat", NULL, "Your games and hours played as a CSV file" },
    { "Playnite", NULL, "A JSON list with playtime, play count and last played" },
    { "Full backup", NULL, "Everything, to restore later with Settings, Data" },
};
static const char *const k_opts[4] = {
    "Uninstalled games", "RetroArch games", "Homebrew and system apps", "Every play session, with start and end times",
};
static const char *const k_names[4] = { "backloggd.csv", "howlongtobeat.csv", "playnite.json", "backup.json" };

// ---------------------------------------------------------------------------
// What goes in

static int include_game(const sl_app *a, int i, const sl_ms *all)
{
    const sl_game *g = &sl_data_get()->games[i];
    if (g->where == W_UNINSTALLED && !a->exp.opt[0])
        return 0;
    if (g->where == W_RETROARCH && !a->exp.opt[1])
        return 0;
    if (g->kind != K_GAME && !a->exp.opt[2])
        return 0;
    return all[i].m > 0 || g->status >= 0;
}

static int count_sessions(const sl_app *a)
{
    const sl_data *d = sl_data_get();
    int n = 0;
    for (int i = 0; i < d->session_count; i++)
        n += sl_session_in(&d->sessions[i], a->profile) && !d->sessions[i].live;
    return n;
}

typedef struct { const char *name; char what[32]; } file_row;

static int build_files(const sl_app *a, file_row *f)
{
    const sl_data *d = sl_data_get();
    static sl_ms all[SL_MAX_GAMES];
    sl_breakdown(a->profile, 0, all);
    int games = 0;
    for (int i = 0; i < d->game_count; i++)
        games += include_game(a, i, all);
    char g[32];
    snprintf(g, sizeof(g), "%d game%s", games, games == 1 ? "" : "s");
    int n = 0;
    for (int i = 0; i < 4; i++)
        if (a->exp.target[i])
        {
            f[n].name = k_names[i];
            snprintf(f[n].what, sizeof(f[n].what), "%s", i == 3 ? "everything" : g);
            n++;
        }
    if (a->exp.opt[3])
    {
        int s = count_sessions(a);
        f[n].name = "sessions.csv";
        snprintf(f[n].what, sizeof(f[n].what), "%d session%s", s, s == 1 ? "" : "s");
        n++;
    }
    return n;
}

// ---------------------------------------------------------------------------
// Writing

static void local_iso(long t, char *out, int n)
{
    if (t <= 0)
    {
        snprintf(out, (size_t)n, "%s", "");
        return;
    }
    struct tm ltm;
    struct tm *lt = sl_plat_local_tm(t, &ltm);
    if (!lt)
    {
        snprintf(out, (size_t)n, "%s", "");
        return;
    }
    snprintf(out, (size_t)n, "%04d-%02d-%02d %02d:%02d:%02d", lt->tm_year + 1900, lt->tm_mon + 1, lt->tm_mday,
             lt->tm_hour, lt->tm_min, lt->tm_sec);
}

static void csv(FILE *f, const char *s, int last)
{
    fputc('"', f);
    for (; *s; s++)
    {
        if (*s == '"')
            fputc('"', f);
        fputc(*s, f);
    }
    fputc('"', f);
    fputs(last ? "\r\n" : ",", f);
}

static void json_str(FILE *f, const char *s)
{
    fputc('"', f);
    for (const unsigned char *p = (const unsigned char *)s; *p; p++)
    {
        if (*p == '"' || *p == '\\')
            fprintf(f, "\\%c", *p);
        else if (*p < 0x20)
            fprintf(f, "\\u%04x", *p);
        else
            fputc(*p, f);
    }
    fputc('"', f);
}

static void make_dirs(const char *path)
{
    char tmp[400];
    snprintf(tmp, sizeof(tmp), "%s", path);
    for (char *p = tmp + 1; *p; p++)
        if (*p == '/')
        {
            *p = 0;
            mkdir(tmp, 0777);
            *p = '/';
        }
    mkdir(tmp, 0777);
}

static const char *platform_of(const sl_game *g)
{
    if (g->where == W_RETROARCH)
        return g->platform[0] ? g->platform : "RetroArch";
    return "PlayStation 4";
}

static const char *status_of(const sl_game *g)
{
    return g->status >= 0 && g->status < SL_STATUS_COUNT ? sl_status_names[g->status] : "";
}

// Finds the USB drive and makes the dated folder. Returns 0 when ready.
static int usb_folder(const char *sub, char *folder, int folder_n, char *why, int why_n)
{
    sl_data_refresh_drives();
    const sl_data *d = sl_data_get();
    if (!d->usb_path[0])
    {
        snprintf(why, (size_t)why_n, "No USB drive found. Plug one in and try again.");
        return -1;
    }
    time_t now = time(NULL);
    struct tm ltm;
    struct tm *lt = sl_plat_local_tm((long)now, &ltm);
    char date[32];
    if (lt)
        snprintf(date, sizeof(date), "%04d-%02d-%02d", lt->tm_year + 1900, lt->tm_mon + 1, lt->tm_mday);
    else
        snprintf(date, sizeof(date), "%ld", (long)now);
    snprintf(folder, (size_t)folder_n, "%s/sleepless/%s%s", d->usb_path, date, sub);
    make_dirs(folder);
    char test[460];
    snprintf(test, sizeof(test), "%s/.write_test", folder);
    FILE *f = fopen(test, "w");
    if (!f)
    {
        snprintf(why, (size_t)why_n, "Could not write to the USB drive (%s).", d->usb_path);
        return -1;
    }
    fclose(f);
    remove(test);
    return 0;
}

static FILE *open_out(const char *folder, const char *name)
{
    char p[460];
    snprintf(p, sizeof(p), "%s/%s", folder, name);
    return fopen(p, "wb");
}

static int copy_file(const char *src, const char *dst)
{
    FILE *in = fopen(src, "rb");
    if (!in)
        return 0;   // nothing to copy
    FILE *out = fopen(dst, "wb");
    if (!out)
    {
        fclose(in);
        return -1;
    }
    char buf[16384];
    size_t n;
    int ok = 1;
    while ((n = fread(buf, 1, sizeof(buf), in)) > 0)
        ok &= fwrite(buf, 1, n, out) == n;
    fclose(in);
    ok &= fclose(out) == 0;
    return ok ? 1 : -1;
}

static const char *const k_own_files[] = { "sessions.log", "edits.txt", "titles.txt", "content_ids.txt", "settings.txt" };

// Copies sleepless's own files into <folder>/raw. Returns files copied, -1 on failure.
static int copy_raw(const char *folder)
{
    char raw[460];
    snprintf(raw, sizeof(raw), "%s/raw", folder);
    make_dirs(raw);
    int n = 0;
    for (size_t i = 0; i < sizeof(k_own_files) / sizeof(k_own_files[0]); i++)
    {
        char src[400], dst[520];
        snprintf(src, sizeof(src), "%s/%s", sl_store_dir(), k_own_files[i]);
        snprintf(dst, sizeof(dst), "%s/%s", raw, k_own_files[i]);
        int r = copy_file(src, dst);
        if (r < 0)
            return -1;
        n += r;
    }
    return n;
}

static int write_backup_json(const sl_app *a, const char *folder)
{
    const sl_data *d = sl_data_get();
    FILE *f = open_out(folder, "backup.json");
    if (!f)
        return -1;
    char t[48];
    local_iso((long)time(NULL), t, sizeof(t));
    fprintf(f, "{\n  \"app\": \"sleepless\",\n  \"version\": ");
    json_str(f, a->version);
    fprintf(f, ",\n  \"exported\": ");
    json_str(f, t);
    fprintf(f, ",\n  \"console\": ");
    json_str(f, d->console_name);
    fprintf(f, ",\n  \"users\": [");
    for (int i = 0; i < d->user_count; i++)
    {
        fprintf(f, "%s\n    {\"id\": \"%08x\", \"name\": ", i ? "," : "", d->users[i].id);
        json_str(f, d->users[i].name);
        fputc('}', f);
    }
    fprintf(f, "\n  ],\n  \"games\": [");
    for (int i = 0; i < d->game_count; i++)
    {
        const sl_game *g = &d->games[i];
        static const char *const where[] = { "internal", "external", "uninstalled", "retroarch", "system" };
        fprintf(f, "%s\n    {\"id\": ", i ? "," : "");
        json_str(f, g->id);
        fprintf(f, ", \"name\": ");
        json_str(f, g->name);
        fprintf(f, ", \"where\": \"%s\", \"version\": ", where[g->where]);
        json_str(f, g->ver);
        fprintf(f, ", \"bytes\": %.0f, \"goldhen_seconds\": %ld, \"goldhen_launches\": %ld, \"status\": ", g->bytes,
                g->gh_secs, g->gh_launches);
        json_str(f, status_of(g));
        fprintf(f, ", \"hidden\": %s}", g->hidden ? "true" : "false");
    }
    fprintf(f, "\n  ],\n  \"sessions\": [");
    int k = 0;
    for (int i = 0; i < d->session_count; i++)
    {
        const sl_session *s = &d->sessions[i];
        if (s->live)
            continue;
        local_iso(s->start, t, sizeof(t));
        fprintf(f, "%s\n    {\"title\": ", k++ ? "," : "");
        json_str(f, d->games[s->game].id);
        fprintf(f, ", \"user\": \"%08x\", \"start\": %ld, \"start_local\": \"%s\", \"seconds\": %d, \"recovered\": %s}",
                s->user >= 0 ? d->users[s->user].id : 0, s->start, t, s->secs, s->recovered ? "true" : "false");
    }
    fprintf(f, "\n  ],\n  \"trophies\": [");
    for (int i = 0; i < d->trophy_set_count; i++)
    {
        const sl_trophy_set *ts = &d->trophy_sets[i];
        fprintf(f, "%s\n    {\"user\": \"%08x\", \"set\": ", i ? "," : "", ts->user >= 0 ? d->users[ts->user].id : 0);
        json_str(f, ts->npcomm);
        fprintf(f, ", \"name\": ");
        json_str(f, ts->name);
        fprintf(f, ", \"unlocked\": %d, \"total\": %d}", ts->got, ts->total);
    }
    fprintf(f, "\n  ]\n}\n");
    if (fclose(f) != 0)
        return -1;
    return copy_raw(folder) < 0 ? -1 : 0;
}

int sl_export_write(const sl_app *a, char *why, int why_n, char *folder, int folder_n)
{
    const sl_data *d = sl_data_get();
    if (usb_folder("", folder, folder_n, why, why_n) != 0)
        return -1;
    static sl_ms all[SL_MAX_GAMES];
    sl_breakdown(a->profile, 0, all);
    int written = 0;
    for (int target = 0; target < 3; target++)
    {
        if (!a->exp.target[target])
            continue;
        FILE *f = open_out(folder, k_names[target]);
        if (!f)
            goto fail;
        if (target == 0)
            fputs("\"Title\",\"Platform\",\"Status\",\"Hours Played\",\"First Played\",\"Last Played\",\"Title ID\"\r\n", f);
        else if (target == 1)
            fputs("\"Title\",\"Platform\",\"Playtime (hours)\",\"Status\",\"Last Played\"\r\n", f);
        else
            fputs("[", f);
        int k = 0;
        for (int i = 0; i < d->game_count; i++)
        {
            if (!include_game(a, i, all))
                continue;
            const sl_game *g = &d->games[i];
            long first, last;
            sl_game_played(a->profile, i, &first, &last);
            if (!last && g->where == W_RETROARCH)
                last = g->ra_last;
            char hours[32], fs[48], ls[48];
            long secs = sl_game_secs(a->profile, i, NULL);
            snprintf(hours, sizeof(hours), "%.1f", secs / 3600.0);
            local_iso(first, fs, sizeof(fs));
            local_iso(last, ls, sizeof(ls));
            if (target == 0)
            {
                csv(f, g->name, 0); csv(f, platform_of(g), 0); csv(f, status_of(g), 0); csv(f, hours, 0);
                csv(f, fs, 0); csv(f, ls, 0); csv(f, g->where == W_RETROARCH ? "" : g->id, 1);
            }
            else if (target == 1)
            {
                csv(f, g->name, 0); csv(f, platform_of(g), 0); csv(f, hours, 0); csv(f, status_of(g), 0); csv(f, ls, 1);
            }
            else
            {
                fprintf(f, "%s\n  {\"Name\": ", k ? "," : "");
                json_str(f, g->name);
                fprintf(f, ", \"GameId\": ");
                json_str(f, g->where == W_RETROARCH ? "" : g->id);
                fprintf(f, ", \"Platform\": ");
                json_str(f, platform_of(g));
                fprintf(f, ", \"Playtime\": %ld, \"PlayCount\": %d, \"LastActivity\": ", secs, all[i].s);
                json_str(f, ls);
                fprintf(f, ", \"CompletionStatus\": ");
                json_str(f, status_of(g));
                fputc('}', f);
            }
            k++;
        }
        if (target == 2)
            fputs("\n]\n", f);
        if (fclose(f) != 0)
            goto fail;
        written++;
    }
    if (a->exp.target[3])
    {
        if (write_backup_json(a, folder) != 0)
            goto fail;
        written++;
    }
    if (a->exp.opt[3])
    {
        FILE *f = open_out(folder, "sessions.csv");
        if (!f)
            goto fail;
        fputs("\"Title ID\",\"Title\",\"User\",\"Start\",\"End\",\"Minutes\",\"Ended by power loss\"\r\n", f);
        for (int i = 0; i < d->session_count; i++)
        {
            const sl_session *s = &d->sessions[i];
            if (!sl_session_in(s, a->profile) || s->live)
                continue;
            char st[48], en[48], mins[16];
            local_iso(s->start, st, sizeof(st));
            local_iso(s->start + s->secs, en, sizeof(en));
            snprintf(mins, sizeof(mins), "%.1f", s->secs / 60.0);
            const sl_game *g = &d->games[s->game];
            csv(f, g->id, 0); csv(f, g->name, 0); csv(f, s->user >= 0 ? d->users[s->user].name : "", 0);
            csv(f, st, 0); csv(f, en, 0); csv(f, mins, 0); csv(f, s->recovered ? "yes" : "no", 1);
        }
        if (fclose(f) != 0)
            goto fail;
        written++;
    }
    sl_store_note_export((long)time(NULL));
    return written;
fail:
    snprintf(why, (size_t)why_n, "Writing to the USB drive failed after %d file%s. Is it full or write-protected?",
             written, written == 1 ? "" : "s");
    return -1;
}

int sl_backup_write(char *why, int why_n, char *folder, int folder_n)
{
    if (usb_folder("-backup", folder, folder_n, why, why_n) != 0)
        return -1;
    int n = copy_raw(folder);
    if (n < 0)
    {
        snprintf(why, (size_t)why_n, "Writing to the USB drive failed. Is it full or write-protected?");
        return -1;
    }
    if (n == 0)
    {
        snprintf(why, (size_t)why_n, "There is nothing to back up yet.");
        return -1;
    }
    sl_store_note_export((long)time(NULL));
    sl_store_note_backup((long)time(NULL));
    return n;
}

// The newest USB/sleepless/<folder>/raw with a sessions.log in it.
static int find_backup(char *out, int n)
{
    sl_data_refresh_drives();
    const sl_data *d = sl_data_get();
    if (!d->usb_path[0])
        return -1;
    char base[360];
    snprintf(base, sizeof(base), "%s/sleepless", d->usb_path);
    DIR *dir = opendir(base);
    if (!dir)
        return -1;
    char best[128] = "";
    struct dirent *e;
    while ((e = readdir(dir)))
    {
        if (e->d_name[0] == '.' || strlen(e->d_name) >= sizeof(best))
            continue;
        char p[700];
        struct stat st;
        snprintf(p, sizeof(p), "%s/%s/raw/sessions.log", base, e->d_name);
        if (stat(p, &st) == 0 && strcmp(e->d_name, best) > 0)
            memcpy(best, e->d_name, strlen(e->d_name) + 1);
    }
    closedir(dir);
    if (!best[0])
        return -1;
    snprintf(out, (size_t)n, "%s/%s/raw", base, best);
    return 0;
}

int sl_backup_restore(char *why, int why_n)
{
    char raw[600];
    if (find_backup(raw, sizeof(raw)) != 0)
    {
        snprintf(why, (size_t)why_n, "No backup found. Backups are in USB/sleepless/<date>/raw/.");
        return -1;
    }
    // Keep what is there now, in case the restore was a mistake.
    char keep[420];
    snprintf(keep, sizeof(keep), "%s/backup/before-restore-%ld", sl_store_dir(), (long)time(NULL));
    make_dirs(keep);
    for (size_t i = 0; i < sizeof(k_own_files) / sizeof(k_own_files[0]); i++)
    {
        char src[400], dst[520];
        snprintf(src, sizeof(src), "%s/%s", sl_store_dir(), k_own_files[i]);
        snprintf(dst, sizeof(dst), "%s/%s", keep, k_own_files[i]);
        if (copy_file(src, dst) < 0)
        {
            snprintf(why, (size_t)why_n, "Could not save a copy of the current files, so nothing was restored.");
            return -1;
        }
    }
    int n = 0;
    for (size_t i = 0; i < sizeof(k_own_files) / sizeof(k_own_files[0]); i++)
    {
        char src[700], dst[400];
        snprintf(src, sizeof(src), "%s/%s", raw, k_own_files[i]);
        snprintf(dst, sizeof(dst), "%s/%s", sl_store_dir(), k_own_files[i]);
        struct stat st;
        if (stat(src, &st) != 0)
        {
            // Not in the backup: start without it (edits made since then go away).
            if (strcmp(k_own_files[i], "edits.txt") == 0)
                remove(dst);
            continue;
        }
        int r = copy_file(src, dst);
        if (r < 0)
        {
            snprintf(why, (size_t)why_n, "Restoring %s failed. The files from before are in %s.", k_own_files[i], keep);
            return -1;
        }
        n += r;
    }
    snprintf(why, (size_t)why_n, "%s", raw);
    return n;
}

// ---------------------------------------------------------------------------
// Drawing

static void draw_target(sl_app *a, sl_ui *ui, int i)
{
    sl_canvas *c = ui->c;
    float x = 606, y = 280 + 94 * i, w = 654, h = 82;
    int on = a->exp.target[i], focus = sl_ui_is_focus(ui, ID_TARGET0 + i);
    sl_fill_rrect(c, x, y, w, h, 18, on ? SL_C_ROW_SELECTED : SL_RGB(16, 31, 64));
    if (focus)
        sl_draw_focus(c, x, y, w, h, 18, 3);
    else if (on)
        sl_stroke_rrect(c, x, y, w, h, 18, 2, SL_C_SELECTED_EDGE);
    if (on)
    {
        sl_fill_rrect(c, 626, y + 27, 28, 28, 9, SL_C_FOCUS);
        sl_draw_icon(c, "M5 12l5 5 9-10", 632, y + 33, 16, 24, 3, SL_C_TEXT_ON_LIGHT);
    }
    else
        sl_stroke_rrect(c, 626, y + 27, 28, 28, 9, 2, SL_C_R1_BORDER);
    int nw = sl_draw_text(c, SL_FONT_SEMIBOLD, 19, 670, y + 16, SL_ALIGN_LEFT, SL_C_TEXT, k_targets[i].name);
    if (k_targets[i].tag)
    {
        int tw = sl_text_width(SL_FONT_SEMIBOLD, 13, k_targets[i].tag) + 20;
        float tx = 670 + nw + 10;
        sl_fill_rrect(c, tx, y + 19, tw, 22, 11, SL_C_CHIP_ON_BG);
        sl_draw_text(c, SL_FONT_SEMIBOLD, 13, tx + 10, y + 21, SL_ALIGN_LEFT, SL_C_CHIP_ON_FG, k_targets[i].tag);
    }
    sl_draw_text(c, SL_FONT_REGULAR, 15, 670, y + 45, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, k_targets[i].desc);
    sl_ui_add(ui, ID_TARGET0 + i, x, y, w, h);
}

void sl_export_draw(sl_app *a, sl_ui *ui)
{
    sl_canvas *c = ui->c;
    const sl_data *d = sl_data_get();
    sl_app_page_title(c, "Export", "Save your history to a USB drive, then import it on Backloggd, HowLongToBeat or Playnite");

    // USB drive
    sl_draw_panel(c, 56, 213, 503, 193);
    sl_draw_text(c, SL_FONT_SEMIBOLD, 22, 83, 236, SL_ALIGN_LEFT, SL_C_TEXT, "USB drive");
    sl_fill_rrect(c, 83, 278, 449, 74, 18, SL_C_RAISED);
    sl_draw_icon(c, USB_ICON, 101, 295, 40, 24, 1.8f, d->usb_path[0] ? SL_HEX(0x7fd6c4) : SL_HEX(0x4a5a7a));
    if (d->usb_path[0])
    {
        char size[24], free_s[24], line[64], sub[96];
        sl_size_label(d->usb.total, size, sizeof(size));
        sl_size_label(d->usb.free, free_s, sizeof(free_s));
        snprintf(line, sizeof(line), "USB drive, %s", size);
        if (d->usb_fs[0])
            snprintf(sub, sizeof(sub), "%s " DOT " %s free " DOT " ready", d->usb_fs, free_s);
        else
            snprintf(sub, sizeof(sub), "%s free " DOT " ready", free_s);
        sl_draw_text(c, SL_FONT_SEMIBOLD, 18, 157, 292, SL_ALIGN_LEFT, SL_C_TEXT, line);
        sl_draw_text_fit(c, SL_FONT_REGULAR, 15, 157, 317, 360, SL_C_TEXT_MUTED, sub);
    }
    else
    {
        sl_draw_text(c, SL_FONT_SEMIBOLD, 18, 157, 292, SL_ALIGN_LEFT, SL_C_TEXT, "No USB drive found");
        sl_draw_text_fit(c, SL_FONT_REGULAR, 15, 157, 317, 360, SL_C_TEXT_MUTED, "Plug one in. It is checked again on Export.");
    }
    long last = sl_store_last_export();
    char ls[96], when[48];
    if (last)
    {
        sl_date_time_label(last, a->set.s[SS_CLOCK] == 1, when, sizeof(when));
        snprintf(ls, sizeof(ls), "Last export or backup: %s", when);
    }
    else
        snprintf(ls, sizeof(ls), "Nothing exported yet");
    sl_draw_text(c, SL_FONT_REGULAR, 15, 83, 362, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, ls);

    // Include
    sl_draw_panel(c, 56, 426, 503, 265);
    sl_draw_text(c, SL_FONT_SEMIBOLD, 22, 83, 449, SL_ALIGN_LEFT, SL_C_TEXT, "Include");
    char who[96];
    snprintf(who, sizeof(who), "For %s. Change this in the top right.",
             a->profile >= sl_profile_all() ? "all users" : sl_profile_name(a->profile));
    sl_draw_text_fit(c, SL_FONT_REGULAR, 15, 83, 495, 450, SL_C_TEXT_MUTED, who);
    for (int i = 0; i < 4; i++)
        sl_w_check(ui, ID_OPT0 + i, 83, 530 + 38 * i, k_opts[i], a->exp.opt[i], 17, SL_C_TEXT);

    // Export for
    sl_draw_panel(c, 579, 213, 708, 797);
    sl_draw_text(c, SL_FONT_SEMIBOLD, 22, 606, 236, SL_ALIGN_LEFT, SL_C_TEXT, "Export for");
    for (int i = 0; i < 4; i++)
        draw_target(a, ui, i);
    sl_draw_text_wrap(c, SL_FONT_REGULAR, 15, 606, 666, 654, 21, SL_C_TEXT_MUTED,
                      sl_goldhen_shown()
                          ? "Playtime is what the tracker recorded. For all users it also counts GoldHEN's earlier "
                            "play count when that is higher (see Settings, Tracking)."
                          : "Playtime is only what the tracker recorded. GoldHEN's older playtime is turned off in "
                            "Settings, Tracking.");
    sl_fill_rrect(c, 606, 740, 654, 96, 16, SL_C_RAISED);
    sl_draw_text(c, SL_FONT_SEMIBOLD, 16, 624, 754, SL_ALIGN_LEFT, SL_C_TEXT, "Importing may need another tool");
    sl_draw_text_wrap(c, SL_FONT_REGULAR, 15, 624, 780, 618, 21, SL_C_TEXT_SOFT,
                      "Backloggd, HowLongToBeat and Playnite may not take these files directly. Bringing them in "
                      "can need a third-party importer tool, script or Playnite extension.");

    // Files
    sl_draw_panel(c, 1307, 213, 557, 797);
    sl_draw_text(c, SL_FONT_SEMIBOLD, 22, 1334, 236, SL_ALIGN_LEFT, SL_C_TEXT, "Files");
    char folder[64];
    time_t now = time(NULL);
    struct tm ltm;
    struct tm *lt = sl_plat_local_tm((long)now, &ltm);
    if (lt)
        snprintf(folder, sizeof(folder), "USB/sleepless/%04d-%02d-%02d/", lt->tm_year + 1900, lt->tm_mon + 1, lt->tm_mday);
    else
        snprintf(folder, sizeof(folder), "USB/sleepless/");
    sl_draw_text(c, SL_FONT_MONO, 15, 1334, 280, SL_ALIGN_LEFT, SL_C_TEXT_SOFT, folder);
    file_row files[5];
    int n = build_files(a, files);
    if (n == 0)
        sl_draw_text(c, SL_FONT_REGULAR, 15, 1334, 316, SL_ALIGN_LEFT, SL_C_TEXT_MUTED, "Nothing selected yet.");
    for (int i = 0; i < n; i++)
    {
        float y = 310 + 53 * i;
        sl_fill_rrect(c, 1334, y, 503, 41, 14, SL_C_RAISED);
        sl_draw_text(c, SL_FONT_MONO, 15, 1348, y + 11, SL_ALIGN_LEFT, SL_C_TEXT, files[i].name);
        sl_draw_text(c, SL_FONT_REGULAR, 15, 1823, y + 10, SL_ALIGN_RIGHT, SL_C_TEXT_MUTED, files[i].what);
    }
    if (a->exp.done)
    {
        int ok = a->exp.done > 0;
        sl_fill_rrect(c, 1334, 835, 503, 80, 16, ok ? SL_C_CHIP_ON_BG : SL_RGB(58, 24, 32));
        sl_draw_text_wrap(c, SL_FONT_REGULAR, 15, 1350, 846, 471, 20, ok ? SL_C_CHIP_ON_FG : SL_RGB(240, 160, 168),
                          a->exp.result);
    }

    // Export button
    char label[32];
    if (n)
        snprintf(label, sizeof(label), "Export %d file%s", n, n == 1 ? "" : "s");
    else
        snprintf(label, sizeof(label), "Nothing to export");
    float bx = 1334, by = 925, bw = 503, bh = 62;
    int focus = sl_ui_is_focus(ui, ID_RUN);
    sl_fill_rrect(c, bx, by, bw, bh, bh / 2, n ? SL_C_TEXT : SL_C_RAISED);
    sl_stroke_rrect(c, bx, by, bw, bh, bh / 2, 1, n ? SL_C_TEXT : SL_C_RAISED_BORDER);
    if (focus)
        sl_draw_focus_around(c, bx, by, bw, bh, bh / 2);
    int tw = sl_text_width(SL_FONT_SEMIBOLD, 20, label);
    float gx = bx + (bw - (22 + 10 + tw)) / 2;
    if (n)
        sl_draw_glyph(c, SL_GLYPH_TRIANGLE, gx, by + 20);
    else
        gx = bx + (bw - tw) / 2 - 32;
    sl_draw_text(c, SL_FONT_SEMIBOLD, 20, gx + 32, by + 17, SL_ALIGN_LEFT, n ? SL_C_TEXT_ON_LIGHT : SL_C_TEXT_MUTED, label);
    sl_ui_add(ui, ID_RUN, bx, by, bw, bh);

    static const sl_glyph g[] = { SL_GLYPH_CROSS, SL_GLYPH_CIRCLE, SL_GLYPH_TRIANGLE };
    static const char *const labels[] = { "Choose", "Back", "Export" };
    sl_app_hints(c, g, labels, 3);
}

int sl_export_input(sl_app *a, sl_ui *ui, sl_input in)
{
    int f = ui->focus;
    if (in == SL_IN_TRIANGLE || (in == SL_IN_CROSS && f == ID_RUN))
    {
        file_row files[5];
        if (build_files(a, files) == 0)
            return 1;
        char why[200], folder[400];
        int n = sl_export_write(a, why, sizeof(why), folder, sizeof(folder));
        if (n < 0)
        {
            a->exp.done = -1;
            snprintf(a->exp.result, sizeof(a->exp.result), "%s", why);
        }
        else
        {
            a->exp.done = n;
            const char *shown = strstr(folder, "/sleepless/");
            snprintf(a->exp.result, sizeof(a->exp.result), "Saved %d file%s to USB%s. You can remove the USB drive.",
                     n, n == 1 ? "" : "s", shown ? shown : "");
        }
        return 1;
    }
    if (in != SL_IN_CROSS)
        return 0;
    if (f >= ID_OPT0 && f < ID_OPT0 + 4)
    {
        a->exp.opt[f - ID_OPT0] ^= 1;
        a->exp.done = 0;
        sl_app_save_settings(a);
        return 1;
    }
    if (f >= ID_TARGET0 && f < ID_TARGET0 + 4)
    {
        a->exp.target[f - ID_TARGET0] ^= 1;
        a->exp.done = 0;
        sl_app_save_settings(a);
        return 1;
    }
    return 0;
}
