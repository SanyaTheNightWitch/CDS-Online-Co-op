CDS ONLINE CO-OP - a mod for Conflict: Desert Storm
Version 0.3.3 test. Up to four players. Unfinished. Unofficial fan mod.
=====================================================================

THIS IS A TEST VERSION
It is for trying out co-op with three and four players and joining a game that
is already running. Two people have played 0.3.1 over the internet by Steam;
the changes in this version have only been tried by automatic players in several
copies of the game on one PC, where all games stayed the same.
Expect problems, and please tell us about them (part 9).

- Everybody who plays together needs this same version. It doesn't join 0.3.1,
  0.26 or any other version.
- It takes the place of the version you have. Your settings and saved games stay.
- Back to the normal version: run the setup of 0.26 again.

NEW IN 0.3.3
- The loadout screen has two special slots, SPECIAL 1 and SPECIAL 2: C4 (comes
  with its detonator) or anti-tank mines, in any mission.
- Every weapon row shows how many you carry. Press Square / X (keyboard:
  Space), then left and right change the amount. Press it again to choose items.

NEW IN 0.3.2
- After restarting a mission the trainer opens again by controller.
- After restarting a mission the loadout screen comes back with the looks and
  weapons you had chosen, for every player, and in single player.
- Somebody who joins a running game gets a fair share of the soldiers: with two
  players, two each.
- The host can give soldiers to other players during a mission: pause menu,
  WHO PLAYS WHOM. The soldier somebody is playing right now stays with them.
- Cutscenes can be skipped again after the others have left.
- Fixed a crash when a mission restarted while the loadout screen was open.

NEW IN 0.3.1
- YOUR ADDRESS on the host's settings page now shows every address of the PC,
  not just one. Left and right choose, Enter copies it. This helps when a VPN
  program is running and the home network's address was missing.
- Joining a running game is more robust: a late packet from the mission before
  no longer stops the catch-up.

NEW IN 0.3.0
- Up to four players online, by Steam invite, by address, or both mixed.
- Joining while the game is running (part 7).
- The host can start alone and invite friends from the pause menu.
- The host chooses who plays which soldier.
- If a player leaves, the others play on and get that player's soldiers.
- A lobby that shows every player: name, soldiers, Steam or IP, ping, ready.
- Enemies don't notice three or four players faster than two.

IN SHORT
- Play the campaign missions online with up to three friends, each on your own
  PC or Steam Deck: by Steam invite, over your home network (LAN) or by IP
  address. This network play is what the mod is about.
  Local split-screen co-op is there too, but not tested with this mod.
- Call tanks, Humvees and other vehicles into any mission of the campaign.
- Drive tanks alone with mouse aim in the style of War Thunder: look where you
  want to shoot, and the turret swings after it.
- All of that works offline too, in single player.
- Pick your squad's weapons freely, before and during a mission.
- Fly around with a free camera and place soldiers and vehicles.
- Runs in widescreen on current Windows and on the Steam Deck.

You need your own copy of Conflict: Desert Storm, the Steam or GOG version.
Older versions of this mod were played on Windows 11 and on a Steam Deck. This
test version has not been tried on a Steam Deck yet.
The GOG version works for a player who used an older version of the mod with it.
We don't have it ourselves. Steam invites may not work without the game on
Steam; joining by address (part 7) doesn't need Steam.
If the setup doesn't recognise your copy, it tells you, changes nothing and
saves a log you can send us (part 9).
There are no game files in this download; it works with your own copy.

CONTENTS
 1 Install              5 Tanks              9 Known problems
 2 Start playing        6 Sandbox           10 Remove
 3 Keys                 7 Online co-op      11 The source code
 4 Vehicles, weapons    8 Good to know      12 Advanced
                                            13 Credits


1 INSTALL
---------
1. Unzip this folder anywhere.
2. Close the game and run DesertStormModSetup.exe.
   Windows may say it doesn't recognise the program, because it isn't signed.
   Only continue if you trust who gave it to you: More info > Run anyway.
   Some antivirus programs flag the installer. We believe these are false
   positives: part 9, "Antivirus warnings", says why and how to check.
