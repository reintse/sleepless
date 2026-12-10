# Third-party code, files and fonts

sleepless itself is under the [MIT license](LICENSE). It includes or uses:

| What | Where | License |
|---|---|---|
| [SQLite](https://sqlite.org) 3.55.0 | `app/source/third_party/sqlite3.c`, `sqlite3.h` | Public domain |
| [stb_image](https://github.com/nothings/stb) 2.34 | `app/source/third_party/stb_image.h` | Public domain or MIT (your choice) |
| [Source Sans 3](https://github.com/adobe-fonts/source-sans) | `app/assets/fonts/SourceSans3-*.ttf` | SIL Open Font License 1.1 (`SourceSans3-OFL.md`) |
| [mononoki](https://github.com/madmalik/mononoki) | `app/assets/fonts/mononoki-*.ttf` | SIL Open Font License 1.1 (`mononoki-OFL.txt`) |
| Source Sans 3 and mononoki, web subsets | `docs/demo/fonts/*.woff2` (browser demo) | SIL Open Font License 1.1 (licence files in the same folder) |
| Game covers in the browser demo | Loaded at run time from the PlayStation Store's image server, and for the PS1, PSP and SNES classics from [libretro-thumbnails](https://github.com/libretro-thumbnails) on GitHub; not stored in this repository | Belong to the games' publishers |
| [GoldHEN Plugins SDK](https://github.com/GoldHEN/GoldHEN_Plugins_SDK) | Downloaded at build time; linked into the tracker | MIT |
| [OpenOrbis PS4 Toolchain](https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain) 0.0.1.416 | Downloaded at build time; builds the app and package | See the toolchain's own license |
| `right.sprx`, `libc.prx`, `libSceFios2.prx` | Downloaded at build time from [Apollo Save Tool](https://github.com/bucanero/apollo-ps4) (commit 83e9912) into the package | Standard files that OpenOrbis homebrew packages ship |
| SDL2, FreeType | Provided by the toolchain and the PS4 system | zlib license, FreeType license |

"PlayStation" and "PS4" are trademarks of Sony Interactive Entertainment Inc. sleepless is not
affiliated with or endorsed by Sony.
