// Sniper rifles: the kick of every shot, and HOLD BREATH.
//
// Kick. A shot (0x4A3393..0x4A34AD) calls FUN_00432c00 (soldier; strength, angle), which adds to where the view is pushed to
// (+0x29F0, degrees: up, sideways); the view (+0x29E4) goes there at 100 degrees a second and comes back after 150 ms. Two faults:
//  - if the player turned, tilted or moved the mouse in that very frame (block +0x58, +0x5C / +0x450) the shot didn't kick, it set
//    the push to 0: nothing to see, and when an earlier shot still held the view up it dropped, a kick downwards;
//  - past 50 degrees the push became a random 25..50, which may be below where the view is: down again.
// For a player's sniper rifle (weapon type 5, class 2) each shot now adds its kick to where the view is, less the higher it is already
// (never past 50, never nothing). Some men took 20 s to bring a heavy rifle down again (2.4 degrees a second for the Barrett), which
// only that fault hid: 25 degrees a second more. The rest as it was.
//
// HOLD BREATH: X, or the left stick pressed (unless ZOOM is on it, the Classic layout), while looking through the scope. FUN_0044f400
// (block; how fast he steadies himself) makes a circle of a size (0x44F62C) that the view follows on a soft spring (+0x334, speed
// +0x34C). Held: a tenth of the size, and the view goes to the middle within about half a second. Nothing of our own is remembered
// between frames, and online the key comes with the player's input (kHoldBreath): alike on both PCs.
#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <iterator>

#include "core/log.h"
#include "core/patch.h"
#include "features/features.h"
#include "features/padlayout.h"

