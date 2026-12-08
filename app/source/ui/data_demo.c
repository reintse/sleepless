// Example data for the desktop preview, based on the UI mockup: two users, a
// year of play, a few trophy sets. The PS4 never shows it.

#include "data.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct
{
    const char *name, *id;
    sl_where where;
    const char *ver;
    double gb;
    int addons, sys;
    long gh;            // GoldHEN seconds, -1 none
} demo_game;

static const demo_game k_games[] = {
    { "Bloodborne", "CUSA00900", W_INTERNAL, "1.09", 33.2, 1, 0, -1 },
    { "Red Dead Redemption 2", "CUSA08519", W_EXTERNAL, "1.32", 121.6, 0, 0, -1 },
    { "God of War", "CUSA07408", W_INTERNAL, "1.35", 45.9, 0, 0, -1 },
    { "Ghost of Tsushima", "CUSA11456", W_INTERNAL, "2.18", 54.3, 0, 0, -1 },
    { "The Last of Us Remastered", "CUSA00552", W_UNINSTALLED, "", 0, 0, 0, -1 },
    { "Jak and Daxter (PS2)", "CUSA03543", W_INTERNAL, "1.02", 4.4, 0, 0, -1 },
    { "Spyro the Dragon (PS1)", "CUSA09422", W_INTERNAL, "1.00", 0.5, 0, 0, -1 },
    { "Daxter (PSP)", "CUSA10872", W_EXTERNAL, "1.00", 1.2, 0, 0, -1 },
    { "The Witcher 3", "CUSA05571", W_EXTERNAL, "1.62", 47.6, 2, 0, 36000 },
    { "Horizon Zero Dawn", "CUSA07325", W_EXTERNAL, "1.54", 29.8, 1, 0, -1 },
    { "Media Player", "NPXS20107", W_SYSTEM, "", 0, 0, 1, -1 },
};
#define NG (int)(sizeof(k_games) / sizeof(k_games[0]))

// Which games each user plays, by weight.
static const int k_weights[2][NG] = {
    { 34, 26, 15, 2, 12, 2, 1, 0, 0, 0, 0 },
    { 0, 0, 65, 10, 0, 0, 0, 0, 0, 0, 0 },
};

static unsigned mix(unsigned h)
{
    h ^= h >> 13;
    h *= 0x5bd1e995u;
    h ^= h >> 15;
    return h;
}

// Made-up trophy names for the example data.
static const char *const k_tro_names[] = {
    "First Steps", "Night Owl", "Explorer", "Sharp Eye", "Collector", "Unbroken", "Daredevil", "Old Friend",
    "Cartographer", "Quick Hands", "Patience", "The Long Road", "Night Shift", "Treasure Hunter", "No Rest",
    "Hidden Path", "Survivor", "Completionist", "Lucky Break", "Steady Aim", "Pathfinder", "Second Wind",
    "Archivist", "Last Light",
};
static const char *const k_tro_descs[] = {
    "Finish the first chapter", "Play past midnight", "Discover every region", "Find a secret area",
    "Collect 50 items", "Win without taking damage", "Beat a boss on hard", "Return to the first town",
    "Open the whole map", "Finish a race under the target time", "Wait for the perfect moment", "Travel 100 km",
    "Finish a job at night", "Open every chest", "Play three days in a row", "Take the hidden road",
    "Survive the final wave", "Finish every side quest", "Win a game of chance", "Hit 20 targets in a row",
    "Find your way without the map", "Get back up after a fall", "Read every note", "Finish the story",
};

static void add_set(sl_data *d, int user, int game, const char *np, int total, const int *grades, int got,
                    long newest)
{
    sl_trophy_set t;
    memset(&t, 0, sizeof(t));
    t.user = user;
    t.game = game;
    snprintf(t.npcomm, sizeof(t.npcomm), "%s", np);
    snprintf(t.name, sizeof(t.name), "%s", d->games[game].name);
    t.total = total;
    t.list = calloc((size_t)total, sizeof(sl_trophy));
    if (!t.list)
        return;
    t.count = total;
    for (int i = 0; i < total; i++)
    {
        sl_trophy *tr = &t.list[i];
        tr->grade = i == 0 ? SL_GRADE_PLATINUM : grades[i % 6];
        tr->hidden = i % 7 == 6;
        int k = (i - 1 + game * 5) % (int)(sizeof(k_tro_names) / sizeof(k_tro_names[0]));
        snprintf(tr->name, sizeof(tr->name), "%s", i == 0 ? "Every Trophy" : k_tro_names[k]);
        snprintf(tr->desc, sizeof(tr->desc), "%s", i == 0 ? "Unlock every other trophy" : k_tro_descs[k]);
        t.total_grade[tr->grade]++;
        if (i > 0 && i <= got)
        {
            tr->when = newest - (long)(got - i) * 86400L * 3 - (long)(mix((unsigned)i) % 7200);
            t.got++;
            t.got_grade[tr->grade]++;
            if (tr->when > t.last)
                t.last = tr->when;
        }
    }
    sl_data_add_trophy_set(d, &t);
}

