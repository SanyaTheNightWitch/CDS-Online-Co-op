// Display mode: fullscreen (the game's only mode), windowed, or borderless window.
//
// The engine is built on the DirectX sample framework, which still creates a windowed device when the adapter's
// fullscreen flag (+0x66c8) is 0 (FUN_00542ac0: back buffer in the desktop format, W x H of the chosen mode). The
// launcher's OK handler FUN_00448570 always writes 1 there (0x44874A) and dialog 108 hides its own "Windowed"
// checkbox (id 1025), so the mode was fullscreen-only. What we change:
//   0x448750  immediate of `mov [ebp+0x66c8], 1` -> 0 for the windowed modes
//   0x411569  call [CreateWindowExA] (FUN_00411470) -> CreateGameWindow: the window is created per-monitor DPI
//             aware, so a 1920x1080 window is 1920x1080 pixels on a 150% desktop (not bitmap-stretched)
//   0x40B897  call [SetWindowPos] after the launcher (window sized to the mode, style 0x14800000) -> PlaceWindow:
//             windowed = caption + minimize box, client W x H centred on the adapter's monitor (scaled down to fit
//             its work area); borderless = popup covering that monitor (D3D stretches the back buffer to it)
//   0x4116AD  message loop: every frame forced the style back to 0x14800000 -> StyleCheck (only in fullscreen)
//   0x4112B0  ClipCursor to the window rect inset by 4 px while active -> ClipToWindow (client area if windowed)
//   0x5386EA  menu cursor = GetCursorPos + ScreenToClient in back-buffer pixels -> ScreenToGame scales the client
//             position when the client area is not the back-buffer size (borderless / shrunk window)
// The mode is taken when the window is placed (after the launcher) and fixed for the session.
#include <windows.h>

#include <algorithm>
#include <cstring>
#include <string>

#include "core/log.h"
#include "core/patch.h"
#include "core/settings.h"
#include "features/features.h"
#include "features/pausemenu.h"

