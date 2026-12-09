<p align="center">
  <a href="https://reintse.github.io/sleepless/demo/"><img src="docs/images/library.png" alt="The sleepless Library tab" width="860"></a>
</p>

<h1 align="center">sleepless</h1>

<p align="center">
  <b>A playtime tracker and game library for jailbroken PS4 consoles running GoldHEN.</b><br>
  See how long you have played every game, keep that history after a game is uninstalled,<br>
  browse your trophies and storage, and export everything to Backloggd, HowLongToBeat or Playnite.
</p>

<p align="center">
  <a href="https://reintse.github.io/sleepless/demo/"><b>▶ Try it in your browser</b></a><br>
  <sub>The whole 1.00 app with example data: every tab, menu and setting works, with a keyboard, mouse or controller.</sub>
</p>

<p align="center">
  <a href="../../releases/latest">Download</a> ·
  <a href="https://pkg-zone.com/details/SLPL00001">PKG-zone</a> ·
  <a href="docs/USER_GUIDE.md">User guide</a> ·
  <a href="docs/FEATURES.md">All features</a> ·
  <a href="docs/TROUBLESHOOTING.md">Troubleshooting</a> ·
  <a href="docs/BUILDING.md">Building</a>
</p>

---

## What it does

- **Tracks every game you play.** A small tracker runs in the background and writes down when each
  game starts and stops, for each PS4 user. It also works for PS1, PS2 and PSP classics and homebrew.
- **Keeps your history.** Uninstall a game and its playtime, trophies and cover stay in sleepless.
  Same game listed twice? Merge the duplicates into one.
- **Uses what your console already knows.** It reads GoldHEN's own play counts (so time played before
  you installed sleepless still counts), the installed games list, your trophy database, saves,
  RetroArch's runtime logs and your drives. Nothing is sent anywhere.
- **Looks good on a TV.** Six tabs, made for the controller:

| | |
|---|---|
| ![Library](docs/images/library.png) **Library**: every game with playtime, a year-long play calendar and per-game details (region included); OPTIONS starts a game | ![Activity](docs/images/activity.png) **Activity**: sessions, milestones, streaks, trophies and installs as a timeline |
| ![Trophies](docs/images/trophies.png) **Trophies**: progress per game and every trophy, with hidden ones revealed on request | ![Storage](docs/images/storage.png) **Storage**: what is using your internal and external drives |
| ![Export](docs/images/export.png) **Export**: save your history to a USB drive for Backloggd, HowLongToBeat or Playnite, or as a full backup | ![Settings](docs/images/settings.png) **Settings**: what counts as play, filters for system apps and homebrew tools, backups and console info |

See [docs/FEATURES.md](docs/FEATURES.md) for the full list.

## Requirements

- A PS4 with **GoldHEN** running (tested on firmware 13.02 with GoldHEN v2.4b18.14).
- A way to install `.pkg` files, such as GoldHEN's Package Installer.
- Optional: a USB drive (exFAT or FAT32) for exports, backups and diagnostics.

## Install

1. Download `sleepless-<version>.pkg` from the [latest release](../../releases/latest), or get it
   from [PKG-zone](https://pkg-zone.com/details/SLPL00001).
2. Copy it to a USB drive, or send it with your usual package installer, and install it on the PS4.
3. Open **sleepless** from the home screen.

That's it. You will see *"sleepless is tracking your games until the next restart"* and the
Library opens.

> **Open sleepless once after every restart.** The PS4 forgets the tracker when it restarts or turns
> off completely (rest mode keeps it running). Open sleepless after GoldHEN is running and tracking
> starts again. If you forget, the time is not lost entirely: GoldHEN's own play count still covers it.

Known limits are listed in the [troubleshooting guide](docs/TROUBLESHOOTING.md#known-limits). The
main one: a game left suspended in rest mode keeps counting until it is closed.


## Using it

| Button | What it does |
|---|---|
| **L2 / R2** | Previous / next tab |
| **D-pad** | Move |
| **Cross** | Select, open, change |
| **Circle** | Back |
| **Triangle** | Game options (Library), change chart (Storage) |
| **Square** | Change drive (Storage) |
| **R1** | Switch between list and graph |
| **OPTIONS** | Start the highlighted game (any list of games) |

The [user guide](docs/USER_GUIDE.md) walks through every tab and setting.

## Your data

Everything sleepless writes stays on the console, in `/data/sleepless/`:

| File | What it holds |
|---|---|
| `sessions.log` | One line when a game starts and one when it stops. The tracker only ever adds to it. |
| `live/` | A heartbeat for each running game, so a session still ends at the right time after a power cut |
| `settings.txt`, `edits.txt` | Your settings, and changes you made (hidden games, statuses, merged duplicates, deleted sessions) |
| `titles.txt`, `content_ids.txt`, `covers/` | Names, regions and covers of every game seen, so they stay after an uninstall |

Back these up from **Settings › Data › Back up to USB**, or let sleepless do it daily, weekly, every
2 weeks, monthly or every 3 months with **Automatic USB backups**. Details are in
[docs/HOW_IT_WORKS.md](docs/HOW_IT_WORKS.md).

## Open source

sleepless is free and open source under the [MIT license](LICENSE). Each
[release](../../releases) has the `.pkg` and the same files unpacked
(`eboot.bin`, `sce_sys`, `sce_module`, `assets`) for anyone who wants to look inside or build their
own package. Every push is built by GitHub Actions, so every download can be traced to its source.

- Build it yourself: [docs/BUILDING.md](docs/BUILDING.md)
- How it works: [docs/HOW_IT_WORKS.md](docs/HOW_IT_WORKS.md)
- Third-party code and fonts: [THIRD_PARTY.md](THIRD_PARTY.md)
- Changes: [CHANGELOG.md](CHANGELOG.md)

Bug reports and pull requests are welcome. For a bug, turn on **Settings › Data › Save diagnostics
on start**, open sleepless with a USB drive plugged in and attach
`sleepless-diagnostics/report.txt` and `data_read.txt` to the issue.

## Thanks

GoldHEN and its plugin SDK, the OpenOrbis PS4 toolchain, Apollo Save Tool (whose package layout
sleepless follows), SQLite, stb_image, Source Sans 3 and mononoki.

sleepless is not affiliated with Sony Interactive Entertainment. "PlayStation" and "PS4" are
trademarks of Sony Interactive Entertainment Inc.
