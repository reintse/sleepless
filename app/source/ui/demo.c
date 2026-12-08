// Example data from the UI mockup. See demo.h.

#include "demo.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

const char *const SL_MON[12] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
const char *const SL_DOW[7] = { "Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun" };

const char *sl_profile_name(sl_profile p)
{
    return p == SL_PROFILE_GUEST ? "Guest-2" : p == SL_PROFILE_ALL ? "All users" : "Ville";
}

// ---------------------------------------------------------------------------
// Dates (Howard Hinnant's civil calendar algorithms)

long sl_days_from_civil(int y, int m, int d)
{
    y -= m <= 2;
    long era = (y >= 0 ? y : y - 399) / 400;
    long yoe = y - era * 400;
    long doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    long doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}

void sl_civil_from_days(long z, int *y, int *m, int *d)
{
    z += 719468;
    long era = (z >= 0 ? z : z - 146096) / 146097;
    long doe = z - era * 146097;
    long yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    long doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    long mp = (5 * doy + 2) / 153;
    *d = (int)(doy - (153 * mp + 2) / 5 + 1);
    *m = (int)(mp < 10 ? mp + 3 : mp - 9);
    *y = (int)(yoe + era * 400 + (*m <= 2));
}

void sl_demo_day_label(int day, char *out, int n)
{
    int y, m, d;
    sl_civil_from_days(sl_days_from_civil(2025, 12, 8) + day, &y, &m, &d);
    snprintf(out, (size_t)n, "%s %d %s %d", SL_DOW[day % 7], d, SL_MON[m - 1], y);
}

// ---------------------------------------------------------------------------
// Days of play, generated the way the mockup does

static sl_day g_days[SL_PROFILE_COUNT][SL_DAYS];
static int g_ready;

static void gen(int seed, int guest, sl_day *out)
{
    for (int i = 0; i < SL_DAYS; i++)
    {
        int w = i / 7, dow = i % 7;
        int v = (i * 73 + w * 31 + seed * 7) % 17;
        int l = v < 6 ? 0 : v < 10 ? 1 : v < 13 ? 2 : v < 15 ? 3 : 4;
        if (guest)
            l = (v < 14 || i < 200) ? 0 : (l < 2 ? l : 2);
        if (dow >= 5 && l > 0)
            l = l + 1 < 4 ? l + 1 : 4;
        if (!guest && i >= 356 && l < 1)
            l = 1;
        int mins[5] = { 0, 25 + i % 30, 70 + (i * 7) % 50, 150 + (i * 11) % 80, 260 + (i * 13) % 90 };
        out[i].mins = mins[l];
        out[i].sessions = l == 0 ? 0 : l + (i % 2);
    }
}

static int level_of(int mins)
{
    return mins == 0 ? 0 : mins < 60 ? 1 : mins < 150 ? 2 : mins < 260 ? 3 : 4;
}

static void ready(void)
{
    if (g_ready)
        return;
    gen(0, 0, g_days[SL_PROFILE_VILLE]);
    gen(11, 1, g_days[SL_PROFILE_GUEST]);
    for (int i = 0; i < SL_DAYS; i++)
    {
        g_days[SL_PROFILE_ALL][i].mins = g_days[0][i].mins + g_days[1][i].mins;
        g_days[SL_PROFILE_ALL][i].sessions = g_days[0][i].sessions + g_days[1][i].sessions;
    }
    for (int p = 0; p < SL_PROFILE_COUNT; p++)
        for (int i = 0; i < SL_DAYS; i++)
            g_days[p][i].level = level_of(g_days[p][i].mins);
    g_ready = 1;
}

const sl_day *sl_demo_days(sl_profile p)
{
    ready();
    return g_days[p];
}

int sl_demo_current_streak(const sl_day *days)
{
    int n = 0;
    for (int i = SL_DAYS - 1; i >= 0 && days[i].mins > 0; i--)
        n++;
    return n;
}

int sl_demo_longest_streak(const sl_day *days)
{
    int best = 0, run = 0;
    for (int i = 0; i < SL_DAYS; i++)
    {
        run = days[i].mins > 0 ? run + 1 : 0;
        if (run > best)
            best = run;
    }
    return best;
}

// ---------------------------------------------------------------------------
// Games

#define DOT "\xC2\xB7"

