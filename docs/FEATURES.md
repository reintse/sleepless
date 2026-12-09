# Everything sleepless does

[Back to the README](../README.md)

## Tracking

- **Background tracker.** A small plugin runs inside the PS4 home screen (`SceShellCore`). It checks
  every 10 seconds which games are running and writes a line to `/data/sleepless/sessions.log` when
  a game starts and when it stops.
- **One tap to start.** Opening the sleepless app starts the tracker. It keeps running until the console
  restarts or turns off. Opening sleepless again while it runs does nothing extra.
- **Per user.** Each session is saved with the PS4 user who was signed in. Users can be tracked
  separately or together.
- **Power cut safe.** While a game runs, the tracker writes a heartbeat every 30 seconds. If the console
  loses power, the next start of sleepless closes that session at its last heartbeat. Such sessions are
  marked "ended by power loss".
- **Every kind of game.** PS4 games, PS1, PS2 and PSP classics packaged as PS4 titles, homebrew, and
  RetroArch games through RetroArch's runtime logs.
- **GoldHEN's older playtime.** GoldHEN keeps its own play count and launch count for each title. sleepless
  reads them, so time played before sleepless was installed still shows. You can turn this off.
- **Short launches ignored.** Sessions shorter than 1 minute are left out by default (Off, 1, 2 or
  5 minutes).
- **Optional notification** "sleepless is tracking …" when a game starts, with the sleepless icon. It
  names the game, or shows its title ID (like CUSA12345) if you prefer.

## Library

- **Every game in one list**, with playtime, last played date, install location badge (Internal,
  External, Uninstalled, RetroArch) and cover.
- **Uninstalled games stay.** Their playtime, name, cover and trophies are kept. Games that only have
  trophies left on the console still show.
- **Filters and sorting.** Show all games or only internal, external, uninstalled or RetroArch. Sort by
  playtime, name or size. Hide system apps and homebrew tools.
- **Summary tiles.** Total playtime; playtime in the last 7, 14, 30, 90 or 365 days (Details popup);
  sessions tracked, sessions in that period or games played; current or longest daily streak.
- **Play calendar.** A year of play as a heat map. Choose it with Cross, then move between days to see
  that day's sessions with real start and end times. Weeks start on Monday or Sunday.
- **Game details.** Title ID and region (Europe, US and Americas, Japan, Asia, Korea or homebrew, can be
  turned off), version, size, sessions, first and last played, installed add-ons, saves,
  GoldHEN play count, patch and cheat files, trophies with the three newest unlocks.
- **Graph view (R1).** The most played games as bars.
- **Start a game with OPTIONS.** On any list of games (Library, Activity, Trophies, Storage and the
  Settings app lists), the OPTIONS button starts the highlighted game.
- **Game options (Triangle):**
  - **Start game.** Starts the game (same as OPTIONS).
  - **Status.** Playing, Completed, Shelved, Abandoned or Backlog, used by the Backloggd export.
  - **Type.** Game, Homebrew tool or System app, to move a title between the filters.
  - **Fix playtime.** Remove a single session that ran by mistake, with a confirmation.
  - **Hide from Library.** It still counts in totals. Undo in Settings.
  - **Merge a duplicate into this game.** When the same game is listed twice (for example a disc and a
    digital copy, two regions, or an old entry with only trophies), pick the other one. Its sessions,
    GoldHEN play counts and trophies then count as one game. Likely duplicates are listed first.
    Nothing is deleted, and Settings, Data, "Merged games" undoes it.
  - **Delete this game's history.** With a confirmation. The original log is never rewritten, so a
    backup made earlier still has everything.

## Activity

- **Timeline** of play sessions (live ones too), playtime milestones (10, 25, 50, 100, 250, 500 and 1000 hours in a game), streaks, trophies
  unlocked and games installed or updated. Grouped as Today, Yesterday and Earlier.
- **Filter** by Everything, Trophies, Play sessions, Milestones, or Installs and updates.
- **Graph view (R1).** Playtime per week for the last 12 weeks.
- **Next milestones** with progress bars, and **the last 14 days by user**.

## Trophies

