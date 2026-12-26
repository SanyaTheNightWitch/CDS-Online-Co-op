# CDS Online Co-op

[![Discord: join our server](https://img.shields.io/badge/Discord-join%20our%20server-5865F2?logo=discord&logoColor=white)](https://discord.gg/nyTPv7aUPQ) for questions and bug reports, if you'd rather not post on GitHub.

**Read this in:** English · [Français](README.fr.md) · [Deutsch](README.de.md) · [Español](README.es.md) · [Italiano](README.it.md) · [Polski](README.pl.md)

**Play the campaign of *Conflict: Desert Storm* (2002) online with a friend, each on your own PC or Steam Deck.**

![Two screens side by side. Left, player 1 sees the other soldier under the tag PLAYER 2. Right, player 2 looks back and sees PLAYER 1](docs/coop.jpg)
*The same moment on both screens: player 1 on the left, player 2 on the right. Taken with two copies of the game on one PC.*

Version 0.26 beta. This is an unfinished, unofficial fan mod. Expect bugs.

The point of this mod is networked co-op, with **Steam invites**, over your **home network (LAN)** or by **IP address**. Every player has
their own full screen, their own two soldiers and their own menus.

Local split-screen co-op is in there too (**MULTIPLAYER > LOCAL CO-OP**). It comes from DesertStormFix, which this mod is built on, and
isn't the focus here. You are welcome to try it, but we haven't tested it with this mod.

## What you need
- Your own copy of Conflict: Desert Storm, the **Steam or GOG version**. No game files are included here.
- For co-op, two people who both own the game and have the same version of this mod.

### Tested on
| System | State |
|---|---|
| Windows 11 | 5 of the 15 missions finished in online co-op |
| Steam Deck (SteamOS) | The same 5 missions, together with a Windows PC |
| GOG version of the game | Works for a player who used the mod with it. We don't have this version ourselves and haven't tried co-op on it yet. Steam invites may not work without the game on Steam; joining by address doesn't need Steam. If the setup doesn't accept your copy, it changes nothing: please [report it](#reporting-a-problem) with its log |
| Other versions of the game, such as a separate German one (sold on CD in 2002) | Not tested. If the setup doesn't recognise your copy, it tells you and changes nothing |
| Other Linux systems | Not tested yet, but you're very welcome to try! Sorry, we don't have the time to support them right now, but the source is open, so feel free to adapt it for your system |

**How far testing has come:** two people have finished 5 of the 15 missions in online co-op so far (33 %): 1, 2, 3, 4 and 5A. Nobody has played
the whole campaign through with this mod yet, so some missions may have problems we don't know about. If you find one, please
[report it](#reporting-a-problem). The [roadmap](ROADMAP.md) shows every mission and what comes next.

## Install
The ready-made release is the recommended way; you don't have to build anything.

**Windows**
1. Download `CDS-Online-Co-op-0.26-beta.zip` from [Releases](../../releases) (marked "Latest") and unzip it.
2. Close the game, run `DesertStormModSetup.exe` and press **Install**. It finds the Steam version by itself; for GOG, choose the game's folder with **Browse**. Windows may warn that the program
   isn't signed: **More info > Run anyway**. If your antivirus complains, see [Antivirus warnings](#antivirus-warnings).
3. Start the game as usual.

**Steam Deck**
1. Hold the power button, choose **Switch to Desktop**, download the same zip and extract it.
2. Double-click **Install on Steam Deck** in the unpacked folder.
3. Start the game as usual. It works in Gaming Mode and in Desktop Mode.

To remove the mod, run the setup again and press **Remove the mod**, or use **Remove from Steam Deck**. The game goes back to how it was,
and your saved games are kept.

## Play together
Pick whichever way suits you. Both players need the same version of the mod.

### With a Steam invite
Nothing to set up, no address and no router settings.
1. One player: **MULTIPLAYER > ONLINE CO-OP > HOST A GAME**, pick a mission, choose a friend on the **INVITE** row, press Enter.
2. The other accepts the invite in Steam's chat, best while in the game's main menu.
3. The host presses **START THE GAME**.

### On the same network (LAN) or by IP address
No Steam invite needed.
1. One player: **MULTIPLAYER > ONLINE CO-OP > HOST A GAME** and pick a mission. The host's screen shows an address.
2. The other: **MULTIPLAYER > ONLINE CO-OP > JOIN A GAME**, type or paste (Ctrl+V) that address and press **CONNECT**.
3. The host presses **START THE GAME**.

- **Same home network:** if Windows asks about the firewall, allow the game on private networks.
- **Over the internet with a VPN program (easier):** programs like [Radmin VPN](https://www.radmin-vpn.com),
  [Tailscale](https://tailscale.com) or [ZeroTier](https://www.zerotier.com) put both PCs in one private network, as if they were at
  home together. Both players install the same one and join the same network. The other player then types the address the VPN program
  shows for the host's PC. No router settings needed.
- **Over the internet without a VPN:** the host forwards **UDP port 41700** in their router to their own PC. The other player types the
  host's public IP address (search for "what is my IP" on the host's PC), not the home address the game shows. Some internet providers
  don't allow this; a VPN program is the way then.
- Only give your address to people you trust. The VPN programs are made by others, and we haven't tested the mod with each of them.

## Play alone, offline
No partner needed: **SINGLE PLAYER > CUSTOM CAMPAIGNS > Spawner Campaign** has all 15 missions with the vehicles, the mouse-aimed tanks
and the sandbox.

| Key | What it does |
|---|---|
| F5 | Trainer menu: vehicles, cheats, tank settings, missions |
| F6 | Free camera; F5 while it is on opens the sandbox |
| F7 | Change your squad's weapons |
| F11 | Frame rate, and ping in co-op |

On a controller, hold View (Share) and press D-pad up for the trainer. Everything else, with the full controller layout, tanks and known
problems, is in [INSTRUCTIONS.md](INSTRUCTIONS.md).

## What it does
**Online co-op**
- The 15 campaign missions for two players, two soldiers each, with Windows and Steam Deck together
- Three ways to connect: Steam invites, LAN, or an IP address over the internet
- Shared briefing, cutscenes, pause and objectives map; each player has their own menu, trainer and loadout
- Both games are compared all the time and put back in step if they ever differ

**Languages**
- The game in English, French, German, Spanish, Italian or Polish: Settings > Game language in the window that opens before the game.
  The game's texts and mission voices come from its own files. The pages this mod adds are translated too (by AI, not checked by native
  speakers yet). Speech in cutscenes and spoken objectives stay in English; Polish is text only

**Mini map**
- The compass shows the level's map, where soldiers are looking, numbered objectives and the distance to the nearest one. **M** (controller:
  View + D-pad down) zooms it, and you can change the key

**Vehicles and sandbox** (alone or in co-op)
- Call tanks, Humvees and other vehicles into any mission
- One-person tanks with **War Thunder style mouse aim**: look where you want to shoot, and the turret swings after it at its own speed
  (works with a stick too)
- Free camera, and a sandbox to place soldiers and vehicles
- Wider weapon choice, before and during a mission

**From DesertStormFix, which this is built on**
- Widescreen, sharper HUD and text, right game speed at high frame rates
- Modern controller support, local split screen and versus (both not tested with this mod), custom missions

## Known limitations
- **No saving in online co-op.** It isn't supported or tested, so play each mission through in one go. If you fail it, you start it over.
  The host can pick any mission, so finished ones don't have to be played again.
- Two players online, not more.
- A player who drops out can't come back into a running mission. The other one can play on alone.
- Going away for a while? Pause first (Esc, or Start on a controller). In a pause the game waits for the other player as long as it takes, also while
  their Steam Deck is asleep. Without a pause, co-op ends after 10 seconds without a connection.
- The full campaign hasn't been played through in co-op yet, so expect problems in some missions. See the [roadmap](ROADMAP.md).
- Online co-op has the 15 campaign missions, not the boot camp. Versus is not online.
- Local split-screen co-op and versus are not tested with this mod.
- Both players need the same version of the mod.

More in [INSTRUCTIONS.md](INSTRUCTIONS.md#9-known-problems).

## Advanced: start options
Set them in Steam: right-click the game > Properties > General > Launch Options.

| Option | What it does |
|---|---|
| `+testcoop` | Adds **TEST ON THIS PC** to the ONLINE CO-OP page. It starts a second copy of the game as player 2, over the same network code two PCs use. Set the display mode to windowed or borderless first; F10 switches windows |
| `+join <address>` | Joins the host at that address once the main menu is up |

More on the two-window test is in [INSTRUCTIONS.md](INSTRUCTIONS.md#12-advanced).

## Reporting a problem
Open an issue with the mission, what happened, and `DesertStormFix.log` from the game folder (for co-op, from both PCs). The mod
sends no reports by itself. The log can hold Steam names and network addresses, so look through it before you post it in public.

**The setup fails?** It says why and saves `CDS-setup-log.txt` next to itself; add that file. It holds the reason, your Windows version and
the list of files in the game's folder, without your Windows user name.

**Low frame rate or stutter?** The log already notes single hitches. If it keeps happening, a frame recording helps a lot:
1. In the mission, where it runs badly, press **Ctrl + F11**. A line with REC shows that it is recording.
2. Play on for about 30 seconds, then press **Ctrl + F11** again to stop.
3. Add the newest `DesertStormFix-frames-....csv` to your report, with your graphics card and screen resolution. It is in the game
   folder, or in `Documents\DesertStormFix` if the game folder can't be written to.

## Antivirus warnings
Some antivirus programs flag the installer. We believe these are **false positives**. When the 0.21 installer was scanned on VirusTotal on
24 December 2026, 9 of 70 engines flagged it, all with generic or machine-learning labels ("Unsafe", "Suspicious", "ML.Attribute",
"Generic") rather than a named virus. Microsoft Defender, Kaspersky, ESET, BitDefender and Malwarebytes found nothing.

Why it happens: the installer is new and not signed (a certificate costs money), it carries the mod's files inside itself, it changes a few
bytes of the game's exe, and the mod works by loading a DLL into the game. Some malware does things like that too, so automatic scanners guess.

You don't have to take our word for it:
- The mod's full source is in this repository, and [BUILD.md](BUILD.md) shows how to build the installer yourself.
- Only download from this repository's [Releases](../../releases). Each release shows its file's SHA-256 checksum, so you can check that
  your copy is the same.
- Scan it yourself. If a scanner names a specific virus rather than a generic label, please don't run it, and [tell us](SECURITY.md).

Please don't turn your antivirus off for this. If you don't feel comfortable running it, that's completely fine.

## Contributing
Fixes and ideas are welcome. **Please don't add game files or other copyrighted material**, in pull requests or in issues. What is okay and
what isn't: [CONTRIBUTING.md](CONTRIBUTING.md).

## Source and building
The full source is here. For playing, use the release above. If you would rather build it yourself, or change it,
[BUILD.md](BUILD.md) shows how, step by step. Valve's `steam_api.dll` and dgVoodoo are not in the source: BUILD.md says where to download
them. You're welcome to fork it and make it your own.

## Credits and licence
**Contributors**
- [SanyaTheNightWitch](https://github.com/SanyaTheNightWitch): idea, direction and play testing
- [Claude](https://claude.com/claude-code), Anthropic's AI: code, automatic tests and documentation

Built on **DesertStormFix** and **PivotalModKit** by [eSKylezZ](https://github.com/eSKylezZ). Controller pictures by
[Zacksly](https://zacksly.itch.io) (CC BY 3.0, changed). Button icons by [Kenney](https://www.kenney.nl) (CC0). dgVoodoo 2 by
[Dege](http://dege.fw.hu/dgVoodoo2/). Everyone and every licence: [CREDITS.md](CREDITS.md).

The mod's own code is under the [MIT licence](LICENSE). Conflict: Desert Storm belongs to its owners. This project is not
affiliated with or endorsed by them, or by Valve.

## Made with AI
All of this mod's own code, tests and texts were written by AI: Claude, by Anthropic, directed and play tested by the owner of this
repository. The projects it is built on (DesertStormFix, PivotalModKit, Lua) and the artwork are their authors' own work and are not
covered by this statement.
