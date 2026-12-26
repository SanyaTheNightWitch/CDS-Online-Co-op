// Squad customise screen (V2 loadout): after a mission's intro and briefing the world is frozen and each soldier's
// uniform, face and kit can be changed on the live soldiers (game addresses and calls below).
//
// Trigger: armed when a MissionN level loads. Opens the first frame the mission is in plain play (front-end state
// [0x617C18] = 0xE and no cinematic bit [0x63C948]+0x1B8C) after an intro cutscene or briefing (0x14) - or within the
// first frames when the mission has neither - so the level is never seen before the screen.
// Freeze: time multiplier [0x5F7E64] = 0.0001 (exactly 0 turns the scene into fog colour); input blocks off by their
// device mask +0x38 = 0 (joystick +0x3C8 = -1 crashed on the first arrow key - some path indexes pads with it).
// Screen: opaque backdrop with a window in the middle where the soldier stands; squad list left, options right, drawn
// at the end of the frame (overlay late draw: our shapes, then text with the game's font).
// Controls: Up/Down option row, Left/Right change it, Q/E or L1/R1 (L2/R2) previous/next soldier, Enter / Cross-A
// start the mission.
// Uniform / face: skin table 0x619848[uniform*4 + role] (0 SAS, 1 US Delta, 2 Russian, 3 Iraqi - the last two are the
// old network multiplayer's factions, CSkins_RU/IR_*.txt: 7 men per role, textures + portraits in chardata.dat), entries
// 0x5C bytes: +4 texture, +0x27 portrait, +0x50/+0x54 name records (char[] first); applied with FUN_00435be0(soldier,
// entry) + the texture manager's pending-load pass FUN_0054a3e0 (else the new textures stay blank).
// Factions and weapons: the kit rows list the soldier's faction's weapons first (features::WeaponFactions). The UNIFORM
// is looks only: it used to hand out the other faction's standard kit, which threw away the weapons already picked.
// During a mission F7 (or game.edit_loadout) opens the SQUAD tab alone, for the squad's living soldiers on foot; what is
// changed there is not remembered for the next mission.
#include <windows.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "core/env.h"
#include "core/log.h"
#include "core/patch.h"
#include "features/click.h"
#include "features/features.h"
#include "features/translate.h"
#include "features/overlay.h"

