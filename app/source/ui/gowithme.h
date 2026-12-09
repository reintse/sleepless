// Syncing play sessions to a gowithme.club profile, the way gowithme's own
// PS5, PS3 and Switch trackers do (github.com/gowithme-club).
//
// Linking: sleepless asks the site for a six-digit code, shows it with a QR
// code, and asks every few seconds whether it was entered at
// gowithme.club. Once it was, the answer carries the console's key, which is
// kept in /data/sleepless/gowithme_key.txt and never leaves the console
// (diagnostics skip it).
//
// Syncing: when sleepless opens (and on "Sync now"), the sessions recorded
// since the last sync go to the site, with the PS4 user's name, the game's
// title id and name, and the start and end times. GoldHEN's older playtime
// can go too, as a lower bound the site only uses where it holds less.
//
// Network requests run on a thread of their own, so the screen never waits.
// Screens read a copy of the state (sl_gwm_state_get) and call
// sl_gwm_tick from the main loop.

#ifndef SL_UI_GOWITHME_H
#define SL_UI_GOWITHME_H

#include <stdint.h>

#include "data.h"

typedef enum
{
    GWM_IDLE,           // nothing running
    GWM_PAIRING,        // a code is shown, waiting for it to be entered
    GWM_SYNCING,
} sl_gwm_job;

typedef struct
{
    int  linked;            // the console has a key
    sl_gwm_job job;
    char code[8];           // "123456" while pairing, "" while asking for one
    long code_expires;      // unix time
    int  just_linked;       // linked during this run of sleepless
    char message[200];      // what happened last: "Sent 12 sessions.", or what went wrong
    int  error;             // message is a problem
    char profile_url[160];  // the profile on gowithme.club, "" when not known yet
    long last_sync;         // unix time of the last sync that worked, 0 when never
    int  last_sent;         // sessions the last sync sent
    long synced_through;    // sessions that ended before this are on the site
    unsigned seq;           // changes every time anything above changes
} sl_gwm_state;

// Reads the saved state and the optional /data/sleepless/gowithme.cfg (host,
// port, platform, pair_url). Safe to call more than once.
void sl_gwm_init(void);
void sl_gwm_state_get(sl_gwm_state *out);

// The page where the code goes ("gowithme.club/ps5") and the platform name
// sent to the site.
const char *sl_gwm_pair_page(void);
const char *sl_gwm_platform(void);

// Starts showing a code. owner is the PS4 user linking the console: the
// site names the console's first profile after them.
void sl_gwm_pair_start(const sl_data *d, uint32_t owner);
void sl_gwm_pair_cancel(void);

// Sends what is new. With goldhen, GoldHEN's own play counts go too, as the
// owner's (GoldHEN counts every user together). Returns 0 when started,
// -1 when not linked or busy.
int  sl_gwm_sync(const sl_data *d, int goldhen);

// Forgets the key. The console stays listed on the site until it is removed
// there.
void sl_gwm_unlink(void);

// Called often from the main loop. Returns 1 when the state changed (the
// screen should be drawn again). *finished is set to 1 once when a sync or
// a link just ended, so the app can show a toast.
int  sl_gwm_tick(int *finished);

// The user who linked the console (0 when unknown).
uint32_t sl_gwm_owner(void);

#endif
