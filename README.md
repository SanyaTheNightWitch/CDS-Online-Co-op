# CDS Online Co-op

**Play the campaign of *Conflict: Desert Storm* (2002) online with a friend, each on your own PC or Steam Deck.**

Version 0.1 beta. This is an unfinished, unofficial fan mod. Expect bugs.

This is networked co-op with Steam invites. It is not split screen and not a local co-op mod: every player has their own
full screen, their own two soldiers and their own menus.

## What you need
- Your own copy of Conflict: Desert Storm, the **Steam version**. No game files are included here.
- For co-op, two people who both own the game and have the same version of this mod.

### Tested on
| System | State |
|---|---|
| Windows 11 | Tested |
| Steam Deck (SteamOS) | Tested |
| Other Linux systems | Not tested. Feel free to try, but there is no guarantee and no support. If yours needs changes, fork this repository and make your own build |

## Install
1. Download `CDS-Online-Co-op-0.1-beta.zip` from **Releases** and unzip it.
2. Windows: close the game, run `DesertStormModSetup.exe`, press **Install**. Windows may warn that the program isn't signed.
   Steam Deck: in desktop mode, double-click **Install on Steam Deck**.
3. Start the game from Steam as usual.

The same program removes the mod again and puts the game back to how it was.

## Play together
1. One player: **MULTIPLAYER > ONLINE CO-OP > HOST A GAME**, pick a mission, choose a friend on the **INVITE** row, press Enter.
2. The other accepts the invite in Steam's chat, best while in the game's main menu.
3. The host presses **START THE GAME**.

Joining by address also works. Keys, controller layout, tanks, sandbox and known problems are in [INSTRUCTIONS.md](INSTRUCTIONS.md).

## What it does
**Online co-op**
- The 15 campaign missions for two players, two soldiers each, with Windows and Steam Deck together
- Steam invites, or joining by address
- Shared briefing, cutscenes, pause and objectives map; each player has their own menu, trainer and loadout
- Both games are compared all the time and put back in step if they ever differ

**Vehicles and sandbox** (alone or in co-op)
- Call tanks, Humvees and other vehicles into any mission
- Drive tanks alone, with the mouse or stick aiming the turret
- Free camera, and a sandbox to place soldiers and vehicles
- Wider weapon choice, before and during a mission

**From DesertStormFix, which this is built on**
- Widescreen, sharper HUD and text, right game speed at high frame rates
- Modern controller support, local split screen, versus, custom missions

## Two downloads
| | For | Difference |
|---|---|---|
| `CDS-Online-Co-op-0.1-beta.zip` | Players | No test tools. Keeps a log, with crashes and hitches |
| `CDS-Online-Co-op-0.1-beta-debug.zip` | Testers and modders | Adds TEST ON THIS PC (two windows on one PC), the DEVELOPER page and a longer log |

The two can play with each other.

## Advanced: start options
Set them in Steam: right-click the game > Properties > General > Launch Options.

| Option | What it does |
|---|---|
| `+testcoop` | Adds **TEST ON THIS PC** to the ONLINE CO-OP page of the normal version. It starts a second copy of the game as player 2, over the same network code two PCs use. Set the display mode to windowed or borderless first; F10 switches windows |
| `+join <address>` | Joins the host at that address once the main menu is up |

More on the two-window test is in [INSTRUCTIONS.md](INSTRUCTIONS.md#12-advanced).

## Reporting a problem
Open an issue with the mission, what happened, and `DesertStormFix.log` from the game folder (for co-op, from both PCs). The mod
sends no reports by itself. The log can hold Steam names and network addresses, so look through it before you post it in public.

## Source and building
[BUILD.md](BUILD.md) explains how to build everything. Fork it if you want to take it somewhere else.

## Credits and licence
Built on **DesertStormFix** and **PivotalModKit** by [eSKylezZ](https://github.com/eSKylezZ). Controller pictures by
[Zacksly](https://zacksly.itch.io) (CC BY 3.0, changed). Button icons by [Kenney](https://www.kenney.nl) (CC0). dgVoodoo 2 by
[Dege](http://dege.fw.hu/dgVoodoo2/). Everyone and every licence: [CREDITS.md](CREDITS.md).

The mod's own code is under the [MIT licence](LICENSE). Conflict: Desert Storm belongs to its owners. This project is not
affiliated with or endorsed by them, or by Valve.
