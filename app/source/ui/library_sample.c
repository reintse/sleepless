// The example data shown in the mockup's Library frame, so the screen can be
// drawn and checked before the real data is read from the console. The mockup
// only shows details for Bloodborne; the other games' details are placeholders.

#include "library.h"

#include <string.h>
#include <stdio.h>

// Calendar levels from the mockup, one character per day, week by week.
static const char k_calendar[] =
    "0024024401302330124022401302130120012002400240140013013401240244013023"
    "3012003200240224013021301240124014001301300120034002402440130233012402"
    "2401302130120012002400240140013013401240244013023301200320024022401302"
    "1301240124014001301300120034002402440130233012402240130213012001200240"
    "0240140013013401240244013023301200320024022401302130124012401400130130"
    "012003411241244";

static sl_game k_games[] = {
    { "CUSA00900", "Bloodborne", "Bb", 0, "CUSA00900 \xC2\xB7 last played today", SL_PLACE_INTERNAL, 195 * 60 + 40,
      "1.09", "33.2 GB", 235, "9 Dec 2025", "Today", "The Old Hunters", "3 \xC2\xB7 2.1 MB",
      { { "Patch: 60 FPS", 1 }, { "Patch: No chromatic aberration", 1 }, { "Cheat: Infinite stamina", 0 } }, 3,
      31, 40, { { "Yharnam Sunrise", "7 Dec 2026, 23:38" }, { "Ludwig, the Holy Blade", "2 Dec 2026, 21:05" },
                { "Orphan of Kos", "28 Nov 2026, 00:12" } }, 3 },
    { "CUSA08519", "Red Dead Redemption 2", "RD", 1, "CUSA08519 \xC2\xB7 last played 4 Dec 2026", SL_PLACE_EXTERNAL, 154 * 60 + 6,
      "1.32", "121.6 GB", 162, "14 Jan 2026", "4 Dec 2026", "", "2 \xC2\xB7 9.8 MB", { { "" } }, 0,
      38, 52, { { "Gunslinger", "4 Dec 2026, 19:02" } }, 1 },
    { "CUSA07408", "God of War", "GW", 2, "CUSA07408 \xC2\xB7 last played 22 Nov 2026", SL_PLACE_INTERNAL, 88 * 60 + 54,
      "1.35", "45.9 GB", 96, "2 Feb 2026", "22 Nov 2026", "", "4 \xC2\xB7 1.2 MB", { { "" } }, 0, 29, 37, { { "" } }, 0 },
    { "CUSA00552", "The Last of Us Remastered", "LU", 3, "CUSA00552 \xC2\xB7 last played 14 Aug 2026", SL_PLACE_UNINSTALLED, 71 * 60 + 7,
      "1.11", "Not installed", 80, "3 Mar 2026", "14 Aug 2026", "Left Behind", "1 \xC2\xB7 0.4 MB", { { "" } }, 0, 44, 58, { { "" } }, 0 },
    { "SNES-SMETROID", "Super Metroid (SNES)", "SM", 4, "RetroArch \xC2\xB7 Snes9x \xC2\xB7 last played yesterday", SL_PLACE_RETROARCH, 53 * 60 + 20,
      "", "3 MB", 61, "20 Apr 2026", "Yesterday", "", "1 \xC2\xB7 8 KB", { { "" } }, 0, 0, 0, { { "" } }, 0 },
    { "CUSA11456", "Ghost of Tsushima", "GT", 5, "CUSA11456 \xC2\xB7 last played 7 Sep 2026", SL_PLACE_INTERNAL, 11 * 60 + 51,
      "2.18", "54.3 GB", 14, "30 Aug 2026", "7 Sep 2026", "", "1 \xC2\xB7 3.0 MB", { { "" } }, 0, 6, 52, { { "" } }, 0 },
    { "CUSA03543", "Jak and Daxter (PS2)", "JD", 6, "CUSA03543 \xC2\xB7 PS2 emulator \xC2\xB7 last played 19 Jul 2026", SL_PLACE_INTERNAL, 11 * 60 + 51,
      "1.00", "1.6 GB", 12, "1 Jul 2026", "19 Jul 2026", "", "1 \xC2\xB7 0.1 MB", { { "" } }, 0, 0, 0, { { "" } }, 0 },
    { "CUSA09422", "Spyro the Dragon (PS1)", "Sp", 7, "CUSA09422 \xC2\xB7 PS1 emulator \xC2\xB7 last played 28 Mar 2026", SL_PLACE_INTERNAL, 5 * 60 + 55,
      "1.00", "0.5 GB", 6, "20 Mar 2026", "28 Mar 2026", "", "1 \xC2\xB7 0.1 MB", { { "" } }, 0, 0, 0, { { "" } }, 0 },
    { "CUSA10872", "Daxter (PSP)", "Dx", 8, "CUSA10872 \xC2\xB7 PSP emulator \xC2\xB7 never played", SL_PLACE_EXTERNAL, 0,
      "1.00", "0.9 GB", 0, "Never", "Never", "", "", { { "" } }, 0, 0, 0, { { "" } }, 0 },
    { "CUSA05571", "The Witcher 3", "W3", 9, "CUSA05571 \xC2\xB7 never played", SL_PLACE_EXTERNAL, 0,
      "1.62", "47.6 GB", 0, "Never", "Never", "", "", { { "" } }, 0, 0, 78, { { "" } }, 0 },
    { "CUSA07325", "Horizon Zero Dawn", "HZ", 10, "CUSA07325 \xC2\xB7 never played", SL_PLACE_EXTERNAL, 0,
      "1.54", "29.8 GB", 0, "Never", "Never", "", "", { { "" } }, 0, 0, 59, { { "" } }, 0 },
};

void sl_library_sample(sl_library *lib)
{
    memset(lib, 0, sizeof(*lib));
    snprintf(lib->console_name, sizeof(lib->console_name), "Living Room PS4");
    snprintf(lib->user_name, sizeof(lib->user_name), "Ville");
    snprintf(lib->tracked_since, sizeof(lib->tracked_since), "8 Dec 2025");
    snprintf(lib->clock, sizeof(lib->clock), "23:50");
    lib->total_minutes = 592 * 60 + 44;
    lib->last14_minutes = 30 * 60 + 32;
    lib->total_sessions = 696;
    lib->streak_days = 10;

    int days = (int)sizeof(k_calendar) - 1;
    for (int i = 0; i < SL_CAL_DAYS; i++)
        lib->calendar[i] = i < days ? (signed char)(k_calendar[i] - '0') : -1;
    lib->today = days - 1;
    snprintf(lib->today_label, sizeof(lib->today_label), "Mon 7 Dec 2026 (today)");
    snprintf(lib->today_summary, sizeof(lib->today_summary), "5h 12m \xC2\xB7 4 sessions");

    lib->games = k_games;
    lib->game_count = (int)(sizeof(k_games) / sizeof(k_games[0]));
}