static const sl_demo_game k_games[G_COUNT] = {
    { G_BB, "Bloodborne", "CUSA00900", W_INTERNAL, "1.09", "33.2 GB", 33.2f, "The Old Hunters", "3 " DOT " 2.1 MB", "31 of 40", "9 Dec 2025", "Today", NULL,
      { { "Yharnam Sunrise", "7 Dec 2026, 23:38" }, { "Ludwig, the Holy Blade", "2 Dec 2026, 21:05" }, { "Orphan of Kos", "28 Nov 2026, 00:12" } }, 3,
      { { "Patch", "60 FPS", 1 }, { "Patch", "No chromatic aberration", 1 }, { "Cheat", "Infinite stamina", 0 } }, 3, 0 },
    { G_RDR, "Red Dead Redemption 2", "CUSA08519", W_EXTERNAL, "1.32", "121.6 GB", 121.6f, "None", "12 " DOT " 4.8 MB", "38 of 52", "1 Jan 2026", "4 Dec 2026", NULL,
      { { "Gunslinger", "4 Dec 2026, 19:02" }, { "Errand Boy", "20 Nov 2026, 22:47" }, { "Zoologist", "9 Nov 2026, 18:30" } }, 3,
      { { "Patch", "Skip intro videos", 1 }, { "Cheat", "Infinite Dead Eye", 0 } }, 2, 0 },
    { G_GOW, "God of War", "CUSA07408", W_INTERNAL, "1.35", "45.9 GB", 45.9f, "None", "4 " DOT " 1.2 MB", "29 of 37", "1 Jun 2026", "22 Nov 2026", "5 Nov 2026",
      { { "Father and Son", "22 Nov 2026, 20:10" }, { "Bear Hunter", "15 Nov 2026, 21:44" }, { "Muspelheim Champion", "11 Nov 2026, 23:02" } }, 3,
      { { "Patch", "Unlocked frame rate", 1 } }, 1, 0 },
    { G_GOT, "Ghost of Tsushima", "CUSA11456", W_INTERNAL, "2.18", "54.3 GB", 54.3f, "None", "1 " DOT " 0.6 MB", "6 of 52", "1 Sep 2026", "7 Sep 2026", "6 Sep 2026",
      { { "The First Step", "1 Sep 2026, 19:15" } }, 1, { { 0 } }, 0, 0 },
    { G_TLOU, "The Last of Us Remastered", "CUSA00552", W_UNINSTALLED, "1.11 (removed)", "Not installed", 0, "Left Behind", "1 " DOT " 0.9 MB", "44 of 58", "1 May 2026", "14 Aug 2026", NULL,
      { { "Look for the Light", "14 Aug 2026, 01:20" }, { "Left Behind", "2 Aug 2026, 22:15" }, { "Survivor", "30 Jul 2026, 20:41" } }, 3,
      { { "Patch", "60 FPS", 0 } }, 1, 0 },
    { G_SMET, "Super Metroid (SNES)", "RetroArch " DOT " Snes9x", W_RETROARCH, "Snes9x core", "3 MB", 0.003f, "None", "Battery save + 4 states", "", "18 Oct 2026", "Yesterday", "1 Dec 2026",
      { { 0 } }, 0, { { "Shader", "CRT", 1 } }, 1, 0 },
    { G_JAK, "Jak and Daxter (PS2)", "CUSA03543 " DOT " PS2 emulator", W_INTERNAL, "1.02", "4.4 GB", 4.4f, "None", "1 " DOT " 0.3 MB", "None yet", "14 Feb 2026", "19 Jul 2026", NULL,
      { { 0 } }, 0, { { "Patch", "Widescreen", 1 }, { "Patch", "60 FPS", 1 } }, 2, 0 },
    { G_SPYRO, "Spyro the Dragon (PS1)", "CUSA09422 " DOT " PS1 emulator", W_INTERNAL, "1.00", "0.5 GB", 0.5f, "None", "1 " DOT " 0.1 MB", "", "2 Mar 2026", "28 Mar 2026", NULL,
      { { 0 } }, 0, { { "Patch", "Texture smoothing", 0 } }, 1, 0 },
    { G_DAX, "Daxter (PSP)", "CUSA10872 " DOT " PSP emulator", W_EXTERNAL, "1.00", "1.2 GB", 1.2f, "None", "None", "", "", NULL, NULL,
      { { 0 } }, 0, { { "Mod", "Custom button prompts", 1 } }, 1, 0 },
    { G_W3, "The Witcher 3", "CUSA05571", W_EXTERNAL, "1.62", "47.6 GB", 47.6f, "Hearts of Stone, Blood and Wine", "None", "0", "", NULL, NULL,
      { { 0 } }, 0, { { 0 } }, 0, 0 },
    { G_HZD, "Horizon Zero Dawn", "CUSA07325", W_EXTERNAL, "1.54", "29.8 GB", 29.8f, "The Frozen Wilds", "None", "0", "", NULL, NULL,
      { { 0 } }, 0, { { 0 } }, 0, 0 },
    { G_MEDIA, "Media Player", "NPXS20107", W_SYSTEM, "System app", "System", 0, "None", "None", "", "", NULL, NULL,
      { { 0 } }, 0, { { 0 } }, 0, 1 },
};