namespace {
constexpr uint32_t kFullscreenImm = 0x448750;    // mov dword ptr [ebp+0x66c8], <imm32> at 0x44874A
constexpr uint32_t kCreateWindowCall = 0x411569;
constexpr uint32_t kPlaceWindowCall = 0x40B897;
constexpr uint32_t kStyleCheck = 0x4116AD, kStyleCheckEnd = 0x4116EC;
constexpr uint32_t kClipCursorFn = 0x4112B0;
constexpr uint32_t kScreenToClientLoad = 0x5386EA;  // mov ebp, [ScreenToClient]
constexpr uint32_t kIatCreateWindowExA = 0x5D8248, kIatSetWindowPos = 0x5D82CC, kIatScreenToClient = 0x5D8220;
constexpr uint32_t kRenderer = 0x63C924;  // W +0x40688, H +0x4068c, HWND +0x14, adapter +0xe0, IDirect3D8* +0x4052c
constexpr uint32_t kGameWindow = 0x606A60;
constexpr uint32_t kClipRect = 0x606944;     // RECT the game clips the cursor to
constexpr uint32_t kShowCursorFn = 0x411240; // (int show): hides / shows the Windows cursor
constexpr LONG kFullscreenStyle = 0x14800000;
constexpr LONG kWindowedStyle = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_VISIBLE | WS_CLIPSIBLINGS;
constexpr LONG kBorderlessStyle = WS_POPUP | WS_VISIBLE | WS_CLIPSIBLINGS;

using ShowCursorFn = void(__cdecl*)(int);
const DPI_AWARENESS_CONTEXT kPerMonitorV2 = reinterpret_cast<DPI_AWARENESS_CONTEXT>(-4);

features::DisplayMode g_mode = features::DisplayMode::Fullscreen;  // fixed once the window is placed
uint8_t* g_renderer = nullptr;  // esi at the SetWindowPos call (the renderer, before 0x63C924 may be set)
bool g_hooked = false;

template <class T>
T& At(uint8_t* base, uint32_t offset) {
    return *reinterpret_cast<T*>(base + offset);
}

uint8_t* Renderer() {
    auto r = *reinterpret_cast<uint8_t**>(kRenderer);
    return r ? r : g_renderer;
}

// Per-monitor DPI awareness for the calling thread (Windows 10 1607+; no-op before).
DPI_AWARENESS_CONTEXT SetThreadDpi(DPI_AWARENESS_CONTEXT ctx) {
    using Fn = DPI_AWARENESS_CONTEXT(WINAPI*)(DPI_AWARENESS_CONTEXT);
    static auto fn = reinterpret_cast<Fn>(GetProcAddress(GetModuleHandleA("user32.dll"), "SetThreadDpiAwarenessContext"));
    return fn ? fn(ctx) : nullptr;
}

void AdjustForDpi(RECT* r, LONG style, HWND wnd) {
    using DpiFn = UINT(WINAPI*)(HWND);
    using AdjustFn = BOOL(WINAPI*)(RECT*, DWORD, BOOL, DWORD, UINT);
    HMODULE user32 = GetModuleHandleA("user32.dll");
    static auto dpiFn = reinterpret_cast<DpiFn>(GetProcAddress(user32, "GetDpiForWindow"));
    static auto adjustFn = reinterpret_cast<AdjustFn>(GetProcAddress(user32, "AdjustWindowRectExForDpi"));
    if (dpiFn && adjustFn)
        adjustFn(r, style, FALSE, 0, dpiFn(wnd));
    else
        AdjustWindowRect(r, style, FALSE);
}

// Monitor of the adapter the game renders on (IDirect3D8::GetAdapterMonitor, vtable +0x38).
HMONITOR GameMonitor(HWND wnd) {
    if (uint8_t* r = Renderer()) {
        auto d3d = At<void**>(r, 0x4052C);
        if (d3d) {
            using Fn = HMONITOR(__stdcall*)(void*, UINT);
            HMONITOR m = reinterpret_cast<Fn>((*reinterpret_cast<void***>(d3d))[14])(d3d, At<UINT>(r, 0xE0));
            if (m) return m;
        }
    }
    return MonitorFromWindow(wnd, MONITOR_DEFAULTTOPRIMARY);
}

constexpr int kBackgroundPos = -8000;   // dev background tests: windows go here (off every monitor)

HWND WINAPI CreateGameWindow(DWORD exStyle, LPCSTR cls, LPCSTR title, DWORD style, int x, int y, int w, int h,
                             HWND parent, HMENU menu, HINSTANCE inst, LPVOID param) {
    DPI_AWARENESS_CONTEXT old = SetThreadDpi(kPerMonitorV2);
    if (features::DevBackground()) {   // dev background tests: off-screen, never the active window
        exStyle |= WS_EX_NOACTIVATE;
        x = y = kBackgroundPos;
    }
    HWND wnd = CreateWindowExA(exStyle, cls, title, style, x, y, w, h, parent, menu, inst, param);
    if (features::DevBackground()) *reinterpret_cast<volatile uint32_t*>(0x60EE2C) = 1;   // active: it never gets WM_ACTIVATE
    if (old) SetThreadDpi(old);  // the launcher dialogs stay as they were (system-scaled)
    return wnd;
}

// A game started by another program (the editor's Play: "+level x.lua", launcher pressed by the plugin) isn't allowed to
// take the foreground - the window stayed behind, inactive (the message loop waits, full screen never takes over, the
// pads aren't acquired). Borrow the foreground thread's input state for the switch; an Alt tap is the fallback.
void BringToFront(HWND wnd) {
    if (features::DevBackground() || !features::QuickStartLevel() || GetForegroundWindow() == wnd) return;
    HWND fg = GetForegroundWindow();
    const DWORD me = GetCurrentThreadId(), other = fg ? GetWindowThreadProcessId(fg, nullptr) : 0;
    const bool attached = other && other != me && AttachThreadInput(other, me, TRUE);
    ShowWindow(wnd, SW_SHOW);
    BringWindowToTop(wnd);
    SetForegroundWindow(wnd);
    if (attached) AttachThreadInput(other, me, FALSE);
    if (GetForegroundWindow() != wnd) {
        INPUT in[2]{};
        in[0].type = in[1].type = INPUT_KEYBOARD;
        in[0].ki.wVk = in[1].ki.wVk = VK_MENU;
        in[1].ki.dwFlags = KEYEVENTF_KEYUP;
        SendInput(2, in, sizeof(INPUT));
        SetForegroundWindow(wnd);
    }
    dslog::Write("Display: +level start - game window %s", GetForegroundWindow() == wnd ? "brought to the front" : "still behind");
}

BOOL WINAPI PlaceWindow(HWND wnd, HWND after, int x, int y, int cx, int cy, UINT flags) {
    g_mode = static_cast<features::DisplayMode>(settings::Get().displayMode);
    // cx/cy = the mode size run through AdjustWindowRect(0xcf0000) by the game; undo that in its DPI context.
    RECT frame{};
    AdjustWindowRect(&frame, WS_OVERLAPPEDWINDOW, FALSE);
    const int w = cx - (frame.right - frame.left), h = cy - (frame.bottom - frame.top);
    SetThreadDpi(kPerMonitorV2);  // the game thread from here on: real pixels for the window, cursor, clipping

    if (g_mode == features::DisplayMode::Fullscreen || w <= 0 || h <= 0) {
        g_mode = features::DisplayMode::Fullscreen;
        const BOOL ok = SetWindowPos(wnd, after, x, y, cx, cy, flags);
        BringToFront(wnd);
        return ok;
    }

    MONITORINFO mi{sizeof mi};
    GetMonitorInfoA(GameMonitor(wnd), &mi);
    SetWindowTextA(wnd, "Conflict: Desert Storm");
    RECT r;
    if (g_mode == features::DisplayMode::Borderless) {
        SetWindowLongA(wnd, GWL_STYLE, kBorderlessStyle);
        r = mi.rcMonitor;
    } else {
        SetWindowLongA(wnd, GWL_STYLE, kWindowedStyle);
        const RECT& work = mi.rcWork;
        int cw = w, ch = h;
        // Shrink (keeping the aspect ratio) until the framed window fits the work area.
        for (int i = 0; i < 2; ++i) {
            RECT f{0, 0, cw, ch};
            AdjustForDpi(&f, kWindowedStyle, wnd);
            const int fw = f.right - f.left, fh = f.bottom - f.top;
            const int aw = work.right - work.left, ah = work.bottom - work.top;
            if (fw <= aw && fh <= ah) break;
            const double s = std::min(static_cast<double>(aw - (fw - cw)) / cw, static_cast<double>(ah - (fh - ch)) / ch);
            cw = static_cast<int>(cw * s);
            ch = static_cast<int>(ch * s);
        }
        r = {0, 0, cw, ch};
        AdjustForDpi(&r, kWindowedStyle, wnd);
        OffsetRect(&r, work.left + ((work.right - work.left) - (r.right - r.left)) / 2 - r.left,
                   work.top + ((work.bottom - work.top) - (r.bottom - r.top)) / 2 - r.top);
        if (r.top < work.top) OffsetRect(&r, 0, work.top - r.top);
    }
    dslog::Write("Display: %s %dx%d, window %ld,%ld %ldx%ld", g_mode == features::DisplayMode::Borderless ? "borderless" : "windowed",
                 w, h, r.left, r.top, r.right - r.left, r.bottom - r.top);
    if (features::DevBackground()) {   // dev background tests: same size, off-screen, behind everything, not activated
        OffsetRect(&r, kBackgroundPos - r.left, kBackgroundPos - r.top);
        const BOOL ok = SetWindowPos(wnd, HWND_BOTTOM, r.left, r.top, r.right - r.left, r.bottom - r.top,
                            SWP_FRAMECHANGED | SWP_SHOWWINDOW | SWP_NOCOPYBITS | SWP_NOACTIVATE);
        return ok;
    }
    BOOL ok = SetWindowPos(wnd, HWND_TOP, r.left, r.top, r.right - r.left, r.bottom - r.top,
                           SWP_FRAMECHANGED | SWP_SHOWWINDOW | SWP_NOCOPYBITS);
    SetForegroundWindow(wnd);
    BringToFront(wnd);
    return ok;
}

// Called at 0x40B897 with the renderer in esi; keeps it for GameMonitor (0x63C924 may not be set yet).
__declspec(naked) void PlaceWindowStub() {
    __asm {
        mov g_renderer, esi
        jmp PlaceWindow
    }
}

// Replaces 0x4116AD..0x4116EC in the message loop (runs each active frame before the frame dispatch).
void __cdecl StyleCheck() {
    if (g_mode != features::DisplayMode::Fullscreen) return;
    HWND wnd = At<HWND>(Renderer(), 0x14);
    if (GetWindowLongA(wnd, GWL_STYLE) != kFullscreenStyle) {
        SetWindowLongA(wnd, GWL_STYLE, kFullscreenStyle);
        reinterpret_cast<ShowCursorFn>(kShowCursorFn)(0);
    }
}

// Replaces FUN_004112B0 (called each active frame and on move / size / focus). Only somebody who plays is held in the window; in menus the
// pointer may leave it (another screen, another program).
void __cdecl ClipToWindow() {
    static int free = -1, told = 0;
    if (const bool now = features::MouseFree(); free != static_cast<int>(now)) {
        free = now;
        if (told++ < 60) dslog::Write("Display: mouse %s", now ? "free (menu or film)" : "held in the window (playing)");
    }
    if (features::DevBackground()) return;  // dev background tests: never clip the PC user's mouse
    if (features::LocalTest() && !features::GameFocused()) return;   // the other window has it
    HWND wnd = *reinterpret_cast<HWND*>(kGameWindow);
    RECT& r = *reinterpret_cast<RECT*>(kClipRect);
    if (g_mode == features::DisplayMode::Fullscreen) {
        GetWindowRect(wnd, &r);
        r.left += 4;
        r.right -= 4;
        r.bottom -= 4;
    } else {
        if (IsIconic(wnd) || !GetClientRect(wnd, &r)) return;
        MapWindowPoints(wnd, nullptr, reinterpret_cast<POINT*>(&r), 2);
    }
    ClipCursor(free ? nullptr : &r);
}

BOOL WINAPI ScreenToGame(HWND wnd, POINT* pt) {
    if (features::DevBackground()) {  // dev background tests: the PC user's mouse is not the game's
        pt->x = pt->y = 1;
#ifndef DS_DIST
        int x = 1, y = 1;
        if (features::TestPointer(x, y)) pt->x = x, pt->y = y;
#endif
        return TRUE;
    }
    if (features::LocalTest() && !features::GameFocused()) {
        pt->x = pt->y = 1;
        return TRUE;
    }
    BOOL ok = ScreenToClient(wnd, pt);
    uint8_t* r = Renderer();
    if (!ok || g_mode == features::DisplayMode::Fullscreen || !r) return ok;
    RECT c;
    const int bw = At<int>(r, 0x40688), bh = At<int>(r, 0x4068C);
    if (GetClientRect(wnd, &c) && c.right > 0 && c.bottom > 0 && (c.right != bw || c.bottom != bh)) {
        pt->x = MulDiv(pt->x, bw, c.right);
        pt->y = MulDiv(pt->y, bh, c.bottom);
    }
    return ok;
}

bool WriteCallJump(uint32_t site, const void* fn, uint32_t jumpTo) {
    uint8_t code[10] = {0xE8, 0, 0, 0, 0, 0xE9};
    const int32_t call = static_cast<int32_t>(reinterpret_cast<uint32_t>(fn) - (site + 5));
    const int32_t jump = static_cast<int32_t>(jumpTo - (site + 10));
    std::memcpy(code + 1, &call, 4);
    std::memcpy(code + 6, &jump, 4);
    return patch::Write(site, code, sizeof code);
}

bool InstallHooks() {
    static const uint8_t kFlagMov[] = {0xC7, 0x85, 0xC8, 0x66, 0x00, 0x00};           // mov [ebp+0x66c8], imm32
    static const uint8_t kStyleOrig[] = {0x8B, 0x15, 0x24, 0xC9, 0x63, 0x00, 0x6A, 0xF0, 0x8B, 0x42};
    static const uint8_t kClipOrig[] = {0xA1, 0x60, 0x6A, 0x60, 0x00};                 // mov eax, [0x606a60]
    static const uint8_t kLoadOrig[] = {0x8B, 0x2D, 0x20, 0x82, 0x5D, 0x00};           // mov ebp, [ScreenToClient]
    static const uint8_t kCreateOrig[] = {0xFF, 0x15, 0x48, 0x82, 0x5D, 0x00};         // call [CreateWindowExA]
    static const uint8_t kPlaceOrig[] = {0xFF, 0x15, 0xCC, 0x82, 0x5D, 0x00};          // call [SetWindowPos]
    uint8_t load[6] = {0xBD, 0, 0, 0, 0, 0x90};                                        // mov ebp, imm32; nop
    const uint32_t screenToGame = reinterpret_cast<uint32_t>(&ScreenToGame);
    std::memcpy(load + 1, &screenToGame, 4);
    if (!patch::Matches(kFullscreenImm - 6, kFlagMov, sizeof kFlagMov) ||
        !patch::Matches(kStyleCheck, kStyleOrig, sizeof kStyleOrig) ||
        !patch::Matches(kClipCursorFn, kClipOrig, sizeof kClipOrig) ||
        !patch::Matches(kScreenToClientLoad, kLoadOrig, sizeof kLoadOrig) ||
        !patch::Matches(kCreateWindowCall, kCreateOrig, sizeof kCreateOrig) ||
        !patch::Matches(kPlaceWindowCall, kPlaceOrig, sizeof kPlaceOrig)) {
        dslog::Write("[fail] Display mode: unexpected bytes - different exe version? Not applied.");
        return false;
    }
    return patch::HookIndirectCall(kCreateWindowCall, &CreateGameWindow, kIatCreateWindowExA) &&
           patch::HookIndirectCall(kPlaceWindowCall, &PlaceWindowStub, kIatSetWindowPos) &&
           WriteCallJump(kStyleCheck, &StyleCheck, kStyleCheckEnd) && patch::WriteJump(kClipCursorFn, &ClipToWindow) &&
           patch::Write(kScreenToClientLoad, load, sizeof load);
}
}  // namespace

