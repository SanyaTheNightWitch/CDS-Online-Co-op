// "PLEASE PRESS ANY KEY TO BEGIN" never takes the key after a mission restart (death -> retry), so the game sits
// on that screen for ever and Windows reports it as not responding.
//
// The wait is FUN_00539a20 (cdecl, arg = timeout in ms, 0 = none; called from 0x40c055 for the briefing screen):
// it drops queued keyboard (0x100-0x108) and mouse-button (0x201-0x209) messages, notes the start time
// ([0x63c958]+0x10), then every 10 ms polls the pads (FUN_00539340: button bit 2 at 0x7541b8[(pad*0x15+b)*4] for
// the slots in 0x754bc8[8]), removes keyboard / mouse-button messages, sleeps, and updates the clock (FUN_004ba5b0,
// this = [0x63c958]). The first input of any kind ends it (then Sleep(20)).
// It only sees the keyboard through window messages. Coming from a running mission the keyboard is still held by
// DirectInput, which keeps those messages from the window, and the level load before it (15+ s with no messages
// handled) lets Windows put a "not responding" ghost over the game window, which then takes the input itself.
//
// The wait is replaced by a copy that does the same, and also counts a key or mouse button pressed while the game
// window is in front (GetAsyncKeyState, which DirectInput does not hide) and hands every other window message on as
// the game's own loop would, so the window keeps answering. Window ghosting is switched off for the process.
#include <windows.h>

#include <cstdint>

#include "core/log.h"
#include "core/patch.h"
#include "features/features.h"

namespace {
constexpr uint32_t kWaitAnyKey = 0x539A20;
constexpr uint32_t kPollPads = 0x539340;
constexpr uint32_t kClockUpdate = 0x4BA5B0;
constexpr uint32_t kClock = 0x63C958;        // object*, +0x10 = time in ms
constexpr uint32_t kPads = 0x754BC8;         // IDirectInputDevice8A*[8]
constexpr uint32_t kPadButtons = 0x7541B8;   // uint32 per button, 0x15 per pad; bit 2 = pressed this poll

using PollFn = void(__cdecl*)();
using ClockFn = void(__thiscall*)(void*);

// The window lost the focus: the game has code to let go of every key (WM_KILLFOCUS in FUN_005393f0), but its window
// procedure never hands it that message, so Alt stayed down after Alt + Tab, like any key held while leaving.
void __cdecl FocusLost() {
    reinterpret_cast<void(__cdecl*)(UINT, WPARAM, LPARAM)>(0x5393F0)(WM_KILLFOCUS, 0, 0);
    reinterpret_cast<void(__cdecl*)()>(0x411300)();
}

uint32_t ClockNow() { return *reinterpret_cast<uint32_t*>(*reinterpret_cast<uint8_t**>(kClock) + 0x10); }

bool PadPressed() {
    auto pads = reinterpret_cast<void* const*>(kPads);
    auto buttons = reinterpret_cast<const uint32_t*>(kPadButtons);
    for (int p = 0; p < 8; ++p) {
        if (!pads[p]) continue;
        for (int b = 0; b < 16; ++b)
            if (buttons[p * 0x15 + b] & 2) return true;
    }
    return false;
}

bool GameInFront() {
    DWORD pid = 0;
    HWND w = GetForegroundWindow();
    return w && GetWindowThreadProcessId(w, &pid) && pid == GetCurrentProcessId();
}

bool IsCountedKey(int vk) { return vk != VK_LWIN && vk != VK_RWIN && vk != VK_APPS; }

// true = a key or mouse button went down since the last call (keys already held at the start do not count).
bool KeyWentDown(bool (&held)[256]) {
    const bool front = GameInFront();
    bool pressed = false;
    for (int vk = 1; vk < 256; ++vk) {
        if (!IsCountedKey(vk)) continue;
        const bool down = (GetAsyncKeyState(vk) & 0x8000) != 0;
        if (down && !held[vk] && front) pressed = true;
        held[vk] = down;
    }
    return pressed;
}

bool RemoveMessages(UINT first, UINT last) {
    MSG m;
    bool any = false;
    while (PeekMessageA(&m, nullptr, first, last, PM_REMOVE)) any = true;
    return any;
}

void __cdecl WaitAnyKey(uint32_t timeout) {
    RemoveMessages(WM_KEYFIRST, WM_KEYLAST);
    RemoveMessages(WM_LBUTTONDOWN, WM_MOUSELAST);
    // Online the players wait for each other at the first frame; time spent here would differ on every PC.
    if (features::NetPlayers() || features::ProbeFps()) return;
    const uint32_t start = ClockNow();
    bool held[256] = {};
    KeyWentDown(held);  // what is held now is not a press

    bool pressed = false;
    for (;;) {
        if (timeout && ClockNow() - start > timeout) return;
        reinterpret_cast<PollFn>(kPollPads)();
        if (PadPressed()) pressed = true;
        if (RemoveMessages(WM_LBUTTONDOWN, WM_MOUSELAST)) pressed = true;
        if (RemoveMessages(WM_KEYFIRST, WM_KEYLAST)) pressed = true;
        MSG m;
        while (PeekMessageA(&m, nullptr, 0, 0, PM_REMOVE)) {
            if (m.message == WM_QUIT) {
                PostQuitMessage(static_cast<int>(m.wParam));
                return;
            }
            TranslateMessage(&m);
            DispatchMessageA(&m);
        }
        if (KeyWentDown(held)) pressed = true;
        Sleep(10);
        reinterpret_cast<ClockFn>(kClockUpdate)(*reinterpret_cast<void**>(kClock));
        if (pressed) {
            Sleep(20);
            return;
        }
    }
}
}  // namespace

namespace features {
void ApplyAnyKey() {
    // Alt + F4 while playing opened the front end's quit screen (state 0x18, 0x40FC44). The game can think Alt is still down
    // after Alt + Tab, so F4 alone did it too, right next to the trainer's F5. Never now: jne -> jmp over it.
    static const uint8_t kQuitKey[] = {0x75, 0x0A, 0x6A, 0x18, 0xE8};
    const bool noQuit = patch::Matches(0x40FC67, kQuitKey, sizeof kQuitKey) && patch::WriteValue(0x40FC67, uint8_t{0xEB});
    dslog::Write(noQuit ? "[ok]   F4 no longer opens the quit screen" : "[fail] F4 quit screen: unexpected code");

    const bool letGo = patch::HookCall(0x411380, reinterpret_cast<const void*>(&FocusLost), 0x411300);
    dslog::Write(letGo ? "[ok]   Alt + Tab: keys are let go when the window loses the focus" : "[fail] Alt + Tab: unexpected code");

    DisableProcessWindowsGhosting();
    static const uint8_t kEntry[] = {0x83, 0xEC, 0x20, 0x8D, 0x44, 0x24, 0x04};  // sub esp,20h; lea eax,[esp+4]
    if (!patch::Matches(kWaitAnyKey, kEntry, sizeof kEntry) || !patch::WriteJump(kWaitAnyKey, &WaitAnyKey)) {
        dslog::Write("[fail] Press any key: wait FUN_00539a20 not as expected - left alone");
        return;
    }
    dslog::Write("[ok]   Press any key: briefing wait takes keys under DirectInput, window keeps answering");
}
}  // namespace features