namespace {
constexpr uint32_t kLevelName = 0x606880;
constexpr uint32_t kGameState = 0x63C948;       // +0x1B8C bit 0 = cutscene
constexpr uint32_t kTimeMultiplier = 0x5F7E64;  // float
constexpr uint32_t kDispatchMode = 0x60EC8C;    // 0 = playing
constexpr uint32_t kFrontEndState = 0x617C18;   // 0xE in play, 0x14 briefing
constexpr uint32_t kBriefingState = 0x14;
constexpr uint32_t kBlocks = 0x60F5B8, kBlockSize = 0x478, kBlockDevices = 0x38, kBlockCount = 0x610798;
constexpr uint32_t kRenderer = 0x63C924;
constexpr uint32_t kGameWindow = 0x606A60;
constexpr uint32_t kJoystickCount = 0x754BE8;
constexpr uint32_t kCharacters = 0x63C9A0, kSquadTeam = 0x5F9B94;
constexpr uint32_t kSkinTable = 0x619848, kSkinCount = 0x6193A8;  // [uniform * 4 + role]
constexpr uint32_t kTextureManager = 0x63C930;
constexpr int kSkinEntrySize = 0x5C;
constexpr int kSides = 4;  // skin table sides: 0 SAS, 1 US Delta, 2 Russian, 3 Iraqi
const char* const kSideLabels[kSides] = {"SAS", "US DELTA", "RUSSIAN", "IRAQI"};

// Armed -> (intro / briefing) Waiting -> Open -> Done. A level that goes straight into play for more than 10 frames
// is a loaded save (fresh missions always start with an intro or briefing): no screen, no carried kits - the save has
// its own. Carry / CarryWaiting: the same for a linked mission, whose kits come from the previous level.
enum class Phase { Idle, Armed, Waiting, Open, Done, Carry, CarryWaiting };
Phase g_phase = Phase::Idle;
char g_level[32] = {};
int g_armedFrames = 0;
float g_savedMultiplier = 1.0f;
int g_savedDevices[4] = {};

// ---- squad ----
struct Member {
    uint8_t* soldier;
    int role;  // squad slot: 0 Bradley (rifleman), 1 Foley (sniper), 2 Connors (heavy), 3 Jones (engineer)
};
Member g_squad[4];
int g_squadCount = 0;
// Online both players have the screen at once, each his own: both PCs run both of them from what is sent (NetScreen) and draw
// only their own player's. Offline there is the first alone. S = the one being worked on (At).
struct Screen {
    int sel = 0;   // selected soldier
    int row = 0;   // selected option row
    int mrow = 0;  // MISSION tab row: objectives, then TIME OF DAY, TIME FLOW
    int textPage = 0, textPages = 1;  // page of the text shown (BRIEFING tab, MISSION tab descriptions): only for the eye
    int tab = 0;
    bool open = false, ready = false;   // online
    bool amounts = false;   // Left / Right change how many, not what
} g_screens[4];
Screen* S = &g_screens[0];
int g_ticks = 0;   // online: frames since the game began, alike on both PCs
// A level that continues the previous one (Mission4 -> 5A, 11B -> 12A -> 12B): the briefing opens with the carried kit,
// free to change, and the time continues (timeofday.cpp).
bool g_briefingClosed = false, g_briefingMessageSent = false;   // the game's briefing popup closed by us (per level)
bool g_linkedLevel = false;   // this level continues g_linkedFrom
bool g_scriptLevel = false;   // a Lua mission (scripthost.cpp)
std::string g_linkedFrom;     // "Mission4"
enum Row { kRowUniform, kRowFace, kRowVoice, kRowMain, kRowSidearm, kRowLauncher, kRowGrenades, kRowSpecial1, kRowSpecial2, kRowCount };
enum Tab { kTabBriefing, kTabMission, kTabSquad, kTabOverview, kTabCount };
const char* const kTabNames[kTabCount] = {"BRIEFING", "MISSION", "SQUAD", "OVERVIEW"};
bool MapTab() { return S->tab == kTabBriefing || S->tab == kTabMission || S->tab == kTabOverview; }
bool g_mid = false;   // opened during the mission
bool TabAvailable(int t) { return g_mid ? t == kTabSquad : t != kTabOverview || features::OverviewAvailable(); }

// Co-op: players take turns (player 1 first); each edits only the soldiers they control (soldier +0x2B00 = owning
// player, set by the game's squad-to-player mapping FUN_00436f70) with their own device. Single player: one turn.
void ReadObjectives();
int g_turn = 0;
bool Linked() { return features::NetPlayers() >= 2; }
int Players() { return Linked() ? features::NetPlayers() : features::CoopPlayers(); }   // 0 = single player (or a dev split without a session)
int OwnerOf(uint8_t* soldier) { return *reinterpret_cast<int*>(soldier + 0x2B00); }
bool Mine(int i) { return Players() == 0 || OwnerOf(g_squad[i].soldier) == g_turn; }
void Turn(int player) { S = &g_screens[player], g_turn = player; }   // online: from here on it is about his screen
int FirstMine() {
    for (int i = 0; i < g_squadCount; ++i)
        if (Mine(i)) return i;
    return -1;
}

const char* const kRoleNames[4] = {"RIFLEMAN", "SNIPER", "HEAVY WEAPONS", "COMBAT ENGINEER"};

int RoleOf(uint8_t* soldier) {
    auto* unit = *reinterpret_cast<uint8_t**>(soldier + 0x24);
    return unit ? *reinterpret_cast<int8_t*>(unit + 0x1C7) : -1;
}

void NoteSquadLaunchers();

void FindSquad() {
    g_squadCount = 0;
    auto mgr = *reinterpret_cast<const uint8_t* const*>(kCharacters);
    if (!mgr) return;
    const uint8_t team = *reinterpret_cast<const uint8_t*>(kSquadTeam);
    if (team >= mgr[0x10] || 1 >= mgr[0x11]) return;
    auto lists = *reinterpret_cast<const uintptr_t* const*>(mgr + 4);
    if (!lists) return;
    for (uintptr_t s = lists[team * mgr[0x11] + 1]; s && g_squadCount < 4; s = *reinterpret_cast<uintptr_t*>(s + 0x14)) {
        auto* soldier = reinterpret_cast<uint8_t*>(s);
        const int role = RoleOf(soldier);
        if (role < 0 || role > 3 || !*reinterpret_cast<void**>(soldier + 0x2A68)) continue;
        g_squad[g_squadCount++] = {soldier, role};
    }
    std::sort(g_squad, g_squad + g_squadCount, [](const Member& a, const Member& b) { return a.role < b.role; });
    NoteSquadLaunchers();
}

// ---- preview camera ----
// The frame's view is set by FUN_004d66c0 (camera manager [0x63C9D8], camera id per view at +0xEC0C) through
// FUN_0054fdf0(view, pos, rot) at 0x4D672D: pos = eye (cm, y up), rot = angles in degrees (x pitch, y yaw, z roll; the view is
// translate(-pos) * rotY * rotX * rotZ). While the screen is open the eye orbits the selected soldier and the fog
// (graphics.cpp) turns everything a few metres behind him into the backdrop colour.
constexpr uint32_t kSetViewSite = 0x4D672D, kSetView = 0x54FDF0;
constexpr uint32_t kFogColour = 0xFF283038;
constexpr float kFogStart = 300.0f, kFogEnd = 480.0f;  // cm from the eye; the soldier stands 2.8 m away
constexpr float kOrbitDistance = 280.0f, kTargetHeight = 95.0f, kEyeHeight = 125.0f, kOrbitSpeed = 0.45f;  // rad/s
LONGLONG g_orbitStart = 0;

void __fastcall SetView(void* view, void* /*edx*/, float* pos, float* rot) {
    using Fn = void(__thiscall*)(void*, float*, float*);
    bool keepOrbit = false;
#ifndef DS_DIST
    {   // dev: Dev\KeepOrbit = 1 keeps the preview camera after the screen closes (to watch the soldier in play)
        DWORD v = 0, size = sizeof v;
        keepOrbit = g_squadCount && RegGetValueA(HKEY_CURRENT_USER, "Software\\DesertStormFix\\Dev", "KeepOrbit",
                                                 RRF_RT_REG_DWORD, nullptr, &v, &size) == ERROR_SUCCESS && v;
    }
#endif
    if (Linked()) {   // round the soldier chosen by the player whose view this is, if he has the screen open
        const int viewer = features::Viewer();
        if (viewer < 0 || !features::LoadoutOf(viewer) || g_screens[viewer].sel >= g_squadCount) {
            float eye[3], ang[3];
            if (features::FreeCamView(eye, ang) || features::TurretView(eye, ang)) return reinterpret_cast<Fn>(kSetView)(view, eye, ang);
            for (int i = 0; i < 3; ++i) eye[i] = pos[i], ang[i] = rot[i];
            features::NetView(eye, ang);
            features::NoteView(eye, ang);
            return reinterpret_cast<Fn>(kSetView)(view, eye, ang);
        }
        const float* at = reinterpret_cast<const float*>(g_squad[g_screens[viewer].sel].soldier + 0x30);
        const float a = g_ticks / 60.0f * kOrbitSpeed;
        float eye[3] = {at[0] + std::sin(a) * kOrbitDistance, at[1] + kEyeHeight, at[2] + std::cos(a) * kOrbitDistance};
        const float dx = at[0] - eye[0], dy = at[1] + kTargetHeight - eye[1], dz = at[2] - eye[2];
        float ang[3] = {-std::atan2(dy, std::sqrt(dx * dx + dz * dz)) * 57.2957795f, std::atan2(dx, dz) * 57.2957795f, 0.0f};
        reinterpret_cast<Fn>(kSetView)(view, eye, ang);
        if (viewer == features::NetPlayer()) features::SceneFogBegin();
        return;
    }
    if ((g_phase != Phase::Open && !keepOrbit) || S->sel >= g_squadCount || features::OverviewPlaying()) {
        float eye[3], ang[3];
        if (g_phase != Phase::Open && !features::OverviewPlaying() && features::TurretView(eye, ang)) {
            reinterpret_cast<Fn>(kSetView)(view, eye, ang);
            return;
        }
        for (int i = 0; i < 3; ++i) eye[i] = pos[i], ang[i] = rot[i];   // (the game goes on with its own ones)
        features::NetView(eye, ang);
        features::NoteView(eye, ang);
        reinterpret_cast<Fn>(kSetView)(view, eye, ang);
        return;
    }
    const float* at = reinterpret_cast<const float*>(g_squad[S->sel].soldier + 0x30);
    LARGE_INTEGER now, freq;
    QueryPerformanceCounter(&now);
    QueryPerformanceFrequency(&freq);
    if (!g_orbitStart) {
        g_orbitStart = now.QuadPart;
#ifndef DS_DIST
        dslog::Write("[dev] Customise camera: game eye %.0f %.0f %.0f rot %.3f %.3f %.3f, soldier %.0f %.0f %.0f", pos[0],
                     pos[1], pos[2], rot[0], rot[1], rot[2], at[0], at[1], at[2]);
#endif
    }
    const float t = static_cast<float>(now.QuadPart - g_orbitStart) / static_cast<float>(freq.QuadPart);
    const float a = t * kOrbitSpeed;
    float eye[3] = {at[0] + std::sin(a) * kOrbitDistance, at[1] + kEyeHeight, at[2] + std::cos(a) * kOrbitDistance};
    const float dx = at[0] - eye[0], dy = at[1] + kTargetHeight - eye[1], dz = at[2] - eye[2];
    constexpr float kDeg = 57.2957795f;  // the angles are in degrees (pitch > 0 looks down)
    float ang[3] = {-std::atan2(dy, std::sqrt(dx * dx + dz * dz)) * kDeg, std::atan2(dx, dz) * kDeg, 0.0f};
    reinterpret_cast<Fn>(kSetView)(view, eye, ang);
    features::SceneFogBegin();
}

// Tutorial / objective bar (FUN_00486d20, drawn after the HUD passes from the render loop): hidden on the screen.
constexpr uint32_t kObjectiveBarSite = 0x40F2AF, kObjectiveBar = 0x486D20;
void __cdecl ObjectiveBar() {
    if (Linked()) {   // runs on both PCs, seen or not
        const bool hide = features::HudUnseen();
        if (hide) features::ShowDrawing(false);
        reinterpret_cast<void(__cdecl*)()>(kObjectiveBar)();
        if (hide) features::ShowDrawing(true);
        return;
    }
    if (!features::CustomiseHidesHud()) reinterpret_cast<void(__cdecl*)()>(kObjectiveBar)();
}

// ---- skins ----
uint8_t* SkinEntry(int uniform, int role, int index) {
    const int k = uniform * 4 + role;
    const int n = reinterpret_cast<int*>(kSkinCount)[k];
    auto* table = reinterpret_cast<uint8_t**>(kSkinTable)[k];
    if (!table || index < 0 || index >= n) return nullptr;
    return table + index * kSkinEntrySize;
}

// Faces offered: every row except the Training variants (texture name ending in a digit + 'T', e.g. Hero01_US_01T);
// mods append their rows after those (mods.cpp), so they are skipped wherever they are.
bool Selectable(int uniform, int role, int index) {
    const uint8_t* entry = SkinEntry(uniform, role, index);
    if (!entry) return false;
    const char* tex = reinterpret_cast<const char*>(entry + 4);
    const size_t len = strlen(tex);
    return !(len >= 2 && (tex[len - 1] == 'T' || tex[len - 1] == 't') && tex[len - 2] >= '0' && tex[len - 2] <= '9');
}

int SkinCount(int uniform, int role) { return reinterpret_cast<int*>(kSkinCount)[uniform * 4 + role]; }

// Uniforms: SAS, US Delta, Russian and Iraqi, plus the mods' uniform variants (.skin "uniform name", features::SkinVariants) - rows
// of the same tables, told apart by texture. A variant row is a uniform choice for its soldier, not another soldier.
std::string OptionOf(int uniform, int role, int index) {
    const uint8_t* entry = SkinEntry(uniform, role, index);
    if (!entry) return "";
    for (const features::SkinVariant& v : features::SkinVariants())
        if (v.uniform == uniform && v.role == role && _stricmp(v.texture.c_str(), reinterpret_cast<const char*>(entry + 4)) == 0)
            return v.name;
    return "";
}

bool InOption(int uniform, int role, int index, const std::string& option) {
    return Selectable(uniform, role, index) && OptionOf(uniform, role, index) == option;
}

struct UniformOption {
    int uniform;
    std::string name;  // "" = plain SAS / US Delta
};

std::vector<UniformOption> UniformOptions(int role) {
    std::vector<UniformOption> out;
    for (int u = 0; u < kSides; ++u) {
        std::vector<std::string> names;
        for (int i = 0, n = SkinCount(u, role); i < n; ++i)
            if (Selectable(u, role, i)) {
                const std::string o = OptionOf(u, role, i);
                if (std::find(names.begin(), names.end(), o) == names.end()) names.push_back(o);
            }
        std::stable_partition(names.begin(), names.end(), [](const std::string& s) { return s.empty(); });
        for (const std::string& s : names) out.push_back({u, s});
    }
    return out;
}

std::string UniformLabel(int uniform, int role, int index) {
    const std::string o = OptionOf(uniform, role, index);
    return !o.empty() ? o : uniform >= 0 && uniform < kSides ? kSideLabels[uniform] : "?";
}

// Next row of the same uniform from `index` in direction dir (dir 0: `index` itself if it fits, else the next one).
int StepSkin(int uniform, int role, int index, int dir, const std::string& option = "") {
    const int n = SkinCount(uniform, role);
    if (n <= 0) return -1;
    int i = ((index % n) + n) % n;
    if (dir == 0 && InOption(uniform, role, i, option)) return i;
    const int step = dir < 0 ? -1 : 1;
    for (int k = 0; k < n; ++k) {
        i = (i + step + n) % n;
        if (InOption(uniform, role, i, option)) return i;
    }
    return -1;
}

// The soldier's current skin as (uniform, index); false if not in the skin tables.
bool CurrentSkin(uint8_t* soldier, int role, int& uniform, int& index) {
    auto* entry = *reinterpret_cast<uint8_t**>(soldier + 0x2A68);
    for (int u = 0; u < kSides; ++u)
        for (int i = 0, n = reinterpret_cast<int*>(kSkinCount)[u * 4 + role]; i < n; ++i)
            if (SkinEntry(u, role, i) == entry) {
                uniform = u, index = i;
                return true;
            }
    return false;
}

const char* NamePart(uint8_t* entry, int offset) {
    auto* rec = entry ? *reinterpret_cast<const char**>(entry + offset) : nullptr;
    return rec ? rec : "";
}

void ApplySkin(uint8_t* soldier, uint8_t* entry) {
    using Apply = void(__thiscall*)(void*, void*);
    using LoadPending = void(__thiscall*)(void*, void*, int);  // (progress callback, its argument) - ret 8
    reinterpret_cast<Apply>(0x435BE0)(soldier, entry);
    reinterpret_cast<LoadPending>(0x54A3E0)(*reinterpret_cast<void**>(kTextureManager), nullptr, 0);
}

// ---- kit ----
enum class Slot { Main, Sidearm, Launcher, Grenades, Special };

// Weapons by class (definition +0xC0: 0 AK, 1 SMG, 2 sniper, 3 pistol, 4 MG, 5 rockets, 7 frag, 10 shotgun, 11 smoke,
// 12 M16A2 - see rumble.cpp).
bool InSlot(uint8_t* def, Slot slot) {
    const int cls = *reinterpret_cast<int*>(def + 0xC0);
    return slot == Slot::Main       ? (cls == 0 || cls == 1 || cls == 2 || cls == 4 || cls == 10 || cls == 12)
           : slot == Slot::Sidearm  ? cls == 3
           : slot == Slot::Launcher ? cls == 5
           : slot == Slot::Grenades ? (cls == 7 || cls == 11)
                                    : true;                 // special: told apart by KitSlotOf alone
}

// The soldier's weapons in a slot: (item, definition).
std::vector<std::pair<uint8_t*, uint8_t*>> KitItems(uint8_t* soldier, Slot slot) {
    std::vector<std::pair<uint8_t*, uint8_t*>> out;
    auto* inv = *reinterpret_cast<uint8_t***>(soldier + 0x26B8);
    if (!inv) return out;
    for (int i = 0; i < 25; ++i) {
        uint8_t* it = inv[i];
        if (!it || *reinterpret_cast<int*>(it + 4) != 6) continue;
        auto* def = *reinterpret_cast<uint8_t**>(it + 0x24);
        // (and a kit weapon of that slot by its Weaps.txt row: the airstrike designator is class 5 like the LAWs)
        if (slot == Slot::Special && *reinterpret_cast<int*>(it + 8) != -1) continue;   // the mission's own (numbered) stays
        if (def && *reinterpret_cast<int*>(def) == 5 && *reinterpret_cast<const char**>(def + 4) && InSlot(def, slot) &&
            features::KitSlotOf(*reinterpret_cast<const char**>(def + 4)) == static_cast<int>(slot))
            out.push_back({it, def});
    }
    return out;
}

// Mission objectives that need a launcher (tanks, SCUDs): the squad never loses its last one on this screen or by a
// carried kit if the mission handed one out. g_squadLaunchers = the squad had one when FindSquad ran (before any
// choice was applied).
bool g_squadLaunchers = false;

bool LauncherElsewhere(uint8_t* soldier) {
    for (int i = 0; i < g_squadCount; ++i)
        if (g_squad[i].soldier != soldier && !KitItems(g_squad[i].soldier, Slot::Launcher).empty()) return true;
    return false;
}

void NoteSquadLaunchers() { g_squadLaunchers = g_squadCount && LauncherElsewhere(nullptr); }

bool MayDropLauncher(uint8_t* soldier) { return !g_squadLaunchers || LauncherElsewhere(soldier); }

// The launcher slot: all launcher items go and the new type comes with as many rockets. The game keeps a stack of
// launchers as one item per launcher with every rocket on the first (Connors' three LAWs in Missions 4, 6, 8: 3, 0,
// 0 - a launcher holds 1, so 3 can't be set on one item), so the new stack is built the same way: one give per
// rocket, each merged onto the first by AddItem. "" = none.
bool SwapLauncher(uint8_t* soldier, const std::string& want) {
    auto items = KitItems(soldier, Slot::Launcher);
    if (want.empty() && !items.empty() && !MayDropLauncher(soldier)) return false;
    if (items.empty()) return want.empty() || features::KitSwap(soldier, nullptr, want, 2);
    int rockets = 0;
    for (auto& [item, def] : items) rockets += features::KitRounds(item);
    rockets = std::clamp(rockets, 1, 9);
    if (!features::KitSwap(soldier, items[0].first, want, 2, want.empty() ? 0 : 1)) return false;
    for (size_t k = 1; k < items.size(); ++k) features::KitSwap(soldier, items[k].first, "", 2);
    if (!want.empty())
        for (int k = 1; k < rockets; ++k) features::KitSwap(soldier, nullptr, want, 2, 1);
    return true;
}

// A weapon's name as the game shows it (catalog text by its id, a mod's display name), else the id.
const char* WeaponLabel(uint8_t* def) {
    const uint32_t hash = *reinterpret_cast<const uint32_t*>(def + 0x80);
    const char* text = features::ModText(hash);
    if (!text) text = features::GameText(hash);
    if (text && *text) return text;
    const char* name = *reinterpret_cast<const char**>(def + 4);
    return strncmp(name, "US_WPN_", 7) ? name : name + 7;
}

void KitText(uint8_t* soldier, Slot slot, char* out, size_t n) {
    out[0] = 0;
    for (auto& [item, def] : KitItems(soldier, slot)) {
        if (out[0]) strncat_s(out, n, ", ", _TRUNCATE);
        strncat_s(out, n, WeaponLabel(def), _TRUNCATE);
    }
    if (!out[0]) strcpy_s(out, n, "-");
}

// The preview shows each soldier with their main weapon in hand: held item set at once (FUN_0042ec10(soldier, item,
// 1) - the 1 skips the switching animation) and the world run at normal speed for a moment (g_settleUntil) so the
// upper-body pose follows (frozen time left a soldier who started the mission with his knife out still holding it).
DWORD g_settleUntil = 0;

void Settle() { g_settleUntil = GetTickCount() + 3000; }

void HoldMain(uint8_t* soldier);

// The soldier's faction: the side of the skin table his skin is in, -1 if none.
int SideOf(uint8_t* soldier) {
    int uniform = -1, index = 0;
    const int role = RoleOf(soldier);
    return role >= 0 && role < 4 && CurrentSkin(soldier, role, uniform, index) ? uniform : -1;
}

// Left / Right on a kit row: the next weapon this level can hand out for the slot (launcher: or none) - the soldier's
// own faction's weapons first, then the others (each group in the usual order).
void ChangeKit(uint8_t* soldier, Slot slot, int dir) {
    const int s = static_cast<int>(slot);
    std::vector<std::string> choices = features::KitChoices(s);
    if (const int side = SideOf(soldier); side >= 0)
        std::stable_partition(choices.begin(), choices.end(),
                              [&](const std::string& w) { return (features::WeaponFactions(w.c_str()) >> side) & 1; });
    if (slot == Slot::Launcher && (KitItems(soldier, slot).empty() || MayDropLauncher(soldier))) choices.insert(choices.begin(), "");
    if (choices.size() < 2 && !(choices.size() == 1 && KitItems(soldier, slot).empty())) return;
    auto items = KitItems(soldier, slot);
    uint8_t* cur = items.empty() ? nullptr : items[0].first;
    const std::string curName = items.empty() ? "" : *reinterpret_cast<const char**>(items[0].second + 4);
    const int n = static_cast<int>(choices.size());
    int idx = -1;
    for (int i = 0; i < n; ++i)
        if (_stricmp(choices[i].c_str(), curName.c_str()) == 0) idx = i;
    const int next = idx < 0 ? (dir > 0 ? 0 : n - 1) : (idx + dir + n) % n;
    if (next == idx) return;
    if (slot == Slot::Launcher ? !SwapLauncher(soldier, choices[next])
                               : !features::KitSwap(soldier, cur, choices[next], s))
        return;   // (no settle: running time let the game switch a freshly made gun back to the knife)
    dslog::Write("Customise: kit %d %s -> %s", s, curName.empty() ? "(none)" : curName.c_str(),
                 choices[next].empty() ? "(none)" : choices[next].c_str());
}

// ---- the two special slots and the amounts ----
// Which special item each of the two rows shows, by role. Kept while the screen is used so that changing one row never
// moves the other; rebuilt from what the soldier carries whenever it no longer fits.
std::string g_special[4][2];

std::string IdOf(uint8_t* def) { return *reinterpret_cast<const char**>(def + 4); }

std::string SpecialAt(const Member& m, int k) {
    std::vector<std::string> have;
    for (auto& [item, def] : KitItems(m.soldier, Slot::Special))
        if (std::find(have.begin(), have.end(), IdOf(def)) == have.end()) have.push_back(IdOf(def));
    std::sort(have.begin(), have.end());
    std::string* slot = g_special[m.role & 3];
    for (int i = 0; i < 2; ++i)
        if (std::find(have.begin(), have.end(), slot[i]) == have.end() || (i == 1 && slot[1] == slot[0])) slot[i].clear();
    for (const std::string& id : have)
        if (id != slot[0] && id != slot[1]) {
            if (slot[0].empty()) slot[0] = id;
            else if (slot[1].empty()) slot[1] = id;
        }
    return slot[k];
}

void SetSpecial(const Member& m, int k, const std::string& want) {
    const std::string cur = SpecialAt(m, k);
    if (_stricmp(cur.c_str(), want.c_str()) == 0) return;
    if (!want.empty() && !features::KitSwap(m.soldier, nullptr, want, 4)) return;
    for (auto& [item, def] : KitItems(m.soldier, Slot::Special))
        if (!cur.empty() && IdOf(def) == cur) features::KitSwap(m.soldier, item, "", 4);
    g_special[m.role & 3][k] = want;
    dslog::Write("Customise: special %d %s -> %s", k + 1, cur.empty() ? "(none)" : cur.c_str(), want.empty() ? "(none)" : want.c_str());
}

std::vector<std::string> SpecialChoices(const Member& m, int k) {
    const std::string other = SpecialAt(m, 1 - k);
    std::vector<std::string> out = {""};
    for (const std::string& c : features::KitChoices(4))
        if (_stricmp(c.c_str(), other.c_str()) != 0) out.push_back(c);
    return out;
}

void ChangeSpecial(const Member& m, int k, int dir) {
    const std::vector<std::string> choices = SpecialChoices(m, k);
    const std::string cur = SpecialAt(m, k);
    const int n = static_cast<int>(choices.size());
    int idx = 0;
    for (int i = 0; i < n; ++i)
        if (_stricmp(choices[i].c_str(), cur.c_str()) == 0) idx = i;
    SetSpecial(m, k, choices[(idx + dir + n) % n]);
}

// The items a row's amount is about, one group per type (a stack of launchers is several items of one type).
std::vector<std::vector<uint8_t*>> AmountItems(const Member& m, int row) {
    const Slot slot = row == kRowMain ? Slot::Main : row == kRowSidearm ? Slot::Sidearm : row == kRowLauncher ? Slot::Launcher
                      : row == kRowGrenades ? Slot::Grenades : Slot::Special;
    std::vector<std::vector<uint8_t*>> out;
    if (row < kRowMain) return out;
    const std::string only = slot == Slot::Special ? SpecialAt(m, row - kRowSpecial1) : "";
    std::vector<std::string> ids;
    for (auto& [item, def] : KitItems(m.soldier, slot)) {
        if (slot == Slot::Special && IdOf(def) != only) continue;
        const size_t at = std::find(ids.begin(), ids.end(), IdOf(def)) - ids.begin();
        if (at == ids.size()) ids.push_back(IdOf(def)), out.emplace_back();
        out[at].push_back(item);
        if (slot == Slot::Main || slot == Slot::Sidearm) break;   // the one the row changes
    }
    return out;
}

int MostAmount(int row) { return row == kRowMain || row == kRowSidearm ? 20 : row == kRowGrenades ? 8 : 6; }

int Amount(const Member& m, int row) {
    const auto groups = AmountItems(m, row);
    if (groups.empty()) return 0;
    int n = 0;
    for (uint8_t* item : groups[0]) n += features::KitAmount(item);
    return n;
}

void SetAmount(const Member& m, int row, int n) {
    if (row == kRowLauncher || row >= kRowSpecial1) {   // one item per rocket / charge: all out, then n anew
        const int slot = row == kRowLauncher ? 2 : 4;
        for (const auto& group : AmountItems(m, row)) {
            const std::string id = IdOf(*reinterpret_cast<uint8_t**>(group[0] + 0x24));
            for (uint8_t* item : group) features::KitSwap(m.soldier, item, "", slot);
            if (slot == 4) features::KitSwap(m.soldier, nullptr, id, slot, n);
            else
                for (int k = 0; k < n; ++k) features::KitSwap(m.soldier, nullptr, id, slot, 1);
        }
        return;
    }
    for (const auto& group : AmountItems(m, row))
        for (size_t i = 0; i < group.size(); ++i) features::SetKitAmount(group[i], i ? 0 : n);   // a stack: all on the first
}

void ChangeAmount(const Member& m, int row, int dir) {
    const int cur = Amount(m, row);
    if (!cur) return;
    const int next = std::clamp(cur + dir, 1, std::max(cur, MostAmount(row)));
    if (next == cur) return;
    SetAmount(m, row, next);
    dslog::Write("Customise: row %d amount %d -> %d", row, cur, next);
}

// ---- remembered choices (registry Enhancements\Loadout<SP|Coop><role> = "uniform;face;main;sidearm;launcher") ----
constexpr char kRegKey[] = "SOFTWARE\\Pivotal Games\\Conflict Desert Storm\\Enhancements";

// The exe has no manifest, so HKLM writes normally land in the VirtualStore. Where virtualization is off (or the key
// is locked down) HKLM refuses with ERROR_ACCESS_DENIED - the values then go to the same path under HKCU. Reads take
// HKCU first: a value is only there while HKLM can't be written (a successful HKLM write removes the HKCU copy).
bool OpenChoiceKey(HKEY* key, bool* fallback) {
    LSTATUS r = RegCreateKeyExA(HKEY_LOCAL_MACHINE, kRegKey, 0, nullptr, 0, KEY_SET_VALUE, nullptr, key, nullptr);
    *fallback = r == ERROR_ACCESS_DENIED;
    if (*fallback) r = RegCreateKeyExA(HKEY_CURRENT_USER, kRegKey, 0, nullptr, 0, KEY_SET_VALUE, nullptr, key, nullptr);
    return r == ERROR_SUCCESS;
}
void SetChoiceString(HKEY key, bool fallback, const std::string& name, const std::string& value) {
    RegSetValueExA(key, name.c_str(), 0, REG_SZ, reinterpret_cast<const BYTE*>(value.c_str()),
                   static_cast<DWORD>(value.size() + 1));
    if (!fallback) RegDeleteKeyValueA(HKEY_CURRENT_USER, kRegKey, name.c_str());  // no stale HKCU copy
}
bool GetChoiceString(const std::string& name, char* buf, DWORD size) {
    DWORD n = size;
    if (RegGetValueA(HKEY_CURRENT_USER, kRegKey, name.c_str(), RRF_RT_REG_SZ, nullptr, buf, &n) == ERROR_SUCCESS)
        return true;
    n = size;
    return RegGetValueA(HKEY_LOCAL_MACHINE, kRegKey, name.c_str(), RRF_RT_REG_SZ, nullptr, buf, &n) == ERROR_SUCCESS;
}

std::string ChoiceValue(int role) {
    char name[32];
    snprintf(name, sizeof name, "Loadout%s%d", *reinterpret_cast<int*>(0x606410) ? "Coop" : "SP", role);
    return name;
}

void HoldMain(uint8_t* soldier) {
    auto items = KitItems(soldier, Slot::Main);
    if (items.empty()) items = KitItems(soldier, Slot::Sidearm);   // a mission kit without a main weapon
    if (items.empty()) return;
    using Hold = void(__thiscall*)(void*, void*, int);
    // Once when the screen opens: the game's own animated switch (argument 3 = 0, as the inventory does), so a soldier
    // left in the intro's knife stance (the main weapon already counts as held) really draws it - the held item is
    // cleared first (instant, the game falls back to the knife) so the switch runs. Weapons changed on the screen then
    // go straight into the hands (KitSwap) - an animated switch to a freshly made weapon left it slung on the back.
    if (*reinterpret_cast<uint8_t**>(soldier + 0x26B0) == items[0].first) reinterpret_cast<Hold>(0x42EC10)(soldier, nullptr, 1);
    reinterpret_cast<Hold>(0x42EC10)(soldier, items[0].first, 0);
}

// Grenades: every grenade item the soldier has, as "id+id" (sorted), "-" for none.
std::string GrenadeSet(uint8_t* soldier) {
    std::vector<std::string> ids;
    for (auto& [item, def] : KitItems(soldier, Slot::Grenades)) ids.push_back(*reinterpret_cast<const char**>(def + 4));
    std::sort(ids.begin(), ids.end());
    ids.erase(std::unique(ids.begin(), ids.end()), ids.end());
    std::string out;
    for (const std::string& id : ids) out += (out.empty() ? "" : "+") + id;
    return out.empty() ? "-" : out;
}

// Replaces all grenades with a set: 2 of each type in a mixed set, 4 of a single type.
void SetGrenades(uint8_t* soldier, const std::string& set) {
    for (auto& [item, def] : KitItems(soldier, Slot::Grenades)) features::KitSwap(soldier, item, "", 3);
    if (set == "-") return;
    std::vector<std::string> ids;
    for (size_t a = 0; a < set.size();) {
        size_t b = set.find('+', a);
        if (b == std::string::npos) b = set.size();
        ids.push_back(set.substr(a, b - a));
        a = b + 1;
    }
    for (const std::string& id : ids)
        for (int k = 0; k < (ids.size() == 1 ? 2 : 1); ++k) features::KitSwap(soldier, nullptr, id, 3);  // 2 per give
}

// The grenade sets on offer: every unlocked type together, then each type alone.
std::vector<std::string> GrenadeChoices() {
    std::vector<std::string> types = features::KitChoices(3);
    std::sort(types.begin(), types.end());
    std::vector<std::string> out;
    if (types.size() > 1) {
        std::string all;
        for (const std::string& t : types) all += (all.empty() ? "" : "+") + t;
        out.push_back(all);
    }
    for (const std::string& t : types) out.push_back(t);
    return out;
}

void ChangeGrenades(uint8_t* soldier, int dir) {
    const std::vector<std::string> choices = GrenadeChoices();
    if (choices.empty()) return;
    const std::string cur = GrenadeSet(soldier);
    const int n = static_cast<int>(choices.size());
    int idx = -1;
    for (int i = 0; i < n; ++i)
        if (_stricmp(choices[i].c_str(), cur.c_str()) == 0) idx = i;
    const int next = idx < 0 ? (dir > 0 ? 0 : n - 1) : (idx + dir + n) % n;
    if (next == idx) return;
    SetGrenades(soldier, choices[next]);
    dslog::Write("Customise: grenades %s -> %s", cur.c_str(), choices[next].c_str());
}

// A soldier's kit as "uniform;face;main;sidearm;launcher;grenades" (- = none).
std::string CurrentChoice(const Member& m) {
    int uniform = 0, index = 0;
    if (!CurrentSkin(m.soldier, m.role, uniform, index)) uniform = index = -1;
    std::string v = std::to_string(uniform) + ";" + std::to_string(index);
    for (Slot slot : {Slot::Main, Slot::Sidearm, Slot::Launcher}) {
        auto items = KitItems(m.soldier, slot);
        v += ";";
        v += items.empty() ? "-" : *reinterpret_cast<const char**>(items[0].second + 4);
    }
    v += ";" + GrenadeSet(m.soldier);
    for (int k = 0; k < 2; ++k) {
        const std::string id = SpecialAt(m, k);
        v += ";" + (id.empty() ? "-" : id);
    }
    for (int row = kRowMain; row < kRowCount; ++row) v += (row == kRowMain ? ";" : ",") + std::to_string(Amount(m, row));
    return v;
}

// Mission 1 with two players: Foley starts in his cell and has nothing until he is let out (soldier +0x284 bit 0x200 is cleared
// then, see FreePrisoners). At the opening he always is one, whether the mission has set the bit yet or not.
bool Prisoner(uint8_t* soldier) {
    if (_stricmp(g_level, "VS_MISSION1.ENV") && _stricmp(g_level, "MISSION1.ENV")) return false;
    return (*reinterpret_cast<uint32_t*>(soldier + 0x284) & 0x200) || (!g_mid && RoleOf(soldier) == 1);
}

// What is remembered of him for the next mission: a prisoner's empty hands aren't a choice, his weapons stay as they were.
std::string KeptChoice(const Member& m, const std::string& before) {
    const std::string now = CurrentChoice(m);
    if (!Prisoner(m.soldier)) return now;
    size_t a = now.find(';'), b = before.find(';');
    if (a != std::string::npos) a = now.find(';', a + 1);
    if (b != std::string::npos) b = before.find(';', b + 1);
    return a == std::string::npos || b == std::string::npos ? before : now.substr(0, a) + before.substr(b);
}

// Applies a kit string where it still fits (weapons found in this mode and loadable in this level).
void ApplyChoice(const Member& m, const std::string& value) {
    std::vector<std::string> part;
    for (size_t a = 0; a <= value.size();) {
        size_t b = value.find(';', a);
        if (b == std::string::npos) b = value.size();
        part.push_back(value.substr(a, b - a));
        a = b + 1;
    }
    if (part.size() < 5) return;
    const int uniform = atoi(part[0].c_str()), index = atoi(part[1].c_str());
    if (uniform >= 0 && uniform < kSides && index >= 0 && index < SkinCount(uniform, m.role) && Selectable(uniform, m.role, index))
        if (uint8_t* entry = SkinEntry(uniform, m.role, index))
            if (entry != *reinterpret_cast<uint8_t**>(m.soldier + 0x2A68)) ApplySkin(m.soldier, entry);
    if (Prisoner(m.soldier)) return dslog::Write("Customise: %s is a prisoner - no weapons until he is free", kRoleNames[m.role]);
    const Slot slots[3] = {Slot::Main, Slot::Sidearm, Slot::Launcher};
    for (int k = 0; k < 3; ++k) {
        const std::string& want = part[2 + k];
        auto items = KitItems(m.soldier, slots[k]);
        const std::string cur = items.empty() ? "-" : *reinterpret_cast<const char**>(items[0].second + 4);
        if (_stricmp(cur.c_str(), want.c_str()) == 0) continue;
        if (want == "-") {
            if (slots[k] == Slot::Launcher) SwapLauncher(m.soldier, "");   // (kept if it is the squad's last one)
            continue;
        }
        const std::vector<std::string> choices = features::KitChoices(k);
        if (std::find_if(choices.begin(), choices.end(), [&](const std::string& c) { return _stricmp(c.c_str(), want.c_str()) == 0; }) == choices.end())
            continue;   // not found in this mode yet / not loadable here
        if (slots[k] == Slot::Launcher)
            SwapLauncher(m.soldier, want);
        else
            features::KitSwap(m.soldier, items.empty() ? nullptr : items[0].first, want, k);
    }
    if (part.size() > 5 && _stricmp(part[5].c_str(), GrenadeSet(m.soldier).c_str()) != 0) {
        const std::vector<std::string> g = GrenadeChoices();
        if (part[5] == "-" || std::find_if(g.begin(), g.end(), [&](const std::string& c) { return _stricmp(c.c_str(), part[5].c_str()) == 0; }) != g.end())
            SetGrenades(m.soldier, part[5]);
    }
    if (part.size() > 7) {
        for (int k = 0; k < 2; ++k)   // both cleared of what goes first, so the two can trade places
            if (_stricmp(SpecialAt(m, k).c_str(), part[6 + k] == "-" ? "" : part[6 + k].c_str()) != 0) SetSpecial(m, k, "");
        const std::vector<std::string> may = features::KitChoices(4);
        for (int k = 0; k < 2; ++k)
            if (std::find_if(may.begin(), may.end(), [&](const std::string& c) { return _stricmp(c.c_str(), part[6 + k].c_str()) == 0; }) != may.end())
                SetSpecial(m, k, part[6 + k]);
    }
    if (part.size() > 8) {   // amounts, one per row from the main weapon on; 0 = leave
        const char* p = part[8].c_str();
        for (int row = kRowMain; row < kRowCount && *p; ++row) {
            const int n = atoi(p);
            if (n > 0 && n != Amount(m, row)) SetAmount(m, row, std::min(n, MostAmount(row)));
            p += strcspn(p, ",");
            if (*p) ++p;
        }
    }
}

std::vector<std::string> SplitChoice(const std::string& value) {
    std::vector<std::string> part;
    for (size_t a = 0; a <= value.size();) {
        size_t b = value.find(';', a);
        if (b == std::string::npos) b = value.size();
        part.push_back(value.substr(a, b - a));
        a = b + 1;
    }
    return part;
}

void SaveChoices() {
    if (features::ProbeTest()) return;   // test runs leave the user's choices alone
    HKEY key;
    bool fallback;
    if (!OpenChoiceKey(&key, &fallback)) return;
    for (int i = 0; i < g_squadCount; ++i)
        if (!Linked() || OwnerOf(g_squad[i].soldier) == features::NetPlayer()) {
            char before[512] = {};
            GetChoiceString(ChoiceValue(g_squad[i].role), before, sizeof before);
            const std::string keep = KeptChoice(g_squad[i], before);
            if (!keep.empty()) SetChoiceString(key, fallback, ChoiceValue(g_squad[i].role), keep);
        }
    RegCloseKey(key);
}

// Online: every soldier as his player left him last, agreed on in the lobby (or at the end of the last briefing), the same on
// both PCs. The team chosen by the host goes before a remembered SAS or US uniform.
char g_netKits[4][features::kKitText] = {};
int g_team = 0;
bool g_newGame = true;
void ApplyNetKits() {
    for (int i = 0; i < g_squadCount; ++i) {
        std::string kit = g_netKits[g_squad[i].role];
        if (kit.empty()) continue;
        const int uniform = atoi(kit.c_str());
        size_t cut = kit.find(';');
        if (g_newGame && (uniform == 0 || uniform == 1) && uniform != g_team && cut != std::string::npos && (cut = kit.find(';', cut + 1)) != std::string::npos)
            kit = "-1;-1" + kit.substr(cut);
        ApplyChoice(g_squad[i], kit);
        dslog::Write("Customise: %s - %s", kRoleNames[g_squad[i].role], kit.c_str());
        dslog::Write("Customise: %s now %s", kRoleNames[g_squad[i].role], CurrentChoice(g_squad[i]).c_str());
    }
}

void ApplyChoices() {
    for (auto& r : g_special) r[0].clear(), r[1].clear();   // (a new level: on every PC alike)
    if (Linked()) return ApplyNetKits();
    for (int i = 0; i < g_squadCount; ++i) {
        char buf[512] = {};
        if (!GetChoiceString(ChoiceValue(g_squad[i].role), buf, sizeof buf)) continue;
        ApplyChoice(g_squad[i], buf);
        dslog::Write("Customise: %s - last choices applied", kRoleNames[g_squad[i].role]);
    }
}

// ---- Lua missions (scripthost.cpp): a mission script's own loadout rules ----
// game.kit(id, {...}) forces a soldier's uniform (skin texture) and kit (weapon ids, "-" = none) and locks those rows;
// game.briefing(text) is the BRIEFING tab's text; game.loadout(false) skips the screen (the kits still apply). Rules
// belong to the running .lua level (features::ScriptLevelActive) and are cleared when the next one starts.
struct ScriptKit {
    std::string uniform;   // skin texture, "" = keep
    std::string slot[4];   // main, sidearm, launcher, grenades: weapon id ("a+b" grenade set), "-" none, "" keep
    bool lock = true;
};
std::map<int, ScriptKit> g_scriptKits;   // by script id (object +8)
bool g_scriptLoadout = true;
std::string g_scriptBriefing;

const ScriptKit* KitRule(uint8_t* soldier) {
    if (!features::ScriptLevelActive() || !soldier) return nullptr;
    auto it = g_scriptKits.find(*reinterpret_cast<int*>(soldier + 8));
    return it == g_scriptKits.end() ? nullptr : &it->second;
}

const char* ItemId(const std::pair<uint8_t*, uint8_t*>& item) { return *reinterpret_cast<const char**>(item.second + 4); }

void ApplyScriptKit(uint8_t* soldier, const ScriptKit& k) {
    const int role = RoleOf(soldier);
    if (!k.uniform.empty() && role >= 0 && role < 4) {
        [&] {
            for (int u = 0; u < kSides; ++u)
                for (int i = 0, n = SkinCount(u, role); i < n; ++i)
                    if (uint8_t* e = SkinEntry(u, role, i); e && _stricmp(reinterpret_cast<const char*>(e + 4), k.uniform.c_str()) == 0) {
                        if (e != *reinterpret_cast<uint8_t**>(soldier + 0x2A68)) ApplySkin(soldier, e);
                        return;
                    }
            dslog::Write("[fail] Customise: mission uniform %s not in the skin tables", k.uniform.c_str());
        }();
    }
    const Slot slots[3] = {Slot::Main, Slot::Sidearm, Slot::Launcher};
    for (int s = 0; s < 3; ++s) {
        const std::string& want = k.slot[s];
        if (want.empty()) continue;
        auto items = KitItems(soldier, slots[s]);
        size_t keep = 0;
        if (want != "-") {
            if (items.empty() || _stricmp(ItemId(items[0]), want.c_str()) != 0) {
                if (!features::KitSwap(soldier, items.empty() ? nullptr : items[0].first, want, s)) continue;
                items = KitItems(soldier, slots[s]);
            }
            keep = 1;   // one of that slot; the rest go
        }
        for (size_t j = keep; j < items.size(); ++j) features::KitSwap(soldier, items[j].first, "", s);
    }
    if (!k.slot[3].empty()) SetGrenades(soldier, k.slot[3]);
    if (KitItems(soldier, Slot::Main).empty()) {   // no main weapon: the sidearm in his hands, not the knife
        auto side = KitItems(soldier, Slot::Sidearm);
        if (!side.empty()) reinterpret_cast<void(__thiscall*)(void*, void*, int)>(0x42EC10)(soldier, side[0].first, 1);
    }
    dslog::Write("Customise: mission kit for %d applied (%s / %s / %s / %s / %s)", *reinterpret_cast<int*>(soldier + 8),
                 k.uniform.empty() ? "-" : k.uniform.c_str(), k.slot[0].c_str(), k.slot[1].c_str(), k.slot[2].c_str(),
                 k.slot[3].c_str());
}

void ApplyScriptKits() {
    if (!features::ScriptLevelActive()) return;
    auto* mgr = *reinterpret_cast<uint8_t**>(0x63C9A0);
    auto* table = mgr ? *reinterpret_cast<uint8_t***>(mgr + 0x30) : nullptr;
    if (!table) return;
    for (const auto& [id, rule] : g_scriptKits)
        if (uint8_t* soldier = table[id]) ApplyScriptKit(soldier, rule);
}

// ---- linked missions: the squad's kit carries on between levels that continue the same operation (Mission4 ->
// Mission5A, Mission11B -> Mission12A -> Mission12B). While a linked level is played the kits are
// snapshotted (every 2 s, registry Carry<role> + CarryFrom, per mode); the next level of the chain applies them instead
// of its own starting kits and skips the customise screen.
const char* const kChains[][4] = {{"Mission4", "Mission5A", nullptr}, {"Mission11B", "Mission12A", "Mission12B", nullptr}};

std::string LevelBase(const char* level) {
    std::string b = level;
    const size_t dot = b.find('.');
    return dot == std::string::npos ? b : b.substr(0, dot);
}

// A Lua mission that sets its own kits. One that runs on a game mission (--@base) has that mission's, so the player's
// remembered choices apply as they do there.
bool OwnKits() { return features::ScriptLevelActive() && !features::ScriptBase()[0]; }
// Boot camp hands out what its lessons need: open to changes, but nothing is changed unasked or remembered.
bool BootCamp() { return _strnicmp(features::ScriptBase(), "Training", 8) == 0; }

bool ChainNext(const std::string& from, const std::string& to) {
    for (auto& chain : kChains)
        for (int i = 0; chain[i] && chain[i + 1]; ++i)
            if (_stricmp(chain[i], from.c_str()) == 0 && _stricmp(chain[i + 1], to.c_str()) == 0) return true;
    return false;
}

bool ChainHasNext(const std::string& level) {
    for (auto& chain : kChains)
        for (int i = 0; chain[i] && chain[i + 1]; ++i)
            if (_stricmp(chain[i], level.c_str()) == 0) return true;
    return false;
}

std::string CarryValue(const char* what) {
    return std::string("Carry") + (*reinterpret_cast<int*>(0x606410) ? "Coop" : "SP") + what;
}

// Online each PC would find its own old notes in its registry: there they are kept for the session only.
char g_carried[4][features::kKitText] = {}, g_carriedFrom[32] = {};
void SnapshotCarry(const std::string& level) {
    if (features::NetPlayers() >= 2) {
        for (int i = 0; i < g_squadCount; ++i) {
            const std::string kit = CurrentChoice(g_squad[i]);
            strcpy_s(g_carried[g_squad[i].role], kit.size() < features::kKitText ? kit.c_str() : "");
        }
        strncpy_s(g_carriedFrom, level.c_str(), _TRUNCATE);
        return;
    }
    HKEY key;
    bool fallback;
    if (!OpenChoiceKey(&key, &fallback)) return;
    for (int i = 0; i < g_squadCount; ++i)
        SetChoiceString(key, fallback, CarryValue(std::to_string(g_squad[i].role).c_str()), CurrentChoice(g_squad[i]));
    SetChoiceString(key, fallback, CarryValue("From"), level);
    RegCloseKey(key);
}

std::string CarryFrom() {
    if (features::NetPlayers() >= 2) return g_carriedFrom;
    char buf[64] = {};
    if (!GetChoiceString(CarryValue("From"), buf, sizeof buf)) return "";
    return buf;
}

void ApplyCarry() {
    for (int i = 0; i < g_squadCount; ++i) {
        char buf[512] = {};
        if (features::NetPlayers() >= 2) {
            if (g_carried[g_squad[i].role][0]) ApplyChoice(g_squad[i], g_carried[g_squad[i].role]);
        } else if (GetChoiceString(CarryValue(std::to_string(g_squad[i].role).c_str()), buf, sizeof buf))
            ApplyChoice(g_squad[i], buf);
    }
}

// Split screen: one full-screen view while the screen is up (renderer viewport count +0x20, viewports +0x24 x 0x18,
// full-screen viewport +0x40650) - the other views would show the level unfogged.
uint8_t g_savedViews[4 + 0x18] = {};
bool g_singleView = false;

void SingleView(bool on) {
    auto* r = *reinterpret_cast<uint8_t**>(kRenderer);
    if (!r || on == g_singleView) return;
    if (on) {
        if (*reinterpret_cast<uint32_t*>(r + 0x20) < 2) return;
        memcpy(g_savedViews, r + 0x20, sizeof g_savedViews);
        *reinterpret_cast<uint32_t*>(r + 0x20) = 1;
        memcpy(r + 0x24, r + 0x40650, 0x18);
    } else {
        memcpy(r + 0x20, g_savedViews, sizeof g_savedViews);
    }
    g_singleView = on;
}

// ---- open / close ----
bool Cutscene() {
    const auto* state = *reinterpret_cast<uint8_t* const*>(kGameState);
    return state && (state[0x1B8C] & 1);
}

int BlockCount() {
    const int n = *reinterpret_cast<int*>(kBlockCount);
    return n < 0 ? 0 : n > 4 ? 4 : n;
}

void LateDraw();
bool g_primed = false;  // input: ignore whatever is held when the screen opens

// The world stopped, the input ours, the backdrop up.
void Freeze() {
    g_primed = false;
    auto* mult = reinterpret_cast<float*>(kTimeMultiplier);
    g_savedMultiplier = *mult;
    *mult = 0.0001f;
    if (Linked()) return overlay::SetLateDraw(&LateDraw);   // (the soldiers hear nothing: NetHandsOff; both views go on)
    for (int i = 0; i < BlockCount(); ++i) {
        int* dev = reinterpret_cast<int*>(kBlocks + i * kBlockSize + kBlockDevices);
        g_savedDevices[i] = *dev;
        *dev = 0;
    }
    overlay::SetLateDraw(&LateDraw);
    g_orbitStart = 0;
    SingleView(true);
    features::SetSceneFog(true, kFogColour, kFogStart, kFogEnd);
}

void Open(bool linked = false) {
    g_mid = false;
    FindSquad();
    if (!g_squadCount) {
        g_phase = Phase::Done;
        dslog::Write("Customise: no squad soldiers in %s - skipped", g_level);
        return;
    }
    g_phase = Phase::Open;
    for (int p = 0; Linked() && p < Players(); ++p) {
        Turn(p);
        *S = Screen{};
        S->open = FirstMine() >= 0 && !features::SeatEmpty(p), S->sel = std::max(0, FirstMine());   // (nobody of his in this mission: nothing to wait for)
        ReadObjectives();
    }
    if (!Linked()) Turn(0), *S = Screen{};
    if (Players() && !Linked()) {   // player 1 may control none of the soldiers listed first
        for (int p = 0; p < Players(); ++p) {
            g_turn = p;
            if (FirstMine() >= 0) break;
        }
        S->sel = std::max(0, FirstMine());
    }
    for (int i = 0; i < g_squadCount; ++i)   // the mission's own kits count as found
        for (Slot slot : {Slot::Main, Slot::Sidearm, Slot::Launcher, Slot::Grenades})
            for (auto& [item, def] : KitItems(g_squad[i].soldier, slot))
                features::KitUnlock(*reinterpret_cast<const char**>(def + 4));
    if (!OwnKits() && !BootCamp() && !linked) ApplyChoices();   // a linked level has the carried kit (ApplyCarry) instead
    ApplyScriptKits();   // a Lua mission's own kits win over the remembered choices
    for (int i = 0; i < g_squadCount; ++i) HoldMain(g_squad[i].soldier);
    Settle();
    Freeze();
    if (Linked()) features::SetSceneFog(true, kFogColour, kFogStart, kFogEnd);
    features::RuleTimeOfDay();   // the mission's start-up set-up (after the overview) may have set its own hour
    dslog::Write("Customise: opened in %s, %d soldiers", g_level, g_squadCount);
}

// ---- during a mission (F7, game.edit_loadout) ----
bool g_request = false;
const char* g_note = nullptr;   // why it didn't open
DWORD g_noteTime = 0;

void NoteDraw() {
    void* font = *reinterpret_cast<void**>(0x60EDB8);
    const auto* r = *reinterpret_cast<uint8_t* const*>(kRenderer);
    if (!g_note || GetTickCount() - g_noteTime > 3000 || !font || !r) return;
    const int w = *reinterpret_cast<const int*>(r + 0x40688), h = *reinterpret_cast<const int*>(r + 0x4068C);
    overlay::DrawCentred(font, g_note, w, h / 4, h / 16, 0xFFE8C060);
}

void Say(const char* text) {
    g_note = text, g_noteTime = GetTickCount();
    overlay::AddLateDraw(&NoteDraw);
}

// Online: the game stands still for both, the other player sees why (LateDraw).
void OpenMidOnline(int p) {
    auto* player = *reinterpret_cast<uint8_t**>(kBlocks + p * kBlockSize + 0x310);
    auto say = [p](const char* text) { if (p == features::NetPlayer()) Say(text); };
    auto seated = [](uint8_t* s) { return *reinterpret_cast<void**>(s + 0x267C) != nullptr; };
    auto living = [](uint8_t* s) { return *reinterpret_cast<float*>(s + 0x54) > 0.0f; };
    if (!player || !living(player)) return;
    if (features::Flying(p)) return say("LOADOUT: LEAVE THE FREE CAMERA FIRST");
    if (seated(player)) return say("LOADOUT: GET OUT OF THE VEHICLE FIRST");
    if ((*reinterpret_cast<uint32_t*>(player + 0x284) & 0x200) && Prisoner(player)) return say("LOADOUT: NOT WHILE YOU ARE A PRISONER");
    if (g_phase != Phase::Open) {
        FindSquad();
        int n = 0;
        for (int i = 0; i < g_squadCount; ++i)
            if (living(g_squad[i].soldier) && !seated(g_squad[i].soldier)) g_squad[n++] = g_squad[i];
        g_squadCount = n;
        for (Screen& s : g_screens) s = Screen{};
        g_mid = true, g_phase = Phase::Open, g_settleUntil = 0;
        Freeze();
    }
    Turn(p);
    *S = Screen{};
    S->open = true, S->tab = kTabSquad, S->row = kRowMain, S->sel = std::max(0, FirstMine());
    for (int i = 0; i < g_squadCount; ++i)
        if (g_squad[i].soldier == player) S->sel = i;
    auto* block = reinterpret_cast<uint8_t*>(kBlocks + p * kBlockSize);
    if (*reinterpret_cast<int*>(block + 0x318) == 1) reinterpret_cast<void(__thiscall*)(void*, int)>(0x44DC70)(block, 0);
    if (p == features::NetPlayer()) g_primed = false, features::SetSceneFog(true, kFogColour, kFogStart, kFogEnd);
    dslog::Write("Customise: player %d opened it during %s, %d soldiers", p + 1, g_level, g_squadCount);
}

void OpenMid() {
    auto* block = reinterpret_cast<uint8_t*>(kBlocks);
    auto* player = *reinterpret_cast<uint8_t**>(block + 0x310);
    auto seated = [](uint8_t* s) { return *reinterpret_cast<void**>(s + 0x267C) != nullptr; };
    auto living = [](uint8_t* s) { return *reinterpret_cast<float*>(s + 0x54) > 0.0f; };
    if (features::CoopPlayers() >= 2) return Say("LOADOUT: NOT IN SPLIT SCREEN");
    if (!player || !living(player)) return;
    if (features::HudHidden()) return Say("LOADOUT: LEAVE THE FREE CAMERA FIRST");
    if (seated(player)) return Say("LOADOUT: GET OUT OF THE VEHICLE FIRST");
    FindSquad();   // (before the others are dropped: it notes whether the squad has a launcher)
    int n = 0;
    for (int i = 0; i < g_squadCount; ++i)
        if (living(g_squad[i].soldier) && !seated(g_squad[i].soldier)) g_squad[n++] = g_squad[i];
    g_squadCount = n;
    if (!n) return Say("LOADOUT: NO SOLDIER TO EQUIP");
    if (*reinterpret_cast<int*>(block + 0x318) == 1)   // looking through his sights: back to the normal view
        reinterpret_cast<void(__thiscall*)(void*, int)>(0x44DC70)(block, 0);
    g_mid = true;
    g_phase = Phase::Open;
    S->tab = kTabSquad;
    S->row = kRowMain;
    S->sel = g_turn = 0;
    for (int i = 0; i < g_squadCount; ++i)
        if (g_squad[i].soldier == player) S->sel = i;
    g_settleUntil = 0;   // frozen from the first frame: there may be a fight going on
    Freeze();
    dslog::Write("Customise: opened during %s, %d soldiers", g_level, g_squadCount);
}

void Close(bool gone = false) {   // gone: the level was replaced under the open screen, its soldiers are freed memory
    if (gone) g_squadCount = 0;
    if (!gone && !g_mid && !g_linkedLevel && !OwnKits() && !BootCamp()) SaveChoices();   // (carried / mission kits aren't choices)
    if (Linked()) {
        for (int i = 0; i < g_squadCount; ++i) {   // for the next mission
            const std::string kit = KeptChoice(g_squad[i], g_netKits[g_squad[i].role]);
            strcpy_s(g_netKits[g_squad[i].role], kit.size() < features::kKitText ? kit.c_str() : "");
            dslog::Write("Customise: %s ends with %s", kRoleNames[g_squad[i].role], kit.c_str());
        }
        g_newGame = false;
        for (Screen& s : g_screens) s = Screen{};
    }
    SingleView(false);
    *reinterpret_cast<float*>(kTimeMultiplier) = g_savedMultiplier;
    for (int i = 0; !Linked() && i < BlockCount(); ++i)
        *reinterpret_cast<int*>(kBlocks + i * kBlockSize + kBlockDevices) = g_savedDevices[i];
    overlay::SetLateDraw(nullptr);
    features::SetSceneFog(false, 0, 0, 0);
    g_phase = Phase::Done;
    g_mid = false;
    dslog::Write("Customise: closed");
}

// ---- input ----
enum : uint32_t { kUp = 1, kDown = 2, kLeft = 4, kRight = 8, kAccept = 16, kPrev = 32, kNext = 64, kTabPrev = 128, kTabNext = 256,
                  kPlay = 512 };
uint32_t g_prevPad[8] = {}, g_prevKeys = 0;
bool MouseHere() { return Linked() || !Players() || features::CoopJoystick(g_turn) < 0; }   // whoever is choosing now has the keyboard and the mouse
enum Spot { kSpotRow = 0, kSpotSoldier = 20, kSpotTab = 40, kSpotPage = 60, kSpotObjective = 80, kSpotTime = 100, kSpotPlay = 110, kSpotAccept = 111 };   // what a click may land on
struct Area { int id; float x, y, w, h; };
std::vector<Area> g_areas;   // as drawn last
void Clickable(int id, float x, float y, float w, float h) { g_areas.push_back({id, x, y, w, h}); }

uint32_t ReadInput() {
    const int count = std::min(*reinterpret_cast<int*>(kJoystickCount), 8);
    int onlyPad = Players() && !Linked() ? features::CoopJoystick(g_turn) : -2;   // -1 = keyboard player, -2 = anyone
    if (onlyPad >= 8) onlyPad = -2;  // no game joystick (dev CoopFakeJoin test players): anyone
    uint32_t in = 0;
    for (int j = 0; j < count; ++j) {
        const uint32_t now = (onlyPad == -2 || onlyPad == j) ? features::ReadJoystick(j) : 0;
        const uint32_t edge = g_primed ? now & ~g_prevPad[j] : 0;
        g_prevPad[j] = now;
        if (edge & (1u << 12 | 1u << 16)) in |= kUp;
        if (edge & (1u << 14 | 1u << 18)) in |= kDown;
        if (edge & (1u << 15 | 1u << 19)) in |= kLeft;
        if (edge & (1u << 13 | 1u << 17)) in |= kRight;
        if (edge & (1u << 2)) in |= kAccept;
        if (edge & (1u << 6)) in |= kPrev;      // L1
        if (edge & (1u << 7)) in |= kNext;      // R1
        if (edge & (1u << 4)) in |= kTabPrev;   // L2
        if (edge & (1u << 5)) in |= kTabNext;   // R2
        if (edge & (1u << 3)) in |= kPlay;      // Square / X: play the overview
    }
    static const int map[][2] = {{VK_UP, kUp},       {VK_DOWN, kDown}, {VK_LEFT, kLeft},  {VK_RIGHT, kRight},
                                 {VK_RETURN, kAccept}, {'Q', kPrev},    {'E', kNext},      {VK_PRIOR, kPrev},
                                 {VK_NEXT, kNext},     {VK_SPACE, kPlay}, {'W', kUp},      {'S', kDown},
                                 {'A', kLeft},         {'D', kRight}};
    uint32_t keys = 0;
    if (onlyPad < 0) {
        for (auto& k : map)
            if (features::KeyHeld(k[0])) keys |= k[1];
        if (features::KeyHeld(VK_TAB)) keys |= features::KeyHeld(VK_SHIFT) ? kTabPrev : kTabNext;   // Shift+Tab: back
    }
    if (g_primed) in |= keys & ~g_prevKeys;
    g_prevKeys = keys;
    g_primed = true;
    return in;
}

// ---- rows ----
// SQUAD tab rows (per soldier): enum Row, at the top.

// A row a Lua mission fixed for this soldier (game.kit with lock): uniform / soldier rows when it set a uniform, the
// kit rows it named.
bool RowLocked(const Member& m, int row) {
    if (row >= kRowMain && Prisoner(m.soldier)) return true;
    const ScriptKit* k = KitRule(m.soldier);
    if (!k || !k->lock) return false;
    if (row == kRowUniform || row == kRowFace) return !k->uniform.empty();
    if (row == kRowMain) return !k->slot[0].empty();
    if (row == kRowSidearm) return !k->slot[1].empty();
    if (row == kRowLauncher) return !k->slot[2].empty();
    if (row == kRowGrenades) return !k->slot[3].empty();
    return false;
}
const char* const kRowNames[kRowCount] = {"UNIFORM", "SOLDIER", "VOICE", "MAIN WEAPON", "SIDEARM", "LAUNCHER", "GRENADES", "SPECIAL 1", "SPECIAL 2"};
constexpr float kRowTop = 0.20f, kOptH = 0.068f;  // fractions of the screen height
float RowY(int r, float H) { return H * (kRowTop + r * kOptH); }

// ---- tabs ----
// MISSION (map, objectives, time of day), SQUAD (the soldiers' rows) and OVERVIEW (the mission's night-vision
// fly-over, only where it has one). L2 / R2 (Tab) switch.

// ---- MISSION tab: the level's map and objectives, as the game's OBJECTIVES screen (state 0xD) has them ----
// Objectives: list [[0x60EDC0]+0x12E4] (next +0xD8), entry +4 text hashes [0] title / [1] description, +0x14 flags (2
// shown, 4 complete, 8 tracked), +0x15 marker index, +0x18 positions (vec3 cm, y up). Map: image [0x6107C0] (-1 =
// none) of sheet [0x60EE20] (records +4: 24 B, +0 page, +0xE w, +0x10 h; UVs +8: 16 B; page textures sheet +0xC
// [page] +0x10); world bounds origin 0x6107D0 / 0x6107D8 (x / z), extents 0x6107C4 / 0x6107CC: u = (x - ox) / ex,
// v = |(z - oz) / ez - 1| (the game's 0x454CF0).
constexpr uint32_t kCampaign = 0x60EDC0, kStrings = 0x60EDCC, kLookup = 0x4F6730;
constexpr uint32_t kMapSheet = 0x60EE20, kMapImage = 0x6107C0;
struct Objective {
    std::string title, text;
    bool done = false, hasPos = false;
    float x = 0, z = 0;
};
std::vector<Objective> g_objectives;   // the shown objectives
std::string g_briefing;                // the game's briefing popup text (BRIEFING tab)
struct Rect {
    float x = 0, y = 0, w = 0, h = 0;
};
Rect g_map;                            // where the map was drawn this frame (w = 0: no map)

std::string Upper(std::string s) {
    for (char& ch : s) ch = static_cast<char>(toupper(static_cast<unsigned char>(ch)));
    return s;
}

std::string GameText(uint32_t hash) {
    void* table = *reinterpret_cast<void**>(kStrings);
    if (hash == 0xFFFFFFFF || !table) return "";
    const char* t = reinterpret_cast<const char*(__thiscall*)(void*, uint32_t)>(kLookup)(table, hash);
    return t ? t : "";
}

void ReadObjectives() {
    g_objectives.clear();
    auto* campaign = *reinterpret_cast<uint8_t**>(kCampaign);
    if (!campaign) return;
    {   // the briefing (FUN_00458800: campaign +0x12EC title, +0x12F0 date, +0x12F4 place, pages +0x12F8..+0x130C)
        std::string story;
        for (uint32_t off = 0x12F8; off <= 0x130C; off += 4) {
            const std::string page = GameText(*reinterpret_cast<uint32_t*>(campaign + off));
            if (!page.empty()) story += (story.empty() ? "" : " ") + page;
        }
        const std::string date = GameText(*reinterpret_cast<uint32_t*>(campaign + 0x12F0));
        const std::string place = GameText(*reinterpret_cast<uint32_t*>(campaign + 0x12F4));
        const std::string head = date + (date.empty() || place.empty() ? "" : ", ") + place;
        g_briefing = head.empty() ? story : story.empty() ? head : head + "\n" + story;
        if (features::ScriptLevelActive() && !g_scriptBriefing.empty()) g_briefing = g_scriptBriefing;
    }
    int guard = 0;
    for (auto* e = *reinterpret_cast<uint8_t**>(campaign + 0x12E4); e && guard < 32; e = *reinterpret_cast<uint8_t**>(e + 0xD8), ++guard) {
        const uint8_t flags = e[0x14];
        if (!(flags & 2)) continue;
        Objective o;
        o.title = GameText(*reinterpret_cast<uint32_t*>(e + 4));
        o.text = GameText(*reinterpret_cast<uint32_t*>(e + 8));
        o.done = (flags & 4) != 0;
        float pos[3] = {};   // the game's marker position: the set position, else the attached object's (FUN_00457270)
        reinterpret_cast<void(__thiscall*)(void*, float*)>(0x457270)(e, pos);
        o.hasPos = pos[0] != 0.0f || pos[2] != 0.0f;
        o.x = pos[0], o.z = pos[2];
        g_objectives.push_back(o);
    }
}

int MissionRows() { return static_cast<int>(g_objectives.size()) + 2; }

// World (cm) -> point on the drawn map; false if outside it.
bool MapPoint(float x, float z, float& sx, float& sy) {
    const float ox = *reinterpret_cast<float*>(0x6107D0), oz = *reinterpret_cast<float*>(0x6107D8);
    const float ex = *reinterpret_cast<float*>(0x6107C4), ez = *reinterpret_cast<float*>(0x6107CC);
    if (g_map.w <= 0 || ex == 0 || ez == 0) return false;
    const float u = (x - ox) / ex, v = std::fabs((z - oz) / ez - 1.0f);
    if (u < 0 || u > 1 || v < 0 || v > 1) return false;
    sx = g_map.x + u * g_map.w, sy = g_map.y + v * g_map.h;
    return true;
}

void Ring(float cx, float cy, float r, float width, uint32_t argb) {
    constexpr int kSegments = 24;
    for (int i = 0; i < kSegments; ++i) {
        const float a0 = 6.2831853f * i / kSegments, a1 = 6.2831853f * (i + 1) / kSegments;
        overlay::QueueLine(cx + r * std::cos(a0), cy + r * std::sin(a0), cx + r * std::cos(a1), cy + r * std::sin(a1), width, argb);
    }
}

// The level's map alone, fitted into the area: g_map.
bool MapPicture(void*& texture, float (&uv)[4], float& iw, float& ih) {
    auto* sheet = *reinterpret_cast<uint8_t**>(kMapSheet);
    const int img = *reinterpret_cast<int*>(kMapImage);
    if (!sheet || img < 0) return false;
    const uint8_t* header = *reinterpret_cast<uint8_t**>(sheet);
    const uint8_t* records = *reinterpret_cast<uint8_t**>(sheet + 4);
    const float* uvs = *reinterpret_cast<float**>(sheet + 8);
    auto* const* pages = *reinterpret_cast<uint8_t* const* const*>(sheet + 0xC);
    if (!header || !records || !uvs || !pages || img >= *reinterpret_cast<const uint16_t*>(header + 6)) return false;
    const uint8_t* rec = records + img * 24;
    memcpy(uv, uvs + img * 4, sizeof uv);
    const uint8_t* page = pages[*reinterpret_cast<const uint16_t*>(rec)];
    texture = page ? *reinterpret_cast<void* const*>(page + 0x10) : nullptr;
    iw = *reinterpret_cast<const uint16_t*>(rec + 0xE), ih = *reinterpret_cast<const uint16_t*>(rec + 0x10);
    return texture && iw > 0 && ih > 0;
}
void DrawMapPicture(const Rect& area) {
    g_map = {};
    void* texture;
    float uv[4], iw, ih;
    if (!MapPicture(texture, uv, iw, ih)) return;
    const float scale = std::min(area.w / iw, area.h / ih);
    g_map = {area.x + (area.w - iw * scale) / 2, area.y + (area.h - ih * scale) / 2, iw * scale, ih * scale};
    const float c[4][2] = {{g_map.x, g_map.y}, {g_map.x + g_map.w, g_map.y}, {g_map.x, g_map.y + g_map.h},
                           {g_map.x + g_map.w, g_map.y + g_map.h}};
    overlay::QueueScreenQuad(texture, c, uv[0], uv[1], uv[2], uv[3]);
}

// The map with the objectives and the squad on it, fitted into the area (queued with the frame's shapes).
void DrawMap(const Rect& area, float H) {
    DrawMapPicture(area);
    if (g_map.w <= 0) return;
    const float r = H * 0.022f, line = std::max(2.0f, H / 360.0f);
    for (int i = 0; i < static_cast<int>(g_objectives.size()); ++i) {
        const Objective& o = g_objectives[i];
        float sx, sy;
        if (!o.hasPos || !MapPoint(o.x, o.z, sx, sy)) continue;
        const bool sel = i == S->mrow && S->tab == kTabMission;
        Ring(sx, sy, sel ? r * 1.3f : r, sel ? line * 1.6f : line, o.done ? 0xFF40C040 : sel ? 0xFFE8C060 : 0xFF2050E0);
    }
    for (int i = 0; i < g_squadCount; ++i) {   // the squad: small squares (the soldier being looked at in gold)
        const float* pos = reinterpret_cast<const float*>(g_squad[i].soldier + 0x30);
        float sx, sy;
        if (!MapPoint(pos[0], pos[2], sx, sy)) continue;
        const float d = H * 0.008f;
        overlay::QueueScreenRect(sx - d - 1, sy - d - 1, 2 * d + 2, 2 * d + 2, 0xFF000000);
        overlay::QueueScreenRect(sx - d, sy - d, 2 * d, 2 * d, i == 0 ? 0xFF40D040 : 0xFF90E090);
    }
}

void ChangeMission(int dir) {
    const int n = static_cast<int>(g_objectives.size());
    if (S->mrow < n) {   // briefing / objective rows: Left / Right turn the text's pages
        S->textPage = std::max(0, std::min(S->textPages - 1, S->textPage + dir));
        return;
    }
    if (Linked() && g_turn != 0) return;   // the host's
    if (g_linkedLevel) return;   // the time continues from the last mission
    int t = features::TimeOfDay(), f = features::TimeFlow();
    if (S->mrow == n) t = (t + dir + features::kTimeOfDayCount) % features::kTimeOfDayCount;
    else f = (f + dir + features::kTimeFlowCount) % features::kTimeFlowCount;
    if (Linked() && features::NetPlayer() != 0) features::SetTimeForNow(t, f), features::RuleTimeOfDay();   // (not remembered here)
    else features::SetTimeOfDay(t, f);
}

void Fill(float x, float y, float w, float h, uint32_t argb) {   // drawn at once (late draw: under the text that follows)
    const float r[1][4] = {{x, y, w, h}};
    overlay::FillRects(r, 1, argb);
}

using overlay::Wrap;

void Change(int dir) {
    if (S->tab == kTabMission) return ChangeMission(dir);
    if (S->tab == kTabBriefing) {
        S->textPage = std::max(0, std::min(S->textPages - 1, S->textPage + dir));
        return;
    }
    Member& m = g_squad[S->sel];
    if (RowLocked(m, S->row)) return;
    if (S->row == kRowVoice && Linked() && g_turn != features::NetPlayer()) return;   // what he hears on his PC
    if (S->row == kRowVoice) {   // AUTO, SAS, DELTA (English game only), OWN (when his skin brings a voice)
        const bool own = features::SoldierHasOwnVoice(m.soldier), accents = features::SpeechLanguage() >= 0;
        int v = features::VoiceChoice(m.role);
        for (int k = 0; k < features::kVoiceCount; ++k) {
            v = (v + dir + features::kVoiceCount) % features::kVoiceCount;
            if ((v == 3 && !own) || ((v == 1 || v == 2) && !accents)) continue;
            break;
        }
        features::SetVoiceChoice(m.role, v);
        dslog::Write("Customise: %s voice -> %s", kRoleNames[m.role], features::VoiceLabel(v));
        return;
    }
    if (S->amounts && S->row >= kRowMain) {
        ChangeAmount(m, S->row, dir);
        return;
    }
    if (S->row >= kRowSpecial1) {
        ChangeSpecial(m, S->row - kRowSpecial1, dir);
        return;
    }
    if (S->row == kRowGrenades) {
        ChangeGrenades(m.soldier, dir);
        return;
    }
    if (S->row == kRowMain || S->row == kRowSidearm || S->row == kRowLauncher) {
        ChangeKit(m.soldier, S->row == kRowMain ? Slot::Main : S->row == kRowSidearm ? Slot::Sidearm : Slot::Launcher, dir);
        return;
    }
    int uniform = 0, index = 0;
    if (!CurrentSkin(m.soldier, m.role, uniform, index)) return;
    if (S->row == kRowUniform) {
        const std::vector<UniformOption> opts = UniformOptions(m.role);
        const std::string cur = OptionOf(uniform, m.role, index);
        int at = 0;
        for (int k = 0; k < static_cast<int>(opts.size()); ++k)
            if (opts[k].uniform == uniform && opts[k].name == cur) at = k;
        if (opts.size() < 2) return;
        const UniformOption to = opts[(at + (dir < 0 ? -1 : 1) + opts.size()) % opts.size()];
        // the same soldier if he has that uniform (a variant of his, or SAS <-> Delta for the hero), else the row at
        // the same place (plain uniforms) or the uniform's first soldier
        uint8_t* was = SkinEntry(uniform, m.role, index);
        int pick = -1;
        for (int i = 0, n = SkinCount(to.uniform, m.role); i < n && pick < 0; ++i)
            if (InOption(to.uniform, m.role, i, to.name) &&
                strcmp(NamePart(SkinEntry(to.uniform, m.role, i), 0x50), NamePart(was, 0x50)) == 0 &&
                strcmp(NamePart(SkinEntry(to.uniform, m.role, i), 0x54), NamePart(was, 0x54)) == 0)
                pick = i;
        if (pick < 0)
            pick = StepSkin(to.uniform, m.role, to.name.empty() ? std::min(index, SkinCount(to.uniform, m.role) - 1) : 0, 0,
                            to.name);
        uniform = to.uniform;
        index = pick;
    } else if (S->row == kRowFace) {
        index = StepSkin(uniform, m.role, index, dir, OptionOf(uniform, m.role, index));
    } else {
        return;  // grenades: shown only
    }
    if (index < 0) return;
    if (uint8_t* entry = SkinEntry(uniform, m.role, index)) {
        ApplySkin(m.soldier, entry);
        dslog::Write("Customise: %s -> %s %s (%s)", kRoleNames[m.role], NamePart(entry, 0x50), NamePart(entry, 0x54),
                     reinterpret_cast<char*>(entry + 4));
    }
}

// Accept: the next player who controls a soldier gets the screen; after the last one the mission starts.
void NextTurn() {
    if (Linked()) {   // each says when he is ready; it goes on when both are
        if (g_mid) {
            S->open = false;
            if (g_turn == features::NetPlayer()) features::SetSceneFog(false, 0, 0, 0);
        } else S->ready = !S->ready;
        dslog::Write("Customise: player %d %s", g_turn + 1, g_mid ? "is done" : S->ready ? "is ready" : "is not ready after all");
        return;
    }
    for (int p = g_turn + 1; p < Players(); ++p) {
        g_turn = p;
        const int first = FirstMine();
        if (first >= 0) {
            S->sel = first;
            S->row = 0;
            g_primed = false;   // the new player's held buttons don't count
            dslog::Write("Customise: player %d's turn", p + 1);
            return;
        }
    }
    Close();
}

// The mouse: a click on an arrow, a row, a soldier, a tab or the line at the bottom; the key it stands for.
uint32_t Click(int id, int arrow);
// 0 = nothing, else the spot + 1, + 0x100 for the arrow on its left, + 0x200 on its right
uint32_t ClickHere() {
    static uint32_t waits = 0;   // START MISSION / BACK TO THE MISSION count when the button is let go: held, it would be the first shot
    if (waits && !*reinterpret_cast<const int*>(0x754C0C)) return std::exchange(waits, 0u);
    if (!MouseHere() || !click::Pressed()) return 0;
    int id = -1;
    const int arrow = click::Arrow(&id);
    for (const Area& a : g_areas) {
        if (arrow) break;
        if (click::In(a.x, a.y, a.w, a.h)) id = a.id;
    }
    if (id == kSpotAccept || id == kSpotPlay) return waits = id + 1, 0;
    return id < 0 ? 0 : id + 1 | (arrow < 0 ? 0x100 : arrow > 0 ? 0x200 : 0);
}
uint32_t Clicked(uint32_t spot) {
    return (spot & 0xFF) ? Click(static_cast<int>(spot & 0xFF) - 1, spot & 0x100 ? -1 : spot & 0x200 ? 1 : 0) : 0;
}
uint32_t Click(int id, int arrow) {
    if (id < kSpotSoldier) S->row = id;
    else if (id < kSpotTab) { if (id - kSpotSoldier < g_squadCount && Mine(id - kSpotSoldier)) S->sel = id - kSpotSoldier; }
    else if (id < kSpotPage) { if (id - kSpotTab < kTabCount && TabAvailable(id - kSpotTab)) S->tab = id - kSpotTab, S->textPage = 0; }
    else if (id >= kSpotObjective && id < kSpotTime) S->mrow = id - kSpotObjective, S->textPage = 0;
    else if (id >= kSpotTime && id < kSpotPlay) S->mrow = static_cast<int>(g_objectives.size()) + id - kSpotTime;
    else if (id == kSpotPlay) return kPlay;
    else if (id == kSpotAccept) return kAccept;
    if (id == kSpotPage && arrow) { S->textPage = std::max(0, std::min(S->textPages - 1, S->textPage + arrow)); return 0; }
    return arrow < 0 ? kLeft : arrow > 0 ? kRight : 0;
}

void Work(uint32_t in);
void Update() {
    if (Linked()) {
        for (int p = 0; p < Players(); ++p) {
            uint16_t keys = 0, spot = 0;
            if (!g_screens[p].open || !features::NetScreen(p, keys, spot)) continue;
            Turn(p);
            const uint32_t in = keys | Clicked(spot);
            if (in) dslog::Write("Customise: player %d keys %X spot %X", p + 1, in, spot);
            Work(S->ready ? in & kAccept : in);
        }
        const bool alone = !features::NetShared();
        bool done = true;
        for (int p = 0; p < Players(); ++p) {
            if ((alone && p != features::NetPlayer()) || features::SeatEmpty(p)) g_screens[p].open = false;
            done = done && (!g_screens[p].open || (!g_mid && g_screens[p].ready));
        }
        if (done) Close();
        return;
    }
    const HWND wnd = *reinterpret_cast<HWND*>(kGameWindow);
    if (!wnd || !features::GameFocused()) return;
    Work(ReadInput() | Clicked(ClickHere()));
}
void Work(uint32_t in) {
    if (S->sel >= g_squadCount) return;
    for (int step : {in & kPrev ? -1 : 0, in & kNext ? 1 : 0}) {
        if (!step) continue;
        for (int k = 1; k <= g_squadCount; ++k) {   // the next of this player's soldiers
            const int i = ((S->sel + step * k) % g_squadCount + g_squadCount) % g_squadCount;
            if (Mine(i)) {
                S->sel = i;
                break;
            }
        }
    }
    for (int step : {in & kTabPrev ? -1 : 0, in & kTabNext ? 1 : 0}) {
        if (!step) continue;
        for (int k = 1; k < kTabCount; ++k) {
            const int t = ((S->tab + step * k) % kTabCount + kTabCount) % kTabCount;
            if (TabAvailable(t)) {
                S->tab = t;
                break;
            }
        }
        S->textPage = 0;
    }
    if (MapTab()) ReadObjectives();
    if (S->tab == kTabOverview && (in & kPlay)) features::StartOverview();
    if (S->tab == kTabSquad && (in & kPlay)) S->amounts = !S->amounts;   // Square / X / Space: what or how many
    if (S->tab == kTabBriefing) {
        if (in & kUp) S->textPage = std::max(0, S->textPage - 1);
        if (in & kDown) S->textPage = std::min(S->textPages - 1, S->textPage + 1);
    } else if (S->tab == kTabMission) {
        const int n = MissionRows();
        if (S->mrow >= n) S->mrow = n - 1;
        if (in & kUp) S->mrow = (S->mrow + n - 1) % n, S->textPage = 0;
        if (in & kDown) S->mrow = (S->mrow + 1) % n, S->textPage = 0;
    } else {
        if (in & kUp) S->row = (S->row + kRowCount - 1) % kRowCount;
        if (in & kDown) S->row = (S->row + 1) % kRowCount;
    }
    if (in & kLeft) Change(-1);
    if (in & kRight) Change(1);
    if (in & kAccept) NextTurn();
}

// ---- drawing ----
float g_W = 0, g_H = 0;

void DrawShapes() {
    const auto* r = *reinterpret_cast<uint8_t* const*>(kRenderer);
    if (!r) return;
    const float W = g_W = static_cast<float>(*reinterpret_cast<const int*>(r + 0x40688));
    const float H = g_H = static_cast<float>(*reinterpret_cast<const int*>(r + 0x4068C));
    constexpr uint32_t kBack = 0xFF12161A, kPanel = 0xFF1C2228, kGold = 0xFFC8A040, kSel = 0xFF3A4652;
    auto band = [](float x, float y, float w, float h, uint32_t c) { overlay::QueueScreenRect(x, y, w, h, c); };
    // backdrop with a window on the soldier (x 0.37..0.63, y 0.14..0.86)
    const float wx0 = W * 0.37f, wx1 = W * 0.63f, wy0 = H * 0.14f, wy1 = H * 0.86f;
    band(0, 0, W, wy0, kBack);
    band(0, wy1, W, H - wy1, kBack);
    band(0, wy0, wx0, wy1 - wy0, kBack);
    band(wx1, wy0, W - wx1, wy1 - wy0, kBack);
    const float t = std::max(2.0f, H / 360.0f);  // window frame
    band(wx0 - t, wy0 - t, wx1 - wx0 + 2 * t, t, kGold);
    band(wx0 - t, wy1, wx1 - wx0 + 2 * t, t, kGold);
    band(wx0 - t, wy0, t, wy1 - wy0, kGold);
    band(wx1, wy0, t, wy1 - wy0, kGold);
    // panels + selection bars
    band(W * 0.04f, H * 0.14f, W * 0.30f, H * 0.72f, kPanel);
    band(W * 0.66f, H * 0.14f, W * 0.30f, H * 0.72f, kPanel);
    if (MapTab()) {   // cover the soldier window: map left, mission text right
        band(wx0 - t, wy0 - t, wx1 - wx0 + 2 * t, wy1 - wy0 + 2 * t, kBack);
        band(W * 0.04f, H * 0.14f, W * 0.50f, H * 0.72f, kPanel);
        band(W * 0.56f, H * 0.14f, W * 0.40f, H * 0.72f, kPanel);
        const float m = H * 0.025f;
        DrawMap({W * 0.04f + m, H * 0.14f + m, W * 0.50f - 2 * m, H * 0.72f - 2 * m}, H);
        return;
    }
    const float rowH = H * 0.09f;
    band(W * 0.04f, H * 0.20f + S->sel * rowH, W * 0.30f, rowH, kSel);
    band(W * 0.66f, RowY(S->row, H), W * 0.30f, H * kOptH, kSel);
}

// Text shortened with "..." to fit maxW pixels (the value, not the arrows around it, gets cut).
using overlay::Fit;

void Text(const char* s, float x, float y, uint32_t argb, bool large = false, bool centre = false, float maxW = 0) {
    void* font = large ? *reinterpret_cast<void**>(0x60EDB8) : overlay::MenuFont();
    if (!font) return;
    const std::string fitted = Fit(font, s, maxW);
    s = fitted.c_str();
    int xi = static_cast<int>(x);
    if (centre) xi -= overlay::TextWidth(font, s) / 2;
    overlay::DrawLabel(font, s, xi, static_cast<int>(y), argb);
}

bool Playing();

// The line at the bottom; its last part (what Enter does) can be clicked.
void DrawPrompt(const std::string& line, float W, float H, uint32_t colour) {
    void* font = overlay::MenuFont();
    Text(line.c_str(), W * 0.5f, H * 0.93f, colour, false, true);
    const size_t last = line.rfind("     ");
    if (!font || last == std::string::npos) return;
    const float all = static_cast<float>(overlay::TextWidth(font, line.c_str())), w = static_cast<float>(overlay::TextWidth(font, line.c_str() + last + 5));
    Clickable(kSpotAccept, W * 0.5f + all / 2 - w, H * 0.895f, w, H * 0.055f);
}

// Prompt line with button icons (icon glyphs inside the game's text): the keys, or the pad of whoever edits now -
// in co-op the player whose turn it is (their own icon style), else the device in use.
std::string PromptLine(bool last) {
    using overlay::Icon;
    int style = Players() && !Linked() ? features::CoopPromptStyle(g_turn) : -1;  // 0 keyboard, 1 PlayStation, 2 Xbox
    if (style < 0) style = features::KeyboardInUse() ? 0 : features::PadStyleXbox() ? 2 : 1;
    const char* action = g_mid ? "BACK TO THE MISSION" : Linked() ? (S->ready ? "NOT READY AFTER ALL" : "READY") : last ? "START MISSION" : "NEXT PLAYER";
    if (!overlay::GlyphsReady()) {
        return std::string(style ? "D-PAD  CHOOSE / CHANGE     L1/R1  SOLDIER     L2/R2  TAB     CROSS  "
                                 : "UP/DOWN  CHOOSE     LEFT/RIGHT  CHANGE     Q/E  SOLDIER     TAB  NEXT TAB     ENTER  ") + action;
    }
    auto icon = [](Icon i) { return std::string(overlay::IconChar(i)); };
    auto pad = [&](int button) {  // game button numbering (0 Triangle .. 7 R1)
        return static_cast<Icon>(static_cast<int>(style == 2 ? Icon::XbTriangle : Icon::PsTriangle) + button);
    };
    const std::string amounts = S->tab != kTabSquad ? std::string() : S->amounts ? "ITEM     " : "AMOUNT     ";
    if (!style)
        return (amounts.empty() ? amounts : "SPACE " + amounts) + icon(Icon::KbArrowUp) + icon(Icon::KbArrowDown) + " CHOOSE     " +
               icon(Icon::KbArrowLeft) + icon(Icon::KbArrowRight) + " CHANGE     " +
               (S->tab == kTabSquad ? icon(Icon::KbQ) + icon(Icon::KbE) + " SOLDIER     " : std::string()) +
               icon(Icon::KbShift) + icon(Icon::KbTab) + icon(Icon::KbTab) + " TAB     " + icon(Icon::KbEnter) + " " + action;
    const Icon vertical = style == 2 ? Icon::XbDpadVertical : Icon::PsDpadVertical;
    const Icon horizontal = style == 2 ? Icon::XbDpadHorizontal : Icon::PsDpadHorizontal;
    return (amounts.empty() ? amounts : icon(pad(3)) + " " + amounts) + icon(vertical) + " CHOOSE     " + icon(horizontal) + " CHANGE     " +
           (S->tab == kTabSquad ? icon(pad(6)) + icon(pad(7)) + " SOLDIER     " : std::string()) + icon(pad(4)) + icon(pad(5)) +
           " TAB     " + icon(pad(2)) + " " + action;
}

// Whether Left / Right on a row has anything else to switch to for this soldier.
bool HasOptions(const Member& m, int row) {
    int u = 0, idx = 0;
    if (RowLocked(m, row)) return false;
    if (row == kRowVoice) return features::SpeechLanguage() >= 0 || features::SoldierHasOwnVoice(m.soldier);
    const bool known = CurrentSkin(m.soldier, m.role, u, idx);
    if (row == kRowUniform) return known && UniformOptions(m.role).size() > 1;
    if (row == kRowFace) return known && StepSkin(u, m.role, idx, 1, OptionOf(u, m.role, idx)) != idx;
    if (S->amounts && row >= kRowMain) return Amount(m, row) > 0;
    if (row >= kRowSpecial1) return SpecialChoices(m, row - kRowSpecial1).size() > 1;
    if (row == kRowGrenades) {
        const std::string cur = GrenadeSet(m.soldier);
        for (const std::string& c : GrenadeChoices())
            if (_stricmp(c.c_str(), cur.c_str()) != 0) return true;
        return false;
    }
    const Slot slot = row == kRowMain ? Slot::Main : row == kRowSidearm ? Slot::Sidearm : Slot::Launcher;
    auto items = KitItems(m.soldier, slot);
    const std::string cur = items.empty() ? "" : *reinterpret_cast<const char**>(items[0].second + 4);
    std::vector<std::string> choices = features::KitChoices(static_cast<int>(slot));
    if (slot == Slot::Launcher && (items.empty() || MayDropLauncher(m.soldier))) choices.push_back("");
    for (const std::string& c : choices)
        if (_stricmp(c.c_str(), cur.c_str()) != 0) return true;
    return false;
}

// MISSION tab text: the mission's title, its objectives (the selected one's description below), the time rows.
void MissionLateDraw(float W, float H) {
    constexpr uint32_t kWhite = 0xFFFFFFFF, kDim = 0xFFA0A8B0, kGoldText = 0xFFE8C060, kDone = 0xFF70C070;
    const char* level = reinterpret_cast<const char*>(kLevelName);
    std::string name = features::LevelDisplayName(level), title = features::LevelTitleText(level);
    for (char& c : name) c = static_cast<char>(toupper(static_cast<unsigned char>(c)));
    const float x = W * 0.58f, maxW = W * 0.36f;
    Text((name + (title.empty() ? "" : " - " + title)).c_str(), x, H * 0.185f, kGoldText, true, false, maxW);
    if (g_map.w <= 0) Text("NO MAP AVAILABLE", W * 0.29f, H * 0.5f, kDim, true, true);
    for (int i = 0; i < static_cast<int>(g_objectives.size()); ++i) {   // numbers next to the rings on the map
        float sx, sy;
        if (g_objectives[i].hasPos && MapPoint(g_objectives[i].x, g_objectives[i].z, sx, sy))
            Text(std::to_string(i + 1).c_str(), sx + H * 0.03f, sy + H * 0.01f,
                 i == S->mrow && S->tab == kTabMission ? kGoldText : kWhite);
    }
    float y = H * 0.25f;
    if (S->tab == kTabOverview) {   // what the tab plays, and how
        Text("NIGHT-VISION OVERVIEW", x, y, kGoldText);
        y += H * 0.05f;
        for (const std::string& l : Wrap(overlay::MenuFont(), "A fly-over of the mission area in night vision, showing each objective, with the "
                                                              "radio briefing. Skip it any time with Esc, Enter, Cross or Circle.", maxW)) {
            Text(l.c_str(), x, y, kWhite);
            y += H * 0.032f;
        }
        y += H * 0.04f;
        int style = Players() && !Linked() ? features::CoopPromptStyle(g_turn) : -1;
        if (style < 0) style = features::KeyboardInUse() ? 0 : features::PadStyleXbox() ? 2 : 1;
        const std::string key = !overlay::GlyphsReady() ? (style ? "SQUARE" : "SPACE")
                                : overlay::IconChar(style == 0 ? overlay::Icon::KbSpace
                                                               : style == 2 ? overlay::Icon::XbSquare : overlay::Icon::PsSquare);
        Text((key + "  PLAY OVERVIEW").c_str(), x, y, kGoldText, true);
        Clickable(kSpotPlay, x, y - H * 0.05f, W * 0.3f, H * 0.07f);
        return;
    }
    if (S->tab == kTabBriefing) {   // the story, in pages of the panel's height
        const float lineH = H * 0.032f, bottom = H * 0.80f;
        const std::vector<std::string> lines = Wrap(overlay::MenuFont(), g_briefing, maxW);
        const int perPage = std::max(1, static_cast<int>((bottom - y) / lineH));
        S->textPages = std::max(1, (static_cast<int>(lines.size()) + perPage - 1) / perPage);
        S->textPage = std::min(S->textPage, S->textPages - 1);
        for (int k = S->textPage * perPage; k < std::min<int>(static_cast<int>(lines.size()), (S->textPage + 1) * perPage); ++k) {
            Text(lines[k].c_str(), x, y, k == 0 ? kGoldText : kWhite);   // the first line: date and place
            y += lineH;
        }
        if (lines.empty()) Text("NO BRIEFING", x, y, kDim);
        if (S->textPages > 1) {
            char page[32];
            snprintf(page, sizeof page, "< PAGE %d/%d >", S->textPage + 1, S->textPages);
            Text(page, x, H * 0.835f, kGoldText);
            click::Note(overlay::MenuFont(), page, static_cast<int>(x), static_cast<int>(H * 0.835f), kSpotPage);
        }
        return;
    }
    Text("OBJECTIVES", x, y, kDim);
    y += H * 0.045f;
    const float rowH = H * 0.045f;
    for (int i = 0; i < static_cast<int>(g_objectives.size()); ++i) {
        const Objective& o = g_objectives[i];
        if (i == S->mrow) Fill(W * 0.56f, y - rowH * 0.72f, W * 0.40f, rowH, 0xFF3A4652);
        if (i < kSpotTime - kSpotObjective) Clickable(kSpotObjective + i, W * 0.56f, y - rowH * 0.72f, W * 0.40f, rowH);
        std::string line = std::to_string(i + 1) + "  " + (o.title.empty() ? "OBJECTIVE" : o.title) + (o.done ? "  (DONE)" : "");
        Text(line.c_str(), x, y, o.done ? kDone : i == S->mrow ? kWhite : kDim, false, false, maxW);
        y += rowH;
    }

    const int n = static_cast<int>(g_objectives.size());
    const float ty = H * 0.72f;   // time rows at the bottom of the panel
    S->textPages = 1;
    if (S->mrow < n && !g_objectives[S->mrow].text.empty()) {   // the selected row's text, in pages that fit above them
        y += H * 0.01f;
        const float lineH = H * 0.03f;
        const std::vector<std::string> lines = Wrap(overlay::MenuFont(), g_objectives[S->mrow].text, maxW);
        const int perPage = std::max(1, static_cast<int>((ty - H * 0.06f - y) / lineH));
        S->textPages = (static_cast<int>(lines.size()) + perPage - 1) / perPage;
        S->textPage = std::min(S->textPage, S->textPages - 1);
        for (int k = S->textPage * perPage; k < std::min<int>(static_cast<int>(lines.size()), (S->textPage + 1) * perPage); ++k) {
            Text(lines[k].c_str(), x, y, kWhite);
            y += lineH;
        }
        if (S->textPages > 1) {
            char page[32];
            snprintf(page, sizeof page, "< PAGE %d/%d >", S->textPage + 1, S->textPages);
            Text(page, x, ty - H * 0.045f, kGoldText);
            click::Note(overlay::MenuFont(), page, static_cast<int>(x), static_cast<int>(ty - H * 0.045f), kSpotPage);
        }
    }
    for (int r = 0; r < 2; ++r) {
        const float ry = ty + r * H * 0.07f;
        const bool sel = S->mrow == n + r;
        if (sel) Fill(W * 0.56f, ry - H * 0.03f, W * 0.40f, H * 0.068f, 0xFF3A4652);
        Text(r ? "TIME FLOW" : "TIME OF DAY", x, ry, kDim);
        const std::string label = r ? features::TimeFlowLabel(features::TimeFlow()) : features::TimeOfDayLabel(features::TimeOfDay());
        std::string value = "< " + label + " >";
        if (g_linkedLevel)
            value = features::TimeContinues() && r == 0 ? "CONTINUES FROM " + Upper(features::LevelDisplayName(g_linkedFrom.c_str())) : label;
        Text(value.c_str(), x, ry + H * 0.032f, sel ? kWhite : kDim);
        Clickable(kSpotTime + r, W * 0.56f, ry - H * 0.03f, W * 0.40f, H * 0.068f);
        click::Note(overlay::MenuFont(), value.c_str(), static_cast<int>(x), static_cast<int>(ry + H * 0.032f), kSpotTime + r);
    }
}

void DrawScreen(float W, float H);
void LateDraw() {
    if (g_phase == Phase::Armed || g_phase == Phase::Waiting || g_phase == Phase::Carry || g_phase == Phase::CarryWaiting) {
        // From the end of the intro until the screen opens - the game's own briefing (closed at once), the skipped
        // overview, the frame play starts (rendered before OnFrameCustomise sees it) - the backdrop covers the frame.
        const auto* r = *reinterpret_cast<uint8_t* const*>(kRenderer);
        const uint32_t fe = *reinterpret_cast<uint32_t*>(kFrontEndState);
        if (r && *reinterpret_cast<int8_t*>(kDispatchMode) == 0 &&
            (Playing() || fe == kBriefingState || features::OverviewSkipPending())) {
            const float rects[1][4] = {{0, 0, static_cast<float>(*reinterpret_cast<const int*>(r + 0x40688)),
                                        static_cast<float>(*reinterpret_cast<const int*>(r + 0x4068C))}};
            overlay::FillRects(rects, 1, 0xFF12161A);
        }
        return;
    }
    if (g_phase == Phase::Open && Linked()) {
        const int me = features::NetPlayer();
        if (!g_screens[me].open) {   // it stands still because of the other one
            const auto* r = *reinterpret_cast<uint8_t* const*>(kRenderer);
            void* font = *reinterpret_cast<void**>(0x60EDB8);
            const char* text = "THE OTHER PLAYER IS CHANGING THEIR LOADOUT";
            if (const int h = r ? *reinterpret_cast<const int*>(r + 0x4068C) : 0; h && font) overlay::DrawCentred(font, text, *reinterpret_cast<const int*>(r + 0x40688), h / 12, h / 16, 0xFFE8C060);
            return;
        }
        Turn(me);
    }
    if (g_phase != Phase::Open || features::OverviewPlaying()) return;
    const float W = g_W, H = g_H;
    if (W <= 0) return;
    g_areas.clear();
    DrawScreen(W, H);
    if (MouseHere() && features::KeyboardInUse()) click::DrawPointer();
}
void DrawScreen(float W, float H) {
    constexpr uint32_t kWhite = 0xFFFFFFFF, kDim = 0xFFA0A8B0, kGoldText = 0xFFE8C060;
    char title[64];
    if (Players()) snprintf(title, sizeof title, "MISSION BRIEFING - PLAYER %d", g_turn + 1);
    else strcpy_s(title, g_mid ? "LOADOUT" : "MISSION BRIEFING");
    if (Linked() && g_mid) strcpy_s(title, "LOADOUT");
    Text(title, W * 0.5f, H * 0.065f, kGoldText, true, true);
    if (Linked() && !g_mid) {   // who is ready
        int others = 0, ready = 0;
        for (int p = 0; p < Players(); ++p)
            if (p != g_turn && g_screens[p].open) ++others, ready += g_screens[p].ready;
        const char* say = !others ? nullptr : ready == others ? (S->ready ? "STARTING" : others > 1 ? "THE OTHER PLAYERS ARE READY" : "THE OTHER PLAYER IS READY")
                          : S->ready ? (others > 1 ? "YOU ARE READY - WAITING FOR THE OTHER PLAYERS" : "YOU ARE READY - WAITING FOR THE OTHER PLAYER") : nullptr;
        if (say) Text(say, W * 0.5f, H * 0.985f, kGoldText, false, true);
    }
    {   // tab bar
        std::string bar;
        float x = W * 0.5f;
        std::vector<int> tabs;
        for (int tb = 0; tb < kTabCount; ++tb)
            if (TabAvailable(tb)) tabs.push_back(tb);
        void* font = overlay::MenuFont();
        float total = 0;
        for (int tb : tabs) total += overlay::TextWidth(font, kTabNames[tb]) + W * 0.04f;
        x -= total / 2;
        for (int tb : tabs) {
            Text(kTabNames[tb], x, H * 0.115f, tb == S->tab ? kGoldText : kDim);
            const float w = static_cast<float>(overlay::TextWidth(font, kTabNames[tb]));
            if (tb == S->tab) Fill(x, H * 0.122f, w, std::max(2.0f, H / 360.0f), kGoldText);
            Clickable(kSpotTab + tb, x - W * 0.01f, H * 0.085f, w + W * 0.02f, H * 0.045f);
            x += w + W * 0.04f;
        }
    }
    if (MapTab()) {
        MissionLateDraw(W, H);
        const bool lastTurn = !Players() || g_turn >= Players() - 1;
        DrawPrompt(PromptLine(lastTurn), W, H, kDim);
        return;
    }
    Text("SQUAD", W * 0.06f, H * 0.185f, kGoldText, true);
    Text("EQUIPMENT", W * 0.68f, H * 0.185f, kGoldText, true);
    const float rowH = H * 0.09f;
    for (int i = 0; i < g_squadCount; ++i) {
        const Member& m = g_squad[i];
        const float y = H * 0.20f + i * rowH;
        Clickable(kSpotSoldier + i, W * 0.04f, y, W * 0.30f, rowH);
        auto* entry = *reinterpret_cast<uint8_t**>(m.soldier + 0x2A68);
        int u = 0, idx = 0;
        char name[80], sub[80];
        snprintf(name, sizeof name, "%s %s", NamePart(entry, 0x50), NamePart(entry, 0x54));
        snprintf(sub, sizeof sub, "%s - %s", kRoleNames[m.role],
                 CurrentSkin(m.soldier, m.role, u, idx) ? UniformLabel(u, m.role, idx).c_str() : "?");
        if (Players()) {   // whose soldier: "P1" ... ; other players' soldiers dimmed during this turn
            char tag[8];
            snprintf(tag, sizeof tag, "P%d", OwnerOf(m.soldier) + 1);
            Text(tag, W * 0.315f, y + rowH * 0.45f, Mine(i) ? kGoldText : 0xFF606870, true);
        }
        Text(name, W * 0.06f, y + rowH * 0.45f, i == S->sel ? kWhite : Mine(i) ? kDim : 0xFF606870, true);
        Text(sub, W * 0.06f, y + rowH * 0.80f, Mine(i) ? kDim : 0xFF606870);
    }
    const Member& m = g_squad[S->sel];
    const float optH = H * kOptH;
    for (int r = 0; r < kRowCount; ++r) {
        const float y = RowY(r, H);
        Text(kRowNames[r], W * 0.68f, y + optH * 0.40f, kDim);
        char value[160] = {};
        int u = 0, idx = 0;
        const bool known = CurrentSkin(m.soldier, m.role, u, idx);
        auto* entry = *reinterpret_cast<uint8_t**>(m.soldier + 0x2A68);
        switch (r) {
        case kRowUniform: snprintf(value, sizeof value, "%s", known ? UniformLabel(u, m.role, idx).c_str() : "?"); break;
        case kRowFace: snprintf(value, sizeof value, "%s %s", NamePart(entry, 0x50), NamePart(entry, 0x54)); break;
        case kRowVoice: snprintf(value, sizeof value, "%s", features::VoiceText(m.soldier, m.role).c_str()); break;
        case kRowMain: KitText(m.soldier, Slot::Main, value, sizeof value); break;
        case kRowSidearm: KitText(m.soldier, Slot::Sidearm, value, sizeof value); break;
        case kRowLauncher: KitText(m.soldier, Slot::Launcher, value, sizeof value); break;
        case kRowGrenades: KitText(m.soldier, Slot::Grenades, value, sizeof value); break;
        case kRowSpecial1:
        case kRowSpecial2: {
            const std::string id = SpecialAt(m, r - kRowSpecial1);
            strcpy_s(value, "-");
            for (auto& [item, def] : KitItems(m.soldier, Slot::Special))
                if (IdOf(def) == id) { snprintf(value, sizeof value, "%s", WeaponLabel(def)); break; }
            break;
        }
        }
        if (const int n = r >= kRowMain && !Prisoner(m.soldier) ? Amount(m, r) : 0) {   // "x5" at the row's right end
            char count[16];
            snprintf(count, sizeof count, "x%d", n);
            Text(count, W * 0.925f, y + optH * 0.85f, r == S->row && S->amounts ? kGoldText : kDim);
        }
        if (r >= kRowMain && Prisoner(m.soldier)) strcpy_s(value, r == kRowMain ? "NONE - PRISONER" : "-");
        const float maxW = W * (r >= kRowMain ? 0.235f : 0.27f);
        std::string shown = value;
        if (HasOptions(m, r)) {   // "< value >" only when Left / Right would change something
            shown = "< " + Fit(overlay::MenuFont(), value, maxW - overlay::TextWidth(overlay::MenuFont(), "<  >")) + " >";
        }
        Text(shown.c_str(), W * 0.68f, y + optH * 0.85f, r == S->row ? kWhite : kDim, false, false, maxW);
        Clickable(kSpotRow + r, W * 0.66f, y, W * 0.30f, optH);
        if (shown.front() == '<') click::Note(overlay::MenuFont(), shown.c_str(), static_cast<int>(W * 0.68f), static_cast<int>(y + optH * 0.85f), kSpotRow + r);
    }
    if (g_linkedLevel && !g_mid)
        Text(("KIT CARRIED OVER FROM " + Upper(features::LevelDisplayName(g_linkedFrom.c_str()))).c_str(), W * 0.68f,
             H * 0.83f, kGoldText, false, false, W * 0.27f);
    const bool last = !Players() || g_turn >= Players() - 1;
    DrawPrompt(PromptLine(last), W, H, kDim);
}

bool g_wanted[4] = {};   // online: the loadout, asked for by the trainer menu
bool Playing() {
    return *reinterpret_cast<uint32_t*>(kFrontEndState) == 0xE && !Cutscene() &&
           *reinterpret_cast<int8_t*>(kDispatchMode) == 0;
}
}  // namespace