namespace {
constexpr uint32_t kKick = 0x432C00, kKickSite = 0x4A34A8, kStillSite = 0x4A3431, kSway = 0x44F400, kSwaySite = 0x44FCF9, kSizeSite = 0x44F620, kSettle = 0x432E10, kSettleSite = 0x42AED5, kClock = 0x63C954;
constexpr uint32_t kBlock0 = 0x60F5B8, kBlockSize = 0x478;
constexpr uint32_t kDoKick = 0x4A3413, kNoKick = 0x4A3439;
constexpr float kMost = 50.0f, kSteady = 0.1f, kThird = 1.0f / 3.0f, kBack = 25.0f, kCalm = 5.0f;
constexpr uint32_t kBindings = 0x60687C, kLookup = 0x40A110, kKeyDown = 0x539DA0;
constexpr int kSlots = 3;

template <class T>
T& At(void* p, uint32_t offset) { return *reinterpret_cast<T*>(static_cast<uint8_t*>(p) + offset); }

bool PlayersSniper(uint8_t* man) {
    if (At<int>(man, 4) != 1 || !At<void*>(man, 0x23C0)) return false;
    auto* gun = reinterpret_cast<uint8_t*(__thiscall*)(void*)>((*reinterpret_cast<uint32_t**>(man))[0x74 / 4])(man);
    auto* type = gun ? At<uint8_t*>(gun, 0x24) : nullptr;
    return type && At<int>(type, 0) == 5 && At<int>(type, 0xC0) == 2;
}

void __fastcall Kick(uint8_t* man, void*, float strength, float angle) {
    const auto original = reinterpret_cast<void(__thiscall*)(void*, float, float)>(kKick);
    if (!PlayersSniper(man)) return original(man, strength, angle);
    float* to = &At<float>(man, 0x29F0);
    const float* at = &At<float>(man, 0x29E4);
    float had[2];
    for (int i = 0; i < 2; ++i) had[i] = std::fabs(at[i]) > std::fabs(to[i]) ? at[i] : to[i], to[i] = 0.0f;
    original(man, strength, angle);
    const float room = std::max(0.1f, 1.0f - std::fabs(had[0]) / (kMost * 1.2f));
    for (int i = 0; i < 2; ++i) to[i] = std::clamp(had[i] + to[i] * room, -kMost, kMost);
}

float Seconds() { return reinterpret_cast<float(__thiscall*)(void*)>(0x4BA480)(*reinterpret_cast<void**>(kClock)); }

// Each frame of a soldier: 150 ms after the shot the push goes back.
void __fastcall Settle(uint8_t* man) {
    reinterpret_cast<void(__thiscall*)(void*)>(kSettle)(man);
    if (At<uint32_t>(*reinterpret_cast<uint8_t**>(kClock), 0x10) < At<uint32_t>(man, 0x29FC) + 150 || !PlayersSniper(man)) return;
    const float step = kBack * Seconds();
    for (int i = 0; i < 2; ++i) {
        float& to = At<float>(man, 0x29F0 + 4 * i);
        to = std::fabs(to) <= step ? 0.0f : to > 0.0f ? to - step : to + step;
    }
}

// The player is turning or moving: ebx is the weapon's type, nothing on the FPU stack.
__declspec(naked) void StillStub() {
    __asm {
        cmp dword ptr [ebx], 5
        jne plain
        cmp dword ptr [ebx + 0xC0], 2
        jne plain
        push kDoKick
        ret
    plain:
        mov dword ptr [esp + 0x34], 0
        push kNoKick
        ret
    }
}

// The keys, mouse buttons and pad button of an action of ours (padlayout::kBreath, kMapZoom).
bool KeyOf(int set, int action) {
    auto* table = *reinterpret_cast<uint8_t**>(kBindings);
    if (!table || set < 0 || set >= At<int>(table, 0)) return false;
    static const int mouse[] = {VK_LBUTTON, VK_RBUTTON, VK_MBUTTON, VK_XBUTTON1, VK_XBUTTON2};
    for (int slot = 0; slot < kSlots; ++slot) {
        const uint32_t code = reinterpret_cast<uint32_t(__thiscall*)(void*, int, int, int)>(kLookup)(table, set, slot, action);
        if (code == 0xFFFFFFFF) continue;
        const uint32_t kind = code >> 16, key = code & 0xFFFF;
        if (kind == 0 && reinterpret_cast<int(__cdecl*)(uint32_t)>(kKeyDown)(key)) return true;
        if (kind == 4 && key < std::size(mouse) && features::KeyHeld(mouse[key])) return true;
    }
    return false;
}
bool PadOf(int player, int joystick, int action) {
    if (joystick < 0) return false;
    const int button = padlayout::ButtonOf(padlayout::Get(player), action);
    return button >= 0 && (features::ReadJoystick(joystick) & (1u << button));
}

// On this PC, not online: that player's own keys or pad.
bool Holds(uint8_t* block, int player, int action) {
    return features::GameFocused() && (((At<uint32_t>(block, 0x38) & 1) && KeyOf(player, action)) || PadOf(player, player == 0 ? 0 : features::CoopJoystick(player), action));
}

float g_size = 1.0f;   // set before every call of the game's function, for that call
__declspec(naked) void SizeStub() {   // instead of fmul [1/3]; the size is the caller's [esp + 0xC]
    __asm {
        fmul kThird
        fld dword ptr [esp + 0x10]
        fmul g_size
        fstp dword ptr [esp + 0x10]
        ret
    }
}

void __fastcall Sway(uint8_t* block, void*, float much) {
    const int player = static_cast<int>((reinterpret_cast<uint32_t>(block) - kBlock0) / kBlockSize);
    uint16_t keys = 0;
    float a, b, c, d;
    bool held;
    if (features::NetCam(player, keys, a, b, c, d)) held = (keys & features::kHoldBreath) != 0;
    else held = features::NetPlayers() < 2 && Holds(block, player, padlayout::kBreath);
    g_size = held ? kSteady : 1.0f;
    reinterpret_cast<void(__thiscall*)(void*, float)>(kSway)(block, much);
    if (!held) return;
    const float keep = std::max(0.0f, 1.0f - kCalm * Seconds());
    for (int i = 0; i < 3; ++i) At<float>(block, 0x334 + 4 * i) *= keep, At<float>(block, 0x34C + 4 * i) *= keep;
}
}  // namespace

