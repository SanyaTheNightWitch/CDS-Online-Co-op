// ONLINE CO-OP > TEST ON THIS PC: both players on one PC, for trying co-op out alone. The game starts a second copy of itself
// as player 2 (environment variable DS_PLAYER2 = "port,player 1's process"), the two windows go side by side and F10 goes from
// one to the other. They talk as two PCs do, through a socket only this PC can reach; the distance between two real PCs
// can be imitated (netlink.cpp, SetLine).
//
// While testing, both windows go on without the focus: at 0x41139C the game notes "not active" ([0x60EE2C] = 0) when it loses it
// and then waits; the value written there is 1 for as long as a test runs. The rest of the focus handling stays (keys and mouse
// let go). A window without the focus gets no keys, mouse or pad (GameFocused in netlink.cpp Capture, padio.cpp), leaves the
// Windows cursor alone (display.cpp) and is silent (the game's sound buffers are DirectSound's usual ones, focus only).
//
// Player 2's copy: its own log and temp folder, writes no save files or address, ends with player 1's game or when they part.
#include <windows.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>

#include "core/log.h"
#include "core/patch.h"
#include "core/settings.h"
#include "features/features.h"

namespace {
constexpr uint32_t kActiveImm = 0x4113A2;                  // mov dword ptr [0x60ee2c], <imm32> at 0x41139C
constexpr uint32_t kSaveFile = 0x4156B6;                   // je: no file name, no file
constexpr uint32_t kGameWindow = 0x606A60;
int g_side = 0, g_port = 0;                                // 1: player 1's window, 2: player 2's
HANDLE g_other = nullptr, g_job = nullptr;
DWORD g_otherId = 0;

HWND Own() { return *reinterpret_cast<HWND*>(kGameWindow); }
bool GoOnWithoutFocus(bool on) {
    static const uint8_t mov[] = {0xC7, 0x05, 0x2C, 0xEE, 0x60, 0x00};
    return patch::Matches(kActiveImm - 6, mov, sizeof mov) && patch::WriteValue(kActiveImm, uint32_t{on});
}
BOOL WINAPI SetCursorPosIfFocused(int x, int y) { return features::GameFocused() ? SetCursorPos(x, y) : TRUE; }
HWND WINAPI SetCaptureIfFocused(HWND w) { return features::GameFocused() ? SetCapture(w) : nullptr; }

HWND WindowOf(DWORD process) {
    struct Search { DWORD process; HWND found; } s{process, nullptr};
    EnumWindows([](HWND w, LPARAM p) -> BOOL {
        auto& s = *reinterpret_cast<Search*>(p);
        DWORD id = 0;
        char name[64] = "", own[64] = "";
        GetWindowThreadProcessId(w, &id);
        if (id != s.process || !IsWindowVisible(w)) return TRUE;
        GetClassNameA(w, name, sizeof name), GetClassNameA(Own(), own, sizeof own);   // the same program: the same class
        if (strcmp(name, own)) return TRUE;
        s.found = w;
        return FALSE;
    }, reinterpret_cast<LPARAM>(&s));
    return s.found;
}
void Common() {
    if (!GoOnWithoutFocus(true)) dslog::Write("[fail] Local test: focus code not recognised");
    if (features::DevBackground()) return;
    static bool hooked = false;
    if (hooked) return;
    hooked = true;
    patch::HookIndirectCall(0x44B4E1, reinterpret_cast<const void*>(&SetCursorPosIfFocused), 0x5D8268);   // mounted gun re-centre
    patch::HookIndirectCall(0x538363, reinterpret_cast<const void*>(&SetCaptureIfFocused), 0x5D8214);
    patch::HookIndirectCall(0x55E08A, reinterpret_cast<const void*>(&SetCaptureIfFocused), 0x5D8214);
}
DWORD WINAPI EndWithPlayerOne(void*) {
    WaitForSingleObject(g_other, INFINITE);
    TerminateProcess(GetCurrentProcess(), 0);
    return 0;
}
}  // namespace

int features::LocalTest() { return g_side; }
int features::LocalTestPort() { return g_port; }
bool features::LocalTestOtherRuns() { return g_other && WaitForSingleObject(g_other, 0) == WAIT_TIMEOUT; }

// Player 2's copy knows what it is from the start (before the log is opened).
void features::ApplyLocalTestSide() {
    const char* v = getenv("DS_PLAYER2");
    unsigned long process = 0;
    if (!v || sscanf(v, "%d,%lu", &g_port, &process) != 2) return;
    g_other = OpenProcess(SYNCHRONIZE, FALSE, process), g_otherId = process;
    if (!g_other) ExitProcess(0);
    g_side = 2;
}
void features::ApplyLocalTest() {
    if (g_side != 2) return;
    Common();
    static const uint8_t je[] = {0x74, 0x43};
    if (!patch::Matches(kSaveFile, je, sizeof je) || !patch::WriteValue(kSaveFile, uint8_t{0xEB})) dslog::Write("[fail] Local test: save file code not recognised");
    CloseHandle(CreateThread(nullptr, 0, EndWithPlayerOne, nullptr, 0, nullptr));
    dslog::Write("[ok]   Local test: this is player 2's window");
}