void features::RequestLoadout(int player) {
    if (Linked()) g_wanted[player & 3] = true;
    else g_request = true;
}
bool features::LoadoutOf(int player) { return Linked() && g_phase == Phase::Open && player >= 0 && player < 4 && g_screens[player].open; }
// This PC's player on his open screen: what he does goes to both.
void features::ReadScreen(uint16_t& keys, uint16_t& spot) {
    if (!LoadoutOf(NetPlayer()) || !GameFocused()) return;
    keys = static_cast<uint16_t>(ReadInput()), spot = static_cast<uint16_t>(ClickHere());
}
void features::OwnKits(char (&kits)[4][kKitText]) {
    if (const char* t = ProbeTest() ? testenv("DS_KITS") : nullptr) {   // tests: "<Bradley's>|<Foley's>"
        const char* cut = strchr(t, '|');
        memset(kits, 0, sizeof kits);
        if (cut && cut - t < static_cast<int>(kKitText) && strlen(cut + 1) < kKitText) memcpy(kits[0], t, cut - t), strcpy_s(kits[1], cut + 1);
        return;
    }
    for (int role = 0; role < 4; ++role) {
        char name[16], buf[512] = {};
        snprintf(name, sizeof name, "LoadoutCoop%d", role);
        kits[role][0] = 0;
        if (GetChoiceString(name, buf, sizeof buf) && strlen(buf) < kKitText) strcpy_s(kits[role], buf);
    }
}
void features::UseKits(const char (&kits)[4][kKitText], int team) {
    memcpy(g_netKits, kits, sizeof g_netKits);
    for (auto& k : g_netKits) k[kKitText - 1] = 0;
    g_team = team, g_newGame = true;
    memset(g_carried, 0, sizeof g_carried), g_carriedFrom[0] = 0;
}
void features::LevelCarryNow(LevelCarry& c) {
    memcpy(c.kits, g_netKits, sizeof c.kits), memcpy(c.carried, g_carried, sizeof c.carried), memcpy(c.from, g_carriedFrom, sizeof c.from);
    c.team = g_team, c.newGame = g_newGame, c.ticks = g_ticks;
    TimeCarry(c.hour, c.ruled, false);
}
void features::LevelCarryBack(const LevelCarry& c) {
    memcpy(g_netKits, c.kits, sizeof c.kits), memcpy(g_carried, c.carried, sizeof c.carried), memcpy(g_carriedFrom, c.from, sizeof c.from);
    for (int i = 0; i < 4; ++i) g_netKits[i][kKitText - 1] = g_carried[i][kKitText - 1] = 0;
    g_carriedFrom[sizeof g_carriedFrom - 1] = 0;
    g_team = c.team, g_newGame = c.newGame != 0, g_ticks = c.ticks;
    LevelCarry t = c;
    TimeCarry(t.hour, t.ruled, true);
}
void features::CloseLoadout(int player) { g_screens[player].open = false; }
std::vector<features::ObjectiveLine> features::Objectives() {
    ReadObjectives();
    std::vector<ObjectiveLine> list;
    for (const Objective& o : g_objectives) list.push_back({o.title, o.text, o.done});
    return list;
}
std::vector<features::ObjectiveMark> features::ObjectiveMarks() {
    std::vector<ObjectiveMark> list;
    auto* campaign = *reinterpret_cast<uint8_t**>(kCampaign);
    int guard = 0, number = 0;
    for (auto* e = campaign ? *reinterpret_cast<uint8_t**>(campaign + 0x12E4) : nullptr; e && guard < 32; e = *reinterpret_cast<uint8_t**>(e + 0xD8), ++guard) {
        const uint8_t flags = e[0x14];
        if (!(flags & 2)) continue;
        ++number;
        if (flags & 4) continue;
        const std::string title = GameText(*reinterpret_cast<uint32_t*>(e + 4));
        bool any = false;
        for (int i = 0; (flags & 8) && i < 12; ++i) {   // all its places, as the compass looks at them
            float pos[3] = {};
            reinterpret_cast<void(__thiscall*)(void*, int, float*)>(0x457330)(e, i, pos);
            if (pos[0] == 0.0f && pos[2] == 0.0f) continue;
            any = true, list.push_back({number, title, pos[0], pos[2], true});
        }
        if (any) continue;
        float pos[3] = {};
        reinterpret_cast<void(__thiscall*)(void*, float*)>(0x457270)(e, pos);
        if (pos[0] != 0.0f || pos[2] != 0.0f) list.push_back({number, title, pos[0], pos[2], false});
    }
    return list;
}
bool features::LevelMap(void*& texture, float (&uv)[4]) {
    float w, h;
    return MapPicture(texture, uv, w, h);
}
// For the co-op pause, like the game's OBJECTIVES screen: the chosen one's ring is large and gold, the others are thin; both players as arrows.
bool features::ObjectiveMap(float x, float y, float w, float h, int chosen) {
    const Rect kept = g_map;
    DrawMapPicture({x, y, w, h});
    const bool there = g_map.w > 0;
    const float r = h * 0.034f, line = std::max(2.0f, h / 240.0f);
    for (int pass = 0; there && pass < 2; ++pass)   // the chosen one on top
        for (int i = 0; i < static_cast<int>(g_objectives.size()); ++i) {
            const Objective& o = g_objectives[i];
            float sx, sy;
            if ((i == chosen) != (pass == 1) || !o.hasPos || !MapPoint(o.x, o.z, sx, sy)) continue;
            if (pass) Ring(sx, sy, r * 1.25f, line * 2.6f, 0xFF000000), Ring(sx, sy, r * 1.25f, line * 1.6f, 0xFFFFB020);
            else Ring(sx, sy, r * 0.7f, line, o.done ? 0xFF308030 : 0xFF2050E0);
        }
    for (int p = 0; there && p < std::max(2, Players()); ++p) {
        auto* soldier = *reinterpret_cast<uint8_t**>(0x60F5B8 + p * 0x478 + 0x310);
        if (!soldier) continue;
        auto* seat = *reinterpret_cast<uint8_t**>(soldier + 0x267C);
        auto* inst = *reinterpret_cast<uint8_t**>((seat ? seat : soldier) + 0x2C);
        if (!inst) continue;
        const float* at = reinterpret_cast<const float*>(inst + 0xF4);
        float turned[3] = {};   // degrees: pitch, yaw, roll
        reinterpret_cast<void(__thiscall*)(void*, float*)>(0x4C9A40)(seat ? seat : soldier, turned);
        const float fx = std::sin(turned[1] / 57.2957795f), fz = -std::cos(turned[1] / 57.2957795f);   // (the map's top is +z)
        float sx, sy;
        if (!MapPoint(at[0], at[2], sx, sy)) continue;
        const float d = r * 0.9f, ax = sx + fx * d * 1.3f, ay = sy + fz * d * 1.3f, bx = sx - fx * d * 0.7f - fz * d * 0.7f, by = sy - fz * d * 0.7f + fx * d * 0.7f,
                    cx = sx - fx * d * 0.7f + fz * d * 0.7f, cy = sy - fz * d * 0.7f - fx * d * 0.7f;
        static const uint32_t colours[4] = {0xFF40E040, 0xFFFFE040, 0xFF40C0FF, 0xFFFF80C0};   // (pausemenu.cpp names them)
        const uint32_t colour = colours[p];
        for (int k = 0; k < 2; ++k) {
            const float t = k ? line * 1.3f : line * 2.6f;
            const uint32_t c = k ? colour : 0xFF000000;
            overlay::QueueLine(ax, ay, bx, by, t, c), overlay::QueueLine(bx, by, cx, cy, t, c), overlay::QueueLine(cx, cy, ax, ay, t, c);
        }
    }
    g_map = kept;
    return there;
}
bool features::CustomiseOpen() { return g_phase == Phase::Open; }
bool features::CustomiseMine() { return g_phase == Phase::Open && (!Linked() || !g_mid || g_screens[features::NetPlayer()].open); }

