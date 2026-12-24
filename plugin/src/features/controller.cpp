// Joypads in game. The game reads every joystick with DirectInput (FUN_00538ed0: Poll + GetDeviceState into a
// DIJOYSTATE2) and expects the layout of a PS2 pad on a USB adapter: buttons 0 Triangle 1 Circle 2 Cross 3 Square
// 4 L2 5 R2 6 L1 7 R1 8 Select 9 L3 10 R3 11 Start 12-15 D-pad up/right/down/left, left stick lX/lY and right stick
// lZ/lRz (range +-128 and deadzone set by the game on those four axes only, 0x5388fb..0x5389ec).
//
// Right after GetDeviceState (0x538F2A, `cmp [0x754c6c], edi` - 6 bytes -> call PadStub; nop) the state is rewritten
// per pad type, found once per device from its vendor id (DIDEVICEINSTANCE guidProduct.Data1 = MAKELONG(vid, pid)):
//   Pads read directly by padio.cpp (XInput pads, DualSense / DualShock 4 over HID) are filled from there instead.
//   PlayStation (and any other pad) through DirectInput: 0 Square 1 Cross 2 Circle 3 Triangle 4 L1 5 R1 6 L2 7 R2
//     8 Create 9 Options 10 L3 11 R3 12 PS 13 touchpad (-> Select too); sticks already on X/Y and Z/Rz.
//   Xbox (vendor 0x045E): 0 A 1 B 2 X 3 Y 4 LB 5 RB 6 View 7 Menu 8 LS 9 RS; right stick on lRx/lRy (0..65535,
//     no range/deadzone from the game -> scaled and dead-zoned here), both triggers on lZ (LT +, RT -) -> L2/R2
//     buttons, lZ/lRz then carry the right stick.
// The POV hat becomes buttons 12-15 for every pad. Bindings (default.key, KEY ASSIGNMENT, per-player layouts)
// then work in the game's numbering whatever pad is used.
#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <iterator>

#include "core/log.h"
#include "core/patch.h"
#include "core/settings.h"
#include "features/features.h"
#include "features/padio.h"
#include "features/padlayout.h"
#include "generated/patch_tables.h"

