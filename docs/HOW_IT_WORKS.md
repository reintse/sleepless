# How sleepless works

[Back to the README](../README.md)

sleepless has three parts, all in this repository:

| Part | Folder | What it is |
|---|---|---|
| The app | `app/` | The PS4 app you open: starts the tracker, reads the console and shows the six tabs |
| The tracker | `plugin/` | A GoldHEN plugin (`.prx`) that runs inside the home screen and records play |
| The canary | `canary/` | A tiny plugin used once per start to check that the home screen accepts plugins |

The tracker and the canary are built into the `.pkg` (in `assets/misc/`). You only ever install the
`.pkg`.

## Starting the tracker

GoldHEN's plugin loader does not run on every setup, so sleepless loads its tracker itself:

1. **Get full file access** from GoldHEN (its SDK "jailbreak" call).
2. **Tidy up**: remove files left by early test builds, and close any session that was still open when
   the console lost power, at its last heartbeat.
3. **Check whether it already runs**: the tracker writes `/data/sleepless/watcher_alive.txt` every
   30 seconds. If that is fresh, nothing more is done.
4. **Copy the tracker and the canary** to `/system/sleepless/`. The PS4 only loads code into the home
   screen from trusted places that stay mounted. The system partition is set back to read-only right
   after.
5. **Load the canary** into sleepless and then into `SceShellCore` through GoldHEN. If it writes its
   file, loading works.
6. **Load the tracker** into `SceShellCore` and wait for its first heartbeat.

A marker file (`arming_in_progress.txt`) is written while loading. If the console restarts during a
load, the next start sees the marker and does not try again, so a bad state can never loop.

## The tracker

Inside the home screen, a thread looks at `/mnt/sandbox` every 10 seconds. Every running game has a
folder there named after its title ID. When a new one appears, the game started; when it goes away, it
stopped. It writes:

```
START|1733670000|CUSA18201|1bb325a1|-|watcher
END|1733673600|CUSA18201|1bb325a1|3600
END|1733680000|CUSA00900|1bb325a1|1200|recovered
```

- `START|unix time|title ID|user ID (hex)|-|watcher`
- `END|unix time|title ID|user ID|seconds played[|recovered]`

While a game runs, `live/<TITLE ID>.txt` holds `title|user|start|last heartbeat`, rewritten every
30 seconds. `recovered` marks a session closed at its last heartbeat after a power cut.

The tracker never edits or removes lines. Changes you make in the app go to `edits.txt` instead.

## What the app reads

| Source | Path on the console | Used for |
|---|---|---|
| The tracker's log | `/data/sleepless/sessions.log`, `live/` | Sessions, playtime, calendar, streaks |
| GoldHEN play stats | `/data/GoldHEN/stats/<TITLE ID>.ini` | Time and launches from before sleepless |
| Installed apps | `/system_data/priv/mms/app.db` | Names, sizes, install and update dates, versions, drive |
| Add-ons | `/system_data/priv/mms/addcont.db` | Installed DLC per game |
| Trophies | `/user/home/<user>/trophy/db/trophy_local.db` | Trophy sets, every trophy, unlock times |
| Trophy links | `/user/appmeta/<TITLE ID>/npbind.dat` | Which trophy set belongs to which game |
| Covers | `/user/appmeta/<TITLE ID>/icon0.png`, `/user/trophy/conf/<NPWR>/ICON0.PNG` | Game covers |
| Saves | `/user/home/<user>/savedata/` | Save count and size |
| GoldHEN patches and cheats | `/data/GoldHEN/patches/xml/<TITLE ID>.xml`, `/data/GoldHEN/cheats/` | Shown per game |
| RetroArch | `/data/retroarch/logs/playlogs/<core>/<game>.lrtl` (or under `/data/self/retroarch`) | RetroArch games and their playtime |
| Users | `/user/home/`, the user service | Names of PS4 users |
| Drives | `/user`, `/mnt/ext0`, `/mnt/usb0`–`7` | Size and free space |
| Console | system service, `hw.sce_subsys_subid`, network control | Name, firmware, southbridge, IP, MAC |

The databases are opened read-only, from a copy in memory, so sleepless never changes them.

**Which playtime counts.** For each game, sleepless adds up the tracker's sessions for the chosen
profile. GoldHEN counts per console, not per user, so for *All users* (or a console with one user)
sleepless shows GoldHEN's count instead when it is higher.

## What the app writes

All in `/data/sleepless/`:

| File | Contents |
|---|---|
| `sessions.log`, `live/` | Written by the tracker (above) |
| `watcher_alive.txt` | The tracker's last check-in time |
| `settings.txt` | `key=value` per setting |
| `edits.txt` | `hide`, `status`, `kind`, `merge`, `delsession`, `delgame` and `delall` lines, applied when reading. `merge|FROM|INTO` folds a duplicate into another game; `merge|FROM|` undoes it |
| `titles.txt` | `TITLE ID|name` of every title seen, so uninstalled games keep their name. The tracker's notification takes the name from the game's `param.sfo` (in `/system_data/priv/appmeta` or `/user/appmeta`), then from this file, then shows the title ID |
| `content_ids.txt` | `TITLE ID|content ID` (like `EP2154-CUSA04865_00-…`); the first two letters give the region |
| `covers/<TITLE ID>.cov` | Each game's cover, 128×128, so uninstalled games keep it |
| `no_notify` | Present when "Notify when tracking starts" is off |
| `notify_id` | Present when the notification should show the title ID instead of the game's name |
| `last_backup.txt` | Time of the last USB backup, for automatic backups |
| `last_report.txt`, `data_read.txt` | What happened at the last start, and what was read |
| `plugin_trace.log`, `plugin_trace_prev.log` | The tracker's step-by-step log (this session and the last) |
| `backup/before-restore-<time>/` | Your files from before a restore |

And `/system/sleepless/` holds the tracker and canary copies (`.sprx`).

## The interface

The screens are drawn in software into a 1920×1080 canvas (anti-aliased shapes, FreeType text with
Source Sans 3 and mononoki) and shown with SDL2. Each tab is one file in `app/source/ui/`:

| File | What it does |
|---|---|
| `app.c`, `ui.c`, `chrome.c` | Tabs, focus and controller handling, menus, dialogs |
| `library.c`, `activity.c`, `trophies.c`, `storage.c`, `export.c`, `settings.c` | The six tabs |
| `data.c`, `data_console.c` | Reading the console and working out totals |
| `data_demo.c` | Example data for the desktop preview |
| `store.c` | sleepless's own files |
| `icons.c` | Covers and the cover cache |
| `platform.c` | Console calls (users, firmware, drives, network, starting games) |
| `sqlvfs.c` | Read-only in-memory file access for SQLite |
| `canvas.c`, `font.c` | Drawing and text |

The desktop preview in `tools/ui_preview` compiles the same files for Linux or macOS. See
[BUILDING.md](BUILDING.md).
