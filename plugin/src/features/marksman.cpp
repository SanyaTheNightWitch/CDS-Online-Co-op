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

#include "core/log.h"
#include "core/patch.h"
#include "features/features.h"
#include "features/padlayout.h"

namespace {
constexpr uint32_t kKick = 0x432C00, kKickSite = 0x4A34A8, kStillSite = 0x4A3431, kSway = 0x44F400, kSwaySite = 0x44FCF9, kSizeSite = 0x44F620, kSettle = 0x432E10, kSettleSite = 0x42AED5, kClock = 0x63C954;
constexpr uint32_t kBlock0 = 0x60F5B8, kBlockSize = 0x478;
constexpr uint32_t kDoKick = 0x4A3413, kNoKick = 0x4A3439;
constexpr float kMost = 50.0f, kSteady = 0.1f, kThird = 1.0f / 3.0f, kBack = 25.0f, kCalm = 5.0f;
constexpr int kZoom = 25, kLeftStick = 9;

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

bool PadBreath(int player, int joystick) {
    if (joystick < 0 || !(features::ReadJoystick(joystick) & (1u << kLeftStick))) return false;
    return padlayout::ButtonOf(padlayout::Get(player), kZoom) != kLeftStick;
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
    else held = features::NetPlayers() < 2 && features::GameFocused() && ((player == 0 && features::KeyHeld('X')) || PadBreath(player, player == 0 ? 0 : features::CoopJoystick(player)));
    g_size = held ? kSteady : 1.0f;
    reinterpret_cast<void(__thiscall*)(void*, float)>(kSway)(block, much);
    if (!held) return;
    const float keep = std::max(0.0f, 1.0f - kCalm * Seconds());
    for (int i = 0; i < 3; ++i) At<float>(block, 0x334 + 4 * i) *= keep, At<float>(block, 0x34C + 4 * i) *= keep;
}
}  // namespace

// Online: this PC's player holds the key.
bool features::BreathHeld() { return KeyHeld('X') || PadBreath(0, 0); }

void features::ApplyMarksman() {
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