namespace {
constexpr uint32_t kDeadzoneVa = 0x538997;  // DIPROP_DEADZONE immediate, 0-10000
constexpr uint32_t kPollSite = 0x538F2A;    // cmp dword ptr [0x754c6c], edi
constexpr uint8_t kPollOriginal[] = {0x39, 0x3D, 0x6C, 0x4C, 0x75, 0x00};
constexpr uint32_t kJoysticks = 0x754BC8, kCurrentJoystick = 0x754C34, kJoystickCount = 0x754BE8;
constexpr int kMaxJoysticks = 8;

using padio::JoyState;

// Game button i <- DirectInput button (0xFF = none). PlayStation DirectInput: 4 L1 5 R1 6 L2 7 R2 (the game: 4 L2
// 5 R2 6 L1 7 R1 - an earlier table passed 4-7 straight through, which put fire on R2 while every prompt said R1).
constexpr uint8_t kPlayStationMap[12] = {3, 2, 1, 0, 6, 7, 4, 5, 8, 10, 11, 9};
constexpr uint8_t kXboxMap[12] = {3, 1, 0, 2, 0xFF, 0xFF, 4, 5, 6, 8, 9, 7};

struct Known {
    void* device;
    features::PadType type;
} g_known[kMaxJoysticks];

features::PadType TypeOf(void* dev) {
    struct Instance {
        DWORD size;
        GUID instance, product;
        DWORD devType;
        char instanceName[260], productName[260];
        GUID ffDriver;
        WORD usagePage, usage;
    } info{};
    info.size = sizeof info;
    using GetInfo = HRESULT(__stdcall*)(void*, Instance*);
    if (FAILED(reinterpret_cast<GetInfo>((*reinterpret_cast<void***>(dev))[15])(dev, &info)))
        return features::PadType::Generic;
    const WORD vid = LOWORD(info.product.Data1);
    const auto type = vid == 0x054C ? features::PadType::PlayStation
                      : vid == 0x045E ? features::PadType::Xbox
                                      : features::PadType::Generic;
    dslog::Write("Pad: \"%s\" (vendor %04X product %04X) -> %s layout", info.productName, vid,
                 HIWORD(info.product.Data1), type == features::PadType::Xbox ? "Xbox" : "PlayStation");
    return type;
}

// The dead zone (percent of the half range). The game's own is per axis: going round with the stick, each axis dies near the other's end, so
// a circle has flat sides and jumps. The stick that looks has a round one instead: the direction stays, only the length is cut.
// The one that walks keeps it per axis: walking straight ahead stays straight.
float DeadZone() { return std::min(settings::Get().padDeadzone, 90u) / 100.0f; }

void Fix(JoyState* s, features::PadType type, int joystick) {
    BYTE raw[12];
    memcpy(raw, s->buttons, sizeof raw);
    const bool xbox = type == features::PadType::Xbox;
    const uint8_t* map = xbox ? kXboxMap : kPlayStationMap;
    const BYTE touchpad = xbox ? 0 : s->buttons[13];  // DualShock 4 / DualSense touchpad click
    for (int i = 0; i < 12; ++i) s->buttons[i] = map[i] == 0xFF ? 0 : raw[map[i]];
    s->buttons[8] |= touchpad;
    if (xbox) {
        constexpr LONG kTrigger = 48;  // of 128 (after the game's deadzone on lZ)
        s->buttons[4] = s->z > kTrigger ? 0x80 : 0;   // LT
        s->buttons[5] = s->z < -kTrigger ? 0x80 : 0;  // RT
        features::ScaleStick(joystick, false, s->rx - 32767, s->ry - 32767, s->z, s->rz);
    }
    const DWORD pov = s->pov[0];
    bool dir[4] = {};
    if (LOWORD(pov) != 0xFFFF) {
        const int oct = static_cast<int>(((pov + 2250) / 4500) % 8);  // 0 up, 2 right, 4 down, 6 left
        dir[0] = oct == 7 || oct <= 1;
        dir[1] = oct >= 1 && oct <= 3;
        dir[2] = oct >= 3 && oct <= 5;
        dir[3] = oct >= 5 && oct <= 7;
    }
    for (int i = 0; i < 4; ++i) s->buttons[12 + i] = dir[i] ? 0x80 : 0;
}

// Select (View, Share) held + D-pad down: the mini map's zoom.
// The trainer and the sandbox on a pad: Select held + D-pad up opens and closes them. While one is open the D-pad, Cross / A
// (choose), Circle / B (close) and Square / X (send away, remove) are its keys and the game doesn't see them; nor any button before it is
// let go. Select alone (OBJECTIVES) reaches the game when it is let go, for a moment.
struct PadMenu {
    uint32_t eaten = 0, wait = 0;
    bool select = false, combo = false, open = false, zoom = false;
    int tap = 0;
    uint32_t vk = 0;             // bits of kMenuKeys held
    DWORD at = 0;
};
PadMenu g_padMenu[kMaxJoysticks];
bool g_trainer = false, g_menuOpen = false;
constexpr struct { int button, vk; } kMenuKeys[] = {{-1, VK_F5}, {12, VK_UP}, {13, VK_RIGHT}, {14, VK_DOWN}, {15, VK_LEFT}, {2, VK_RETURN}, {1, VK_BACK}, {3, VK_DELETE}};

// Pads read directly (XInput / HID, padio.cpp) replace the DirectInput state; the rest is remapped.
void __cdecl FixState(JoyState* s) {
    const int j = *reinterpret_cast<int*>(kCurrentJoystick);
    if (j < 0 || j >= kMaxJoysticks || !reinterpret_cast<void**>(kJoysticks)[j]) return;
    if (!padio::Fill(j, *s)) Fix(s, features::JoystickType(j), j);
    uint32_t held = 0;
    for (int i = 0; i < 16; ++i) held |= s->buttons[i] & 0x80 ? 1u << i : 0;
    const uint32_t left = features::PadMenuButtons(j, held);
    if (left != held)
        for (int i = 0; i < 16; ++i) s->buttons[i] = left >> i & 1 ? 0x80 : 0;
}

// At 0x538F2A: the state is at [esp+8] of the poll function = [esp+0x2c] after our return address and pushad.
__declspec(naked) void PadStub() {
    __asm {
        pushad
        lea eax, [esp + 0x2C]
        push eax
        call FixState
        add esp, 4
        popad
        cmp dword ptr ds:[0x754C6C], edi
        ret
    }
}
}  // namespace