void features::ResetScriptLoadout() {
    g_scriptKits.clear();
    g_scriptLoadout = true;
    g_scriptBriefing.clear();
}
void features::SetScriptLoadout(bool on) { g_scriptLoadout = on; }
void features::SetScriptBriefing(const std::string& text) { g_scriptBriefing = text; }
void features::SetScriptKit(int id, const std::string& uniform, const std::string (&slots)[4], bool lock) {
    ScriptKit& k = g_scriptKits[id];
    k.uniform = uniform;
    for (int i = 0; i < 4; ++i) k.slot[i] = slots[i];
    k.lock = lock;
}
void features::ApplyScriptKitNow(int id) {   // game.kit after the start: at once
    auto* mgr = *reinterpret_cast<uint8_t**>(0x63C9A0);
    auto* table = mgr ? *reinterpret_cast<uint8_t***>(mgr + 0x30) : nullptr;
    auto it = g_scriptKits.find(id);
    if (table && table[id] && it != g_scriptKits.end()) ApplyScriptKit(table[id], it->second);
}
bool features::CustomiseHidesHud() {
    return (g_phase == Phase::Open && !features::OverviewPlaying()) || features::ScriptFilmPlaying();
}

// The level this one continues ("Mission4"), "" if it doesn't continue another.
std::string features::LinkedFrom() { return g_linkedLevel ? g_linkedFrom : std::string(); }

