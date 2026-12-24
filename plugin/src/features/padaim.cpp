// Aim while a pad's button is held (CONTROLLER screen, AIM: HOLD), as shooters do it today.
//
// The game only knows "aim mode" on / off: each press of HEAD_TOGGLE (action 20) flips the player block's flag +0x364
// (0x44D62A), and the game clears it by itself when the soldier can't aim. While the button is held the action is
// therefore pressed for one read whenever the flag is off, and for a moment after letting go whenever it is still on.
// The action's own state (block +0xD4, bit 4 = held at the last read) says whether the last read was such a press.
// Online the button travels, and both PCs turn it into presses from the same flag (netlink.cpp).
#include "features/features.h"

#include <windows.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "core/log.h"
#include "core/patch.h"
#include "features/padlayout.h"

namespace {
constexpr uint32_t kBlocks = 0x60F5B8, kBlockSize = 0x478, kPadButtons = 0x7541B8, kPadSize = 0x150;
constexpr int kAim = 20, kSwitch = 18, kAfter = 15;   // reads after letting go

bool Held(const uint8_t* block, int player, int action) {
    const int joystick = *reinterpret_cast<const int32_t*>(block + 0x3C8);
    if (!(*reinterpret_cast<const uint32_t*>(block + 0x38) & 2) || joystick < 0 || joystick >= 8) return false;
    const int button = padlayout::ButtonOf(padlayout::Get(player), action);
    return button >= 0 && button < 16 && (reinterpret_cast<const uint32_t*>(kPadButtons + joystick * kPadSize)[button] & 4);
}
}  // namespace

uint32_t features::ReadPadAim(const uint8_t* block) {
    const int slot = static_cast<int>((reinterpret_cast<uintptr_t>(block) - kBlocks) / kBlockSize);
    if (slot < 0 || slot >= padlayout::kPlayers) return 0;
    const int player = features::NetPlayers() >= 2 ? 0 : slot;
    static int since[padlayout::kPlayers] = {kAfter, kAfter, kAfter, kAfter};
    const bool down = Held(block, player, kAim), hold = padlayout::AimHold(player);
    since[slot] = down ? 0 : since[slot] < kAfter ? since[slot] + 1 : kAfter;
    return (down ? kPadAim : 0u) | (hold && since[slot] < kAfter ? kPadAimHold : 0u) | (Held(block, player, kSwitch) ? kPadSwitch : 0u) |
           (padlayout::AimAssist(player) <= 0 ? kPadNoAssist : 0u);
}

int features::AimPress(const uint8_t* block, uint32_t pad, int pressed) {
    if (!(pad & kPadAimHold)) return pressed;
    const bool aiming = *reinterpret_cast<const int*>(block + 0x364) != 0;
    return aiming != ((pad & kPadAim) != 0) && !(block[0x84 + kAim * 4] & 4);
}