// ---- the keys in the game's own KEY ASSIGNMENT ----
// The game has 80 actions, two of them (PEEK_LEFT, PEEK_RIGHT) in its files only: nothing reads them. They are ours (mini map zoom, hold
// breath), so their keys are kept in current.key like all others. The screen's rows come from a table {action, list, text, action it is
// used within, group, devices} x 34 and an end (0x50): moved here with two rows more, after "aim".
namespace {
constexpr uint32_t kRows = 0x5EA5B0, kRowSize = 24, kRowCount = 34, kAfterRow = 11, kLoadKeys = 0x472380, kSaveKeys = 0x472480;
constexpr uint32_t kRowRefs[] = {0x445258, 0x445261, 0x445AD6, 0x445CCC, 0x445CE5, 0x446232, 0x44628A, 0x4462A3, 0x446416, 0x44641C, 0x44643B,
                                 0x44644A, 0x446468, 0x44647C, 0x446483, 0x44648E, 0x4464B1, 0x4464C6, 0x4465C2, 0x4465E1, 0x4465EA};
constexpr uint32_t kLoadSites[] = {0x409F82, 0x409F99, 0x445C2D}, kSaveSite = 0x445BF2;
constexpr struct { int action, key; uint32_t text; } kOurs[] = {{padlayout::kBreath, 0x2D, features::kTextBreath}, {padlayout::kMapZoom, 0x32, features::kTextMapZoom}};   // X, M
constexpr int kOurCount = static_cast<int>(std::size(kOurs));
uint32_t g_rows[(kRowCount + 1 + kOurCount) * 6];
bool g_rowsMoved = false;

bool IsKey(int32_t e) { return e >= 0 && ((e >> 16) == 0 || (e >> 16) == 4); }
int32_t* Entry(uint8_t* table, int set, int slot, int action) {
    auto* data = At<int32_t*>(table, 12);
    return data ? &data[(set * kSlots + slot) * At<int>(table, 8) + action] : nullptr;
}
bool HasKey(uint8_t* table, int set, int action) {
    for (int slot = 0; slot < kSlots; ++slot)
        if (const int32_t* e = Entry(table, set, slot, action); e && IsKey(*e)) return true;
    return false;
}
// Test runs keep their own file: the game's is in the player's Documents, beside his saves.
const char* KeyFile(const char* file) {
    static char own[MAX_PATH] = "";
    if (!testenv("DS_PROBE") || _stricmp(file, "current.key")) return file;
    if (!own[0]) {
        GetModuleFileNameA(nullptr, own, MAX_PATH);
        if (char* slash = strrchr(own, '\\')) strcpy_s(slash + 1, own + MAX_PATH - slash - 1, "test-current.key");
    }
    return own;
}
// A file without a key for one of ours is from before 0.22 (or the game's default.key): it gets our default, unless that key does
// something else by now.
bool __fastcall LoadKeys(uint8_t* table, void*, const char* file, int set) {
    const bool good = reinterpret_cast<bool(__thiscall*)(void*, const char*, int)>(kLoadKeys)(table, KeyFile(file), set);
    for (const auto& o : kOurs) {
        bool used = HasKey(table, set, o.action);
        for (int a = 0; a < padlayout::kActions && !used; ++a)
            for (int slot = 0; slot < kSlots; ++slot)
                if (const int32_t* e = Entry(table, set, slot, a); e && *e == o.key) used = true;
        for (int slot = 0; slot < kSlots && !used; ++slot)
            if (int32_t* e = Entry(table, set, slot, o.action); e && *e < 0) *e = o.key, used = true, dslog::Write("Keys: action %d gets its own default in set %d", o.action, set);
    }
    return good;
}
bool __fastcall SaveKeys(uint8_t* table, void*, const char* file, int set) {
    return reinterpret_cast<bool(__thiscall*)(void*, const char*, int)>(kSaveKeys)(table, KeyFile(file), set);
}
void MoveRows() {
    const auto* old = reinterpret_cast<const uint32_t*>(kRows);
    bool same = old[kRowCount * 6] == 0x50 && old[(kAfterRow - 1) * 6] == 20;
    for (uint32_t ref : kRowRefs) same = same && *reinterpret_cast<const uint32_t*>(ref) - kRows < kRowSize;
    if (!same) return dslog::Write("[fail] Marksman: the list of keys");
    memcpy(g_rows, old, kAfterRow * kRowSize);
    for (int i = 0; i < kOurCount; ++i) {
        const uint32_t row[6] = {static_cast<uint32_t>(kOurs[i].action), 1, kOurs[i].text, 0x50, 0, 5};   // keys and mouse buttons
        memcpy(g_rows + (kAfterRow + i) * 6, row, sizeof row);
    }
    memcpy(g_rows + (kAfterRow + kOurCount) * 6, old + kAfterRow * 6, (kRowCount + 1 - kAfterRow) * kRowSize);
    for (uint32_t ref : kRowRefs) patch::WriteValue(ref, *reinterpret_cast<const uint32_t*>(ref) - kRows + reinterpret_cast<uint32_t>(g_rows));
    g_rowsMoved = true;
    for (uint32_t site : kLoadSites)
        if (!patch::HookCall(site, reinterpret_cast<const void*>(&LoadKeys), kLoadKeys)) dslog::Write("[fail] Marksman: key files at %08X", site);
    if (!patch::HookCall(kSaveSite, reinterpret_cast<const void*>(&SaveKeys), kSaveKeys)) dslog::Write("[fail] Marksman: saving keys");
}
}  // namespace
const void* features::KeyActions() { return g_rowsMoved ? g_rows : reinterpret_cast<const void*>(kRows); }

