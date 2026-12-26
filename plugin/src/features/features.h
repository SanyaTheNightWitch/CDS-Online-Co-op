#pragma once
#include <functional>
#include <string>
#include <vector>
#include <cstdint>

// Each Apply* brings the game in line with the current settings (patch or un-patch). Called once before
// WinMain, and again when the launcher saves new settings (before any game code uses the patched sites).
struct lua_State;  // Lua (third_party/lua), for the script host's registrations

namespace features {
enum class DisplayMode : uint32_t { Fullscreen, Windowed, Borderless };  // settings::Values::displayMode
enum class PadType { Keyboard, PlayStation, Xbox, Generic };

void ApplyWidescreen();  // launcher lists non-4:3 modes
void ApplyHud();         // resolution-scaled HUD/menus + layout clamps
void ApplyController();  // DualShock 4 / DualSense remap + D-pad
void ApplyTiming();      // exact game clock (no turbo at high FPS)
void ApplyFrameCap();    // frame limiter: min(cap, monitor refresh)
void ApplyLauncher();    // "Enhancements" settings in the launcher's Detail Settings dialog
void ApplyInGameInput(); // in-game menus: hide the cursor + pad prompts while a pad is in use
void ApplySplitScreen(); // local split screen: player set-up for players 2-4 (views are built per frame)
void ApplyDiscord();     // Discord Rich Presence (mission, single player / split screen + players)
void ApplyDisplay();     // display mode: fullscreen / windowed / borderless window
void ApplyCinematics();  // skip the start-up logos / mission cutscenes
void ApplyGraphics();    // anti-aliasing (MSAA) + anisotropic filtering via the D3D8 device
void ApplyCoop();        // front-end CO-OP entry + join screen (Xbox-style local co-op set-up)
void ApplyFontSharp();   // sharper text: font texture enlarged to the HUD scale
void ApplyControls();    // Options -> CONTROLS: keyboard & mouse / controller (per-player pad layouts)
void ApplyMouse();       // mouse acceleration off by default (game option, value kept in our settings)
bool TestPointer(int& x, int& y);   // click.cpp: test runs
void TestPointerCentre();
void ApplyMenus();       // menu lists: the pointer selects only when moved; overwrite question defaults to YES
void ApplyFollowers();   // the Emir / Franklin: player-controllable followers with a pistol (followers.cpp)
void OnFrameFollowers();
void* GiveSpawnedWeapon(void* soldier, const char* weapon, int mags);  // loadout.cpp: weapon in his hands, no unlock
struct ObjectiveMark { int number; std::string title; float x, z; bool tracked; };
std::vector<ObjectiveMark> ObjectiveMarks();   // customise.cpp: the open ones that have a place; tracked: the compass points there
bool LevelMap(void*& texture, float (&uv)[4]);   // the level's map picture: left, top, right, bottom in its texture
void ApplyMiniMap();                             // minimap.cpp
void MiniMapFor(int player, float ox, float oy);
struct ObjectiveLine { std::string title, text; bool done; };
std::vector<ObjectiveLine> Objectives();   // customise.cpp: the mission's, as shown now
bool ObjectiveMap(float x, float y, float w, float h, int chosen);   // the level's map with them and the players on it (queued); false: it has none
bool StillPicture(void (*draw)());   // graphics.cpp: a picture while the game stands still
bool PickUpTest(void* soldier);   // tests: he picks a medikit up
bool GiveSpawnedMedikit(void* soldier);                                // loadout.cpp: a MediKit (level's own record)
void ApplyAudio();       // audio listener stays behind the soldier while aiming (no louder mix when zoomed)
void ApplyShadows();      // shadow volumes end below the caster (no shadows through floors / walls)
void ApplyAnyKey();       // anykey.cpp: "press any key" wait sees keys under DirectInput, window keeps answering
void ApplyMarksman();    // sniper rifles: the kick, hold breath
bool BreathHeld();
constexpr uint32_t kTextMapZoom = 0xC0080021, kTextBreath = 0xC0080020;   // its name in the lists of keys
const void* KeyActions();   // the rows of KEY ASSIGNMENT (the game's table with ours)
void ApplyTooltips();    // inventory: "use" hints (MediKit on yourself, fire mode)
void ApplyDiagnostics(); // game messages / file opens in the log (dev), performance overlay (F11)
void ApplyLoadout();      // squad kits: scene rewrite (dev rules) + runtime weapon spawn for the customise screen
void ApplyMods();          // loose files from Mods\<mod>\ replace / add game files (mods.cpp)
int ModCount();
bool ReadGameTable(const char* name, std::string& out);  // mods.cpp: game table incl. mod rows
bool ModHasFile(const char* name);  // mods.cpp: a mod (or a file the plugin made) provides this file
std::string ModFilePath(const char* name);  // mods.cpp: full path of that file ("" = no mod has it)
const char* ModText(uint32_t hash);  // mods.cpp: texts mods define (weapon display names), by catalog hash
const std::vector<std::string>& ModWeapons();  // mods.cpp: weapon ids made by .weapon files
void ModLog(const char* fmt, ...);  // mods.cpp: a mod message - log + Mods\DesertStormFix-report.txt ("[fail]" = problem)
int ModProblems();                  // mods.cpp: "[fail]" messages since the last build of the mod state
int ModWeaponMagazines(const std::string& id);   // mods.cpp: a .weapon file's "magazines" (0 = not set)
std::string SkinBody(const char* texture);        // mods.cpp: body model a .skin gives the soldiers wearing this texture
std::string SkinNormalMap(const char* texture);  // mods.cpp: normal map a .skin gives its body ("" = the soldier's own)
void ApplyBodies();                          // bodies.cpp: soldier bodies from .skin files
void OnFrameBodies();
// Time of day (timeofday.cpp): TIME OF DAY 0 mission default, 1 dawn, 2 day, 3 dusk, 4 night; TIME FLOW 0 mission
// default (stopped at a chosen hour), 1-4 one game hour per 10 / 5 / 2 / 1 real minutes.
constexpr int kTimeOfDayCount = 5, kTimeFlowCount = 5;
void ApplyTimeOfDay();
void OnFrameTimeOfDay();
int TimeOfDay();
int TimeFlow();
void SetTimeOfDay(int time, int flow);  // applied at once in a mission, remembered (not on a linked level)
bool TimeContinues();                   // this linked level continues the previous one's hour
void RuleTimeOfDay();                   // apply the setting now (the briefing screen opened)
const char* TimeOfDayLabel(int i);
const char* TimeFlowLabel(int i);
std::string LevelTitleText(const char* level);    // discord.cpp: the level's title text ("RESCUE"), "" if unknown
std::string LevelDisplayName(const char* level);  // discord.cpp: "Mission4.env" -> "Mission 4"
// Squad voices (voices.cpp): VOICE 0 auto (the uniform's accent, or the skin's own voice), 1 SAS, 2 Delta, 3 the skin's own.
constexpr int kVoiceCount = 4;
void ApplyVoices();   // dev builds: counts plays from an assigned voice bank
void OnFrameVoices();
void ForgetVoiceBanks();                 // a level is being loaded
int VoiceChoice(int role);
void SetVoiceChoice(int role, int v);   // remembered per soldier and mode
const char* VoiceLabel(int v);
std::string VoiceText(uint8_t* soldier, int role);   // what the VOICE row shows
bool SoldierHasOwnVoice(uint8_t* soldier);           // his skin brings a voice (.skin "voice line")
void ApplyLanguage();                     // language.cpp: the game's texts and speech in the language set
const wchar_t* LanguageName(uint32_t i);  // in that language; nullptr after the last one
int SpeechLanguage();                     // mods.cpp: 0 UK / 6 US English speech; -1 another language (no accents)
std::string SkinVoice(const char* texture);  // mods.cpp: bank name of a .skin's own voice ("" = none)
// Factions = the skin tables' sides (uniform index 0 SAS, 1 US Delta, 2 Russian, 3 Iraqi) as bits.
constexpr int kFactionSas = 1, kFactionDelta = 2, kFactionRussian = 4, kFactionIraqi = 8;
int WeaponFactions(const char* id);  // mods.cpp: a weapon's factions (.weapon "faction", else by its id)
void ApplyCustomise();     // squad customise screen: orbit camera hook
void SetSceneFog(bool on, uint32_t colour, float start, float end);  // graphics.cpp
void SceneFogBegin();
bool LoadoutUsesFillers();
void RequestLoadout(int player = 0);       // the squad screen during a mission (customise.cpp), on the next frame
bool MouseFree();            // a menu of any sort is up: the pointer moves freely and may leave the window (display.cpp)
bool CustomiseMine();        // ... and this PC's player is choosing
bool CustomiseOpen();        // squad customise screen is up (customise.cpp)
// Lua missions' loadout rules (customise.cpp, set by scripthost.cpp's game.kit / game.briefing / game.loadout)
void ResetScriptLoadout();
void SetScriptLoadout(bool on);
void SetScriptBriefing(const std::string& text);
void SetScriptKit(int id, const std::string& uniform, const std::string (&slots)[4], bool lock);
void ApplyScriptKitNow(int id);
bool ScriptLevelActive();    // scripthost.cpp: a .lua level is running
bool ScriptLoadingSave();    // ... and it was started from a saved state (LOAD GAME, or a restart of the mission)
bool TakeUserLoad();         // loadout.cpp: LOAD GAME from a file since the last call
uint32_t LevelStarts();      // scripthost.cpp: counts every level start, a restart too
// movie.cpp: scripted 2D films for Lua missions (game.image / draw / music / film ...)
void RegisterFilmFunctions(::lua_State* L);   // into the `game` table on top of the stack
bool ScriptFilmPlaying();   // world frozen, HUD hidden, the loadout screen waits
void ResetScriptFilm();
// turret.cpp: the driver of a vehicle named by the script (game.drive_turret) works its gun
void RegisterTurretFunctions(::lua_State* L);
void ResetTurretDrive();
void ForgetTurretAim();             // both players' aim starts again from where the guns point
bool TurretMouse(uint8_t* block);   // true = the mouse is used for the gun, not for steering
void OnFrameTurret();               // every frame, after the input poll
float TurretZoomFov();              // the gun sight's vertical field of view, 0 = not in use
void DrawTurretScope(uint8_t* block);
void NoteViewFov(float fov);        // the field of view the next view is drawn with
bool TurretView(float (&eye)[3], float (&angles)[3]);   // true = camera behind it
void NoteScriptUpdate();    // the mission script ran its update(): its overlay may be drawn
bool CustomiseHidesHud();    // ... and hides the HUD (not while its overview plays)
std::string LinkedFrom();    // the level this one continues ("Mission4"), "" if none (customise.cpp)
// Mission overview (overview.cpp): the night-vision fly-over, skipped after the briefing, replayed on demand.
bool OverviewAvailable();    // the loaded mission's script has one
void StartOverview();
bool OverviewPlaying();
bool OverviewSkipPending();  // the automatic one is starting: cinematics.cpp answers its movie-cancel query
void ApplyOverview();
void OnFrameOverview();
void OnFrameCustomise();
void CustomiseStep();              // online, from the game's frame
constexpr int kKitText = 200;      // online: a soldier's uniform and kit as text ("uniform;face;main;sidearm;launcher;grenades;special;special;amounts")
void OwnKits(char (&kits)[4][kKitText]);
struct LevelCarry { char kits[4][kKitText], carried[4][kKitText], from[32]; int32_t team, newGame; float hour; int32_t ruled, ticks; };   // what our own code carries into a level
void LevelCarryNow(LevelCarry& c);
void LevelCarryBack(const LevelCarry& c);
void TimeCarry(float& hour, int32_t& ruled, bool put);   // timeofday.cpp: the hour the last level ended at
void CloseLoadout(int player);        // online: he is gone
void UseKits(const char (&kits)[4][kKitText], int team);   // the session's, for both PCs; team 0 SAS, 1 US
void ReadScreen(uint16_t& keys, uint16_t& spot);   // this PC's player on the open loadout screen, to be sent
bool NetScreen(int player, uint16_t& keys, uint16_t& spot);
bool PlainTest();                  // a test run without films and briefings (DS_BRIEF: with them)
void OnFrameLoadoutDev();   // dev: F8 spawns an MP5SD, F7 swaps the uniform (loadout.cpp)
// Kit changes on the customise screen (loadout.cpp): slots 0 main weapon, 1 sidearm, 2 launcher, 3 grenades.
std::vector<std::string> KitWeaponIds();                  // every weapon a kit slot can take (squad list + .weapon)
void KitUnlock(const char* weapon);                       // counts as found in this mode (the mission's kits)
bool KitUnlocked(const char* weapon);                     // found in this mode (single player / co-op), or a mod weapon
int KitSlotOf(const char* weapon);                        // -1 = not a kit weapon
std::vector<std::string> KitChoices(int slot);            // weapons this level can hand out for a slot
// weapon "" = remove only; mags > 0 = magazines to hand out (else the slot's / the .weapon file's count)
bool KitSwap(void* soldier, void* oldItem, const std::string& weapon, int slot, int mags = 0);
int KitAmount(void* item);                                // magazines / rockets / grenades / charges an item holds
void SetKitAmount(void* item, int amount);
int KitRounds(void* item);                                // rounds an item holds (reserve + magazine)
// Uniform variants from .skin files with "uniform name = ..." (mods.cpp): rows of the skin tables (uniform 0 SAS /
// 1 US Delta, role = squad slot) that the customise screen offers on its UNIFORM row, not as other soldiers.
struct SkinVariant {
    int uniform, role;
    std::string texture, name;  // name as shown, upper case
};
const std::vector<SkinVariant>& SkinVariants();
// Mod weapon pictures (weaponicons.cpp): HUD weapon panel, inventory, pick-up icon.
int AddWeaponIcon(const std::string& path, const std::string& baseIcon);  // -> n for Weaps.txt "DSFIX_ICON_<n>"
void* WeaponIconTexture(const void* sheet, int image);  // the texture to bind for that image, or null
void ApplyWeaponIcons();
void OnFrameWeaponIcons();
void ResetWeaponIcons();   // hot reload (mods.cpp)
bool ReloadMods();         // mods.cpp: rebuild from the Mods folders + the game's tables again (front-end only)
int ModsGeneration();      // bumped by every reload
const std::vector<std::string>& LoadedMods();  // folder names of the mods in use
// VERSUS menu (versus.cpp): LEGACY ONLINE (the game's network screens) / SPLIT SCREEN (local versus, to come).
void* VersusScreen();                 // screen for front-end state 0x42
void* VersusSetupScreen();            // MATCH SETUP screen, front-end state 0x44
constexpr uint32_t kStateMultiplayer = 0x49;   // front-end state of MULTIPLAYER: ONLINE CO-OP, LOCAL CO-OP, VERSUS
uint32_t MultiplayerItemText();       // the main menu item's text hash
void* MultiplayerScreen();
const char* VersusText(uint32_t hash);
// campaigns.cpp: custom campaigns (Mods\<mod>\campaign.txt -> SINGLE PLAYER -> CUSTOM CAMPAIGNS, state 0x45)
void ApplyCampaigns();
void OnFrameCampaigns();
void CampaignsMenuItem(void* singlePlayerScreen);  // from coop.cpp's SINGLE PLAYER set-up wrapper
void* CampaignsScreen();
const char* CampaignsText(uint32_t hash);
void ApplySaves();                       // saves.cpp: no limit on saved games
const char* SavesText(uint32_t hash);
const char* ScriptBase();                // scripthost.cpp: the mission a Lua level runs on ("Mission1.dll"), "" = none
const char* ScriptText(uint32_t hash);   // scripthost.cpp: texts a Lua mission made with game.text
const char* CampaignNext(const char* level);         // next mission of the level's campaign, "FrontEnd.dll" after the last
void ApplyVersus();
void OnFrameVersus();
bool VersusSession();                // a local versus match (MP level, local host session) is set up
void VersusAssignPlayers();          // splitscreen.cpp AssignPlayers: each player gets their MP soldier
// MODS menu (modsmenu.cpp): the Mods folders ON / OFF (renames "_Name" <-> "Name"; applies after a restart).
void* ModsMenuScreen();              // screen for front-end state 0x43
uint32_t ModsMenuItemText();         // the main menu item's text hash
const char* ModsMenuText(uint32_t hash);
void OnFrameModsMenu();
void ApplyModsMenu();   // main menu: "DESERTSTORMFIX x INSTALLED" / mod count overlay
void LogLayoutOffsetHits();  // hud.cpp, dev: which screen uses which layout-offset site
const char* QuickStartLevel();  // scripthost.cpp: "+level <name>" on the command line (editor Play), else nullptr
void ApplyScriptHost();  // scripthost.cpp: ".lua" levels run by an embedded Lua instead of a MissionN.dll
void ApplyRumble();      // weapon rumble retuned (nothing for throwing / placing); notes what fired per player
void ApplyDevHooks();    // development builds only: test hooks (start level)
void OnFrameDev();       // development builds only: F9 = test pop-up message

uint32_t VsyncFps();        // frame rate V-Sync holds the game at, 0 = not synced (graphics.cpp)
uint32_t VsyncProbeFps();   // frame cap while V-Sync is being checked, 0 = not checking
long long FrameStartQpc();  // QPC at the start of this frame's update + render (after the frame-cap wait)
void OnFrame();            // once per game frame (from the frame-cap hook), before update + render
void OnFrameInput();       //   in-game input device tracking (ingame_input.cpp)
void OnFrameSplitScreen(); //   split-screen viewports (splitscreen.cpp)
void OnFrameDiscord();     //   Discord status snapshot (discord.cpp)
void OnFrameCoop();        //   co-op join screen (coop.cpp)
void OnFrameFontSharp();   //   drops sharp font copies of unloaded fonts (fontsharp.cpp)
void OnFrameDiagnostics(); //  frame times + performance overlay (diagnostics.cpp)
void OnFrameControls();    //   builds the CONTROLS screens (controls.cpp)

PadType JoystickType(int joystick);  // the game's joystick j by vendor (Xbox, else PlayStation layout)
// Reads joystick j now: bits 0-15 = the game's buttons (after the per-pad fix-up), 16-19 left stick up/right/down/left.
uint32_t ReadJoystick(int joystick);
void FollowActivePad();  // once per frame: player 1's joystick = the pad used last (not in co-op missions)
void SetPadDeadzone(uint32_t percent);  // CONTROLLER screen: saved + applied to the open pads at once
void ForgetJoystick(int joystick);  // slot j emptied / re-filled (hot-plug): forget its pad type and direct I/O
void ApplyCheats();                     // cheats.cpp: OPTIONS > CHEATS (unlock code from any pad, extra rows, cheat saves)
bool CheatsActive();                    // any cheat on (save names get "Cheats ")
bool CheatsUnlocked();
bool CheatOn(const char* name);             // invulnerable, infinite_health, infinite_ammo, enemy_ai
bool SetCheat(const char* name, bool on);   // false = no such cheat
void* DeveloperScreen();                // developer.cpp: CHEATS > DEVELOPER (state 0x46)
const char* DeveloperText(uint32_t hash);
void ApplyFreeCam();
void RegisterFreeCamFunctions(::lua_State* L);   // game.free_camera, camera_aim, place_at, seat
void OnFrameFreeCam();
void NoteView(const float* eye, const float* angles);   // the scene's camera as drawn: place, degrees
bool FreeCamActive();                   // freecam.cpp: player 1 flies the free camera
bool HudHidden();                       // customise screen or free camera: the HUD wrappers draw nothing                  // freecam.cpp: F6 / L3 + R3 in a mission once cheats are unlocked
const char* CheatsText(uint32_t hash);  // the cheat rows' own texts (Lookup hook)
void OnFrameHotplug();   // hotplug.cpp: pads plugged in / out while the game runs, "controller disconnected" pause
int SplitScreenPlayers();
int ProbeFps();          // netprobe.cpp
bool ProbeTest();         // a test run (DS_PROBE), not an online game
bool ProbeClock();
void NetSync(bool on);   // clocks and random numbers in step
void ApplyProbe();
void ApplyCrashLog();   // netprobe.cpp
bool InstallNetSame();   // netsame.cpp: nothing that depends on the PC while online
void NetSame(bool on);
bool NetYaw(int player, float& yaw);
// netmend.cpp: the second player's game put right from the host's
void ApplyMend();
void MendWhere(const char* name, uint32_t address);
void MendPlace(bool on);
void MendLevelStart();
void MendBegin();
bool MendHopeless();   // the two PCs' memory isn't alike in this level: no use trying again
int MendNews();        // the host's, once: 1 = the other PC is put right, 2 = it can't be
bool Mend(uint32_t frame);
bool IsMendPacket(const void* packet, int size);
void MendSurvey(uint32_t frame);
void MendPacket(int from, const void* packet, int size);
constexpr int kTankSettings = 8;
void TankPercents(int player, int* percent);           // turret.cpp: the settings of player 0 to 3 (offline 0)
void SetTankPercents(int player, const int* percent);  // for now, not remembered
uint32_t CheatBits();
void SetCheatBits(uint32_t bits);
void SetTimeForNow(int time, int flow);
void NetRounding();
void DiagSession();   // netdiag.cpp: what the log needs when two PCs differ
void DiagUnit(uint32_t tick, int id, uint32_t kind, const float* at, const float* turn, uint32_t health);
void DiagShow(uint32_t tick, const char* why);
void ProbeLevelStart(const char* level);
void ProbeFrame();
void DiceShow(uint32_t first, uint32_t last);   // the log: who rolled the shared dice
uint32_t ProbeTick();
// netlink.cpp: online co-op
void ApplyNet();
struct Online {        // for the F11 display (netlobby.cpp)
    bool open = false, here = false, playing = false, alone = false;   // here: the other player
    int me = 0, delay = 0, players = 1, count = 1;   // 0 = the host; frames; seats, and how many of them are taken
    double ping = -1;                  // ms, < 0 = unknown
    const char* way = "";
    std::string names[4];              // never for the log
};
Online OnlineNow();
bool MayDeal();                              // the host with somebody else there: he may give the soldiers out (pause menu)
std::string DealRow(int role, int step);     // its row for one of the squad; step: to the next player
std::string InviteRow(int step, bool send);   // the host in a running game others may join: the pause menu's row for a Steam friend; "" = none
int NetMe();   // online: this PC's player, from 0
void ScaleStick(int joystick, bool left, long x, long y, long& outX, long& outY);   // +-32767 -> +-128, the dead zone (controller.cpp)
bool PlayerTag();                           // online: a tag over the soldier the other player controls (playertag.cpp)
void SetPlayerTag(bool on);
void TagView();                             // this player's view has just been drawn
int NetPlayers();
void EachOfSquad(const std::function<void(uint8_t*)>& f);   // followers.cpp
bool NetBlind();                      // online: this frame isn't shown
void DrawNothing(bool on);            // blind.cpp: the game goes through its drawing, but the graphics card gets nothing
bool NetShared();   // online with the others still there: the squad is split between them
int NetPlayer();    // this PC's player, from 0; -1 = not online
void DrawPartner(uint8_t* block, int place);  // online: a player's weapon, small in the corner; place: how many are above it
void ShowDrawing(bool show);  // false: whatever is drawn stays out of the picture (splitscreen.cpp), until true
void NetLevelStart(const char* level);
uint32_t NetFirstRay();                  // a number both PCs work out for this level
uint32_t NetEpoch();                    // levels started in this session
void NetEnd();                          // back in the main menu
bool NetFast();                         // online: catching up with the others: no waiting between frames
bool SeatEmpty(int player);             // online: nobody plays there (in step)
void NetLoading();                      // the next level is about to load
bool NetKey(int vk, const uint8_t* block = nullptr);   // a key held by that player (null = the host), in step
enum : uint16_t { kCamToggle = 1, kCamPlace = 2, kCamUp = 4, kCamDown = 8, kCamFast = 16, kLoadoutKey = 32, kSkipFilm = 64, kHoldBreath = 128 };   // the free camera's keys, online
bool NetCam(int player, uint16_t& keys, float& side, float& ahead, float& turn, float& tilt);   // of that player, in step
void NetAhead(float& turn, float& tilt);
bool NetHandsOff(int player);      // online: his soldier gets nothing of what he presses (free camera, loadout screen)
bool LoadoutOf(int player);        // online: that player has the loadout screen open (customise.cpp)
void ForgetFreeCams();             // a new level
void ForgetFreeCam(int player);
bool Flying(int player);           // online: he flies the free camera
void ReadFreeCam(uint16_t& keys, int8_t& side, int8_t& ahead, float& turn, float& tilt);   // freecam.cpp: this PC's keys, to be sent
bool FreeCamView(float* eye, float* angles);   // the view being drawn is a free camera's
bool HudUnseen();                  // online: the HUD runs (the game aims with it) but stays out of this PC's picture
int Viewer();                      // online: whose view is being drawn, -1 = nobody's; else 0
uint32_t PadMenuButtons(int joystick, uint32_t held);   // controller.cpp: what of the pad's buttons the game gets, with the trainer about
bool PadKey(int vk);        // a key of the trainer's menus is held on a pad
void SetPadMenu(bool trainer, bool open);
bool PadMenuOpen();
bool PadMapZoom(int joystick);   // View (Select) held + D-pad down
bool MapZoomHeld(int player);   // or the player's key or button for it (marksman.cpp)
const char* KeyText(const char* what);   // a key or button by name, for whatever this player has in his hands (ingame_input.cpp)
bool AmmoLow(uint8_t* item);     // ingame_input.cpp: a tenth of the magazine or less
bool FilmSkipped();         // online: both players want to skip the cutscene
const char* FilmVote();     // what to show about it, null = nothing
bool NetTurret(const uint8_t* block, float& turn, float& tilt);
void TurretMouseDegrees(uint8_t* block, float dt, float& turn, float& tilt);   // turret.cpp
// netlobby.cpp: main menu ONLINE CO-OP (state 0x47)
struct CampaignLevel { std::string file, title; };
std::vector<CampaignLevel> CampaignLevels();   // campaigns.cpp: every mission of the campaign mods in use
void* OnlineScreen();
uint32_t OnlineItemText();
const char* OnlineText(uint32_t hash);
void OnFrameOnline();
void NetFrame(uint32_t hash, bool hashed);
bool NetRelays();                          // online, three or more: this PC passes on what comes in
void NetRelay();
double NetPaceMs();                        // longer frames by this while ahead of the other PC
// localtest.cpp: ONLINE CO-OP > TEST ON THIS PC
int LocalTest();                       // 0 no, 1 player 1's window, 2 player 2's
int LocalTestPort();
bool LocalTestOtherRuns();
void ApplyLocalTestSide();
void ApplyLocalTest();
const char* LocalTestStart(int port);  // nullptr = started
void LocalTestEnd();
bool LocalTestTurn();                  // hidden test runs: whether this window would have the focus
void OnFrameLocalTest();
void KeepPlace();                      // display.cpp: back to the half PlaceForTest chose, if something moved it
void PlaceForTest(int side);           // display.cpp: 1 left half, 2 right half, 0 back to where it was
void NetView(float* eye, float* angles);   // the own view turned by what the mouse did since (netlink.cpp)
bool NetAxis(const uint8_t* block, int action, int opposite, float& value);
bool NetMouse(const uint8_t* block, float& dx, float& dy);
bool DevKeys();          // the developer test keys are on
bool DevBackground();    // dev background test mode is on (no cursor clipping / capture)
bool GameFocused();      // the game window is in front (dev background mode: always) - dev.cpp
bool KeyHeld(int vk);    // a key is down: GetAsyncKeyState in front, or the game's own key table (posted keys)
void ApplyDevBackground();  // dev: Dev\RunInBackground  // local players in the current level (1 = single player)
bool SplitHudOffset(float& x, float& y);  // during a split view's HUD pass: that view's origin
const char* ControlsText(uint32_t hash);  // CONTROLS screens' own texts, nullptr if not ours
void* ControlsScreen(uint32_t state);     // our front-end screens for states 0x3F.., nullptr if none
// The menus of CONTROLS, for the co-op pause (pausemenu.cpp).
void ControllerPageOpen();
bool ControllerPageRound();               // reads the input; false = back
void ControllerPageDraw();
bool LoadKeyProfile(int n);               // false: empty
void SaveKeyProfile(int n);
void ClearKeyProfile(int n);
bool MouseAcceleration();
void SetMouseAcceleration(bool on);
bool KeyProfileSaved(int profile);        // keyboard & mouse profile 0-3 exists
void ApplyCoopKeyProfiles();              // co-op keyboard players' chosen profiles into their binding sets
int CoopKeyProfile(int player);           // co-op player's keyboard profile (-1 = current keys / not a keyboard)
// A pad's aim button (padaim.cpp): down, "held to aim" (also just after letting go); and its switch-target button (a tank's
// next gun). ReadPadAim: this PC's pad now, once per read of the player's buttons; PadAim: what the game goes by, online in step.
constexpr uint32_t kPadAim = 1, kPadAimHold = 2, kPadSwitch = 4, kPadNoAssist = 8;
uint32_t ReadPadAim(const uint8_t* block);
uint32_t PadAim(const uint8_t* block);
bool InstallPadAim();                     // netlink.cpp: the button reader
void PadTilt(uint8_t* block);             // ... once the player's sticks and mouse are read
bool InstallPadTilt();                    // padaim.cpp: the view stays up or down when the stick is let go
void TestSticks(int joystick);
void TestPad(int joystick);               // test runs: DS_PAD
int AimPress(const uint8_t* block, uint32_t pad, int pressed);   // action 20's answer; pressed = the game's own
const char* PadButtonName(int button);
bool KeyboardInUse();                     // the last menu input came from the keyboard / mouse
bool PadStyleXbox();                      // the pad last used is an Xbox pad
const char* CoopText(uint32_t hash);  // text of the co-op screen's own string hashes, nullptr if not ours
int CoopPlayers();                    // players of the running co-op session (0 = none)
int CoopClass(int player);             // versus: the class (character skill 0 rifleman, 1 heavy, 2 sniper, 3 engineer)
int CoopTeam(int player);              // versus: the team the player picked on the join screen (-1 = none)
void OpenVersusJoin(bool keepPlayers);  // VERSUS > SPLIT SCREEN: the join screen in versus mode (coop.cpp)
void VersusPlayersJoined();             // join screen Begin in versus mode -> the match level (versus.cpp)
bool VersusTakeStart();                 // the join screen's update should load the level now (once)
void VersusJoinBack();                  // join screen Back in versus mode -> MATCH SETUP, players kept
bool VersusTeams();                     // the chosen versus mode has teams (team deathmatch; not deathmatch)
int CoopJoystick(int player);         // that player's game joystick index, -1 = keyboard & mouse
int PlayerOfJoystick(int joystick);   // player (0-3) a game joystick belongs to: co-op session / join screen, else 0
// Trigger feel for what a player fires: held weapon, or the weapon that fired in the last 1.5 s (mounted / vehicle).
enum class TriggerFeel { Default, None, Light, Rifle, Heavy, MachineGun, Launcher };
TriggerFeel PlayerTriggerFeel(int player);
const char* ControlIconText(int player, uint32_t action);  // icon character of a player's button for an action
const char* GameText(uint32_t hash);  // the game's own text for a catalog.dat hash (current language), or nullptr
int CoopPromptStyle(int player);      // co-op player's icon style: 0 keyboard, 1 PlayStation, 2 Xbox; -1 no session

void OnSettingsChanged();  // re-applies everything that depends on settings
}  // namespace features

// Choices kept between starts (keep.cpp).
namespace keep {
bool Get(const char* name, uint32_t& v);   // false: never set, v as it was
void Set(const char* name, uint32_t v);
uint32_t Current(const char* name);            // VolumeMusic, VolumeFx (0..1), MouseSpeedX / Y (300 slow .. 100 fast), MouseInvert as they are now
void Choose(const char* name, uint32_t v);     // chosen in a menu of ours: counts at once and is kept
void OnFrame();
}
