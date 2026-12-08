# Troubleshooting

[Back to the README](../README.md)

## Common questions

**Do I need the `sleepless_tracker.prx` file?**
No. The tracker is inside the `.pkg`. Install the `.pkg` and nothing else. Do not add the tracker to
GoldHEN's `plugins.ini`; sleepless loads it itself.

**Do I have to open sleepless every time?**
Once after each restart or full power-off, after GoldHEN is running. Rest mode keeps the tracker
running.

**A game shows time I didn't play.**
Open the game's options (Triangle), choose *Fix playtime* and remove the session. The most common cause
is a game left suspended in rest mode.

**A game has an ID like CUSA11585 instead of a name.**
It was uninstalled before sleepless saw it, and the console no longer has its name. Its GoldHEN
playtime still counts.

**The same game shows twice.**
An uninstalled game can show once from GoldHEN's play count (by title ID) and once from its trophies
(by trophy set), because the console keeps no link between the two after an uninstall.

**Some apps are in the wrong filter.**
Change them with *Type* in the game's options, or in *Settings › Tracking › System apps list /
Homebrew tools list*.

**A cover shows initials.**
The game had no cover on the console when sleepless last read it (for example, uninstalled before
sleepless 0.18). Covers are saved from now on, so newly uninstalled games keep theirs.

**The Backloggd / HowLongToBeat / Playnite file won't import.**
These sites and apps may not take these files directly. Use a third-party importer tool, a script, or
a Playnite extension that reads CSV or JSON.

## Messages when sleepless starts

| Message | What it means | What to do |
|---|---|---|
| sleepless is tracking your games until the next restart | All good | Nothing |
| sleepless is already tracking since this restart | It was already started | Nothing |
| sleepless could not get file access from GoldHEN | GoldHEN isn't running | Start GoldHEN, then open sleepless again |
| Tracker loaded but did not report in | It loaded but has not checked in yet | Open sleepless again in a minute; if it repeats, send a report |
| The home screen would not load the canary | GoldHEN could not load plugins into the home screen | Update GoldHEN; send a report |
| The tracker could not be placed on the system partition | The system partition could not be written | Restart, jailbreak again, and retry |
| The last arming attempt restarted the PS4 | The console restarted while the tracker was loading | sleepless won't retry by itself; send a report |

## Sending a report

1. *Settings › Data › Save diagnostics on start*: turn it on.
2. Plug in a USB drive (exFAT or FAT32), then close and reopen sleepless.
3. Attach `sleepless-diagnostics/report.txt` and `sleepless-diagnostics/data_read.txt` from the drive
   to a [GitHub issue](../../../issues).
4. Turn the setting off again.

The report lists file paths, title IDs, sizes and what was read. It also holds copies of the console's
app and trophy databases in that folder, which name your games and PS4 user names; share only what you
are comfortable with.

## Known limits

- **A suspended game keeps counting.** The tracker sees a game as running until its process closes, so a
  game left suspended in rest mode counts that time. Close games before rest mode, or remove the session
  with *Fix playtime*.
- **The tracker stops at a restart.** Open sleepless once after each restart.
- **GoldHEN's count is per console.** Time from before sleepless shows under *All users*, or under the
  user when the console has only one.
- **Serial number and model name** are not shown in *About*; there is no safe way to read them.
- **RetroArch** needs its runtime logs turned on to show playtime.
