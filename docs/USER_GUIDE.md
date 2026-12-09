# User guide

[Back to the README](../README.md) · [All features](FEATURES.md) · [Troubleshooting](TROUBLESHOOTING.md)

## 1. Install

1. Jailbreak the PS4 and start GoldHEN as usual.
2. Download `sleepless-<version>.pkg` from the [releases page](../../../releases/latest).
3. Install it with GoldHEN's Package Installer (or any package installer you use).
4. Open **sleepless** from the home screen.

The first start takes a few seconds longer: sleepless reads your games, trophies and covers and saves
a copy of each cover.

## 2. Start tracking after every restart

When sleepless opens it starts the background tracker and shows *"sleepless is tracking your games until
the next restart"*. You can close sleepless with the PS button; the tracker keeps going.

The tracker stops when the console restarts or turns off completely. **Open sleepless once after each
restart**, after GoldHEN is running. Rest mode does not stop it.

Settings › Background tracker shows whether it is running right now.

## 3. Moving around

| Button | What it does |
|---|---|
| L2 / R2 | Previous / next tab |
| D-pad | Move the highlight |
| Cross | Select, open, change |
| Circle | Back (up to the tab bar, or out of a panel) |
| Triangle | Game options in the Library; change chart in Storage |
| Square | Change drive in Storage |
| R1 | List or graph (Library, Activity, Trophies) |
| OPTIONS | Start the highlighted game (on any list of games) |

The bright ring is always where you are. A dimmer outline shows the selected item when the ring is
somewhere else.

**Profiles.** The name in the top right is whose play you are looking at. Pick a user, or All users.
With "Track each user separately" off, only All users is offered.

## 4. Library

![Library](images/library.png)

- **Tiles** along the top: total playtime, playtime in a period (Cross on *Details* to pick 7 days to
  a year), sessions or games played (Cross to switch), current or longest streak (Cross to switch).
- **Play calendar.** Move onto it and it lights up as a whole. Press **Cross** to move between days;
  the right side then shows that day's sessions with times. Press **Circle** when done.

  ![A day in the calendar](images/calendar-day.png)

- **Game list.** Storage filter, sort order, *Hide system apps* and *Hide tools*. Moving through the
  list shows each game's details on the right, including its title ID and region (from the game's
  content ID: Europe, US and Americas, Japan, Asia, Korea or homebrew; turn off in Settings › Display). R1 shows the most played games as a graph.
- **Game options** (Triangle, or Cross on a game):

  ![Game options](images/game-options.png)

  | Option | What it does |
  |---|---|
  | Start game | Starts the game. OPTIONS on a highlighted game does the same, on every tab |
  | Status | Playing, Completed, Shelved, Abandoned, Backlog or not set. Used by the Backloggd export |
  | Type | Game, Homebrew tool or System app: which filter it belongs to |
  | Fix playtime | Lists the game's sessions; pick one that ran by mistake and confirm to remove it |
  | Hide from Library | Hides the game. It still counts in totals. Show it again in Settings › Data |
  | Merge a duplicate into this game | For a game listed twice (disc and digital, two regions, or an old trophy-only entry). Pick the other entry and confirm: its sessions, GoldHEN play counts and trophies count as this game from then on. Likely duplicates are listed first. If you pick an installed copy while on an uninstalled entry, the installed one is kept as the game. Undo in Settings › Data › Merged games |
  | Delete this game's history | Removes all its tracked sessions (for this profile), after you confirm |

## 5. Activity

![Activity](images/activity.png)

A timeline of what happened: play sessions (including games running now), hour milestones, streaks,
trophies, installs and updates. *Show* picks one kind. R1 shows playtime per week for 12 weeks. On the
right are your next milestones and the last 14 days for each user. Cross on an event opens its game.

## 6. Trophies

![Trophies](images/trophies.png)

Totals by grade at the top. Pick a game on the left and press **Cross** (or Right) to move into its
trophy list; **Circle** (or Left) goes back. *Show* filters all, unlocked or locked trophies.