uint32_t features::PadMenuButtons(int j, uint32_t held) {
    if (j < 0 || j >= kMaxJoysticks) return held;
    PadMenu& p = g_padMenu[j];
    if (*reinterpret_cast<const uint32_t*>(0x617C18) != 0xE || features::CustomiseOpen()) {   // the game's menus and the squad screen have them all
        p = {}, p.eaten = held;
        return held;
    }
    constexpr uint32_t kSelect = 1u << 8, kDown = 1u << 14;
    const uint32_t kUp = g_trainer ? 1u << 12 : 0;
    uint32_t vk = 0, give = 0;
    if (held & kSelect) {
        if (!p.select) p.combo = (p.eaten & kSelect) != 0;   // (held since a menu: not a tap)
        if (held & kUp && !(p.eaten & kUp && !p.combo)) p.combo = true, vk |= 1;
        p.zoom = (held & kDown) && (p.zoom || !(p.eaten & kDown));
        if (p.zoom) p.combo = true;
        p.eaten |= kSelect | (held & (kUp | kDown));
    } else {
        if (p.select && !p.combo) p.tap = 3;
        p.zoom = false;
    }
    p.select = (held & kSelect) != 0;
    if (p.tap > 0) --p.tap, give = kSelect;
    if (g_menuOpen != p.open) p.open = g_menuOpen, p.wait = held;
    p.wait &= held;
    if (p.open)
        for (int i = 1; i < static_cast<int>(std::size(kMenuKeys)); ++i) {
            const uint32_t bit = 1u << kMenuKeys[i].button;
            if (!(held & bit)) continue;
            p.eaten |= bit;
            if (!(p.wait & bit) && !(held & kSelect)) vk |= 1u << i;
        }
    p.eaten &= held;
    p.vk = vk, p.at = GetTickCount();
    return (held & ~p.eaten) | give;
}
bool features::PadKey(int vk) {
    for (int i = 0; i < static_cast<int>(std::size(kMenuKeys)); ++i)
        if (kMenuKeys[i].vk == vk)
            for (const PadMenu& p : g_padMenu)
                if (p.vk >> i & 1 && GetTickCount() - p.at < 250) return true;
    return false;
}
bool features::PadMapZoom(int j) { return j >= 0 && j < kMaxJoysticks && g_padMenu[j].zoom && GetTickCount() - g_padMenu[j].at < 250; }
void features::SetPadMenu(bool trainer, bool open) { g_trainer = trainer, g_menuOpen = trainer && open; }
bool features::PadMenuOpen() { return g_menuOpen; }