// Player 1: starts the second copy. nullptr, or what went wrong.
const char* features::LocalTestStart(int port) {
    if (g_side == 2) return "THIS IS PLAYER 2'S WINDOW";
    if (settings::Get().displayMode == static_cast<uint32_t>(DisplayMode::Fullscreen)) return "CHOOSE WINDOWED OR BORDERLESS IN THE LAUNCHER'S SETTINGS FIRST";
    LocalTestEnd();
    wchar_t exe[MAX_PATH] = L"", temp[MAX_PATH] = L"";
    GetModuleFileNameW(nullptr, exe, MAX_PATH), GetTempPathW(MAX_PATH, temp);
    std::wstring folder = exe, own = temp;
    folder.resize(folder.find_last_of(L'\\'));
    own += L"DesertStormFix-player2";                       // the merged mod files: each copy builds its own
    CreateDirectoryW(own.c_str(), nullptr);
    char side[48];
    snprintf(side, sizeof side, "%d,%lu", port, GetCurrentProcessId());
    wchar_t oldTemp[MAX_PATH] = L"", oldTmp[MAX_PATH] = L"";
    const bool hadTemp = GetEnvironmentVariableW(L"TEMP", oldTemp, MAX_PATH) != 0, hadTmp = GetEnvironmentVariableW(L"TMP", oldTmp, MAX_PATH) != 0;
    SetEnvironmentVariableA("DS_PLAYER2", side), SetEnvironmentVariableW(L"TEMP", own.c_str()), SetEnvironmentVariableW(L"TMP", own.c_str());
    std::wstring command = L"\"" + std::wstring(exe) + L"\"";
    STARTUPINFOW si{sizeof si};
    PROCESS_INFORMATION pi{};
    const BOOL ok = CreateProcessW(exe, command.data(), nullptr, nullptr, FALSE, CREATE_SUSPENDED, nullptr, folder.c_str(), &si, &pi);
    const DWORD error = GetLastError();
    SetEnvironmentVariableA("DS_PLAYER2", nullptr), SetEnvironmentVariableW(L"TEMP", hadTemp ? oldTemp : nullptr), SetEnvironmentVariableW(L"TMP", hadTmp ? oldTmp : nullptr);
    if (!ok) {
        dslog::Write("[fail] Local test: second copy not started (%lu)", error);
        return "THE SECOND WINDOW COULDN'T BE STARTED";
    }
    if (!g_job && (g_job = CreateJobObjectW(nullptr, nullptr)) != nullptr) {   // it never outlives this one
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION limit{};
        limit.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        SetInformationJobObject(g_job, JobObjectExtendedLimitInformation, &limit, sizeof limit);
    }
    if (g_job) AssignProcessToJobObject(g_job, pi.hProcess);
    ResumeThread(pi.hThread), CloseHandle(pi.hThread);
    g_other = pi.hProcess, g_otherId = pi.dwProcessId, g_port = port, g_side = 1;
    Common();
    PlaceForTest(1);
    dslog::Write("Local test: player 2's window started (process %lu, port %d)", g_otherId, port);
    return nullptr;
}
void features::LocalTestEnd() {
    if (g_side != 1) return;
    if (LocalTestOtherRuns()) TerminateProcess(g_other, 0);
    CloseHandle(g_other);
    g_other = nullptr, g_otherId = 0, g_side = 0;
    GoOnWithoutFocus(false);
    PlaceForTest(0);
    dslog::Write("Local test: ended");
}

// Hidden test runs have no focus: an event both copies know stands for it (set: player 2 has it).
HANDLE Turn() { static HANDLE h = CreateEventA(nullptr, TRUE, FALSE, "DesertStormFixTestTurn"); return h; }
bool features::LocalTestTurn() { return (WaitForSingleObject(Turn(), 0) == WAIT_OBJECT_0) == (g_side == 2); }

void features::OnFrameLocalTest() {
    if (!g_side) return;
    if (g_side == 1 && !LocalTestOtherRuns()) return LocalTestEnd();
    static bool placed = false, was = true, sized = false, wasFront = false;
    if (g_side == 2 && !sized) sized = true, PlaceForTest(2);   // (once the picture's size is known)
    if (g_side == 2 && !placed && *reinterpret_cast<uint32_t*>(0x617C18) == 1) {   // at the menu: back to player 1, who chooses
        placed = true;
        if (HWND w = GameFocused() && !DevBackground() ? WindowOf(g_otherId) : nullptr) SetForegroundWindow(w);
    }
    // Pressed here only if this window was in front the frame before as well: the F10 that brought it to the front is still
    // held then, and would send the player straight back.
    const bool down = DevBackground() ? KeyHeld(VK_F10) : (GetAsyncKeyState(VK_F10) & 0x8000) != 0, front = GameFocused(), now = down && front && wasFront;
    if (now && !was && DevBackground()) {
        dslog::Write("Local test: F10");
        g_side == 1 ? SetEvent(Turn()) : ResetEvent(Turn());
    } else if (now && !was) {
        HWND w = WindowOf(g_otherId);
        AllowSetForegroundWindow(g_otherId);
        const BOOL ok = w && SetForegroundWindow(w);
        dslog::Write("Local test: F10, other window %p, %s", w, ok ? "to the front" : "not brought to the front");
    }
    was = down, wasFront = front;
    // In case something moved the window all the same (see TestWindow in display.cpp): back to its half.
    static DWORD checked = 0;
    if (GetTickCount() - checked > 500) checked = GetTickCount(), KeepPlace();
}
