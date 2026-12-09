# Changelog

## 1.02 (test)

- **Sync to gowithme.club** (*Settings › gowithme.club*): link the console with a six-digit code or
  QR code, then your sessions go to your gowithme.club profile each time sleepless opens, next to
  PS5, Switch, Steam and Xbox play. GoldHEN's older playtime can go too. Off until you link. See
  [docs/GOWITHME.md](docs/GOWITHME.md).
- The gowithme.club key is never copied into diagnostics or backups.

## 1.01 (test)

- Times and dates follow the console's own time zone and summer time setting (Settings, Date and
  Time on the PS4). 1.0 showed UTC, which was hours off for most people.
- Settings, About shows the GoldHEN version when it can be read from the GoldHEN payload that PPPwn
  keeps in `/data/GoldHEN/payloads/goldhen.bin`.
- The diagnostics report lists the GoldHEN version and the time zone offset, and copies each game's
  trophy files, to find trophies the trophy database leaves out.

## 1.0

The first public release. Everything from the test builds below, tested on a PS4 with GoldHEN.
See [docs/FEATURES.md](docs/FEATURES.md) for the full list.

## 0.19 (test, last before 1.0)

- Fixed: *Start game* could shut the console down. It sent the system launch settings in the wrong
  layout; it now uses the same layout as other open source launchers, for the user holding the
  controller.
- OPTIONS starts the highlighted game on every list of games (Library, Activity, Trophies, Storage,
  Settings app lists), with a button hint.
- *Merge a duplicate into this game* in game options: two entries of one game become one (sessions,
  GoldHEN counts, trophies). Undo in *Settings › Data › Merged games*.
- Game details show the region from the content ID (*Settings › Display › Show game region*).
- *Name in the notification*: the game's name (new default) or its title ID.
- *Automatic USB backups*: off, daily, weekly, every 2 weeks, monthly or every 3 months, made when
  sleepless opens.
- Backups also hold `content_ids.txt`. Settings notes that would be off screen show as a message instead.

## 0.18 (test, release candidate for 1.0)

- Storage: the Internal / External / Both drives switch works with a USB drive as the external drive.
- Trophies: Cross on a hidden trophy reveals its name and description (Cross again hides it).
- Covers are saved in `/data/sleepless/covers`, so games keep their cover after an uninstall.
- The tracker starts on the first open after every restart. Before, a log left from the last session
  made sleepless skip a start to collect it, so it often had to be opened twice.
- Diagnostics go to the USB drive only when starting the tracker failed, or when
  *Settings › Data › Save diagnostics on start* is on.
- New setting: *Notify when tracking starts*.
- No more "test build is starting" notification.
- Builds upload the `.pkg` on its own (not zipped) and the unpacked package files; tagged versions
  become GitHub releases.
- New README, user guide, feature list, how-it-works, building and troubleshooting docs. MIT license.

## 0.17 (test)

- *Show GoldHEN's older playtime* switch.
- Editable *System apps* and *Homebrew tools* lists with separate hide switches; *Type* in game options.
- Game covers instead of initials. Notifications use the sleepless icon.
- Play calendar: whole-calendar focus first, Cross to pick days.
- Uninstalled games with only trophies show in the Library.
- External drive: empty mount points ignored; plain USB drives (exFAT, FAT32, NTFS) shown.
- Storage: 14 games by name, "N smaller games" for the rest, 8 largest games.
- About: southbridge, IP, MAC, connection, CPU temperature, uptime.
- Export: note about third-party importers.

## 0.16 (test)

- Every tab shows real data from the console: the tracker's sessions, GoldHEN stats, installed apps,
  add-ons, trophies, saves, patches, cheats, RetroArch logs and drives.
- Trophies: *Select game* opens the trophy list.
- Game options work: start game, status, fix playtime, hide, delete history.
- Export to USB (Backloggd, HowLongToBeat, Playnite, full backup, sessions), backup and restore.
- Settings are saved.

## 0.15 (test)

- One clear highlight style; play calendar day view.

## 0.14 (test)

- The full six-tab interface (Library, Activity, Trophies, Storage, Export, Settings) on example data.

## 0.01 to 0.13 (tests)

- The tracker plugin and the work to load it on firmware 13.02, where GoldHEN's plugin loader did not
  run: loading into the home screen process, a canary check, loading from the system partition, never
  retrying a load that restarted the console, power-cut recovery and USB diagnostics.