void features::OnFrameCustomise() {
    if (!Linked()) return CustomiseStep();
    if (LoadoutOf(NetPlayer())) Turn(NetPlayer()), DrawShapes();
}
// Online called from the game's own frame (cheats.cpp), or the two PCs would do it in different ones.
void features::CustomiseStep() {
    ++g_ticks;
    char level[32] = {};
    memcpy(level, reinterpret_cast<const char*>(kLevelName), sizeof level - 1);
    static uint32_t epoch = 0, starts = 0;   // (the same mission once more is a new level as well)
    static bool userLoad = false;
    if (strcmp(level, g_level) != 0 || epoch != features::NetEpoch() || starts != features::LevelStarts()) {  // new level
        epoch = features::NetEpoch(), starts = features::LevelStarts();
        userLoad = features::TakeUserLoad();
        if (g_phase == Phase::Open) Close(true);
        memcpy(g_level, level, sizeof g_level);
        g_scriptLevel = features::ScriptLevelActive();
        g_phase = _strnicmp(level, "Mission", 7) == 0 || g_scriptLevel ? Phase::Armed : Phase::Idle;
        g_linkedLevel = false;
        g_briefingClosed = g_briefingMessageSent = false;
        if (g_phase == Phase::Armed && ChainNext(CarryFrom(), LevelBase(level))) {
            g_phase = Phase::Carry;
            g_linkedLevel = true;
            g_linkedFrom = CarryFrom();
        }
        g_armedFrames = 0;
        // (the backdrop over the intro's last frames; a Lua mission has no intro - its opening film must stay visible)
        overlay::SetLateDraw((g_phase == Phase::Armed || g_phase == Phase::Carry) && !g_scriptLevel ? &LateDraw : nullptr);
    }
    if (*reinterpret_cast<int8_t*>(kDispatchMode) != 0) return;  // loading / other
    if ((g_phase == Phase::Armed || g_phase == Phase::Waiting || g_phase == Phase::Carry || g_phase == Phase::CarryWaiting) &&
        *reinterpret_cast<uint32_t*>(kFrontEndState) == kBriefingState) {
        // The game's briefing popup (map + story): closed as its Esc does (state 0xE; its leave sets [0x61079C] and its
        // update then starts the overview, which overview.cpp skips). The setter ignores calls during a transition.
        reinterpret_cast<void(__cdecl*)(uint32_t)>(0x47EF20)(0xE);
        if (!g_briefingClosed) dslog::Write("Customise: game briefing closed (tick %u)", GetTickCount());
        g_briefingClosed = true;
    }
    // The briefing's own update sends the mission script message 0x3B once the state is 0xE (0x4024F4: [0x60F578]+8
    // (0x3B, 0)) - the script's step from its intro state to the overview and then its mission set-up (state 2 of
    // MissionN.dll; without it no trigger or AI logic ever runs). Closed by us, the briefing's update doesn't run
    // again, so the message is sent here, once.
    if (g_briefingClosed && !g_briefingMessageSent && *reinterpret_cast<uint32_t*>(kFrontEndState) == 0xE) {
        g_briefingMessageSent = true;
        if (auto* scripts = *reinterpret_cast<uint8_t**>(0x60F578)) {
            reinterpret_cast<void(__cdecl*)(int, int)>(*reinterpret_cast<uint32_t*>(scripts + 8))(0x3B, 0);
            dslog::Write("Customise: briefing message 0x3B sent to the mission script");
        }
    }
    const bool playing = Playing();
    if (Linked()) {
        static bool down[4] = {};
        for (int p = 0; p < Players(); ++p) {
            uint16_t keys = 0;
            float n[4];
            const bool now = features::NetCam(p, keys, n[0], n[1], n[2], n[3]) && (keys & features::kLoadoutKey), wanted = g_wanted[p] || (now && !down[p]);
            down[p] = now, g_wanted[p] = false;
            if (!wanted) continue;
            if (g_phase == Phase::Open && g_mid && g_screens[p].open) Turn(p), NextTurn();
            else if (playing && (g_phase == Phase::Idle || g_phase == Phase::Done || (g_phase == Phase::Open && g_mid))) OpenMidOnline(p);
        }
    }
    {   // F7 during a mission: the loadout, and back
        static bool down = false;
        const bool now = !Linked() && features::GameFocused() && features::KeyHeld(VK_F7) && !features::KeyHeld(VK_CONTROL);
        const bool wanted = g_request || (now && !down);
        down = now;
        g_request = false;
        if (wanted && g_phase == Phase::Open && g_mid) Close();
        else if (wanted && playing && (g_phase == Phase::Idle || g_phase == Phase::Done)) OpenMid();
    }
    switch (g_phase) {
    case Phase::Armed:  // intro / briefing first
    case Phase::Carry:
        if (g_scriptLevel) {   // a Lua mission goes straight into play: its update() runs a few frames first
            if (!playing) break;
            if (features::ScriptFilmPlaying()) {   // its opening film first (movie.cpp)
                g_armedFrames = 0;
                break;
            }
            if (features::ScriptLoadingSave() && userLoad) {   // LOAD GAME keeps the save's kits; a restart does not
                g_phase = Phase::Done;
                overlay::SetLateDraw(nullptr);
            } else if (++g_armedFrames > 15) {
                if (g_scriptLoadout && !features::PlainTest()) {   // test runs: straight into the mission
                    Open();
                } else {
                    ApplyScriptKits();
                    g_phase = Phase::Done;
                    overlay::SetLateDraw(nullptr);
                }
            }
            break;
        }
        if (!playing) {
            g_phase = g_phase == Phase::Carry ? Phase::CarryWaiting : Phase::Waiting;
        } else if (++g_armedFrames > 10) {
            if (userLoad || features::PlainTest()) {
                dslog::Write("Customise: %s went straight into play (a loaded save) - no loadout screen / carried kits", g_level);
                g_phase = Phase::Done;
                overlay::SetLateDraw(nullptr);
            } else if (g_phase == Phase::Carry) {   // a restart: as at a first start
                g_phase = Phase::CarryWaiting;
            } else {
                g_phase = Phase::Waiting;
            }
        }
        break;
    case Phase::Waiting:
        if (playing) Open();
        break;
    case Phase::Open:
        {   // the overview (OVERVIEW tab) plays in the running world, unfogged, with the screen out of the way
            static bool overview = false;
            const bool now = features::OverviewPlaying();
            if (now != overview) {
                overview = now;
                if (now) features::SetSceneFog(false, 0, 0, 0);
                else features::SetSceneFog(true, kFogColour, kFogStart, kFogEnd), g_primed = false;   // back on OVERVIEW
            }
            if (now) {
                *reinterpret_cast<float*>(kTimeMultiplier) = g_savedMultiplier;
                break;
            }
        }
        {
            const bool settling = GetTickCount() < g_settleUntil;
            *reinterpret_cast<float*>(kTimeMultiplier) = settling ? g_savedMultiplier : 0.0001f;
        }
        Update();
        if (g_phase == Phase::Open && !Linked()) DrawShapes();
        break;
    case Phase::CarryWaiting:   // the previous linked mission's kits, once the intro / briefing is over
        if (playing) {
            FindSquad();
            ApplyCarry();
            dslog::Write("Customise: %s continues from %s - kits carried over", g_level, CarryFrom().c_str());
            Open(true);
        }
        break;
    default:
        break;
    }
    // In a linked mission (one with a next level in its chain): keep a snapshot of the kits for the next level.
    static DWORD lastSnap = 0;
    if (playing && g_phase != Phase::Open && ChainHasNext(LevelBase(g_level)) && GetTickCount() - lastSnap > 2000) {
        lastSnap = GetTickCount();
        FindSquad();
        if (g_squadCount) SnapshotCarry(LevelBase(g_level));
    }
}

void features::ApplyCustomise() {
    if (!patch::HookCall(kSetViewSite, reinterpret_cast<const void*>(&SetView), kSetView))
        dslog::Write("[fail] Customise: camera hook");
    if (!patch::HookCall(kObjectiveBarSite, reinterpret_cast<const void*>(&ObjectiveBar), kObjectiveBar))
        dslog::Write("[fail] Customise: objective bar hook");
}