// Online: this PC's player holds the key.
bool features::BreathHeld() {
    const bool key = KeyOf(0, padlayout::kBreath), pad = PadOf(0, 0, padlayout::kBreath);
    static bool was = false;
    if (testenv("DS_CLICK") && (key || pad) != was) was = key || pad, dslog::Write("Test: breath %s", key ? "by key" : pad ? "by pad" : "off");
    return key || pad;
}

bool features::MapZoomHeld(int player) {
    const bool online = NetPlayers() >= 2;
    const int own = online ? 0 : player, joystick = own == 0 ? 0 : CoopJoystick(own);
    if (!GameFocused()) return false;
    if (joystick >= 0 && PadMapZoom(joystick)) return true;
    if (online) return KeyOf(0, padlayout::kMapZoom) || PadOf(0, 0, padlayout::kMapZoom);
    return Holds(reinterpret_cast<uint8_t*>(kBlock0 + own * kBlockSize), own, padlayout::kMapZoom);
}

void features::ApplyMarksman() {
    MoveRows();
    const uint8_t still[8] = {0xC7, 0x44, 0x24, 0x34, 0, 0, 0, 0};
    if (!patch::Matches(kStillSite, still, sizeof still) || !patch::HookCall(kKickSite, reinterpret_cast<const void*>(&Kick), kKick) ||
        !patch::HookCall(kSettleSite, reinterpret_cast<const void*>(&Settle), kSettle) ||
        !patch::WriteJump(kStillSite, reinterpret_cast<const void*>(&StillStub)))
        dslog::Write("[fail] Marksman: the kick of sniper rifles");
    const uint8_t size[6] = {0xD8, 0x0D, 0x18, 0x88, 0x5D, 0};
    uint8_t call[6] = {0xE8, 0, 0, 0, 0, 0x90};
    const uint32_t to = reinterpret_cast<uint32_t>(&SizeStub) - (kSizeSite + 5);
    memcpy(call + 1, &to, 4);
    if (!patch::Matches(kSizeSite, size, sizeof size) || !patch::Write(kSizeSite, call, sizeof call) ||
        !patch::HookCall(kSwaySite, reinterpret_cast<const void*>(&Sway), kSway)) dslog::Write("[fail] Marksman: hold breath");
}