3. It finds the Steam version by itself. For GOG, press Browse and choose the
   game's folder. Press Install.
4. Start the game as usual.
Updating from an older version: the same steps. Your settings are kept.

On a Steam Deck (SteamOS)
1. Hold the power button and choose "Switch to Desktop".
2. Unpack the download: right-click it > Extract.
3. In the unpacked folder double-click "Install on Steam Deck". If the Deck
   asks, choose Execute or Continue. A window says when it is done.
4. Start the game from Steam as usual. It works in Gaming Mode and in
   Desktop Mode.
There is nothing to set in Steam. If the menu says STEAM IS OUT OF DATE: the
game's page > gear > Properties > Compatibility > force Proton Experimental.
If the double-click does nothing: open Konsole in that folder and type
  python3 steamos/install.py
The game uses the Deck's own resolution, 1280x800, by itself.
Updating from an older version: the same steps with the new download.
"Remove from Steam Deck" puts the game back to how it was. If Steam repairs or
verifies the game, run "Install on Steam Deck" again.


2 START PLAYING
---------------
SINGLE PLAYER > CUSTOM CAMPAIGNS, then
  Spawner Campaign     all 15 missions of the campaign
  Spawner Boot Camp    the three training levels
The normal campaign is still there. It gets the wider weapon choice and the
better graphics, but not the vehicle spawner or the sandbox.
Two to four players: MULTIPLAYER > ONLINE CO-OP in the main menu, see part 7.


3 KEYS
------
F5           Trainer menu: call vehicles, cheats, tank settings, missions
             Arrow keys choose, Enter does it, F5 closes it, Delete sends
             the chosen vehicle away
F6           Free camera on and off
F6, then F5  Sandbox
X (hold)     Hold your breath in a sniper scope: the sway almost stops
M            Zoom the mini map: 30 m, 50 m, 80 m, as far as the radar sees
             X and M can be changed: KEY ASSIGNMENT, page COMBAT
F7           Change your squad's weapons during a mission
Ctrl + F11   Frame recording on and off, for reporting stutter (part 9)
F11          Frame rate display; in co-op also the ping and who is in the
             game. Press again for one short line, once more to close it