void sl_load_demo(sl_data *d)
{
    d->demo = 1;
    snprintf(d->console_name, sizeof(d->console_name), "Living Room PS4");
    snprintf(d->firmware, sizeof(d->firmware), "13.02");
    d->user_count = 2;
    d->users[0].id = 0x1bb325a1;
    snprintf(d->users[0].name, sizeof(d->users[0].name), "User1");
    d->users[1].id = 0x1bb325a2;
    snprintf(d->users[1].name, sizeof(d->users[1].name), "User2");
    d->initial_user = d->users[0].id;
    d->tracker_seen = d->today + 23 * 3600L;
    d->internal.known = 1;
    d->internal.total = 862e9;
    d->internal.free = 214e9;
    d->external.known = 1;
    d->external.total = 1.8e12;
    d->external.free = 1.41e12;
    d->external_card = d->external;
    snprintf(d->external_name, sizeof(d->external_name), "Extended storage");

    for (int i = 0; i < NG; i++)
    {
        sl_game g;
        memset(&g, 0, sizeof(g));
        snprintf(g.id, sizeof(g.id), "%s", k_games[i].id);
        snprintf(g.name, sizeof(g.name), "%s", k_games[i].name);
        g.where = k_games[i].where;
        g.sys = k_games[i].sys;
        snprintf(g.ver, sizeof(g.ver), "%s", k_games[i].ver);
        // Example content ids: a mix of regions.
        static const char *const regions[] = { "EP9000", "UP1004", "EP9000", "UP9000", "JP9000" };
        snprintf(g.content_id, sizeof(g.content_id), "%s-%.9s_00-EXAMPLE000000000", regions[i % 5], g.id);
        g.bytes = k_games[i].gb * 1e9;
        g.installed = g.where == W_UNINSTALLED ? 0 : d->today - (40 + i * 23) * 86400L;
        g.addons = k_games[i].addons;
        g.saves = g.where == W_SYSTEM ? 0 : 1 + i % 3;
        g.save_bytes = g.saves * 1.3e6;
        g.patches = i % 3 == 0;
        g.gh_secs = k_games[i].gh;
        g.gh_launches = k_games[i].gh > 0 ? 12 : -1;
        g.status = -1;
        sl_data_add_game(d, &g);
    }
    sl_game ra;
    memset(&ra, 0, sizeof(ra));
    snprintf(ra.id, sizeof(ra.id), "RA-0000demo");
    snprintf(ra.name, sizeof(ra.name), "Super Metroid (SNES)");
    ra.where = W_RETROARCH;
    snprintf(ra.core, sizeof(ra.core), "Snes9x");
    ra.gh_secs = 9 * 3600L + 40 * 60;
    ra.ra_last = d->today - 86400L + 13 * 3600L;
    ra.addons = -1;
    ra.status = -1;
    sl_data_add_game(d, &ra);
    d->retroarch_logs = 1;

    // A year of evenings, the way the mockup's calendar looks.
    for (int u = 0; u < 2; u++)
        for (int i = 0; i < SL_DAYS; i++)
        {
            int w = i / 7, seed = u ? 11 : 0;
            int v = (i * 73 + w * 31 + seed * 7) % 17;
            int l = v < 6 ? 0 : v < 10 ? 1 : v < 13 ? 2 : v < 15 ? 3 : 4;
            if (u)
                l = (v < 14 || i < 200) ? 0 : (l < 2 ? l : 2);
            long day = d->today - (long)(SL_DAYS - 1 - i) * 86400L;
            int mins[5] = { 0, 25 + i % 30, 70 + (i * 7) % 50, 150 + (i * 11) % 80, 260 + (i * 13) % 90 };
            int n = l == 0 ? 0 : l + (i % 2);
            int left = mins[l];
            long t = day + (17 * 60 + (i % 4) * 15) * 60L;
            for (int k = 0; k < n; k++)
            {
                unsigned h = mix((unsigned)(i * 2654435761u) ^ (unsigned)(k * 40503u + 7u + u));
                int total = 0;
                for (int g = 0; g < NG; g++)
                    total += k_weights[u][g];
                int r = (int)(h % (unsigned)total), pick = 0;
                for (int g = 0; g < NG; g++)
                {
                    if (r < k_weights[u][g]) { pick = g; break; }
                    r -= k_weights[u][g];
                }
                int m = k == n - 1 ? left : mins[l] / n;
                if (m < 3)
                    m = 3;
                left -= m;
                sl_session s;
                memset(&s, 0, sizeof(s));
                s.game = pick;
                s.user = u;
                s.start = t;
                s.secs = m * 60;
                s.live = u == 0 && i == SL_DAYS - 1 && k == n - 1;
                sl_data_add_session(d, &s);
                t += (m + 20) * 60L;
            }
        }

    static const int grades[6] = { SL_GRADE_BRONZE, SL_GRADE_BRONZE, SL_GRADE_SILVER, SL_GRADE_BRONZE,
                                   SL_GRADE_GOLD, SL_GRADE_BRONZE };
    add_set(d, 0, 0, "NPWR07890_00", 40, grades, 31, d->today + 20 * 3600L);
    add_set(d, 0, 1, "NPWR12345_00", 52, grades, 38, d->today - 3 * 86400L);
    add_set(d, 0, 2, "NPWR13348_00", 37, grades, 29, d->today - 15 * 86400L);
    add_set(d, 1, 2, "NPWR13348_00", 37, grades, 4, d->today - 40 * 86400L);
    add_set(d, 0, 4, "NPWR06221_00", 58, grades, 44, d->today - 115 * 86400L);
    add_set(d, 0, 3, "NPWR21029_00", 52, grades, 6, d->today - 97 * 86400L);
    sl_data_log(d, "Example data (desktop preview)");
}
