# Syncing to gowithme.club

[gowithme.club](https://gowithme.club) is a free profile that adds up your play from PlayStation,
Steam, Xbox and Nintendo Switch, including jailbroken PS5s, PS3s and Switches through gowithme's own
open-source trackers. sleepless can send your PS4 play there too, so everything ends up in one place.

It is **off until you link the console**. Nothing is sent before that.

> **Status (1.02, test):** gowithme.club has not yet confirmed a platform name for jailbroken
> PS4s. sleepless sends `ps4-cfw`. If linking says *"gowithme.club did not accept this console"*,
> the site does not take PS4s yet. Nothing else is wrong.

## Link the console

1. Open **Settings › gowithme.club** and press **Link**.
2. A six-digit code and a QR code appear. Scan the QR code with your phone, or go to
   `gowithme.club/ps5` and type the code. Sign in with Google, Telegram or Discord. An account is
   made the first time.
3. The panel says **Linked!** and sends your sessions straight away.

The code changes every 10 minutes. sleepless stops asking for codes after 20 minutes, or when you
close the panel.

## What gets sent, and when

- **When:** each time sleepless opens (*Sync when sleepless opens*), and when you press **Sync
  now**. You open sleepless once after every restart anyway, so the profile stays up to date.
- **Sessions:** the PS4 user's name, the game's title ID and name, and when the session started and
  ended. Only games are sent. System apps, homebrew tools, homebrew, RetroArch and sessions under
  10 seconds are left out. Sessions you deleted in sleepless are not sent.
- **GoldHEN's older playtime** (optional): GoldHEN's own play count per game. gowithme.club only
  uses it where it holds less time for that game. GoldHEN counts all users together, so it is sent
  as the user who linked the console. On a console with several users this switch starts off.
- **The console:** its name from the system settings, the firmware version, and a console ID made
  by hashing the console's OpenPSID. The OpenPSID itself never leaves the console.

Nothing is lost when the PS4 is offline. The next sync sends what is missing. Sessions from the 3
days before the last sync are sent again, which the site ignores if it already has them.

## Files

| File in `/data/sleepless/` | What it holds |
|---|---|
| `gowithme_key.txt` | The console's key. Keep it private. Diagnostics and backups leave it out. |
| `gowithme.txt` | When the last sync ran, how many sessions it sent, and the profile link |
| `gowithme_log.txt` | One line per request and its answer, for troubleshooting (no key in it) |
| `gowithme.cfg` | Optional. `host`, `port`, `platform` and `pair_url` overrides, for testing |

## Unlink

**Settings › gowithme.club › Unlink** forgets the key on the console. What was already sent stays on
your profile. To remove the console from the site too, open your gowithme.club settings.

## Testing without the real site

`tools/gowithme_mock.py` is a small stand-in for gowithme's API. Run it on a computer, then put

```
host = 192.168.1.10
port = 8099
```

(your computer's address) in `/data/sleepless/gowithme.cfg` on the PS4. The desktop preview uses
`SL_GWM_HOST=127.0.0.1 SL_GWM_PORT=8099` instead.

## How it talks to the site

The same plain-HTTP JSON API that gowithme's own
[PS5 tracker](https://github.com/gowithme-club/ps5-playtime-tracker) (MIT) uses:
`/ingest/v1/pair` and `/pair/poll` to link, then `/heartbeat`, `/sessions` and `/playtimes` with the
key as a Bearer token. The requests run on a thread of their own, so the screen never waits for the
network. The code is in `app/source/ui/gowithme.c`.