- **Read from the console's own trophy database** for each user, including uninstalled games.
- **Totals** of platinum, gold, silver and bronze, and trophies unlocked in a chosen period.
- **Games list** with progress and last unlock date. **Graph view (R1)**: unlocks per month for 12
  months.
- **Trophy list** per game: Cross on a game opens it. Show all, unlocked or locked. Unlock dates and
  times.
- **Hidden trophies** stay hidden until you press Cross on them, which reveals the name and description
  (press again to hide).

## Storage

- **Internal drive, extended storage or a USB drive** (exFAT, FAT32 or NTFS): size, used and free space.
- **What's using space** as a donut, pie, bar chart or stacked bar (Triangle), for the internal drive,
  the external drive or both (Square). The 14 biggest games by name, then smaller games together,
  apps and homebrew, saves, system files and free space.
- **Largest games** with their drive. Cross opens the game in the Library.
- **Not played lately.** Which installed games have not been played in 90 days (or since tracking
  began) and how much space they use.

## Export

- **To a USB drive**, in `sleepless/<date>/`:
  - `backloggd.csv`: title, platform, status, hours, first and last played
  - `howlongtobeat.csv`: title, platform, hours, status, last played
  - `playnite.json`: playtime in seconds, play count, last played
  - `backup.json` and a `raw/` copy of sleepless's own files: everything, for a restore
  - `sessions.csv`: every session with start and end times (optional)
- **Choices:** include uninstalled games, RetroArch games, homebrew and system apps.
- Exports use the profile chosen in the top right (one user, or all).
- A note explains that some sites need a third-party importer.

## Settings

- **Tracking:** per-user tracking, ignore short sessions, notification on start, game name or title ID
  in the notification, GoldHEN's older
  playtime, hide system apps, the system apps list, hide homebrew tools, the homebrew tools list.
- **Display:** console name, start tab, 24 or 12-hour clock, first day of the week, background waves,
  game covers, game region.
- **RetroArch:** include RetroArch games, runtime log status, scan again.
- **Export:** first choice of site, sessions file, folder.
- **Background tracker:** whether it is running (with its last check-in), how it starts, read the console
  again.
- **Data:** back up to USB, automatic USB backups (off, daily, weekly, every 2 weeks, monthly or every
  3 months, made when sleepless opens), restore the newest backup (your current files are kept first),
  show hidden games, undo merged games, delete one game's history, save diagnostics on start, delete all history.
- **About:** console name, system software, southbridge, IP address, MAC address, connection (wired or
  Wi-Fi network), CPU temperature, time since the console started, GoldHEN and its version, sleepless version and what
  was read.

## gowithme.club sync

- Off until you link. *Settings › gowithme.club › Link* shows a six-digit code and a QR code to enter
  at gowithme.club with your phone.
- Sends each game session (user, title ID, name, start and end) when sleepless opens and on *Sync
  now*, so PS4 play sits next to PS5, Switch, Steam and Xbox play on one profile.
- Optional: GoldHEN's older playtime per game, as the linking user's.
- Works offline: what was not sent goes next time. The key never goes into diagnostics or backups.
- Details: [GOWITHME.md](GOWITHME.md).

## Everywhere

- **Made for the TV and controller**: one clear highlight, L2/R2 for tabs, Circle to go back, OPTIONS
  to start the highlighted game.
- **Profiles:** pick one user or all users in the top right. The choice is remembered.
- **Game covers** from the console, saved so uninstalled games keep theirs. Uninstalled games with
  trophies use the trophy icon.
- **Edits are safe.** The tracker's log is only ever added to. Hides, statuses, merges and deletions are kept
  separately in `edits.txt` and applied when reading.
- **Settings are saved** and kept between starts.
- **Your time zone.** Times and dates use the time zone and summer time set on the console.
- **Diagnostics.** When starting the tracker fails, or when turned on in Settings, a full report goes to a
  USB drive.
- **Nothing leaves the console.** sleepless never connects to the internet and needs no account.

## For developers

- Plain C with the OpenOrbis toolchain and the GoldHEN plugin SDK.
- Software-rendered interface (FreeType text, anti-aliased shapes) on SDL2.
- Built and packaged by GitHub Actions on every push; tagged versions become releases.
- A desktop preview (`tools/ui_preview`) renders every screen on Linux or macOS, with example data or
  a folder copied from a console.