Hidden trophies show as *Hidden trophy* until you press **Cross** on one. Press Cross again to hide it.

## 7. Storage

![Storage](images/storage.png)

The cards at the top show the internal drive, the external drive (PS4 extended storage, or else a plain
USB drive), the biggest game and the number of games installed.

*What's using space* breaks a drive down. **Triangle** changes the chart (donut, pie, bars, stacked bar).
**Square** changes the drive (internal, external, both). *Largest games* lists the 8 biggest; Cross opens
one in the Library.

## 8. Export

![Export](images/export.png)

1. Plug in a USB drive (exFAT or FAT32).
2. Tick what to export: Backloggd, HowLongToBeat, Playnite, and/or a full backup.
3. Choose what to include: uninstalled games, RetroArch games, homebrew and system apps, every session.
4. Press **Export**. Files go to `sleepless/<date>/` on the drive.

The export uses the profile chosen in the top right. These sites may not import the files directly;
you may need a third-party importer tool, script or Playnite extension.

## 9. Settings

![Settings](images/settings.png)

| Section | Settings |
|---|---|
| Tracking | Track each user separately · Ignore short sessions · Notify when tracking starts · Name in the notification (game name or title ID) · Show GoldHEN's older playtime · Hide system apps · System apps list · Hide homebrew tools · Homebrew tools list |
| Display | Console name · Start on · Time format · Weeks start on · Background waves · Game icons · Show game region |
| RetroArch | Include RetroArch games · Runtime logs · Scan now |
| Export | First choice · Include every play session · Folder on the USB drive |
| Background tracker | Status · How it starts · Read the console again |
| Data | Back up to USB · Automatic USB backups · Restore from USB · Hidden games · Merged games · Delete one game's history · Save diagnostics on start · Delete all history |
| gowithme.club | Status · Link this PS4 (code and QR code) · Sync now · Sync when sleepless opens · Include GoldHEN's older playtime · What is sent · Unlink this PS4 |
| About | Console name · System software · Southbridge · IP address · MAC address · Connection · CPU temperature · Time since the console started · Homebrew enabler · sleepless version |

**The system apps and homebrew tools lists.** Ticked titles are hidden by the matching *Hide* switch
and left out of exports. sleepless guesses at first: stock apps are system apps, and homebrew such as
Apollo Save Tool, PS4-Xplorer or Itemzflow are tools. Press Cross on any title to add or remove it.
When you install a new tool, add it here or with *Type* in the Library.

**gowithme.club.** Press *Link*, then scan the QR code with your phone or type the code at
gowithme.club/ps5. After that your sessions go to your gowithme.club profile each time sleepless
opens. See [GOWITHME.md](GOWITHME.md).

**RetroArch.** In RetroArch, turn on *Settings › Saving › Save Runtime Log (Per Core)* so it records
how long you play each game. sleepless reads those logs.

## 10. Back up and restore

*Settings › Data › Back up to USB* copies sleepless's own files (`sessions.log`, `edits.txt`,
`titles.txt`, `content_ids.txt`, `settings.txt`) to `sleepless/<date>-backup/raw` on the USB drive. A
full export does the same.

**Automatic backups.** *Settings › Data › Automatic USB backups* makes the same backup by itself:
daily, weekly, every 2 weeks, monthly (every 30 days) or every 3 months (every 91 days). It happens
when you open sleepless and the time has come, so keep a USB drive plugged in. If no drive is there, a
message says a backup is due, and it is made the next time sleepless opens with a drive. The row shows
the date of the last backup.

*Restore from USB* finds the newest backup on the drive and puts it back. The files that were there
before are kept in `/data/sleepless/backup/before-restore-<time>/` first, so a restore can be undone.

## 11. Removing sleepless

1. Delete the app from the home screen.
2. Optional: delete `/data/sleepless/` with an FTP client or file manager to remove its history, and
   `/system/sleepless/` (the tracker files) with a file manager that can write to the system partition.
   The tracker is never loaded again once the app is gone, so leaving them does no harm.
