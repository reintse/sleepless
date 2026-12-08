# Building sleepless

[Back to the README](../README.md)

## The easy way: GitHub Actions

Every push builds the package with `.github/workflows/build.yml`. Fork the repository, push, and
download the result from the run's *Artifacts*:

- `sleepless-<version>-test-<commit>.pkg`: the package
- `sleepless-<version>-test-<commit>-unpacked.zip`: the same files unpacked

Pushing a tag that starts with `v` (for example `v1.0`) also publishes a GitHub release named
`sleepless-<version>.pkg`. If `docs/releases/<tag>.md` exists it becomes the release notes.

## On your own computer (Linux)

You need `clang`, `lld`, `llvm`, `make`, `python3` with Pillow, `curl` and `git`.

```sh
# 1. The OpenOrbis toolchain (the release Apollo Save Tool uses)
curl -sL https://github.com/illusion0001/OpenOrbis-PS4-Toolchain/releases/download/0.0.1.416/toolchain.tar.gz | tar xz
export OO_PS4_TOOLCHAIN=$PWD/OpenOrbis/PS4Toolchain

# 2. The GoldHEN plugin SDK
git clone https://github.com/GoldHEN/GoldHEN_Plugins_SDK deps/GoldHEN_SDK
export GOLDHEN_SDK=$PWD/deps/GoldHEN_SDK
make -C "$GOLDHEN_SDK"

# 3. The tracker and the canary
make -C plugin
make -C canary

# 4. Files the package needs
mkdir -p app/assets/misc app/sce_sys/about app/sce_module
cp plugin/bin/sleepless_tracker.prx canary/bin/sleepless_canary.prx app/assets/misc/
python3 tools/make_icon.py app/sce_sys/icon0.png
A=https://raw.githubusercontent.com/bucanero/apollo-ps4/83e9912b31fa06ad59cbc24dd17ba31e06cb406d
curl -sSfL $A/sce_sys/about/right.sprx -o app/sce_sys/about/right.sprx
curl -sSfL $A/sce_module/libc.prx -o app/sce_module/libc.prx
curl -sSfL $A/sce_module/libSceFios2.prx -o app/sce_module/libSceFios2.prx

# 5. The app and the package
make -C app
ls app/*.pkg
```

The version is `VERSION` in `app/Makefile` (`01.00` is 1.0) and `SL_VERSION` in
`app/source/main.c`.

## Desktop preview of the screens

`tools/ui_preview` builds the interface for Linux or macOS and saves a screenshot, so you can work on
the screens without a PS4. It needs a C compiler and FreeType (`libfreetype-dev` on Debian/Ubuntu,
`brew install freetype` on macOS).

```sh
make -C tools/ui_preview
# Buttons are pressed in order: up down left right x o tri sq l1 r1 l2 r2 options
tools/ui_preview/preview library.ppm
tools/ui_preview/preview trophies.ppm r2 r2 down x
```

Without settings it shows example data. To see a real console, copy its files into a folder laid out
like the console (`system_data/priv/mms/app.db`, `user/home/<id>/trophy/db/trophy_local.db`,
`data/GoldHEN/stats/*.ini`, `data/sleepless/sessions.log`, …) and point the preview at it:

```sh
SL_ROOT=/path/to/console-copy SL_LOG=1 tools/ui_preview/preview out.ppm
```

`SL_LOG=1` prints what was read. A `preview.txt` in that folder can stand in for what only a
console can answer, one per line:

```
user|1bb325a1|Name
initial|1bb325a1
console|My PS4
firmware|13.02
ip|192.168.1.20
mac|70:9E:29:00:00:00
connection|Wi-Fi (Home)
southbridge|Belize B0 (0x20200)
temp|52
uptime|3600
drive|/user|1000000000000|300000000000|ufs
drive|/mnt/usb0|2000000000000|1200000000000|exfatfs
```

## Layout of the repository

```
app/            the PS4 app (source/, assets/fonts, Makefile)
plugin/         the tracker (GoldHEN plugin)
canary/         the plugin-loading check
tools/          make_icon.py (the app icon), ui_preview (desktop preview)
docs/           this documentation and its screenshots
```
