# CDS Online Co-op: four-player test, version 0.3.3

**Play the campaign of *Conflict: Desert Storm* (2002) online with up to three friends. Friends can also join while you are already playing.**

![The host's lobby with four players. Each row shows a name, a soldier, Steam or IP, the ping, and who is ready](docs/lobby.jpg)
*The host's screen with four players. The names are made up.*

> **This is a test version.** Two people have played 0.3.1 over the internet. What is new in 0.3.3 has only been tried by automatic
> players, in several copies of the game on one PC, where all games stayed the same. Nobody has played with three or four on real PCs
> yet. So expect problems and please [tell us about them](#tell-us-about-problems).

This is a **test branch** of [CDS Online Co-op](https://github.com/SanyaTheNightWitch/CDS-Online-Co-op). The normal version for two players is on the [main page](https://github.com/SanyaTheNightWitch/CDS-Online-Co-op).

**On this page:** [What's new](#whats-new) · [Install](#install) · [Play together](#play-together) · [Who plays which soldier](#who-plays-which-soldier) ·
[Join a running game](#join-a-game-that-is-already-running) · [When somebody leaves](#when-somebody-leaves) · [During the game](#during-the-game) ·
[Good to know](#good-to-know) · [What was tested](#what-was-tested-and-what-wasnt) · [Please try this](#please-try-this) · [Problems](#tell-us-about-problems)

## What's new
**New in 0.3.3**
- **Two special slots** on the loadout screen: **C4** (comes with its detonator) or **anti-tank mines**, in any mission
- **Choose how many** you carry: magazines, grenades, rockets and charges. Press Square / X (keyboard: Space), then left and right

**New in 0.3.2**
- **Restarting a mission** keeps your looks and weapons, and the trainer opens by controller again
- **Joining late** gets you a fair share of the soldiers: with two players, two each
- **The host can hand soldiers over during a mission** (pause menu, **WHO PLAYS WHOM**)
- **Cutscenes can be skipped** again after the others have left
- Fixed a crash when a mission restarted while the loadout screen was open

**New since the normal version**
- **Up to four players**, each on their own PC with their own full screen
- **Join later:** friends can come in while the mission is running. You can even start alone and invite them from the pause menu
- **The host chooses who plays which soldier**
- **If a player leaves, the others play on** and get that player's soldiers
- **A lobby that shows everybody:** name, soldiers, Steam or IP, ping, and who is ready
- **Steam and IP mixed:** one friend can come by Steam invite, another by address
- **Fair enemies:** they don't notice three or four players any faster than two

Everything from the normal version is still in: vehicles, mouse-aimed tanks, sandbox, free camera, weapon choice, mini map, six languages.

## Install
You need your own copy of the game, the **Steam or GOG version**. No game files are included here.

**Windows**
1. Download `CDS-Online-Co-op-0.3.3-test.zip` from [its release page](https://github.com/SanyaTheNightWitch/CDS-Online-Co-op/releases/tag/v0.3.3-test) and unzip it.
2. Close the game, run `DesertStormModSetup.exe` and press **Install** (or **Update / repair** if you already have the mod).
3. Start the game as usual.

Windows may warn that the program isn't signed: **More info > Run anyway**. Only do that if you trust where you got it from.

**Steam Deck** (this version hasn't been tried on one yet)
1. Hold the power button, choose **Switch to Desktop**, download the same zip and extract it.
2. Double-click **Install on Steam Deck** in the unpacked folder.
3. Start the game as usual.

**Good to know before you install**
- **Everybody who plays together needs this same version.** It doesn't connect to 0.3.1, 0.26 or any other version.
- It takes the place of the version you have now. Your saved games and settings stay.
- **Back to the normal version:** download [0.26](https://github.com/SanyaTheNightWitch/CDS-Online-Co-op/releases), run its setup and press **Update / repair**.
- **Remove the mod completely:** run the setup again and press **Remove the mod**.

## Play together
One player is the **host**. The others connect to the host's PC.

### With Steam invites (easiest)
1. Everybody starts the game from Steam.
2. The host: **MULTIPLAYER > ONLINE CO-OP > HOST A GAME**. On the row **INVITE**, choose a friend with left and right and press Enter. Do the
   same for the next friend.
3. The friends accept the invite in Steam's chat, best while they are in the game's main menu.
4. Each friend sets **READY** to **YES**.
5. The host presses **START THE GAME**.

### On the same network, or by address
1. The host finds the right IP address (see the table) and tells it to the friends.
2. The host: **HOST A GAME**.
3. The friends: **JOIN A GAME**, type the host's address or paste it with Ctrl+V, then **CONNECT**.
4. Everybody sets **READY** to **YES**, and the host presses **START THE GAME**.

**Which IP address?** Always the **host's**. Which one it is depends on how you play together:

| You play | The address the friends type |
|---|---|
| With **Radmin VPN**, Tailscale, ZeroTier or another VPN program (the easy way over the internet) | The one the **VPN program** shows for the host's PC. Everybody installs the same program and joins the same network in it first |
| Over the internet **without a VPN program** | The host's public IP address: the host searches the web for **"what is my IP"**. The host also has to forward **UDP port 41700** in the router. Some internet providers don't allow that; use a VPN program then |
| In the **same home**, on the same network | The one the game shows: **HOST A GAME**, open the row **GAME**, look at **YOUR ADDRESS** |

- **YOUR ADDRESS** in the game is never the public one, so it only helps at home or with a VPN program. It now shows every address of the PC:
  left and right choose, Enter copies. If a VPN program is running, the game may show that program's address first; choose the home one with left
  and right. At home, you can also use the one from Windows: Settings > Network & internet > your Wi-Fi or Ethernet > **IPv4 address**.
- If Windows asks about the firewall, allow the game.
- Only give your address to people you trust.

### The host's screen
- **A player's row:** press Enter on it to change who plays whom, or to remove that player.
- **GAME:** opens the settings: mission, difficulty, team, **OTHERS CAN JOIN LATER**, your address, your name.
- **INVITE:** your Steam friends.

Playing without Steam? Type a name on the settings page, or you are just called PLAYER 2, PLAYER 3 and so on.

## Who plays which soldier
There are four soldiers: Bradley, Foley, Connors and Jones.

| Players | Soldiers, unless the host changes it |
|---|---|
| 2 | Two each |
| 3 | The host has two, the others one each |
| 4 | One each |

The host can change this: press Enter on a player's row and open **WHO PLAYS WHOM**. Left and right give a soldier to another player. Everybody
keeps at least one. With two players, Bradley and Foley can't both belong to the same player.

During a mission the host presses Esc and opens **WHO PLAYS WHOM**. The soldier somebody is controlling at that moment stays with them.

- Key **1** is your first soldier, key **2** your second, if you have one.
- Your orders only move your own soldiers.
- A tag over a soldier shows who is playing him. You can turn the tags off in the pause menu.

**Missions 1 and 2 are for two players only.** With three or four, start with mission 3.

## Join a game that is already running
The host decides this with **OTHERS CAN JOIN LATER** on the settings page. It is on from the start.

1. Join as always: accept the Steam invite, or use **JOIN A GAME** with the host's address.
2. You see a black screen with a bar. Your PC is playing through the mission so far, very fast, to catch up. The others just play on.
3. Then you take over a soldier that nobody is controlling at that moment. If all are taken, you wait until one is free.
4. The soldiers are then shared out by themselves: with two players, two each. The host can change that in the pause menu.

**How long does it take?** In our tests, 5 to 12 seconds for every minute already played. Joining a mission that has been running for 20 minutes could
take 2 to 4 minutes. We haven't tried one that long yet.

- **Start alone:** the host presses **START THE GAME** twice and plays. Friends can come in later.
- **Invite while playing:** the host presses Esc and uses the row **INVITE**.
- **Changed your mind?** Esc brings you back to the menu while you are catching up.
- **The host starts another mission meanwhile?** Then you catch up with the new one by yourself, with nothing to press.

## When somebody leaves
- **A friend leaves:** everybody else plays on and gets that friend's soldiers.
- **A friend's game crashes or the connection breaks:** the game waits 10 seconds, then the others play on.
- **They want to come back:** they can join again, see above.
- **The host leaves:** co-op ends. Everybody can play on, but alone.

## During the game
- **Pause:** Esc pauses for everybody. Each player has their own menu. The game goes on when nobody's menu is open any more. A pause can last as long
  as you like.
- **Going away? Pause first.** Without a pause you are out of the game after 10 seconds without a connection, for example when a Steam Deck goes
  to sleep.
- **Films:** a film is skipped when everybody has pressed Esc, Space or Enter once. The votes are shown at the bottom right.
- **Briefing:** each player chooses weapons for their own soldiers. The mission starts when all have pressed **READY**.
- **Vehicles, sandbox, free camera:** every player can use them. What one player places is there for all.

| Key | What it does |
|---|---|
| F5 | Trainer menu: vehicles, cheats, tank settings, missions |
| F6 | Free camera; F5 while it is on opens the sandbox |
| F7 | Change your soldiers' weapons |
| F11 | Frame rate, ping, and who is in the game |
| M | Zoom the mini map |

Controller, tanks, sandbox and everything else: [INSTRUCTIONS.md](INSTRUCTIONS.md).

## Good to know
- **No saving in online co-op.** Play a mission through in one go. The host can pick any mission, so finished ones don't have to be played again.
- **A small delay is normal.** Looking around answers at once. Walking and shooting come a little later, because the PCs wait for each other. With three
  or four players it is more than with two, because everything goes through the host's PC. On a bad line it was about 0.17 seconds in our tests.
- **Who should host?** The friend with the best internet connection. That helps everybody.
- **"THE TWO GAMES DIFFERED - BACK IN STEP":** the games had drifted apart and were put right by themselves. Everything stands still for about a
  second. Just play on, but please tell us.
- **"THE TWO GAMES NO LONGER MATCH":** that didn't work this time. Restart the mission together.

## What was tested, and what wasn't
"Tested" means: automatic players in up to four copies of the game on one PC, for about a minute or two at a time. Every copy was compared with the
others the whole time.

| | State |
|---|---|
| Four players | Tested in missions 3, 4, 5A, 5B, 8, 12A and 12B |
| Three players | Tested in missions 6 and 11A |
| Two players | Tested in missions 1, 2, 5B, 6, 8 and 9 |
| Joining later | Tested in missions 1, 4, 5A, 5B, 6, 8 and 10, up to 2 minutes into the mission |
| Leaving, crashing, coming back in | Tested |
| Restarting a mission: looks and weapons kept | Tested (new in 0.3.2) |
| Sharing out and handing over soldiers | Tested with two and three players (new in 0.3.2) |
| Special slots and amounts: placing and setting off C4, placing a mine, restart | Tested with two players in mission 6 (new in 0.3.3) |
| **Loading a saved game with C4, or taking it into the next mission** | **Not yet** |
| **The trainer on a real controller after a restart** | **Not yet** |
| Pause, films, briefing, next mission, vehicles, sandbox | Tested |
| A bad internet line | Tested with an imitated one |
| Two players on real PCs over the internet | Played once, with 0.3.1 |
| **Three or four on real PCs** | **Not yet** |
| **Real Steam invites** with more than two players | **Not yet** (only with a stand-in for Steam) |
| **Steam Deck** with this version | **Not yet** |
| **Playing a whole mission** with three or four | **Not yet** |
| **CONTINUE** after a finished mission with four | **Not yet** |
| **Joining after more than 2 minutes** | **Not yet** |

## Please try this
Whatever you try helps, and "it just worked" is worth telling us too.

1. Three or four friends, Steam invites, mission 3 from start to end
2. After the mission: **CONTINUE** to the next one
3. One friend joins 5, 10 or 20 minutes into a mission
4. Start alone and invite somebody from the pause menu
5. One friend leaves in the middle and comes back
6. One friend by Steam and one by address in the same game
7. A Steam Deck together with Windows PCs

## Tell us about problems
Open an [issue](https://github.com/SanyaTheNightWitch/CDS-Online-Co-op/issues) and say it is about **0.3.3 test**. This helps us most:

- Which mission, how many players, and who was the host
- What happened, and what you did just before
- The file `DesertStormFix.log` **from every PC**. In Steam: right-click the game > Manage > Browse local files. Copy it before you start the game again

The log stays on your PC unless you send it. It can hold Steam names and network addresses, so look through it before you share it.

**The game stutters?** Press **Ctrl + F11**, play on for 30 seconds, press it again, and send the newest `DesertStormFix-frames-....csv` from the
game's folder too.

**The setup fails?** It says why and saves `CDS-setup-log.txt` next to itself. Send us that file.

**Your antivirus complains?** Some programs flag the setup because it is new, not signed, and changes the game. We believe these are false alarms;
[INSTRUCTIONS.md](INSTRUCTIONS.md#9-known-problems) says more. Please don't turn your antivirus off. If you don't feel comfortable running it,
that's completely fine.

## Who made this
- [SanyaTheNightWitch](https://github.com/SanyaTheNightWitch): idea, direction and play testing
- [Claude](https://claude.com/claude-code), Anthropic's AI: code, automatic tests and texts

Built on **DesertStormFix** and **PivotalModKit** by [eSKylezZ](https://github.com/eSKylezZ). Controller pictures by [Zacksly](https://zacksly.itch.io)
(CC BY 3.0, changed), button icons by [Kenney](https://www.kenney.nl) (CC0), dgVoodoo 2 by [Dege](http://dege.fw.hu/dgVoodoo2/). Everyone and every
licence: [CREDITS.md](CREDITS.md).

This is an unofficial fan mod. Conflict: Desert Storm belongs to its owners; they, Valve and the people above have nothing to do with it.
The mod's own code is under the [MIT licence](LICENSE).

*The other folders on this page (`plugin`, `Mods`, `spawner`, `installer`) are the source code. You don't need them to play. If you want to look or
build it yourself: [BUILD.md](BUILD.md).*