// ---- looking up and down ----
// On foot and not aiming, the game takes the stick's place (block +0x5C, -1..1) for the view's tilt itself (50 degrees at
// 1): let go, and the view goes back to the middle. The mouse adds up in +0x44C instead and stays. So the stick moves
// +0x44C too, at a speed. In a vehicle's or gun's seat and while aiming it is a speed already: left alone.
// 0x44B220 reads, in this order: AIM_PITCH, the mouse (+0x450 its tilt, +0x454 "the mouse did it"), then followers.cpp calls PadTilt.
// Everything is kept in the player's block, which both PCs of an online game have alike: "the pad was last" is +0x454 = 0
// with the mark in +0x450, which the game only looks at when +0x454 is set.
namespace {
constexpr uint32_t kTiltSite = 0x44B2FA, kAxis = 0x450920, kKeepSite = 0x44B37F, kGameClock = 0x63C954;
constexpr uint32_t kPadMark = 0x3F800001;
constexpr float kTiltMost = 50.0f;   // degrees at 1
float g_tiltStick = 0.0f, g_turnRead = 0.0f;
bool g_padLast = false, g_tiltHooked = false;

template <class T> T& In(uint8_t* block, int offset) { return *reinterpret_cast<T*>(block + offset); }
bool TiltIsPlace(uint8_t* block) {
    const auto* soldier = In<const uint8_t*>(block, 0x310);
    return soldier && In<int>(block, 0x318) == 0 && !*reinterpret_cast<void* const*>(soldier + 0x267C);
}
float __fastcall ReadTilt(uint8_t* block, void*, int action, int opposite) {
    const float v = reinterpret_cast<float(__thiscall*)(void*, int, int)>(kAxis)(block, action, opposite);
    g_padLast = v != 0.0f || (In<int>(block, 0x454) == 0 && In<uint32_t>(block, 0x450) == kPadMark);
    g_tiltStick = In<int>(block, 0x3B8) ? -v : v;   // upside down, as the game does it with +0x5C
    g_turnRead = In<float>(block, 0x40);
    if (!g_padLast || !TiltIsPlace(block)) return v;
    const auto* clock = *reinterpret_cast<uint8_t* const*>(kGameClock);
    if (g_tiltStick != 0.0f && *reinterpret_cast<const int*>(clock)) {
        // As fast as he turns: his own turning speed (vtable +0x8C, degrees a second) times the value's square (0x425DF0).
        auto* soldier = In<uint8_t*>(block, 0x310);
        const float turn = reinterpret_cast<float(__thiscall*)(void*)>((*reinterpret_cast<void***>(soldier))[0x8C / 4])(soldier);
        const float step = g_tiltStick * (g_tiltStick > 0 ? g_tiltStick : -g_tiltStick) * turn / kTiltMost;
        float& tilt = In<float>(block, 0x44C);
        tilt += step * *reinterpret_cast<const float*>(clock + 0xA8);
        tilt = tilt < -1.0f ? -1.0f : tilt > 1.0f ? 1.0f : tilt;
    }
    return 0.0f;
}

// His upper body follows the view's place at 50 degrees a second at most, slower and slower close to it (0x42E2F0): the view
// went on after the stick was let go. When the mouse was used last (+0x454) it is there at once; now also when the pad was.
constexpr uint32_t kFollowSite = 0x42E348;   // mov eax, [ecx + 0x454]
int __fastcall AtOnce(uint8_t* block) {
    const bool pad = In<int>(block, 0x454) == 0 && In<uint32_t>(block, 0x450) == kPadMark && TiltIsPlace(block);
#ifndef DS_DIST
    static const bool probe = testenv("DS_TILTLOG") != nullptr;
    static const bool old = [] { char p[MAX_PATH] = {}; const char* f = testenv("DS_OLDTILT"); const DWORD n = GetCurrentDirectoryA(MAX_PATH, p); return f && n > 2 && strstr(f, p + n - 2); }();
    const auto* s = In<const uint8_t*>(block, 0x310);
    static float last = 0.0f;
    static int more = 0;
    if (probe && s && block == reinterpret_cast<uint8_t*>(kBlocks)) {
        if (g_tiltStick != last) more = 40, last = g_tiltStick;
        if (more > 0) --more, dslog::Write("Follow: stick %.2f, place %.3f, upper body %.2f of %.2f, side %.2f of %.2f, pad %d old %d", g_tiltStick, In<float>(block, 0x44C),
            *reinterpret_cast<const float*>(s + 0x328), *reinterpret_cast<const float*>(s + 0x334), *reinterpret_cast<const float*>(s + 0x32C), *reinterpret_cast<const float*>(s + 0x338), pad, old);
    }
    if (old) return In<int>(block, 0x454);
#endif
    return pad || In<int>(block, 0x454) != 0;
}
__declspec(naked) void FollowStub() {
    __asm {
        push ecx
        push edx
        call AtOnce
        pop edx
        pop ecx
        ret
    }
}
}  // namespace
void features::PadTilt(uint8_t* block) {
    if (!g_tiltHooked) return;
#ifndef DS_DIST
    static int reads = 0;
    if (features::ProbeTest() && g_padLast && ++reads % 20 == 1)
        dslog::Write("Tilt: stick %.2f, place %d, clock %d %.4f, adds up %.3f, mouse %.3f %d %d", g_tiltStick, TiltIsPlace(block), **reinterpret_cast<int**>(kGameClock),
                     *reinterpret_cast<const float*>(*reinterpret_cast<uint8_t**>(kGameClock) + 0xA8), In<float>(block, 0x44C), In<float>(block, 0x450), In<int>(block, 0x454), In<float>(block, 0x40) != g_turnRead);
#endif
    const bool mouse = In<float>(block, 0x450) != 0.0f || In<float>(block, 0x40) != g_turnRead;
    if (g_padLast && !mouse) {
        In<float>(block, 0x5C) = TiltIsPlace(block) ? In<float>(block, 0x44C) : g_tiltStick;
        In<int>(block, 0x454) = In<int>(block, 0x458) = 0;   // the pad's turning speeds
        In<uint32_t>(block, 0x450) = kPadMark;
    }
}
bool features::InstallPadTilt() {
    static const uint8_t keep[] = {0x75, 0x06}, always[] = {0xEB, 0x06};   // +0x44C is no longer cleared because a pad was used
    static const uint8_t read[] = {0x8B, 0x81, 0x54, 0x04, 0x00, 0x00};
    uint8_t call[6] = {0xE8, 0, 0, 0, 0, 0x90};
    *reinterpret_cast<int32_t*>(call + 1) = static_cast<int32_t>(reinterpret_cast<uint32_t>(&FollowStub) - (kFollowSite + 5));
    return g_tiltHooked = patch::Matches(kKeepSite, keep, sizeof keep) && patch::Matches(kFollowSite, read, sizeof read) && patch::Write(kFollowSite, call, sizeof call) && patch::HookCall(kTiltSite, reinterpret_cast<const void*>(&ReadTilt), kAxis) &&
                          patch::Write(kKeepSite, always, sizeof always);
}