void features::ScaleStick(int joystick, bool left, long x, long y, long& outX, long& outY) {
    const float dz = DeadZone(), fx = x / 32767.0f, fy = y / 32767.0f;
    int player = 0;
    for (int p = 1; p < padlayout::kPlayers; ++p)
        if (features::CoopJoystick(p) == joystick && features::NetPlayers() < 2) player = p;
    bool looks = !left;
    for (int32_t e : padlayout::Get(player).entry[0xB])   // TURN LEFT / RIGHT
        if (e >= 0 && (e >> 16) == 1) looks = ((e & 0xFFFF) < 6) == left;
    if (looks) {
        const float m = std::sqrt(fx * fx + fy * fy), k = m <= dz ? 0.0f : std::min(1.0f, (m - dz) / (1.0f - dz)) / m;
        outX = static_cast<long>(fx * k * 128.0f), outY = static_cast<long>(fy * k * 128.0f);
        return;
    }
    const auto one = [dz](float v) {
        const float m = std::fabs(v);
        return m <= dz ? 0L : static_cast<long>((v < 0 ? -1.0f : 1.0f) * std::min(1.0f, (m - dz) / (1.0f - dz)) * 128.0f);
    };
    outX = one(fx), outY = one(fy);
}

// Player 1's input block reads one joystick (block +0x3c8, 0 at every level load), so with two pads only the first
// enumerated one worked in the menus and in single player. Outside a co-op mission it follows the pad used last:
// any button held (game button states 0x7541B8 + j * 0x150, bit 4 = down) or a stick pushed past half way (axes
// 0x754270 + j * 0x150: lY, lX, lRz, lZ as -1..1).
// In a co-op mission each player keeps their pad; but the pause menu (and other menus: any front-end state other
// than 0xE) is read from player 1's block only, so while one is open player 1's block takes every pad and the
// keyboard, and gets its own joystick / devices back when play resumes.
void features::FollowActivePad() {
    auto* block0 = reinterpret_cast<uint8_t*>(0x60F5B8);
    auto& joystick0 = *reinterpret_cast<int32_t*>(block0 + 0x3C8);
    auto& devices0 = *reinterpret_cast<uint32_t*>(block0 + 0x38);
    static int32_t savedJoystick = -2;
    static uint32_t savedDevices = 0;
    if (features::CoopPlayers() >= 2 && features::SplitScreenPlayers() >= 2) {
        const bool menu = *reinterpret_cast<uint32_t*>(0x617C18) != 0xE;
        if (!menu) {
            if (savedJoystick != -2) joystick0 = savedJoystick, devices0 = savedDevices, savedJoystick = -2;
            return;  // playing: own pads
        }
        if (savedJoystick == -2) savedJoystick = joystick0, savedDevices = devices0;
        devices0 = 3;  // keyboard & mouse and pad
    } else if (savedJoystick != -2) {
        joystick0 = savedJoystick, devices0 = savedDevices, savedJoystick = -2;
    }
    if (!(devices0 & 2)) return;
    const int count = std::min(*reinterpret_cast<int*>(kJoystickCount), kMaxJoysticks);
    for (int j = 0; j < count; ++j) {
        if (!reinterpret_cast<void**>(kJoysticks)[j]) continue;
        bool active = false;
        const auto* buttons = reinterpret_cast<const uint32_t*>(0x7541B8 + j * 0x150);
        for (int b = 0; b < 16 && !active; ++b) active = (buttons[b] & 4) != 0;
        const auto* axes = reinterpret_cast<const float*>(0x754270 + j * 0x150);
        for (int a = 0; a < 4 && !active; ++a) active = axes[a * 3] > 0.5f || axes[a * 3] < -0.5f;
        if (active && joystick0 != j) {
            joystick0 = j;
            dslog::Write("Pad: player 1 now uses joystick %d", j);
            return;
        }
    }
}

void features::ForgetJoystick(int joystick) {
    if (joystick >= 0 && joystick < kMaxJoysticks) g_known[joystick] = {};
    padio::Forget(joystick);
}

features::PadType features::JoystickType(int joystick) {
    if (joystick < 0 || joystick >= kMaxJoysticks) return PadType::Generic;
    void* dev = reinterpret_cast<void**>(kJoysticks)[joystick];
    if (!dev) return PadType::Generic;
    Known& k = g_known[joystick];
    if (k.device != dev) k = {dev, TypeOf(dev)};
    return k.type;
}