In a tank (driver's seat):
W / S        Drive            A / D        Turn the hull
Mouse        Aim the turret   Left click   Fire
Right click  Gun sight        Q            Next weapon

Free camera:
W A S D      Move             Q / E        Down and up
Shift        Faster           Space        Puts your soldier where you look

CONTROLLER (CONTROLS > CONTROLLER in the game's menu)

  LT aim (hold)          RT fire                LB orders (hold)       RB switch target
  A  action / use        B  stand, crouch, prone  X  go                Y  weapons (hold)
  Left stick move, steer      Right stick look, aim a tank's gun       RS click zoom
  D-pad up / down next / previous soldier       D-pad left / right previous / next target
  LS click (hold) hold your breath in a sniper scope (not in the Classic layout)
  View objectives        Menu pause             In menus: A accept, B back
  Hold View + D-pad down zoom the mini map (or give it a button of its own on this screen)
  Hold View + D-pad up   trainer menu, or the sandbox while the free camera is on
      (PlayStation: Share, Steam Deck: View.) D-pad chooses, A does it, X sends away or removes, B closes.
      The loadout is there too: CHEATS page, Change loadout.
      Machine guns and sniper rifles only fire standing still, as in the
      original. CHEATS page, Shoot while moving, changes that.
  Both sticks pressed    free camera on and off

- The keys for the menus are shown in the top left corner for a few seconds
  when a mission starts.
- In a tank: LT gun sight, RT fire, RB next gun.
- The CONTROLLER screen has other layouts (CLASSIC = as the game came), AIM:
  HOLD or PRESS ON / OFF, and every button by itself.
- AIM ASSIST there: NONE, LOW, MEDIUM (as it comes) or HIGH. Near an enemy
  your soldier has seen, the stick turns the view more slowly and draws a
  little towards him; the mouse gets no such help. By itself the game also
  turns your soldier to his target whenever you don't look around, with mouse
  or pad. NONE switches that off too: only the target buttons (D-pad left /
  right, RB) still turn you to an enemy, once for each press.
- LOOK SENSITIVITY and the gyro count while aiming too.

MENUS AND STATISTICS
- Volumes, mouse sensitivity, INVERT, F11, the versus match and the co-op
  difficulty are kept between starts. Loading a saved game no longer changes
  them.
- MAIN MENU > MULTIPLAYER holds ONLINE CO-OP, LOCAL CO-OP (split screen) and
  VERSUS. The last two are not tested with this mod.
- The mouse works on the < and > beside a setting, in the briefing and on the
  CONTROLLER screen.
- MAIN MENU > STATISTICS: shots, hits, kills, times hit and more for each
  soldier, for the last mission and for all missions. Versus isn't counted.


4 VEHICLES AND WEAPONS
----------------------
Vehicles you can call with F5:
  Humvee, Humvee TOW, Land Rover, US truck, M2 Bradley, M1 Abrams,
  T-72, T-62, BMP-1, BMP-2, ZSU-23-4 (its gun doesn't turn), Ural truck
You can get into them like into any vehicle of the game.
A destroyed one is marked "destroyed" in the menu: call it again and it comes
back whole.
Weapons: choose them in the briefing before a mission, or with F7 during one.


5 TANKS
-------
- In the Abrams, Bradley, T-72, T-62 and BMPs one person drives and shoots, with
  mouse aim in the style of War Thunder, alone or in co-op. The mouse moves
  a circle, and the turret swings after it at its own speed.
- Q changes weapons: the Abrams has its cannon and a machine gun beside it,
  the Bradley its chain gun, TOW missiles and a machine gun.
- The bar under the crosshair fills while the gun reloads (4.5 seconds for the
  big guns). Another display shows the vehicle's health.
- Turret speed, mouse speed, camera and zoom can be changed: F5 > TANK.
- F5 menu, TANK page: "Mouse aim" OFF gives the game's own tank controls back.
  "Mouse speed" and "Controller speed" are set separately.


Ammo: the numbers beside the weapon are the rounds loaded / the rounds left.
Reloading throws nothing away. RELOAD shows up when 10% or less is loaded; you
can reload before that all the same.


6 SANDBOX
---------
F6 for the free camera, then F5: place enemy soldiers and vehicles.
  Enter / left click   Place
  Left / Right         Vehicle with or without a crew
  Delete               Remove the one you are looking at


7 ONLINE CO-OP
--------------
Two, three or four players, one PC each, the 15 missions of the Spawner Campaign
(not the boot camp). Missions 1 and 2 are for two players only.
One player is the host. The others connect to the host's PC. Everybody needs this
same version and the same mods switched on.

Playing together through Steam
1. Everybody starts the game from Steam.
2. The host: MULTIPLAYER > ONLINE CO-OP > HOST A GAME. On the row INVITE choose a
   friend with left and right and press Enter. Do the same for the next friend.
3. The friends get the invite in Steam's friends chat and accept it there, best
   while in the game's main menu.
4. Each of them sets READY to YES. The host sees everybody in the list and
   presses START THE GAME.
Everybody needs the game in their own Steam account.

LAN, IP address or VPN
- The host tells the others the address: HOST A GAME, then the GAME row opens the
  SETTINGS page, which shows it. The others choose JOIN A GAME, type or paste it
  (Ctrl+V) and press CONNECT.
- Same home network: if Windows asks about the firewall, allow it on private
  networks.
- Over the internet with a VPN program (easier), such as Radmin VPN, Tailscale or
  ZeroTier: everybody installs the same one and joins the same network. The
  others then type the address the VPN program shows for the host's PC.
- Over the internet without a VPN: the host forwards UDP port 41700 in the router
  to their own PC. The others type the host's public IP address (search for
  "what is my IP" on the host's PC), not the home address the game shows. Some
  internet providers don't allow this; use a VPN program then.
- Friends by Steam and friends by address can play in the same game.
- Only give your address to people you trust. The VPN programs are made by
  others, and we haven't tested the mod with each of them.

The host's screen
- The list shows every player: name, soldiers, Steam or IP, ping, ready.
- Enter on a player: WHO PLAYS WHOM, and REMOVE to take that player out.
- The GAME row opens SETTINGS: mission, difficulty, team (SAS or US Delta Force),
  OTHERS CAN JOIN LATER, your address and your name. Without Steam, type a name
  there, else you are "PLAYER 2", "PLAYER 3" and so on.

Who plays whom
- Two players: two soldiers each. Three: the host has two, the others one each.
  Four: one each.
- The host can change that on WHO PLAYS WHOM: left and right give a soldier to
  another player. Everybody keeps at least one. With two players, Bradley and
  Foley are never the same player's.
- In mission 2 there is the Emir, a VIP to protect. You can look through him and
  tell him to follow or stop, but not play as him.
- Key 1 is your own first soldier, key 2 your second if you have one. Your orders
  only move your own soldiers.
- Each player hears the sounds from where their own soldier is.
- A tag shows which soldier another player controls right now. PLAYER TAG in the
  pause menu turns it on or off, on your PC only.

Joining a game that is already running
- The host's SETTINGS page has OTHERS CAN JOIN LATER. It is on YES to begin with.
- The new player joins as always: accept the Steam invite, or JOIN A GAME with the
  host's address.
- Their PC then plays through the mission so far by itself, quickly and without a
  picture. A bar shows how far it is. The others play on meanwhile. In our tests
  this took 5 to 12 seconds for each minute already played, so a long mission can
  take a few minutes.
- After that the new player gets a soldier nobody is playing at that moment. If
  all are taken, they wait until one is free.
- The soldiers are shared out by themselves: with two players, two each. To change
  it, the host presses Esc and opens WHO PLAYS WHOM: left and right give a soldier
  to another player. The one somebody is playing right now can't be given away.
- The host can start alone: press START THE GAME twice.
- The host can invite Steam friends during the mission: Esc, then the row INVITE.
- If the host starts another mission while somebody is still catching up, that
  player begins again with the new one by themselves.
- Esc while catching up goes back to the menu.

When somebody leaves
- A player leaves, or their game crashes: the others play on and get the soldiers.
  After a crash or a lost connection the game waits 10 seconds first.
- That player can join again if OTHERS CAN JOIN LATER is on YES.
- The host leaves: co-op ends, and everybody plays on alone from there.

Pause
- Esc (Menu on a pad) pauses the game for everybody. Each player has their own
  menu: objectives, statistics, options, leaving. The game goes on when nobody's
  menu is open any more.
- A pause can last as long as you like. So pause before you go away or put a
  Steam Deck to sleep: without a pause you are out of the game after 10 seconds
  without a connection.
- OPTIONS has what the normal menu has: volumes, keys and key profiles, mouse
  speed, invert and acceleration, the whole CONTROLLER screen, player tag.
  There is no saving in co-op: see part 9.

Team, briefing, cutscenes
- Cutscenes play for everybody. To skip one, everybody presses Esc, Space or
  Enter (pad: A, B or Menu) once. The vote is shown at the bottom right.
- The briefing comes up for everybody. Each player looks through it and changes
  their own soldiers; the mission starts when all have pressed READY.
  All weapons the mission can load are there to choose.
- F7 (or "Change loadout" in the F5 menu) changes your soldiers' weapons during
  a mission. The game stands still for everybody until you are done.
- Every player has the F5 menu, each on their own screen, can call vehicles and
  aim a tank's turret with the mouse, with their own tank settings. Cheats and
  going to another mission count for everybody.
- F6, the free camera, with teleport and the F5 sandbox: each player has their
  own. What one places is there for all. (Cheats must be on, as alone.)

Difficulty
- Enemy hits do half the damage of single player, and one bullet takes a
  quarter of full health at most. Explosions have no such limit.
- The co-op screen remembers the last difficulty you hosted with.

Delay
- Looking around answers at once. Walking and shooting come a little later,
  because each game waits for the others' keys: 1 or 2 frames in the same house,
  about 5 (80 ms) at 80 ms ping with two players. It adjusts by itself.
- With three or four players it is more, because everything goes through the
  host's PC: about 170 ms on a bad line in our tests. It helps when the player
  with the best and nearest internet connection is the host.

Two players on one PC: that is MULTIPLAYER > LOCAL CO-OP (split screen). It comes
with DesertStormFix, which this mod is built on, and isn't the focus here. You
are welcome to try it, but we haven't tested it with this mod.


8 GOOD TO KNOW
--------------
- Resolution and graphics options are in the launcher that opens before the
  game. If you change your screen or its resolution, run the setup again and
  press Update / repair. Do the same after Steam repairs or verifies the game.
- Game language: English, French, German, Spanish, Italian or Polish. Choose it
  in the launcher: Settings > Game language. The pages this mod adds change with
  it; their translations were made by AI, so tell us if something reads wrong.
  The cutscenes' speech, spoken objectives and this setup stay in English.
  Polish is text only, without its special letters. In online co-op each player
  can use their own language.
- Load a saved game with the same version of the mod you saved it with, and
  don't load saves from the Spawner Campaign without the mod.
- If Discord is running, your status shows the mission you are playing. You can
  turn that off in the launcher's Detail Settings.


9 KNOWN PROBLEMS
----------------
- No saving in online co-op. It isn't supported or tested, so don't count on it:
  play a mission through in one go. If you fail it, you start it over. The host
  can pick any mission, so the ones you finished don't have to be played again.
- Old saves from the middle of a mission can crash the game while loading, if
  the mod has changed that mission since. Start the mission again instead.
- This is a test version. With older versions two people have finished 5 of the
  15 missions in co-op (1, 2, 3, 4 and 5A). Nobody has finished one with three or
  four players yet.
- If the host leaves, co-op ends for everybody.
- Missions 1 and 2 are for two players only.
- Joining a running game: tried up to 2 minutes into a mission, in missions 1, 4,
  5A, 5B, 6, 8 and 10. Later and elsewhere it may take long or go wrong.
- Not tried yet: real PCs over the internet, Steam invites with more than two
  players, a Steam Deck with this version, going on with CONTINUE after a mission
  with four players.
- The invite is answered in Steam's chat or friends window. Steam's overlay
  inside the game may not open.
- "THE TWO GAMES DIFFERED - BACK IN STEP": the games had drifted apart, and
  one was put right from the host's. The game stands still for about a second
  while that happens; then just play on. Please send the logs all the same.
- "THE MISSION IS OVER FOR THE OTHER PLAYER" or "THE TWO GAMES NO LONGER
  MATCH": that didn't work. Restart the mission together.
Reporting: say which mission and what happened, and add DesertStormFix.log from
the game folder (Steam: right-click the game > Manage > Browse local files). For
co-op, the one from every PC. The log stays on your PC unless you send it. It
can hold Steam names and addresses: look through it before you post it.

If the setup fails: it says why and saves CDS-setup-log.txt next to itself. Send
that file. It holds the reason, your Windows version and the list of files in
the game's folder, without your Windows user name.

Low frame rate or stutter: the log notes single hitches. If it keeps happening,
add a frame recording as well:
1. Where it runs badly, press Ctrl + F11. A line with REC shows it is recording.
2. Play on for about 30 seconds, then press Ctrl + F11 again to stop.
3. Send the newest DesertStormFix-frames-....csv too, and say which graphics
   card and resolution you use. It is in the game folder, or in
   Documents\DesertStormFix if the game folder can't be written to.

Antivirus warnings: some antivirus programs flag the installer. We believe these
are false positives. When the 0.21 installer was scanned on VirusTotal on 24
December 2026, 9 of 70 engines flagged it, all with generic or machine-learning
labels rather than a named virus. Microsoft Defender, Kaspersky, ESET,
BitDefender and Malwarebytes found nothing.
Why it happens: the installer is new and not signed, carries the mod's files
inside itself, changes a few bytes of the game's exe, and the mod loads a DLL
into the game. Some malware does things like that too, so scanners guess.
You can check for yourself: the full source is on GitHub. If a scanner names a
specific virus, don't run it, and tell us. Please don't turn your antivirus off
for this; if you don't feel comfortable running it, that is completely fine.


10 REMOVE
---------
Run DesertStormModSetup.exe again and press Remove the mod (Steam Deck: "Remove
from Steam Deck"). The game goes back
to how it was. Saved games and your settings in Windows are kept.

On a Steam Deck D3D8.dll and dgVoodoo.conf are left out; Proton does that part.
What the mod changes: it adds dinput8.dll, D3D8.dll, dgVoodoo.conf and the Mods
and DesertStormMod folders to the game folder, and changes 4 bytes in
DesertStorm.exe so it runs on current Windows (on a Steam Deck also the name of
one file it loads); Remove changes them back. For
your Windows user only, it sets a compatibility option for the game.


11 THE SOURCE CODE
------------------
You don't need it to play. It is on the mod's GitHub page:
  plugin      C++ source of dinput8.dll: tanks, displays, sandbox, co-op
  Mods        The mission mods as installed. The .lua files can be edited
  spawner     Scripts that make the mission mods
  installer   Source of the setup program
BUILD.md says how to build each part. In short, with Visual Studio 2022
or newer and its C++ tools, in the plugin folder:
  cmake -S . -B build-clean -A Win32 -DDS_CLEAN=ON
  cmake --build build-clean --config RelWithDebInfo
Then put build-clean\RelWithDebInfo\dinput8.dll into the game folder of an
installed mod. For co-op, everybody needs the same version.


12 ADVANCED
-----------
Start options. In Steam: right-click the game > Properties > General > Launch
Options. Nobody needs these to play.
  +testcoop         Two windows on one PC, to try co-op alone
  +join <address>   Join the host at that address once the menu is up

+testcoop adds a row TEST ON THIS PC to MULTIPLAYER > ONLINE CO-OP. It starts a
second copy of the game that joins as player 2, over the same network code two
PCs use.
- First set the display mode to "Windowed" or "Borderless window" in the
  launcher's settings; it can't work in full screen.
- Choose the mission in the first window, then START THE GAME.
- F10 goes from one window to the other. Only the one in front gets your keys,
  mouse and pad, and only that one makes sound.
- PRETEND DISTANCE adds the delay of an internet line (ping in ms).
- Player 2's window saves nothing, writes DesertStormFix-player2.log and closes
  together with the first.
Take the option out again when you are done; the row is gone then.
This is for two players only.

Working on the mod yourself? BUILD.md on the GitHub page says how to build a debug
version with the test tools and a longer log.


13 CREDITS
----------
DesertStormFix and PivotalModKit by eSKylezZ (MIT licence), changed for this mod.
This mod is built on them.
  https://github.com/eSKylezZ/PivotalFix-ScriptExtender
Lua by Lua.org, PUC-Rio (MIT licence)
dgVoodoo 2 by Dege, D3D8.dll unmodified - http://dege.fw.hu/
Steam invites: steam_api.dll by Valve, unmodified, from the Steamworks SDK
Controller pictures by Zacksly (CC BY 3.0), cropped and scaled
  https://zacksly.itch.io - https://creativecommons.org/licenses/by/3.0/
Button icons by Kenney (CC0) - https://www.kenney.nl
Licences: licences.txt
Conflict: Desert Storm belongs to its owners. This mod is not affiliated with or
endorsed by them, by Valve or by anyone named above.

MADE WITH AI: all of this mod's own code, tests and texts were written by AI
(Claude, by Anthropic), directed and play tested by a person. The projects it is
built on and the artwork are their authors' own work, see above.
