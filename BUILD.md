# Building the four-player test of CDS Online Co-op

Just want to play? Take the ready-made release from [Releases](https://github.com/SanyaTheNightWitch/CDS-Online-Co-op/releases); that is the recommended way and you need none of this.
Nothing here is from the game.

## Short version
1. Install [Git](https://git-scm.com) and [Visual Studio](https://visualstudio.microsoft.com) 2022 or newer with "Desktop development with C++".
2. Get the source (Code > Download ZIP, or `git clone`).
3. In a Developer PowerShell, in the `plugin` folder:

       cmake -S . -B build-clean -A Win32 -DDS_CLEAN=ON
       cmake --build build-clean --config RelWithDebInfo

4. Install the mod with the setup program from Releases, then copy `build-clean/RelWithDebInfo/dinput8.dll` over the one in the game folder.
   On a Steam Deck that file is called `dsfix32.dll`.

The setup program has already put `steam_api.dll` and dgVoodoo in place, so you need neither for this. You only need to download them to
pack a whole release yourself; see the end of this page. Everybody you play with needs the same build.

## What is where
| Folder | What it is |
|---|---|
| `plugin/` | C++ source of `dinput8.dll`: online co-op, tanks, HUD, loadouts, sandbox. Based on DesertStormFix |
| `Mods/` | The finished mission mods as installed. The `.lua` files can be edited directly |
| `spawner/` | Scripts that generate `Mods/` |
| `installer/` | Source of the setup programs, the player texts and the script that packs a release |

Online co-op is in `plugin/src/features/`: `netlink.cpp` (connection, same frame on both PCs), `netlobby.cpp` (menu), `steam.cpp`
(lobby, invites, packets), `netprobe.cpp` and `netsame.cpp` (keep both games identical), `netmend.cpp` (puts a differing game back in
step), `netjoin.cpp` and `blind.cpp` (joining a running game), `netdiag.cpp` (what the log needs then), `followers.cpp` (orders, damage), `splitscreen.cpp` (views and HUD).

## The plugin
Needs Visual Studio 2022 or newer, or its Build Tools, with the C++ workload. In `plugin/`:

    cmake -S . -B build-clean -A Win32 -DDS_CLEAN=ON
    cmake --build build-clean --config RelWithDebInfo

That is the clean version. For the debug version:

    cmake -S . -B build -A Win32
    cmake --build build --config RelWithDebInfo

`DS_CLEAN` keeps the log with its crash and hitch reports and leaves out what only tests need: the DEVELOPER page, the `DS_...`
environment variables (`src/core/env.h`) and everything under `#ifndef DS_DIST`. TEST ON THIS PC stays, hidden behind `+testcoop`.
After changing a `.h` file, add `--clean-first` to the second command: a normal rebuild can miss it.

To try your build, install the mod with the setup program, then replace `dinput8.dll` in the game folder. Online co-op only joins two
plugins made from the same source with the same compiler version, and the same files in `Mods/`: give everybody you play with your build. The
clean and the debug version of one source play together. If you publish your own version, change `kVersion` in `netlobby.cpp` too.

## The mission mods (only if you change `spawner/`)
Needs Git Bash, Python, [PivotalModKit](https://github.com/eSKylezZ/PivotalModKit) and your own game's level archives extracted with
it, one folder per level:

    bash spawner/build_all.sh <PivotalModKit> <extracted archives> <game folder> <new output folder>

## A release
Needs Git Bash, Python, PivotalModKit and an unzipped [dgVoodoo 2](http://dege.fw.hu/dgVoodoo2/) download. Build both versions first:

    EDITION=clean VER=0.3.3-test bash installer/build_release.sh plugin <PivotalModKit> Mods <dgVoodoo folder>
    EDITION=debug VER=0.3.3-test bash installer/build_release.sh plugin <PivotalModKit> Mods <dgVoodoo folder>

For Steam invites and the Steam Deck files, put `STEAM_API=<path of steam_api.dll>` in front. That file is Valve's: get the Steamworks
SDK from partner.steamgames.com and take the one in `sdk/redistributable_bin`. Without it everything but the invites works.