uint32_t features::ReadJoystick(int joystick) {
    if (joystick < 0 || joystick >= kMaxJoysticks) return 0;
    void* dev = reinterpret_cast<void**>(kJoysticks)[joystick];
    if (!dev) return 0;
    JoyState s{};
    if (!padio::Fill(joystick, s)) {
        uint8_t buffer[0x110] = {};
        void** vt = *reinterpret_cast<void***>(dev);
        reinterpret_cast<HRESULT(__stdcall*)(void*)>(vt[25])(dev);  // Poll
        if (FAILED(reinterpret_cast<HRESULT(__stdcall*)(void*, DWORD, void*)>(vt[9])(dev, sizeof buffer, buffer))) return 0;
        memcpy(&s, buffer, sizeof s);
        Fix(&s, JoystickType(joystick), joystick);
    }
    uint32_t bits = 0;
    for (int i = 0; i < 16; ++i)
        if (s.buttons[i] & 0x80) bits |= 1u << i;
    constexpr LONG kPush = 64;  // of 128
    if (s.y < -kPush) bits |= 1u << 16;
    if (s.x > kPush) bits |= 1u << 17;
    if (s.y > kPush) bits |= 1u << 18;
    if (s.x < -kPush) bits |= 1u << 19;
    return bits;
}

// CONTROLLER screen: a new deadzone for every pad - saved, used by our own scaling (padio, Xbox right stick) and set
// on the joysticks already open (the game sets DIPROP_DEADZONE on X / Y / Z / Rz once, when it opens a device).
void features::SetPadDeadzone(uint32_t percent) {
    settings::Values v = settings::Get();
    v.padDeadzone = std::min<uint32_t>(percent, 90);
    if (!settings::Save(v)) return;
    if (patch::Matches(kPollSite, kPollOriginal, sizeof kPollOriginal)) return;  // controller support off
    const int32_t value = static_cast<int32_t>(v.padDeadzone * 100);
    patch::WriteValue(kDeadzoneVa, value);
    struct {
        DWORD size, headerSize, obj, how, data;
    } prop{sizeof prop, 16, 0, 1 /* DIPH_BYOFFSET */, static_cast<DWORD>(value)};
    for (int j = 0; j < kMaxJoysticks; ++j) {
        void* dev = reinterpret_cast<void**>(kJoysticks)[j];
        if (!dev) continue;
        for (DWORD axis : {0u, 4u, 8u, 0x14u}) {  // lX, lY, lZ, lRz
            prop.obj = axis;
            using SetProperty = HRESULT(__stdcall*)(void*, uintptr_t, void*);
            reinterpret_cast<SetProperty>((*reinterpret_cast<void***>(dev))[6])(dev, 5 /* DIPROP_DEADZONE */, &prop);
        }
    }
    dslog::Write("Pad: deadzone %u%%", v.padDeadzone);
}

void features::ApplyController() {
    const auto& s = settings::Get();
    uint8_t call[6] = {0xE8, 0, 0, 0, 0, 0x90};
    const int32_t rel = static_cast<int32_t>(reinterpret_cast<uint32_t>(&PadStub) - (kPollSite + 5));
    memcpy(call + 1, &rel, 4);
    if (!s.controller) {
        patch::RevertGroup("Controller", gen::kPad);
        if (patch::Matches(kPollSite, call, sizeof call)) patch::Write(kPollSite, kPollOriginal, sizeof kPollOriginal);
        return;
    }
    if (!patch::Matches(kPollSite, kPollOriginal, sizeof kPollOriginal) && !patch::Matches(kPollSite, call, sizeof call)) {
        dslog::Write("[fail] Controller: unexpected code at 0x%08X", kPollSite);
        return;
    }
    if (patch::ApplyGroup("Controller", gen::kPad)) {
        patch::WriteValue(kDeadzoneVa, static_cast<int32_t>(s.padDeadzone * 100));
        patch::Write(kPollSite, call, sizeof call);
    }
}