// Two windows side by side (localtest.cpp): the picture is scaled to the window.
namespace {
RECT g_place{};
bool g_placed = false, g_dragged = false;
// dgVoodoo puts the game's window in the middle of the screen again and again (CenterAppWindow), without a word to the window:
// caught at the call, for a test window only. The player may still drag it.
decltype(&SetWindowPos) g_setWindowPos = nullptr;
decltype(&MoveWindow) g_moveWindow = nullptr;
bool Held(HWND wnd) { return g_placed && !g_dragged && wnd == At<HWND>(Renderer(), 0x14) && !IsIconic(wnd); }
BOOL WINAPI SetWindowPosHeld(HWND wnd, HWND after, int x, int y, int w, int h, UINT flags) {
    if (Held(wnd)) x = g_place.left, y = g_place.top, w = g_place.right - g_place.left, h = g_place.bottom - g_place.top;
    return g_setWindowPos(wnd, after, x, y, w, h, flags);
}
BOOL WINAPI MoveWindowHeld(HWND wnd, int x, int y, int w, int h, BOOL repaint) {
    if (Held(wnd)) x = g_place.left, y = g_place.top, w = g_place.right - g_place.left, h = g_place.bottom - g_place.top;
    return g_moveWindow(wnd, x, y, w, h, repaint);
}
// user32's own functions are "jmp [where it really is]" (Windows 10 and 11). With the game started from Steam the overlay has written
// its own jump over that, so the place is looked up in user32's imports from win32u.dll: under the overlay, whoever calls.
uint32_t RealPlace(const char* name) {
    auto* user = reinterpret_cast<uint8_t*>(GetModuleHandleA("user32.dll"));
    const HMODULE under = GetModuleHandleA("win32u.dll");
    if (!user || !under) return 0;
    const auto real = reinterpret_cast<uint32_t>(GetProcAddress(under, (std::string("NtUser") + name).c_str()));
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS32*>(user + reinterpret_cast<const IMAGE_DOS_HEADER*>(user)->e_lfanew);
    const auto& dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (!real || !dir.VirtualAddress) return 0;
    for (auto* i = reinterpret_cast<const IMAGE_IMPORT_DESCRIPTOR*>(user + dir.VirtualAddress); i->Name; ++i)
        if (!_stricmp(reinterpret_cast<const char*>(user + i->Name), "win32u.dll"))
            for (auto* slot = reinterpret_cast<const uint32_t*>(user + i->FirstThunk); *slot; ++slot)
                if (*slot == real) return reinterpret_cast<uint32_t>(slot);
    return 0;
}
template <class F>
bool Catch(const char* name, F ours, F& theirs) {
    static const uint8_t jump[] = {0xFF, 0x25};
    const auto at = reinterpret_cast<uint32_t>(GetProcAddress(GetModuleHandleA("user32.dll"), name));
    if (!at) return false;
    const auto mine = reinterpret_cast<uint32_t>(ours);
    const auto* code = reinterpret_cast<const uint8_t*>(at);
    const bool plain = patch::Matches(at, jump, sizeof jump);
    const uint32_t slot = plain ? *reinterpret_cast<const uint32_t*>(at + 2) : RealPlace(name);
    if (!plain) dslog::Write("Display: %s begins with %02X %02X %02X %02X %02X (another program's hook), real place %08X", name, code[0], code[1], code[2], code[3], code[4], slot);
    if (!slot) {
        if (code[0] != 0xE9) return false;   // (then KeepPlace puts the window back afterwards)
        theirs = reinterpret_cast<F>(at + 5 + *reinterpret_cast<const int32_t*>(at + 1));   // in front of the other hook
        return patch::WriteJump(at, reinterpret_cast<const void*>(ours));
    }
    theirs = *reinterpret_cast<F*>(slot);
    patch::Write(slot, &mine, sizeof mine);
    return *reinterpret_cast<uint32_t*>(slot) == mine;
}
// The mouse belongs to whatever window is in front. The game, dgVoodoo (CaptureMouse) and the re-centring for mounted guns all hold or
// move it, and some of them went on after Alt + Tab: caught here for everything in this process, whoever calls.
decltype(&ClipCursor) g_clipCursor = nullptr;
decltype(&SetCursorPos) g_setCursorPos = nullptr;
int g_kept = 0;
bool InFront() {
    DWORD id = 0;
    const HWND w = GetForegroundWindow();
    return w && GetWindowThreadProcessId(w, &id) && id == GetCurrentProcessId();
}
void Kept(const char* what) {
    if (++g_kept <= 3) dslog::Write("Display: mouse left alone, the game isn't in front (%s)", what);
}
BOOL WINAPI ClipCursorInFront(const RECT* r) {
    if (!r || InFront()) return g_clipCursor(features::MouseFree() ? nullptr : r);
    return Kept("hold"), TRUE;
}
BOOL WINAPI SetCursorPosInFront(int x, int y) {
    if (InFront()) return features::MouseFree() || g_setCursorPos(x, y);   // (the game puts it back in the middle after every move, over our screens too)
    return Kept("move"), TRUE;
}
void CALLBACK FrontChanged(HWINEVENTHOOK, DWORD, HWND wnd, LONG, LONG, DWORD, DWORD) {
    static bool was = true;
    DWORD id = 0;
    GetWindowThreadProcessId(wnd, &id);
    const bool ours = id == GetCurrentProcessId();
    if (was && !ours && g_clipCursor) g_clipCursor(nullptr);
    was = ours;
}
void FreeMouse() {
    if (const char* overlay = features::ProbeTest() ? testenv("DS_OVERLAY") : nullptr) dslog::Write("Test: overlay loaded: %d", LoadLibraryA(overlay) != nullptr), Sleep(1500);
    const bool clip = Catch("ClipCursor", &ClipCursorInFront, g_clipCursor), move = Catch("SetCursorPos", &SetCursorPosInFront, g_setCursorPos);
    if (!features::DevBackground()) SetWinEventHook(EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND, nullptr, &FrontChanged, 0, 0, WINEVENT_OUTOFCONTEXT);
    dslog::Write("%s Alt + Tab: the mouse is free while the game isn't in front (%d, %d)", clip && move ? "[ok]  " : "[fail]", clip, move);
    if (features::ProbeTest() && testenv("DS_OVERLAY")) {   // nothing moves, whether it works or not: where it is, the whole desktop
        POINT p;
        GetCursorPos(&p);
        const RECT all{-30000, -30000, 30000, 30000};
        const int before = g_kept;
        SetCursorPos(p.x, p.y), ClipCursor(&all);
        dslog::Write("Test: %d of 2 calls caught", g_kept - before);
    }
}
WNDPROC g_windowProc = nullptr;
LRESULT CALLBACK TestWindow(HWND wnd, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_ENTERSIZEMOVE) g_dragged = true;
    if (m == WM_EXITSIZEMOVE) g_dragged = false, GetWindowRect(wnd, &g_place);
    return CallWindowProcA(g_windowProc, wnd, m, w, l);
}
void HoldTestWindow(HWND wnd) {
    if (g_windowProc) return;
    g_windowProc = reinterpret_cast<WNDPROC>(SetWindowLongA(wnd, GWL_WNDPROC, reinterpret_cast<LONG>(&TestWindow)));
    const bool set = Catch("SetWindowPos", &SetWindowPosHeld, g_setWindowPos), move = Catch("MoveWindow", &MoveWindowHeld, g_moveWindow);
    dslog::Write("Display: test window held in place (%d, %d)", set, move);
}
}
// Every menu: the game's own ones, the briefing and the pause (front-end state), and ours, which are drawn over the running mission.
bool features::MouseFree() {
#ifndef DS_DIST
    static const bool old = ProbeTest() && testenv("DS_OLDMOUSE");
    if (old) return false;
#endif
    const auto* state = *reinterpret_cast<const uint8_t* const*>(0x63C948);
    return *reinterpret_cast<const uint32_t*>(0x617C18) != 0xE || CustomiseMine() || pausemenu::Shown() || (state && (state[0x1B8C] & 1));   // (a film)
}
void features::KeepPlace() {
    HWND wnd = At<HWND>(Renderer(), 0x14);
    RECT r;
    if (!g_placed || g_dragged || !wnd || IsIconic(wnd) || !GetWindowRect(wnd, &r) || EqualRect(&r, &g_place)) return;
    dslog::Write("Display: test window was at %ld,%ld %ldx%ld, back to %ld,%ld", r.left, r.top, r.right - r.left, r.bottom - r.top, g_place.left, g_place.top);
    SetWindowPos(wnd, nullptr, g_place.left, g_place.top, g_place.right - g_place.left, g_place.bottom - g_place.top, SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOCOPYBITS);
}
void features::PlaceForTest(int side) {
    static RECT old{};
    static LONG oldStyle = 0;
    HWND wnd = At<HWND>(Renderer(), 0x14);
    if (!wnd || g_mode == DisplayMode::Fullscreen) return;
    const UINT how = SWP_FRAMECHANGED | SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOCOPYBITS;
    g_placed = false;
    if (side == 0) {
        if (!oldStyle) return;
        SetWindowLongA(wnd, GWL_STYLE, oldStyle);
        SetWindowPos(wnd, nullptr, old.left, old.top, old.right - old.left, old.bottom - old.top, how);
        SetWindowTextA(wnd, "Conflict: Desert Storm");
        oldStyle = 0;
        return;
    }
    if (!oldStyle) GetWindowRect(wnd, &old), oldStyle = GetWindowLongA(wnd, GWL_STYLE);
    MONITORINFO mi{sizeof mi};
    GetMonitorInfoA(GameMonitor(wnd), &mi);
    RECT work = mi.rcWork;
    if (DevBackground()) OffsetRect(&work, kBackgroundPos - work.left, kBackgroundPos - work.top);
    SetWindowLongA(wnd, GWL_STYLE, kWindowedStyle);
    RECT frame{};
    AdjustForDpi(&frame, kWindowedStyle, wnd);
    const int fw = frame.right - frame.left, fh = frame.bottom - frame.top, half = (work.right - work.left) / 2;
    const int bw = std::max(At<int>(Renderer(), 0x40688), 1), bh = std::max(At<int>(Renderer(), 0x4068C), 1);
    int w = half, h = MulDiv(w - fw, bh, bw) + fh;
    if (h > work.bottom - work.top) h = work.bottom - work.top, w = MulDiv(h - fh, bw, bh) + fw;
    SetWindowTextA(wnd, side == 1 ? "PLAYER 1 - F10: go to player 2" : "PLAYER 2 - F10: go to player 1");
    SetWindowPos(wnd, nullptr, work.left + (side == 1 ? half - w : half), work.top + (work.bottom - work.top - h) / 2, w, h, how);
    g_placed = GetWindowRect(wnd, &g_place) != 0;
    HoldTestWindow(wnd);
    dslog::Write("Display: test window %d, %ld,%ld %dx%d", side, g_place.left, g_place.top, w, h);
}

void features::ApplyDisplay() {
    if (!g_hooked) {
        g_hooked = InstallHooks();
        if (!g_hooked) return;
        FreeMouse();
        dslog::Write("[ok]   Display mode: window hooks");
    }
    // Read by the launcher's OK handler, after the settings dialog may have changed the mode.
    const uint32_t fullscreen = settings::Get().displayMode == static_cast<uint32_t>(DisplayMode::Fullscreen);
    patch::WriteValue(kFullscreenImm, fullscreen);
}