const sl_demo_game *sl_demo_games(void) { return k_games; }

const sl_demo_game *sl_demo_game_by_name(const char *name)
{
    for (int i = 0; i < G_COUNT; i++)
        if (strcmp(k_games[i].name, name) == 0)
            return &k_games[i];
    return NULL;
}

const char *sl_demo_last_played(const sl_demo_game *g, sl_profile p)
{
    if (p == SL_PROFILE_VILLE)
        return g->last_ville;
    if (p == SL_PROFILE_GUEST)
        return g->last_guest;
    return g->last_ville ? g->last_ville : g->last_guest;
}

// ---------------------------------------------------------------------------
// Playtime per game: each range's total split between games by fixed shares.

typedef struct { sl_game_key key; double share; } share;
typedef struct { int range; share s[8]; int n; } shares;

static const shares k_ville[] = {
    { 7,   { { G_BB, .7 }, { G_SMET, .2 }, { G_RDR, .1 } }, 3 },
    { 14,  { { G_BB, .6 }, { G_RDR, .25 }, { G_SMET, .15 } }, 3 },
    { 30,  { { G_BB, .45 }, { G_RDR, .3 }, { G_GOW, .15 }, { G_SMET, .1 } }, 4 },
    { 90,  { { G_BB, .42 }, { G_RDR, .3 }, { G_GOW, .18 }, { G_SMET, .1 } }, 4 },
    { 365, { { G_BB, .33 }, { G_RDR, .26 }, { G_GOW, .15 }, { G_TLOU, .12 }, { G_SMET, .09 },
             { G_JAK, .02 }, { G_GOT, .02 }, { G_SPYRO, .01 } }, 8 },
};
static const shares k_guest[] = {
    { 7,   { { G_SMET, 1 } }, 1 },
    { 14,  { { G_SMET, 1 } }, 1 },
    { 30,  { { G_SMET, 1 } }, 1 },
    { 90,  { { G_GOW, .6 }, { G_SMET, .4 } }, 2 },
    { 365, { { G_GOW, .65 }, { G_SMET, .25 }, { G_GOT, .1 } }, 3 },
};

static void add_split(sl_profile who, int range, sl_ms out[G_COUNT])
{
    const sl_day *days = sl_demo_days(who);
    const shares *table = who == SL_PROFILE_GUEST ? k_guest : k_ville;
    const shares *sh = NULL;
    for (int i = 0; i < 5; i++)
        if (table[i].range == range)
            sh = &table[i];
    if (!sh)
        return;
    int m = 0, s = 0;
    for (int i = SL_DAYS - range; i < SL_DAYS; i++)
    {
        m += days[i].mins;
        s += days[i].sessions;
    }
    int part_m[8], part_s[8], sum_m = 0, sum_s = 0;
    for (int i = 0; i < sh->n; i++)
    {
        // Same rounding as the mockup's JavaScript (Math.floor of a double).
        part_m[i] = (int)floor(m * sh->s[i].share);
        part_s[i] = (int)floor(s * sh->s[i].share);
        sum_m += part_m[i];
        sum_s += part_s[i];
    }
    part_m[0] += m - sum_m;
    part_s[0] += s - sum_s;
    for (int i = 0; i < sh->n; i++)
    {
        out[sh->s[i].key].m += part_m[i];
        out[sh->s[i].key].s += part_s[i];
    }
}

void sl_demo_breakdown(sl_profile p, int range, sl_ms out[G_COUNT])
{
    memset(out, 0, sizeof(sl_ms) * G_COUNT);
    if (p == SL_PROFILE_ALL)
    {
        add_split(SL_PROFILE_VILLE, range, out);
        add_split(SL_PROFILE_GUEST, range, out);
    }
    else
        add_split(p, range, out);
}

