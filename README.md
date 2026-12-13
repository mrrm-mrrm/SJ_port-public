# SJ_port

A native C + SDL port of *Spelljammer: Pirates of Realmspace* (SSI / Cybertech, 1992). The original's behaviour is documented by a functional decompilation, kept in a separate repository, which this port uses as its reference. The port is not a byte-faithful copy: it is refactored, runs natively without DOSBox, and may extend the game; every deviation from the original is a recorded design decision.

Status: **v1.0**, the Faithful Windows Port: the whole game from the title screen to the endings, natively on Windows 10 and 11 (x64), with the original's rules, pictures, texts and music. How it differs from the DOS game: [`DEVIATIONS.md`](DEVIATIONS.md).

SJ_port is an unofficial fan project and includes none of the original game's files: you need your own copy. Licence and legal notice: [`NOTICE.md`](NOTICE.md).

## Playing

1. Buy and install *Spelljammer: Pirates of Realmspace* from GOG. The port is made and tested for the GOG release.
2. Download `SJ_port-<version>-win64.zip` from the repository's Releases page and unzip it into a folder you can write to, for example `Documents\SJ_port`. Do not unzip it into the GOG game's folder.
3. Start `sjport.exe`. It finds the GOG installation by itself; if it cannot, it asks for the folder: choose the GOG folder of Spelljammer or its `GAME\SPELLJAM` folder. It remembers the choice.
4. The port saves into `SJ_port_data\` beside `sjport.exe` (below) and never changes the GOG installation. Its saves are its own: it does not load the DOS game's saves.

Alt+Enter toggles full screen; closing the window quits at once without saving. Nothing else needs installing: no DOSBox and no Visual C++ Redistributable.

## The port's folders

`sjport.exe` keeps everything it writes in one folder beside itself, `SJ_port_data\`:

| Path | What |
|---|---|
| `SJ_port_data\save\` | The save folder: your saves, each one file `NAME_save.sav` that the game lists as `NAME.GSF` (the finale's `TORIL_FN` among them), the last-save record `DEFAULT.NAM`, and their folders |
| `SJ_port_data\current\` | The current game: the files the game changes as you play |
| `SJ_port_data\installation.txt` | The installation's folder, remembered once a start has found and checked it |

- Put the port in a folder you can write to: it creates `SJ_port_data\` there.
- The first start, which is any start that finds no save folder, creates it empty. The port's saves are its own: it takes over neither the DOS game's saves nor its last-save record, and its saves are not made for the DOS game to load.
- The current game starts from the installation's files at the first start, and again at any start that finds none.
- The port never changes the original game's files: it reads the installation and writes only into `SJ_port_data\`.

## Third-party libraries

Beside `sjport.exe` ship two libraries:

| File | Library | Licence | Source |
|---|---|---|---|
| `SDL3.dll` | SDL3 3.4.18 | zlib | the release archive the build fetches (`libsdl-org/SDL`, tag `release-3.4.18`) |
| `nukedopl3.dll`, with its licence text as `nukedopl3-LICENSE.txt` | Nuked-OPL3 1.8, the OPL3 emulator that plays the music | LGPL-2.1-or-later | [`third_party/nuked-opl3/`](third_party/nuked-opl3/): upstream's files unchanged (`https://github.com/nukeykt/Nuked-OPL3`, commit `765ec96`) and the build file that makes the DLL |

`nukedopl3.dll` can be replaced by one rebuilt from that source, or from a changed one. The tests' `utest.h` (Unlicense, [`third_party/utest/`](third_party/utest/)) does not ship.

## Building from source

From an "x64 Native Tools Command Prompt for VS 2019" (or later) at the repository root, with CMake 3.25 or later and Ninja on the PATH:

```
cmake --workflow --preset msvc-release
```

configures, builds and runs the tests; the program and its DLLs land in `build\msvc-release\bin\`. The tests that need the game's files read the folder named by `SJPORT_GAME_DIR` (a copy of your `GAME\SPELLJAM` folder) and are skipped without it. Contributing: [`CONTRIBUTING.md`](CONTRIBUTING.md).

## Licence

SJ_port's own code and documents are released under CC0 1.0 Universal ([`LICENSE`](LICENSE)); the original game and the bundled libraries are not, and keep their owners' rights and licences ([`NOTICE.md`](NOTICE.md), §Third-party libraries above).
