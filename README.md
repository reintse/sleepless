# sleepless
a janky wip PS4 playtime tracker 



# sleepless

A playtime and library tracker for jailbroken PS4 consoles running GoldHEN.
sleepless records every game you launch, including PS1, PS2 and PSP classics and RetroArch,
and keeps that history even after a game is uninstalled.

Status: **test build 0.01**. This build has no screens yet. It proves that tracking works on a
real console and collects the information needed to build the real app.

## What the current test build does

GoldHEN's plugin loader does not run on every setup (it never ran on firmware 13.02 with
GoldHEN v2.4b18.14), so since test 0.05 sleepless does not rely on it.

When you open the sleepless app it:

1. **Cleans up after earlier test builds.** Removes the tracker line it once added to
   `/data/GoldHEN/plugins.ini` and the tracker copies in `/data/GoldHEN/plugins/` and `/data/self/`.
   GoldHEN's plugin loader never ran on 13.02 with v2.4b18.14, so sleepless no longer uses it.
   If the console restarted while a game was running, it also closes that session in the log
   at its last heartbeat.
2. **Arms the tracker.** The PS4 only loads code into the home screen from trusted places that stay
   mounted, so sleepless copies the tracker to `/system/sleepless/` (like Itemzflow keeps its daemon
   in `/system/vsh/app/ITEM00002`) and sets the system partition back to read-only. It then asks
   GoldHEN to load the tracker into the PS4 home screen process (`SceShellCore`). From there it
   checks every 10 seconds which games are running and logs them. This lasts until the next
   restart, so open sleepless once after each boot (after WebKitty and GoldHEN). Opening it again
   while armed does nothing.
3. **Saves diagnostics to a USB drive**, if one is plugged in, in a `sleepless-diagnostics` folder:
   folder listings, the system's app databases, trophy databases, RetroArch play logs, GoldHEN's
   plugin config and the tracker's log. Nothing is sent anywhere.
4. **Reports with notifications** and a `report.txt`. Then it stays open; close it with the PS button.

In test builds the tracker shows a "sleepless is tracking CUSAxxxxx" notification when a game
starts. It writes:

- `/data/sleepless/sessions.log`: one `START` line per launch and an `END` line when the game closes
  (`END|…|recovered` when the session was cut short and closed at its last heartbeat)
- `/data/sleepless/live/<TITLEID>.txt`: a heartbeat updated every 30 seconds, so a session still
  has an end time if the console loses power
- `/data/sleepless/plugin_trace.log`: a step-by-step debug log

A game suspended in the background still counts as running for now.

## The interface

After setting up the tracker the app opens its interface on the Library tab. All six tabs from the
design mockup work: Library, Activity, Trophies, Storage, Export and Settings. For now they show the
mockup's example data (users Ville and Guest-2); reading the tracker's `sessions.log` comes next.

| Button | What it does |
| --- | --- |
| D-pad or left stick | Move between controls |
| Cross | Press, pick or switch what is highlighted |
| Circle | Close a popup or menu, or go back up to the tab bar |
| L2 / R2 | Previous / next tab |
| R1 | Switch between list and graph (Library, Activity, Trophies) |
| Triangle | Game options (Library), next chart (Storage), export (Export) |
| Square | Next drive (Storage) |

Settings that change the interface (background waves, game icons, 12 or 24 hour clock, hide system
apps) take effect straight away. Settings are not saved yet, and the action buttons (back up,
restore, delete, scan, reinstall, import font) and the Export button only show what they will do.

## Installing a test build

1. Open the latest run under **Actions → Build sleepless** and download the artifact.
2. Unzip it and copy `sleepless-<version>-test-xxxxxxxx.pkg` to the root of a USB drive (exFAT or FAT32).
3. Install the package with GoldHEN's package installer.
4. Open sleepless with the USB drive plugged in, wait for the "Done" notification, and close it.
5. Start any game. You should see "sleepless is tracking …".

## Removing the tracker

Restart the PS4 (the tracker is gone until sleepless is opened again). To remove the files, delete
`/system/sleepless` (with an FTP client that can write to the system partition) and copy
`/data/sleepless/backup/plugins.ini.original` back over `/data/GoldHEN/plugins.ini`, or delete the
`sleepless_tracker.prx` line from `plugins.ini`.

## Building

GitHub Actions builds everything on each push (see `.github/workflows/build.yml`). To build
locally on Linux you need the OpenOrbis PS4 toolchain (`OO_PS4_TOOLCHAIN`), the GoldHEN Plugin SDK
(`GOLDHEN_SDK`), clang, lld and llvm, then follow the same steps as the workflow.

## Layout

- `plugin/`: the GoldHEN tracker plugin (C)
- `app/`: the sleepless app package (C)
  - `app/source/ui/`: the screens, drawn in software into a 1920 x 1080 canvas (anti-aliased
    shapes in `canvas.c`, FreeType text in `font.c`, colours and sizes from the mockup in `theme.h`)
  - `app/source/ui_main.c`: opens the SDL2 window, reads the controller and shows the canvas
- `tools/`: build helpers (icon generator)
- `tools/ui_preview/`: draws a screen on a desktop computer and saves it as an image, to check
  layout without a console (`make -C tools/ui_preview && tools/ui_preview/preview out.ppm r2 down x`
  draws the screen after pressing R2, down and Cross; needs FreeType)

## Credits

- [OpenOrbis PS4 Toolchain](https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain)
- [GoldHEN Plugin SDK](https://github.com/GoldHEN/GoldHEN_Plugins_SDK) (MIT); the GoldHEN syscall
  helper in `app/source/main.c` is adapted from it
- [Source Sans 3](https://github.com/adobe-fonts/source-sans) by Adobe, the interface font (SIL Open
  Font License 1.1, see `app/assets/fonts/SourceSans3-OFL.md`)
- [mononoki](https://github.com/madmalik/mononoki) by Matthias Tellen, the logo and file name font (SIL Open Font
  License 1.1, see `app/assets/fonts/mononoki-OFL.txt`)
- Build setup modelled on [GoldHEN Plugins Repository](https://github.com/GoldHEN/GoldHEN_Plugins_Repository)
  and [Apollo Save Tool](https://github.com/bucanero/apollo-ps4)
