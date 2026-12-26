# Changes

## 0.26 beta
Both players need this version: 0.26 does not join 0.24 or the multi-language test. It has everything the multi-language test brought (see below), and fixes for what went wrong in our longest co-op session so far: missions 1 to 5A, a Windows PC and a Steam Deck, one in English and one in German.

New
- [Roadmap](ROADMAP.md): which missions have been finished in online co-op so far, and what comes next

Fixed
- Online co-op: a long pause no longer ends the game together. Pause and go and eat: the game waits as long as it takes. If nothing comes from the other PC, a Steam Deck that has gone to sleep for example, the menu says so and the game goes on when it is back. LEAVE THE CO-OP GAME ends the waiting. (Before, the mod didn't look after the Steam connection during a pause, and 10 seconds of silence ended co-op.) A Windows PC doesn't go to sleep by itself during a pause
- Online co-op, mission 1: the two games could go apart when the bridge blew up, because smoke and debris used up different random numbers on the two PCs
- Online co-op: putting the two games back in step didn't work when the players used different languages
- Online co-op: a moment after the games had been put back in step, player 2's game could crash
- Online co-op: when the two games had gone apart and could not be put right, the host was told BACK IN STEP all the same. Both players now see the same message
- Mission 4, the film in night vision: vehicles were black on the Steam Deck. A mistake in the original game; on Windows this mod's graphics settings hide it
- Co-op pause menu, OPTIONS: MUSIC VOLUME changed the sound effects and FX VOLUME the music

Known
- The two games can't always be put back in step: once they have made different things, say an enemy only one PC has, it isn't possible. The message says so; restart the mission together then

## Multi-language test (test version, made from 0.24 beta)
A pre-release for trying out the languages; 0.24 stays the normal version. Both players need this version: it does not join 0.24.

New
- Game language: English, French, German, Spanish, Italian or Polish. Choose it in the window that opens before the game: Settings > Game language. The Steam version is sold in English only, but the others were in its files all along; nothing extra is downloaded
- French, German, Spanish and Italian: menus, briefings, objectives, weapon names and the soldiers' voices in the missions
- Polish: text only, as the game has no Polish voices. It is shown without its special letters (l for ł), which the game's font doesn't have
- Everything this mod adds is translated too: main menu, online co-op, loadout and briefing, trainer, sandbox, controller, statistics, the co-op pause menu, all messages, and the window before the game. (The first upload of this test still had these in English)
- Polish: about 110 texts the game itself had left in English, such as the list of controls and the graphics settings, are translated now
- Readmes in French, German, Spanish, Italian and Polish, on GitHub and in the download
- The mod's translations were made by AI and no native speaker has checked them yet. If something reads wrong, please tell us
- In online co-op each player can use their own language
- If the setup can't install or remove the mod, it says why and saves `CDS-setup-log.txt` next to itself. Send that file with your report. It lists the reason, your Windows version and the files in the game's folder, without your Windows user name. It stays on your PC unless you send it

Still in English
- The speech in cutscenes and spoken objectives: the Steam version has those sound files in English only
- The setup program, the log files and the Discord status

Fixed
- Three French texts showed wrong letters, a mistake of the original game
- The F5 / F6 / F7 hint at the start of a mission covered the soldiers' names on the loadout screen; it waits until the mission starts now
- Long messages, such as the help on the online co-op page, go on in a second line instead of running off a narrow screen, and long objective names no longer run into OPEN in the co-op pause menu

Changed
- The setup recognises the old version on CD, which the mod isn't made for or tested on, and says what to do
- The readme and the setup now say Steam or GOG version. Other versions of the game, such as a separate German one, aren't tested

## 0.24 beta
Both players need this version: 0.24 does not join 0.23.

Fixed
- The mouse was locked on the briefing and loadout screens and could hardly be used there. In every menu, the briefing, the pause and films it now moves freely and can leave the window; it is only held while you control your soldier
- Mission 1: the helicopter that takes off flies away and disappears. In the original game it stays in the air at the edge of the map for the rest of the mission

Changed
- START MISSION, READY and BACK TO THE MISSION react when the mouse button is let go, so that the same click can't fire a shot

## 0.23 beta
Both players need this version: 0.23 does not join 0.22.

Fixed
- Mission 1: Foley no longer has weapons from the loadout screen while he is a prisoner. His weapon rows say NONE - PRISONER and the loadout key is refused until he is out of his cell. The weapons you chose for him are kept for mission 2
- STATISTICS: soldiers who were given another SOLDIER on the loadout screen were not counted (shots, hits, kills)

Changed
- The log says what your squad picks up during a mission, such as the C4 in mission 1, and no longer fills up with one message of the game repeated every frame

## 0.22 beta
Both players need this version: 0.22 does not join 0.21.

New
- Mini map: the level's map turns inside the compass. Soldiers are arrows that show where they look, open objectives are numbered, and the name and distance of the nearest one is under it
- Mini map zoom: M steps through 30 m, 50 m (the default), 80 m and as far as the radar sees. On a controller: hold View (Share) and press D-pad down. Your choice is kept
- Hold breath and mini map zoom can be put on any key or mouse button (KEY ASSIGNMENT, page COMBAT) and any controller button (CONTROLLER screen). Hold breath stays on X and the left stick's press; the CLASSIC layout has no button for it until you choose one, as its left stick press zooms

Fixed
- M1 Abrams: using the coaxial machine gun took the roof .50 cal away from the gunner. They are two separate guns now, which can fire at the same time, and the coax does not run out of ammunition
- M2 Bradley: the coax no longer depends on another vehicle being free

Changed
- The installer now names its product and version properly in Windows. Some antivirus programs flag it; the README explains why we believe these are false positives, and how to check

## 0.21 beta
Both players need this version: 0.21 does not join 0.2.

New
- Hold breath: hold X (controller: press the left stick) while looking through a sniper scope and the sway almost stops. In the Classic controller layout the left stick is already Zoom, so there it is the keyboard only

Fixed
- Vehicles: "no room" everywhere in Mission 4, in the open too. The search for ground began at an object that mission does not have
- Sniper rifles: the recoil was missing whenever you moved or turned in the moment of the shot, and the view could even drop. Every shot now kicks upwards, also when you fire quickly, and the view comes back down sooner
- SHOOT WHILE MOVING: machine guns, sniper rifles and rocket launchers were not raised to aim while you walked, so the shot often did not come. Now it does

Removed
- The old K, L, J and B keys for vehicles. The F5 trainer does all of it: Enter calls a vehicle, Delete sends it away

## 0.2 beta
Both players need this version: 0.2 does not join 0.1.

Fixed
- Online co-op: both players could be stuck on "WAITING FOR THE OTHER PLAYER" when a mission began. Moving the mouse quickly on the loadout screen caused it
- Gunshots and other sounds went missing in busy fights, most of all with two players. The game could only play 6 sounds at once; now it is 32. This helps single player too

New
- SHOOT WHILE MOVING, in the CHEATS menu and on the CHEATS page of the F5 trainer: machine guns, sniper rifles and other heavy weapons fire while you walk or strafe. Off by default, as in the original game. In online co-op the host's choice counts for both
- The log of the time before is kept as `DesertStormFix-previous.log`, and the log says more when one game waits for the other

## 0.1 beta
First public version.
- Online co-op for two over Steam or by address, on Windows and Steam Deck
- Vehicle spawner, one-person tanks, sandbox, free camera, wider loadouts