// ---------------------------------------------------------------------------

typedef struct { const char *name, *initials; unsigned bg, fg; } icon;
static const icon k_icons[] = {
    { "Bloodborne", "Bb", 0x3a2d52, 0xd7c8f0 },
    { "Red Dead Redemption 2", "RD", 0x5a2a1c, 0xf4c3a8 },
    { "God of War", "GW", 0x24365c, 0xb9d0f5 },
    { "Ghost of Tsushima", "GT", 0x4d3a14, 0xf0d89a },
    { "The Last of Us Remastered", "LU", 0x1f3d33, 0xa8e0c8 },
    { "Super Metroid (SNES)", "SM", 0x3d2350, 0xe2b8f5 },
    { "The Witcher 3", "W3", 0x40291c, 0xe8c4a4 },
    { "Horizon Zero Dawn", "HZ", 0x173d4a, 0xa8dcef },
    { "Media Player", "MP", 0x2a3142, 0xc3cbd8 },
    { "Jak and Daxter (PS2)", "JD", 0x4a3a12, 0xf2d98c },
    { "Spyro the Dragon (PS1)", "Sp", 0x3b1f4f, 0xdcb4f7 },
    { "Daxter (PSP)", "Dx", 0x47301a, 0xf0c89c },
};

void sl_demo_icon(const char *name, const char **initials, unsigned *bg, unsigned *fg)
{
    for (size_t i = 0; i < sizeof(k_icons) / sizeof(k_icons[0]); i++)
        if (strcmp(k_icons[i].name, name) == 0)
        {
            *initials = k_icons[i].initials;
            *bg = k_icons[i].bg;
            *fg = k_icons[i].fg;
            return;
        }
    *initials = "?";
    *bg = 0x2a3142;
    *fg = 0xc3cbd8;
}

// Splits a calendar day into sessions. The demo days only have totals, so the
// games come from that period's breakdown and the times are made up, but they
// always add up to the day's minutes and session count.
int sl_demo_day_sessions(sl_profile p, int day, sl_session *out, int max)
{
    const sl_day *d = &sl_demo_days(p)[day];
    int n = d->sessions < max ? d->sessions : max;
    if (n <= 0 || d->mins <= 0)
        return 0;
    int ago = SL_DAYS - 1 - day;
    int range = ago < 7 ? 7 : ago < 14 ? 14 : ago < 30 ? 30 : ago < 90 ? 90 : 365;
    sl_ms win[G_COUNT];
    sl_demo_breakdown(p, range, win);
    int total = 0;
    for (int g = 0; g < G_COUNT; g++)
        total += win[g].m;

    int weight[32], wsum = 0;
    for (int k = 0; k < n; k++)
    {
        unsigned h = (unsigned)(day * 2654435761u) ^ (unsigned)(k * 40503u + 7u);
        h ^= h >> 13;
        h *= 0x5bd1e995u;
        h ^= h >> 15;
        // Game: weighted by its share of the period.
        int pick = G_BB;
        if (total > 0)
        {
            int r = (int)(h % (unsigned)total);
            for (int g = 0; g < G_COUNT; g++)
            {
                if (r < win[g].m) { pick = g; break; }
                r -= win[g].m;
            }
        }
        out[k].game = (sl_game_key)pick;
        weight[k] = 2 + (int)((h >> 8) % 5);
        wsum += weight[k];
    }
    // Lengths share the day's minutes; starts follow each other with breaks.
    int left = d->mins;
    int dow = day % 7;      // day 0 is a Monday
    int t = (dow >= 5 ? 12 * 60 : 17 * 60) + (day % 4) * 15;
    for (int k = 0; k < n; k++)
    {
        int m = k == n - 1 ? left : d->mins * weight[k] / wsum;
        if (m < 1)
            m = 1;
        left -= m;
        out[k].mins = m;
        out[k].start = t;
        t += m + 20 + (day * 7 + k * 11) % 40;
    }
    // If the evening runs past midnight, start earlier.
    int end = out[n - 1].start + out[n - 1].mins;
    if (end > 23 * 60 + 50)
    {
        int shift = end - (23 * 60 + 50);
        for (int k = 0; k < n; k++)
            out[k].start -= shift;
        if (out[0].start < 8 * 60)      // a very long day: start at 8:00 and keep it
            for (int k = 0, s = out[0].start; k < n; k++)
                out[k].start += 8 * 60 - s;
    }
    return n;
}
