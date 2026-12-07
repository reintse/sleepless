# sleepless
a janky wip PS4 playtime tracker 



# Sleepless

A playtime and library tracker for jailbroken PS4 consoles running GoldHEN.
Sleepless records every game you launch, including PS1, PS2 and PSP classics and RetroArch,
and keeps that history even after a game is uninstalled.

Status: **test build 0.01**. This build has no screens yet. It proves that tracking works on a
real console and collects the information needed to build the real app.

## What test build 0.01 does

When you open the Sleepless app it:

1. **Installs the tracker plugin.** Copies `sleepless_tracker.prx` to `/data/GoldHEN/plugins/` and
   adds it under `[default]` in `/data/GoldHEN/plugins.ini`. The original `plugins.ini` is backed up
   once to `/data/sleepless/backup/plugins.ini.original`.
2. **Saves diagnostics to a USB drive**, if one is plugged in, in a `Sleepless-diagnostics` folder:
   folder listings, the system's app databases, trophy databases, RetroArch play logs, GoldHEN's
   plugin config and the tracker's log. Nothing is sent anywhere.
3. **Reports with notifications** and a `report.txt`. Then it stays open; close it with the PS button.

The tracker plugin then runs with every game. In this test build it shows a
"Sleepless is tracking CUSAxxxxx" notification when a game starts. It writes:

- `/data/sleepless/sessions.log`: one `START` line per launch and an `END` line on clean exit
- `/data/sleepless/live/<TITLEID>.txt`: a heartbeat updated every 30 seconds, so a session still
  has an end time if the game crashes or the power goes out

## Installing a test build

1. Open the latest run under **Actions → Build Sleepless** and download the artifact.
2. Unzip it and copy `Sleepless-test-xxxxxxxx.pkg` to the root of a USB drive (exFAT or FAT32).
3. On the PS4, make sure **plugins are enabled** in the GoldHEN menu, then install the package with
   GoldHEN's package installer.
4. Open Sleepless once with the USB drive plugged in, wait for the "Done" notification, and close it.
5. Start any game. You should see "Sleepless is tracking …".

## Removing the tracker

Copy `/data/sleepless/backup/plugins.ini.original` back over `/data/GoldHEN/plugins.ini`,
or delete the `sleepless_tracker.prx` line from `plugins.ini`.

## Building

GitHub Actions builds everything on each push (see `.github/workflows/build.yml`). To build
locally on Linux you need the OpenOrbis PS4 toolchain (`OO_PS4_TOOLCHAIN`), the GoldHEN Plugin SDK
(`GOLDHEN_SDK`), clang, lld and llvm, then follow the same steps as the workflow.

## Layout

- `plugin/`: the GoldHEN tracker plugin (C)
- `app/`: the Sleepless app package (C)
- `tools/`: build helpers (icon generator)

## Credits

- [OpenOrbis PS4 Toolchain](https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain)
- [GoldHEN Plugin SDK](https://github.com/GoldHEN/GoldHEN_Plugins_SDK) (MIT); the GoldHEN syscall
  helper in `app/source/main.c` is adapted from it
- Build setup modelled on [GoldHEN Plugins Repository](https://github.com/GoldHEN/GoldHEN_Plugins_Repository)
  and [Apollo Save Tool](https://github.com/bucanero/apollo-ps4)