namespace {
float g_testAxis[12] = {};
bool g_test = false;
}
void features::TestSticks(int joystick) {   // the game reads the sticks first and polls the real pads between frames
    if (!g_test || joystick < 0 || joystick >= 8) return;
    if (features::NetPlayers() < 2) *reinterpret_cast<uint32_t*>(kBlocks + 0x38) |= 2;   // the game takes it away without a pad
    memcpy(reinterpret_cast<void*>(0x754268 + joystick * kPadSize), g_testAxis, sizeof g_testAxis);
}
// Test runs: DS_PAD="<from>-<to>:<button>,<from>-<to>:a<axis code>=<value>,...": a pad that isn't there, in reads of player 1's buttons.
void features::TestPad(int joystick) {
    static const char* const list = testenv("DS_PAD");
    if (!list || joystick < 0 || joystick >= 8 || !features::ProbeTest()) return;
    const auto* block = reinterpret_cast<const uint8_t*>(kBlocks);
    auto* player = reinterpret_cast<const uint8_t*(__cdecl*)(int)>(0x40A280)(0);
    static const bool menu = testenv("DS_PADMENU") != nullptr;   // also in the menus
    static uint32_t screen = 0;
    if (const uint32_t now = *reinterpret_cast<const uint32_t*>(0x617C18); menu && now != screen) dslog::Write("Test pad: screen %X", screen = now);
    const bool inMenu = menu && *reinterpret_cast<const uint32_t*>(0x617C18) != 0xE;
    if (!inMenu) if (*reinterpret_cast<const uint32_t*>(0x617C18) != 0xE || !player || *reinterpret_cast<const int*>(player + 8) < 1 ||
        *reinterpret_cast<const int*>(player + 8) > 2 || !*reinterpret_cast<const uint32_t*>(block + 0x310)) return;   // playing (1) or aiming (2): no film, no menu
    if (features::NetPlayers() < 2) *reinterpret_cast<uint32_t*>(kBlocks + 0x38) |= 2;   // the PC may have none
    static int read = 0;
    static DWORD last = 0;
    static uint32_t held[16];
    if (inMenu && GetTickCount() - last < 12) return (void)memcpy(reinterpret_cast<void*>(kPadButtons + joystick * kPadSize), held, sizeof held);   // the menus ask often in every frame
    last = GetTickCount();
    ++read;
    uint32_t down = 0;
    float axis[12] = {};
    for (const char* p = list; p && *p; p = strchr(p, ',') ? strchr(p, ',') + 1 : nullptr) {
        int from = 0, to = 0, code = 0;
        float value = 0.0f;
        if (sscanf_s(p, "%d-%d:a%d=%f", &from, &to, &code, &value) == 4) {
            if (read >= from && read < to && code >= 0 && code < 12) {
                axis[code] = value;
                if (code % 3 != 2) axis[code / 3 * 3 + 2] = code % 3 ? value : -value;
            }
        } else if (sscanf_s(p, "%d-%d:%d", &from, &to, &code) == 3 && read >= from && read < to && code >= 0 && code < 16) down |= 1u << code;
    }
    down = features::PadMenuButtons(joystick, down);
    auto* buttons = reinterpret_cast<uint32_t*>(kPadButtons + joystick * kPadSize);
    static uint32_t before = 0;
    for (int b = 0; b < 16; ++b) {
        const bool now = down >> b & 1, was = before >> b & 1;
        buttons[b] = now ? was ? 4u : 6u : was ? 9u : 1u;
    }
    before = down;
    memcpy(held, buttons, sizeof held);
    // DS_CIRCLE=<from>-<to>: the right stick goes round, once in 60 reads (all the way out: a pretend raw stick through ScaleStick).
    static const char* const circle = testenv("DS_CIRCLE");
    int from = 0, to = 0;
    if (circle && sscanf_s(circle, "%d-%d", &from, &to) == 2 && read >= from && read < to) {
        const float a = (read - from) * 6.2831853f / 60.0f;
        long x = 0, y = 0;
        features::ScaleStick(joystick, false, static_cast<long>(32767 * std::sin(a)), static_cast<long>(-32767 * std::cos(a)), x, y);
        const float v[2] = {y / 128.0f, x / 128.0f};
        for (int i = 0; i < 2; ++i) axis[6 + i * 3] = v[i] < 0 ? -v[i] : 0.0f, axis[7 + i * 3] = v[i] > 0 ? v[i] : 0.0f, axis[8 + i * 3] = v[i];
        const auto* cameras = *reinterpret_cast<const uint8_t* const*>(0x63C9D8);
        const auto* rot = reinterpret_cast<const float*>(cameras + *reinterpret_cast<const int*>(cameras + 0xEC0C) * 0x1D8 + 0x58);
        if ((read - from) % 5 == 0) dslog::Write("Circle: %d stick %.2f %.2f mode %d view %.2f %.2f place %.3f", (read - from) * 6, v[1], v[0], *reinterpret_cast<const int*>(block + 0x318), rot[1], rot[0], *reinterpret_cast<const float*>(block + 0x44C));
    }
    memcpy(g_testAxis, axis, sizeof axis), g_test = true;
    if (inMenu) return;
    const auto* soldier = *reinterpret_cast<const uint8_t* const*>(block + 0x310);
    const auto state = [&](int action) { return *reinterpret_cast<const uint32_t*>(block + 0x84 + action * 4) & 4; };
    uint32_t sum = down | *reinterpret_cast<const uint32_t*>(block + 0x364) << 16;
    for (int a = 0; a < 0x50; ++a)
        if (a != kAim) sum = sum * 33 + state(a);
    static uint32_t lastSum = 0;
    const bool changed = sum != lastSum;
    lastSum = sum;
    if (changed || read % 1500 == 0 || (g_testAxis[2] + g_testAxis[5] + g_testAxis[8] + g_testAxis[11] != 0.0f && read % 20 == 0)) {
        dslog::Write("Test pad: read %d, buttons %04X, joystick %d, player 1 aims %d (mode %d), fire %X, orders %X, weapons %X, stance %X, switch %X, soldier %d, turns %.2f, tilts %.2f, at %.0f %.0f, busy %d %d %d state %X", read, down, joystick,
                     *reinterpret_cast<const int*>(block + 0x364), *reinterpret_cast<const int*>(block + 0x318), state(0), state(26), state(43), state(5), state(18),
                     *reinterpret_cast<const int*>(soldier + 8),
                     *reinterpret_cast<const float*>(block + 0x40), *reinterpret_cast<const float*>(block + 0x5C),
                     *reinterpret_cast<const float*>(soldier + 0x30), *reinterpret_cast<const float*>(soldier + 0x38),
                     *reinterpret_cast<const int*>(block + 0x3E4), *reinterpret_cast<const int*>(block + 0x418),
                     *reinterpret_cast<const int*>(block + 0x34), *reinterpret_cast<const uint32_t*>(soldier + 0x2674));
    }
}
