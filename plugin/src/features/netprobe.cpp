// Online co-op: what keeps two copies of the game identical. From the start of a level the game's clocks count frames (60
// per game second) instead of real time, the random numbers start from a fixed seed, and nothing asks what a screen shows.
// On during an online session (NetSync), taken out again after it.
// Tests: DS_PROBE=<frames per second to run at> turns it on from the start, with scripted keys, and writes probe.txt (a
// checksum of every unit's position, turn and health) and rand.txt (who asked for each random number).
#include <windows.h>
#include <intrin.h>

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <iterator>
#include <utility>
#include <vector>

#include "core/log.h"
#include "core/patch.h"
#include "features/features.h"
#include "features/stats.h"

namespace {
constexpr uint32_t kClockFn = 0x4BA370, kSeed = 0x5FE850, kManager = 0x63C9A0, kFind = 0x4CA660;
constexpr uint32_t kTimeGetTime = 0x5D82F4, kGetTickCount = 0x5D806C;
int g_fps = -1;
bool g_level = false, g_sync = false;
uint32_t g_tick = 0, g_calls = 0, g_clockCalls = 0;
FILE* g_out = nullptr;
using TimeFn = DWORD(WINAPI*)();
TimeFn g_timeGetTime, g_getTickCount;

__declspec(noinline) unsigned short Control() {
    unsigned short control;
    __asm { fnstcw control }
    return control;
}
__declspec(noinline) uint32_t Sse() { return _mm_getcsr(); }
__declspec(noinline) void MathTest() {
    static const bool p24 = testenv("DS_MATH") && strchr(testenv("DS_MATH"), 'p');
    if (p24) _controlfp(_PC_24, _MCW_PC);
    static const bool p64 = testenv("DS_MATH") && strchr(testenv("DS_MATH"), 'x');
    if (p64) _controlfp(_PC_64, _MCW_PC);
}
uint32_t Virtual() { return 10000000u + static_cast<uint32_t>(static_cast<uint64_t>(g_tick) * 1000 / 60) + (++g_calls > 2000000 ? g_calls / 2000000 : 0); }
uint32_t __cdecl Clock() {
    if (g_level) return Virtual();
    LARGE_INTEGER t, f;
    QueryPerformanceCounter(&t), QueryPerformanceFrequency(&f);
    return static_cast<uint32_t>(t.QuadPart / f.QuadPart * 1000 + t.QuadPart % f.QuadPart * 1000 / f.QuadPart);
}
DWORD WINAPI TimeGetTime() { return g_level ? Virtual() : g_timeGetTime(); }
DWORD WINAPI TickCount() { return g_level ? Virtual() : g_getTickCount(); }

// The keyboard, scripted: forward, turns, now and then a jump of keys. DirectInput codes; replaces "is this key held".
int __cdecl ScriptedKey(uint32_t code) {
    if (const uint32_t v = code < 512 ? reinterpret_cast<const uint32_t*>(0x753940)[code] : 0; v == 1 || v == 2 || v == 4) return 1;   // posted by a test
    if (!g_level || g_tick < 300 || *reinterpret_cast<uint32_t*>(0x617C18) != 0xE) return 0;
    static const bool still = testenv("DS_STILL") != nullptr;
    if (still) return 0;
    const uint32_t t = (g_tick + (features::NetPlayer() == 1 ? 200 : 0)) / 90 % 6;
    if (code == 0x11) return t != 3;                    // W
    if (code == 0x1E) return t == 1 || t == 3;          // A
    if (code == 0x20) return t == 4;                    // D
    return 0;
}

void Mix(uint32_t& h, const void* p, size_t n) {
    for (size_t i = 0; i < n; ++i) h = (h ^ static_cast<const uint8_t*>(p)[i]) * 16777619u;
}
}  // namespace

// Who asked for each random number: rand.txt, one line per call (frame, return address, a few of the callers above).
namespace {
FILE* g_rand = nullptr;
void __cdecl Asked(uint32_t* stack) {
    if (!g_level || !g_rand) return;
    fprintf(g_rand, "%u %X", g_tick, stack[0]);
    int n = 0;
    for (int i = 1; i < 90 && n < 5; ++i) {   // likely return addresses: after a call in the exe
        const uint32_t v = stack[i];
        if (v > 0x401005 && v < 0x5D7000 && (*reinterpret_cast<uint8_t*>(v - 5) == 0xE8 || *reinterpret_cast<uint8_t*>(v - 2) == 0xFF || *reinterpret_cast<uint8_t*>(v - 3) == 0xFF))
            fprintf(g_rand, " %X", v), ++n;
    }
    fputc('\n', g_rand);
}
// The game's random numbers, written again: the same results, but sound and drawing get dice of their own, because what
// is heard and seen differs from PC to PC.
uint32_t g_ownSeed = 1, g_ownFloat = 0, g_ownInt = 0;
bool OldPuffs() { static const bool on = testenv("DS_OLDPUFFS") != nullptr && features::ProbeTest(); return on; }   // tests: as in 2.1
bool OldBridge() {   // tests: DS_OLDBRIDGE=<ends of the copies' folders>: as in 0.25 there
    static const bool on = [] {
        char dir[MAX_PATH] = "";
        const char* const list = testenv("DS_OLDBRIDGE");
        return list && features::ProbeTest() && GetCurrentDirectoryA(sizeof dir, dir) && strchr(list, dir[strlen(dir) - 1]);
    }();
    return on;
}
// A puff of smoke, dust, sparks or debris asks for one of a limited number of particles (0x4F0B10) and, only if one is free, rolls dice
// for its size, way and age. How many are free differs from PC to PC, so with the shared dice a full pool on one PC only made the
// games differ (2.1, a rocket's trail 0x4F4995: the first real game with a Steam Deck). The dice behind such a request (addresses
// after the calls; found by guard3.py):
constexpr uint32_t kPuffs[] = {
    0x404A51, 0x404AC4, 0x404AF7, 0x41820D, 0x41821D, 0x418230, 0x4182E2, 0x4182FD, 0x418364, 0x41847E, 0x418491, 0x4184A4,
    0x418561, 0x4188EC, 0x418A6D, 0x418A7D, 0x418A8D, 0x418B24, 0x418BA6, 0x418BBB, 0x418C18, 0x418D7C, 0x418D8C, 0x418D9C,
    0x418E2E, 0x418EB0, 0x418EC5, 0x418F22, 0x424A59, 0x424EDD, 0x424EF0, 0x424F03, 0x424FBD, 0x42C5FD, 0x42C610, 0x42C623,
    0x42C6D4, 0x42C6E9, 0x42C792, 0x42C7D0, 0x42C7E3, 0x42C7F6, 0x42C8A7, 0x4379F9, 0x437A09, 0x437A19, 0x437AC4, 0x437AD4,
    0x437AE7, 0x4A1852, 0x4A1862, 0x4A1872, 0x4A1F65, 0x4A208A, 0x4A210E, 0x4A219A, 0x4A21B3, 0x4A2216, 0x4A23AB, 0x4A2446,
    0x4A246A, 0x4A2522, 0x4A2546, 0x4A26F6, 0x4A2706, 0x4A2716, 0x4A328F, 0x4BCB80, 0x4BCB95, 0x4BCBA7, 0x4E900D, 0x4E902A,
    0x4E90AB, 0x4E9145, 0x4E985B, 0x4E986D, 0x4E9A0D, 0x4E9A1F, 0x4E9A96, 0x4E9AB8, 0x4E9AD5, 0x4E9B11, 0x4E9B29, 0x4E9B3D,
    0x4E9B51, 0x4E9C0A, 0x4E9C1C, 0x4E9C93, 0x4E9CB5, 0x4E9CD2, 0x4E9D16, 0x4E9D2B, 0x4E9D3F, 0x4E9D80, 0x4E9D98, 0x4E9DAE,
    0x4E9E80, 0x4E9E92, 0x4E9F09, 0x4E9F2B, 0x4E9F48, 0x4E9F82, 0x4E9F97, 0x4E9FAB, 0x4EA114, 0x4EA126, 0x4EA19A, 0x4EA1BC,
    0x4EA1D9, 0x4EA226, 0x4EA23B, 0x4EA24F, 0x4EA290, 0x4EA2A8, 0x4EA2BE, 0x4F49B7, 0x4F49CA, 0x4F49E5, 0x4F49F8, 0x4F4A0B,
    0x4FD3FE, 0x4FD40E, 0x4FD41E, 0x4FD46A, 0x4FD51F, 0x4FD52F, 0x4FD542, 0x4FD595, 0x4FD5B2, 0x511B5C, 0x513D91, 0x5167CB,
    0x5195A7, 0x5195D4, 0x51961F, 0x51963C, 0x54C629, 0x54C650, 0x54C663, 0x54C718, 0x54C7B7, 0x54C7CA, 0x54C7DD,
};
bool Cosmetic(uint32_t from) {
    return from >= 0x558000 && from < 0x563000      // sound
        || (from >= 0x4EF000 && from < 0x4F3000)    // particles: how many there are depends on what this PC has drawn and mended
        || (from >= 0x555520 && from < 0x555F40 && !OldPuffs() && !OldBridge())   // where in its cloud a new particle begins (0x555520, 0x555E30, asked by the above only): the bridge of mission 1, 2026-12-26
        || (!OldPuffs() && std::binary_search(std::begin(kPuffs), std::end(kPuffs), from))
        || ((from == 0x4D20C9 || from == 0x4D20D7) && !OldPuffs())     // the grain of night sight, while drawing: one tile after another, as many as this PC's screen takes
        || from == 0x4D4339 || from == 0x4D4360;    // sand in the air round the camera, while drawing (left over from the last mission too)
}
struct Roll { uint32_t tick, from; };
constexpr uint32_t kRolls = 16384;                          // who rolled the shared dice lately
Roll g_rolls[kRolls];
uint32_t g_rollCount = 0;
uint32_t From(void* stack) {   // the address after the call
    const uint32_t from = *static_cast<uint32_t*>(stack);
    if (!Cosmetic(from)) Asked(static_cast<uint32_t*>(stack)), g_rolls[g_rollCount++ % kRolls] = {g_tick, from};
    return from;
}
uint32_t& Next(uint32_t& index, uint32_t& at) { at = index++; if (index >= 2048) index = 0; return at; }
float TableFloat(uint32_t from) {
    uint32_t at;
    Next(Cosmetic(from) ? g_ownFloat : *reinterpret_cast<uint32_t*>(0x61DFE4), at);
    return reinterpret_cast<const float*>(0x61BFE0)[at];
}
uint32_t TableInt(uint32_t from) {
    uint32_t at;
    Next(Cosmetic(from) ? g_ownInt : *reinterpret_cast<uint32_t*>(0x61DFE8), at);
    return reinterpret_cast<const uint32_t*>(0x619FE0)[at];
}
int __cdecl Rand() {
    const uint32_t from = From(_AddressOfReturnAddress());
    uint32_t& seed = Cosmetic(from) ? g_ownSeed : *reinterpret_cast<uint32_t*>(kSeed);
    seed = seed * 0x343FD + 0x269EC3;
    return seed >> 16 & 0x7FFF;
}
float __cdecl RandomUpTo(float a) { return TableFloat(From(_AddressOfReturnAddress())) * a; }
float __cdecl RandomBetween(float a, float b) { return TableFloat(From(_AddressOfReturnAddress())) * (b - a) + a; }
uint32_t __cdecl RandomInt() { return TableInt(From(_AddressOfReturnAddress())); }
uint32_t __cdecl RandomBelow(uint32_t n) { return TableInt(From(_AddressOfReturnAddress())) % n; }
uint32_t __cdecl RandomRange(uint32_t a, uint32_t b) { return TableInt(From(_AddressOfReturnAddress())) % (b - a) + a; }
}  // namespace

// "When was this last drawn?" decides how soldiers animate, aim and vanish, and the answer differs with every screen.
// Instead: near any player = just now, otherwise = long ago. Only the drawing code still gets the real answer.
namespace {
constexpr float kSeenRange = 20000.0f;   // cm
bool SeenUnit(const uint8_t* unit) { return *reinterpret_cast<const float*>(unit + 0x274) <= kSeenRange; }
uint32_t Now() { return *reinterpret_cast<uint32_t*>(*reinterpret_cast<uint32_t*>(0x63C954) + 0x10); }
uint32_t __fastcall LastDrawnTime(const uint8_t* unit) { return SeenUnit(unit) ? Now() : 0; }          // 0x4C9EF0
uint32_t __fastcall FramesSinceDrawn(const uint8_t* unit) { return SeenUnit(unit) ? 0 : 1000; }        // 0x4C9F00
uint32_t __fastcall EverDrawn(const uint8_t*) { return 1; }                                            // 0x4C9F10
uint32_t __fastcall InstanceFramesSinceDrawn(const uint8_t* inst) {                                    // 0x4CD980
    const uint32_t from = reinterpret_cast<uint32_t>(_ReturnAddress());
    if (from == 0x4CFE43 || from == 0x520A36) return *reinterpret_cast<uint32_t*>(0x5F9C30) - *reinterpret_cast<const uint32_t*>(inst + 0xD0);
    return 0;   // dust, muzzle smoke: always made
}
// "Is this point in any camera's view?" (0x4DBDA0): bullets only make dust and blood where someone looks, with the game's
// dice. Bullets always make them (a distance check to the players comes first).
uint32_t __fastcall InAnyView(uint8_t* views, void*, const float* point) {
    const uint32_t from = reinterpret_cast<uint32_t>(_ReturnAddress());
    if (from >= 0x4A3000 && from < 0x4A5000) return 1;
    for (uint32_t i = 0; i < *reinterpret_cast<uint32_t*>(views + 8); ++i)
        if (auto* view = reinterpret_cast<void**>(views + 0x19AC)[i])
            if (reinterpret_cast<uint32_t(__thiscall*)(void*, const float*)>(0x5503B0)(view, point) == 1) return 1;
    return 0;
}
}  // namespace

// The shared dice in these frames, to be compared with the other PC's log: "address x times" in the order they were rolled.
void features::DiceShow(uint32_t first, uint32_t last) {
    std::vector<Roll> rolls;
    for (uint32_t i = g_rollCount > kRolls ? g_rollCount - kRolls : 0; i < g_rollCount; ++i)
        if (const Roll& r = g_rolls[i % kRolls]; r.tick >= first && r.tick <= last) rolls.push_back(r);
    for (size_t i = 0; i < rolls.size();) {
        char line[700];
        const uint32_t tick = rolls[i].tick;
        int n = snprintf(line, sizeof line, "Dice: frame %u:", tick);
        while (i < rolls.size() && rolls[i].tick == tick) {
            size_t k = i;
            while (k < rolls.size() && rolls[k].tick == tick && rolls[k].from == rolls[i].from) ++k;
            if (n < 660) n += k - i > 1 ? snprintf(line + n, sizeof line - n, " %Xx%u", rolls[i].from, static_cast<unsigned>(k - i)) : snprintf(line + n, sizeof line - n, " %X", rolls[i].from);
            i = k;
        }
        dslog::Write("%s", line);
    }
}

int features::ProbeFps() {
    if (g_fps < 0) {
        const char* v = testenv("DS_PROBE");
        g_fps = v ? atoi(v) : 0;
    }
    return g_fps ? g_fps : g_sync ? 60 : 0;
}
bool features::PlainTest() { static const bool films = testenv("DS_BRIEF") != nullptr; return ProbeTest() && !films; }
bool features::ProbeTest() { return ProbeFps() && g_fps > 0; }
bool features::ProbeClock() { return g_level; }

namespace {
struct Old { uint32_t at; uint8_t bytes[5]; };
std::vector<Old> g_old;
void Keep(uint32_t at) {
    Old o{at};
    memcpy(o.bytes, reinterpret_cast<void*>(at), sizeof o.bytes);
    g_old.push_back(o);
}
void Jump(uint32_t at, const void* to) { Keep(at), patch::WriteJump(at, to); }
void Pointer(uint32_t at, const void* to) { Keep(at), patch::WriteValue(at, reinterpret_cast<uint32_t>(to)); }
}  // namespace

// A crash leaves its place in the log (from the start on: ApplyCrashLog); Windows' own report comes as before.
namespace {
// "d3d8.dll+1234" for an address
void Where(uint32_t at, char* out, size_t size) {
    HMODULE m = nullptr;
    char path[MAX_PATH] = "";
    if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<const char*>(at), &m) && m)
        GetModuleFileNameA(m, path, sizeof path);
    const char* name = strrchr(path, '\\');
    snprintf(out, size, "%s+%X", *path ? (name ? name + 1 : path) : "?", at - reinterpret_cast<uint32_t>(m));
}
LPTOP_LEVEL_EXCEPTION_FILTER g_oldFilter = nullptr;
LONG WINAPI Crashed(EXCEPTION_POINTERS* e) {
    static bool once = false;
    if (!once) {
        once = true;
        const auto& c = *e->ContextRecord;
        char line[260] = "";
        int n = 0;
        __try {
            for (auto* p = reinterpret_cast<uint32_t*>(c.Esp), *end = p + 160; p < end && n < 200; ++p)
                if (*p > 0x401005 && *p < 0x5D7000 && *reinterpret_cast<uint8_t*>(*p - 5) == 0xE8) n += snprintf(line + n, sizeof line - n, " %X", *p);
        } __except (1) {}
        char where[300];
        Where(c.Eip, where, sizeof where);
        dslog::Write("CRASH: %08X at %08X (%s), address %08X, frame %u, from%s", e->ExceptionRecord->ExceptionCode, c.Eip, where,
                     e->ExceptionRecord->NumberParameters > 1 ? static_cast<uint32_t>(e->ExceptionRecord->ExceptionInformation[1]) : 0, g_tick, line);
        __try {
            features::MendWhere("eax", c.Eax), features::MendWhere("ebx", c.Ebx), features::MendWhere("ecx", c.Ecx), features::MendWhere("edx", c.Edx), features::MendWhere("esi", c.Esi), features::MendWhere("edi", c.Edi);
            for (int i = 0; i < 10; ++i) {   // what lies on the stack, and what the addresses among it lead to
                const uint32_t v = reinterpret_cast<uint32_t*>(c.Esp)[i];
                char line[160] = "";
                MEMORY_BASIC_INFORMATION m;
                if (v >= 0x5E6000 && !(v & 3) && VirtualQuery(reinterpret_cast<void*>(v), &m, sizeof m) && m.State == MEM_COMMIT && !(m.Protect & (PAGE_NOACCESS | PAGE_GUARD)) && reinterpret_cast<uint8_t*>(m.BaseAddress) + m.RegionSize - reinterpret_cast<uint8_t*>(v) > 48)
                    for (int k = 0, n = 0; k < 12; ++k) n += snprintf(line + n, sizeof line - n, " %X", reinterpret_cast<uint32_t*>(v)[k]);
                dslog::Write("CRASH: stack %d %08X:%s", i, v, line);
            }
            if (c.Eip == 0x48F929) features::MendWhere("[ebx+26BC]", *reinterpret_cast<uint32_t*>(c.Ebx + 0x26BC));
        } __except (1) {}
    }
    return g_oldFilter ? g_oldFilter(e) : EXCEPTION_CONTINUE_SEARCH;
}
}  // namespace

// From the start on. Under Wine also what goes wrong before the first picture, even if somebody handles it or the game just ends.
void features::ApplyCrashLog() {
    if (auto* f = SetUnhandledExceptionFilter(&Crashed); f != &Crashed) g_oldFilter = f;
    if (!GetProcAddress(GetModuleHandleA("ntdll.dll"), "wine_get_version")) return;
    AddVectoredExceptionHandler(0, [](EXCEPTION_POINTERS* e) -> LONG {
        static int left = 12;
        const uint32_t code = e->ExceptionRecord->ExceptionCode;
        if (code >> 28 == 0xC && left > 0) {
            --left;
            char where[300];
            Where(e->ContextRecord->Eip, where, sizeof where);
            dslog::Write("Fault: %08X at %s, address %08X", code, where, e->ExceptionRecord->NumberParameters > 1 ? static_cast<uint32_t>(e->ExceptionRecord->ExceptionInformation[1]) : 0);
        }
        return EXCEPTION_CONTINUE_SEARCH;
    });
    atexit([] { dslog::Write("The game has ended"); });
}

void features::NetSync(bool on) {
    if (on == g_sync) return;
    g_sync = on;
    if (!on) {
        g_level = false;
        for (size_t i = g_old.size(); i-- > 0;) patch::Write(g_old[i].at, g_old[i].bytes, sizeof g_old[i].bytes);
        g_old.clear();
        return;
    }
    if (auto* f = SetUnhandledExceptionFilter(&Crashed); f != &Crashed) g_oldFilter = f;
    if (!g_timeGetTime) g_timeGetTime = *reinterpret_cast<TimeFn*>(kTimeGetTime), g_getTickCount = *reinterpret_cast<TimeFn*>(kGetTickCount);
    Jump(kClockFn, reinterpret_cast<const void*>(&Clock));
    Pointer(kTimeGetTime, reinterpret_cast<const void*>(&TimeGetTime));
    Pointer(kGetTickCount, reinterpret_cast<const void*>(&TickCount));
    if (!testenv("DS_OLDSEEN")) {
        Jump(0x4C9EF0, reinterpret_cast<const void*>(&LastDrawnTime));
        Jump(0x4C9F00, reinterpret_cast<const void*>(&FramesSinceDrawn));
        Jump(0x4C9F10, reinterpret_cast<const void*>(&EverDrawn));
        Jump(0x4DBDA0, reinterpret_cast<const void*>(&InAnyView));
        Jump(0x4CD980, reinterpret_cast<const void*>(&InstanceFramesSinceDrawn));
    }
    if (const char* m = testenv("DS_MATH")) {
        dslog::Write("Math: Intel physics %d, D3DX state %X", *reinterpret_cast<uint8_t*>(0x7708C0), *reinterpret_cast<uint32_t*>(0x5F5908));
        if (strchr(m, 'P')) _controlfp(_PC_24, _MCW_PC);
        if (strchr(m, 'X')) _controlfp(_PC_64, _MCW_PC);
        if (strchr(m, 'i')) *reinterpret_cast<uint8_t*>(0x7708C0) = 1;
        if (strchr(m, 'a')) *reinterpret_cast<uint8_t*>(0x7708C0) = 0;
        if (strchr(m, 'c')) reinterpret_cast<uint32_t(__stdcall*)(int)>(0x4AB8CD)(0);
    }
    Jump(0x567469, reinterpret_cast<const void*>(&Rand));
    Jump(0x4B7DC0, reinterpret_cast<const void*>(&RandomUpTo));
    Jump(0x4B7DF0, reinterpret_cast<const void*>(&RandomBetween));
    Jump(0x4B7E30, reinterpret_cast<const void*>(&RandomInt));
    Jump(0x4B7E60, reinterpret_cast<const void*>(&RandomBelow));
    Jump(0x4B7E90, reinterpret_cast<const void*>(&RandomRange));
    // The game stands still while its window isn't in front (0x411694: active flag) - the other player would have to wait.
    static const uint32_t always = 1;
    Pointer(0x411695, &always);
    // the mod's own timers too
    uint8_t* base = nullptr;
    MEMORY_BASIC_INFORMATION mi;
    if (VirtualQuery(reinterpret_cast<const void*>(&features::ApplyProbe), &mi, sizeof mi)) base = static_cast<uint8_t*>(mi.AllocationBase);
    auto* nt = reinterpret_cast<IMAGE_NT_HEADERS32*>(base + reinterpret_cast<IMAGE_DOS_HEADER*>(base)->e_lfanew);
    auto* iat = reinterpret_cast<uint32_t*>(base + nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IAT].VirtualAddress);
    const uint32_t count = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IAT].Size / 4;
    int own = 0;
    for (uint32_t i = 0; i < count; ++i)
        if (iat[i] == reinterpret_cast<uint32_t>(GetProcAddress(GetModuleHandleA("kernel32.dll"), "GetTickCount")))
            Pointer(reinterpret_cast<uint32_t>(iat + i), reinterpret_cast<const void*>(&TickCount)), ++own;
    dslog::Write("Net: clocks and random numbers in step (own GetTickCount replaced %d times)", own);
}

// Hidden copies never put a box on the screen (the physics' "MeFatalError"): written down, and that copy ends.
int WINAPI NoBox(HWND, const char* text, const char* caption, UINT) {
    dslog::Write("[fail] a box: %s: %s", caption ? caption : "", text ? text : "");
    TerminateProcess(GetCurrentProcess(), 3);
    return 0;
}

void features::ApplyProbe() {
    if (!ProbeTest()) return;
    if (HMODULE user = GetModuleHandleA("user32.dll"))
        if (void* box = reinterpret_cast<void*>(GetProcAddress(user, "MessageBoxA")))
            patch::WriteJump(reinterpret_cast<uint32_t>(box), reinterpret_cast<const void*>(&NoBox));
    // DS_LOBBY tests go through the menus: NetSync comes from the session there
    if (!testenv("DS_LOBBY")) NetSync(true);
    patch::WriteJump(0x539DA0, reinterpret_cast<const void*>(&ScriptedKey));   // (not "KeyHeld": that is features::KeyHeld here)
    // the real mouse (its wheel reaches hidden copies too) stays out: 0x5386DE je -> jmp, the state is never filled
    patch::WriteValue<uint8_t>(0x5386DE, 0xE9), patch::WriteValue<uint32_t>(0x5386DF, 0x5387C5 - 0x5386E3), patch::WriteValue<uint8_t>(0x5386E3, 0x90);
    AddVectoredExceptionHandler(0, [](EXCEPTION_POINTERS* e) -> LONG {
        static int left = 6;
        if (e->ExceptionRecord->ExceptionCode == 0xC0000005 && left-- > 0) {
            const auto& c = *e->ContextRecord;
            char line[260] = "";
            int n = 0;
            for (auto* p = reinterpret_cast<uint32_t*>(c.Esp), *end = p + 160; p < end && n < 200; ++p)
                if (*p > 0x401005 && *p < 0x5D7000 && *reinterpret_cast<uint8_t*>(*p - 5) == 0xE8) n += snprintf(line + n, sizeof line - n, " %X", *p);
            dslog::Write("Probe: fault at %08X, address %08X, ecx %08X, from%s", c.Eip, static_cast<uint32_t>(e->ExceptionRecord->ExceptionInformation[1]), c.Ecx, line);
        }
        return EXCEPTION_CONTINUE_SEARCH;
    });
    dslog::Write("Probe: on, %d fps", g_fps);
}

// Missions 5B, 11B and 12B go on with who came through 5A, 11A and 12A: the game takes out everybody else (FUN_00457d00), so from
// any other mission (the spawner menu's MISSIONS page) Jones was gone. Then the level starts as from the mission list, all four and
// their own kit: [0x60EE14] = 1, cleared when a mission is won (0x4578B1). Not for a loaded game ([0x606424]) or a restart.
void WholeSquad(const char* level) {
    static char last[64] = "";
    char first[64];
    strcpy_s(first, level), _strlwr_s(first);
    if (!strcmp(first, last)) return;
    const bool begun = last[0] != 0;
    char before[64];
    strcpy_s(before, last), strcpy_s(last, first);
    for (const char* half : {"5b.", "11b.", "12b."})
        if (char* at = strstr(first, half)) {
            at[strlen(half) - 2] = 'a';
            if (begun && strcmp(first, before) && !*reinterpret_cast<const int*>(0x606424)) {
                dslog::Write("Squad: %s doesn't follow %s - all four take part", level, first);
                *reinterpret_cast<int*>(0x60EE14) = 1;
            }
            return;
        }
}

void features::ProbeLevelStart(const char* level) {
    stats::LevelStart();
    if (level && strlen(level) < 60) WholeSquad(level);
    if (!g_sync) return;
    if (const char* slow = testenv("DS_SLOW")) Sleep(atoi(slow));
    g_level = true, g_tick = 0;
    features::NetLevelStart(level);
    // The game's own random numbers: two tables of 2048, filled at start-up from the time, and where it is in each.
    reinterpret_cast<void(__cdecl*)(uint32_t)>(0x4B7D50)(12345);
    *reinterpret_cast<uint32_t*>(kSeed) = 12345;
    // Three countdowns to the next dust and noise of things hitting the ground (0x511A84, 0x513CC3, 0x5166F9): the game
    // starts them once per run of the program, so a window that has played before would throw its dust, with the game's
    // dice, at another moment than one that hasn't.
    *reinterpret_cast<float*>(0x646F80) = 0.25f, *reinterpret_cast<uint8_t*>(0x646F84) |= 1;
    *reinterpret_cast<float*>(0x646F94) = 0.25f, *reinterpret_cast<uint8_t*>(0x646F98) |= 1;
    *reinterpret_cast<float*>(0x646FA0) = 0.5f, *reinterpret_cast<uint8_t*>(0x646FA4) |= 1;
    *reinterpret_cast<float*>(0x64717C) = 1.0f;   // when the physics last moved (0x51EED8), s: from the last mission or the menu
    *reinterpret_cast<float*>(0x640640) = 0.0f;   // the part of a puff of dust or water still owed (0x4E8E80)
    // Every ray marks what it has looked at with its number, so nothing is tried twice; a mark that happens to be there
    // already hides a piece of ground from the ray. The same numbers on both PCs, and others for every mission.
    *reinterpret_cast<uint32_t*>(0x5F9F48) = features::NetFirstRay();
    // What a soldier or vehicle knows of the ground under it is measured again when frame number % how many such notes were
    // ever made fits its own number (0x50EF30, 0x50EFA0): counted on for as long as the program runs.
    *reinterpret_cast<uint32_t*>(0x646F64) = 16;
    // Every soldier takes the next number of these two counters; it decides in which frames he looks around and picks a
    // target (0x407550, 0x422934, 0x49C0E8, 0x422561). They count on from mission to mission: from 0 on every PC instead.
    *reinterpret_cast<uint32_t*>(0x6198C4) = 0, *reinterpret_cast<uint32_t*>(0x60F264) = 0;
    *reinterpret_cast<uint32_t*>(0x60F23C) = 0;   // no enemy shouts before this time
    // The players' blocks: mouse movement adds up in +0x44C while "the mouse was used last" (+0x458) is set, and goes on as
    // a pushed stick (+0x5C). A new mission doesn't clear it, and after a mission each PC's own mouse moved it. Also the
    // places last aimed at (+0x388, +0x39C).
    for (uint32_t block = 0x60F5B8; block < 0x60F5B8 + 4 * 0x478; block += 0x478) {
        memset(reinterpret_cast<void*>(block + 0x40), 0, 0x28), memset(reinterpret_cast<void*>(block + 0x44C), 0, 0x10);
        memset(reinterpret_cast<void*>(block + 0x388), 0, 12), memset(reinterpret_cast<void*>(block + 0x39C), 0, 12);
    }
    if (!ProbeTest()) return;
    if (testenv("DS_DUMP")) {   // the game's own variables at the start of a level, to compare two windows
        if (FILE* f = fopen(LocalTest() == 2 ? "data2.bin" : "data.bin", "wb")) {
            fwrite(reinterpret_cast<const void*>(0x5E0000), 1, 0x757000 - 0x5E0000, f);
            fclose(f);
        }
    }
    if (g_out) fclose(g_out);
    g_out = fopen(LocalTest() == 2 ? "probe2.txt" : "probe.txt", "w");
    if (g_rand) fclose(g_rand);
    g_rand = fopen(LocalTest() == 2 ? "rand2.txt" : "rand.txt", "w");
}

namespace {
// A soldier's pose is worked out by whoever asks first in a frame, usually the drawing code; those not drawn keep an old
// one, and shoot from it. So: everyone's pose, every frame, at the same moment on every PC.
void PoseEveryone() {
    if (testenv("DS_OLDPOSE")) return;
    static double total = 0;
    static int frames = 0, posed = 0;
    LARGE_INTEGER a, b, f;
    QueryPerformanceCounter(&a);
    auto* world = *reinterpret_cast<void**>(kManager);
    for (int id = 0; world && id < 1000; ++id) {
        auto* o = reinterpret_cast<uint8_t*(__thiscall*)(void*, int)>(0x4CA660)(world, id);
        auto* inst = o ? *reinterpret_cast<uint8_t**>(o + 0x2C) : nullptr;
        const uint32_t type = inst ? *reinterpret_cast<uint32_t*>(o + 4) : 9;
        if (type > 1) continue;   // vehicles and people
        const auto* model = *reinterpret_cast<uint8_t**>(inst + 0xC8);
        if (type == 0 && frames % 600 == 0 && model && features::ProbeTest() && (*reinterpret_cast<uint32_t*>(o + 0xC) & 1))
            dslog::Write("Probe: vehicle %d, model kind %u, posed %u", id, *reinterpret_cast<const uint32_t*>(model + 8), *reinterpret_cast<uint32_t*>(inst + 0x220));
        if (!model || *reinterpret_cast<const uint32_t*>(model + 8) != 4 || *reinterpret_cast<uint32_t*>(inst + 0x220)) continue;
        reinterpret_cast<void(__thiscall*)(void*)>(0x502670)(inst), ++posed;
    }
    QueryPerformanceCounter(&b), QueryPerformanceFrequency(&f);
    total += (b.QuadPart - a.QuadPart) * 1000.0 / f.QuadPart;
    if (++frames % 600 == 0) dslog::Write("Probe: poses %.1f a frame, %.3f ms", posed / 600.0, total / 600), total = 0, posed = 0;
}
}  // namespace

void LogCarried() {
    // DS_PICKUP="<frame>:<object id>,...": player 1 picks these up
    static const char* const picks = features::ProbeTest() ? testenv("DS_PICKUP") : nullptr;
    for (const char* p = picks; p && *p; p = strchr(p, ',') ? strchr(p, ',') + 1 : nullptr) {
        uint32_t frame = 0, id = 0;
        auto* mgr = *reinterpret_cast<uint8_t**>(0x63C9A0);
        auto* s = *reinterpret_cast<uint8_t**>(0x60F8C8);
        if (sscanf(p, "%u:%u", &frame, &id) != 2 || frame != g_tick || !mgr || !s) continue;
        auto* o = reinterpret_cast<uint8_t*(__thiscall*)(void*, uint32_t)>(0x4CA660)(mgr, id);
        dslog::Write("Test: object %u in play %d, picked up", id, o ? *reinterpret_cast<uint32_t*>(o + 0xC) & 1 : -1);
        if (o) reinterpret_cast<void(__thiscall*)(void*, void*)>(0x432070)(s, o);
    }
    static const bool carry = testenv("DS_CARRY") != nullptr;   // tests: what the players carry
    if (carry && features::ProbeTest() && (g_tick == 30 || g_tick % 300 == 0))
        for (int p = 0; p < 4; ++p) {
            auto* s = *reinterpret_cast<uint8_t**>(0x60F8C8 + p * 0x478);
            auto** inv = s ? *reinterpret_cast<uint8_t***>(s + 0x26B8) : nullptr;
            if (!inv) continue;
            std::string line;
            for (int i = 0; i < 25; ++i)
                if (uint8_t* it = inv[i]) {
                    auto* def = *reinterpret_cast<uint8_t**>(it + 0x24);
                    const char* id = def ? *reinterpret_cast<const char**>(def + 4) : nullptr;
                    char one[96];
                    snprintf(one, sizeof one, " %d:%s#%d(%d+%d)", i, id ? id : "?", *reinterpret_cast<int*>(it + 8), *reinterpret_cast<int*>(it + 0x80), *reinterpret_cast<int*>(it + 0x54));
                    line += one;
                }
            dslog::Write("Test: tick %u, player %d (captive %d) at %.0f %.0f %.0f carries%s", g_tick, p + 1, *reinterpret_cast<uint32_t*>(s + 0x284) >> 9 & 1, *reinterpret_cast<float*>(s + 0x30),
                         *reinterpret_cast<float*>(s + 0x34), *reinterpret_cast<float*>(s + 0x38), line.c_str());
        }
}

void features::ProbeFrame() {   // before each frame
    if (!g_level) return;
    ++g_tick, g_calls = 0;
    void* mgr = *reinterpret_cast<void**>(kManager);
    if (!mgr || *reinterpret_cast<int8_t*>(0x60EC8C) != 0) return;
    PoseEveryone();
    static int range[4] = {-1, 0, -1, 0};   // DS_DETAIL=<first>-<last>[,<first>-<last>]: every unit in each of these frames
    static bool read = false;
    if (!read) {
        read = true;
        if (const char* v = testenv("DS_DETAIL")) sscanf(v, "%d-%d,%d-%d", &range[0], &range[1], &range[2], &range[3]);
    }
    const int t = static_cast<int>(g_tick);
    const bool close = (range[0] >= 0 && t >= range[0] && t <= range[1]) || (range[2] >= 0 && t >= range[2] && t <= range[3]);
    static int track = testenv("DS_TRACK") ? atoi(testenv("DS_TRACK")) : 0;   // units' places in every frame up to this one
    const bool detail = g_out && (g_tick % 60 == 0 || close || t <= track);
    if (t <= track) {   // what reaches the game from the real devices
        const auto* m = reinterpret_cast<const uint32_t*>(0x754C24);
        fprintf(g_out, "n %u mouse %X %X %X %X pads %u focus %X\n", g_tick, m[0], m[1], m[2], m[3], *reinterpret_cast<uint32_t*>(0x754BE8), *reinterpret_cast<uint32_t*>(0x60EE2C));
    }
    static const uint32_t dumpAt = testenv("DS_DUMPAT") ? strtoul(testenv("DS_DUMPAT"), nullptr, 10) : 0;
    if (dumpAt && g_tick == dumpAt)   // everything about everyone, to compare two windows: id, kind, 0x2C00 bytes; then the game's variables
        if (FILE* f = fopen(LocalTest() == 2 ? "units2.bin" : "units.bin", "wb")) {
            for (int id = 0; id < 1000; ++id) {
                auto* o = reinterpret_cast<uint8_t*(__thiscall*)(void*, int)>(kFind)(mgr, id);
                if (!o || *reinterpret_cast<uint32_t*>(o + 4) != 1) continue;
                fwrite(&id, 4, 1, f);
                static uint8_t copy[0x2C00];
                memset(copy, 0, sizeof copy);
                __try { memcpy(copy, o, sizeof copy); } __except (1) {}
                fwrite(copy, 1, sizeof copy, f);
            }
            fclose(f);
            if ((f = fopen(LocalTest() == 2 ? "vars2.bin" : "vars.bin", "wb"))) fwrite(reinterpret_cast<const void*>(0x5E0000), 1, 0x757000 - 0x5E0000, f), fclose(f);
        }
    static float walked[4], last[4][3];
    if (g_tick == 1) memset(walked, 0, sizeof walked);
    for (int i = 0; i < 4 && ProbeTest(); ++i) {   // the players' soldiers: way walked
        const uint8_t* s = *reinterpret_cast<uint8_t* const*>(0x60F5B8 + i * 0x478 + 0x310);
        const uint8_t* o = s ? *reinterpret_cast<uint8_t* const*>(s + 0x2C) : nullptr;
        if (!o) continue;
        const float* at = reinterpret_cast<const float*>(o + 0xF4);
        const float dx = at[0] - last[i][0], dz = at[2] - last[i][2], d = sqrtf(dx * dx + dz * dz);
        if (g_tick > 60 && d < 100.0f) walked[i] += d;
        memcpy(last[i], at, sizeof last[i]);
    }
    if (g_tick % 300 == 0 && ProbeTest()) {
        auto unit = [](int i) { auto* s = *reinterpret_cast<uint8_t* const*>(0x60F5B8 + i * 0x478 + 0x310); return s ? *reinterpret_cast<const int*>(s + 8) : -1; };
        dslog::Write("Probe: walked %.0f and %.0f, %.0f, %.0f, soldiers %d and %d, %d, %d", walked[0], walked[1], walked[2], walked[3], unit(0), unit(1), unit(2), unit(3));
    }
    LogCarried();
    if (g_tick % 300 == 0) dslog::Write("Probe: tick %u, front end 0x%X, cutscene %d", g_tick, *reinterpret_cast<uint32_t*>(0x617C18), *reinterpret_cast<uint8_t**>(0x63C948) ? (*reinterpret_cast<uint8_t**>(0x63C948))[0x1B8C] & 1 : -1);
    uint32_t h = 2166136261u;
    int units = 0;
    __try {
        for (int id = 0; id < 1000; ++id) {
            auto* o = reinterpret_cast<uint8_t*(__thiscall*)(void*, int)>(kFind)(mgr, id);
            if (!o || !(*reinterpret_cast<uint32_t*>(o + 0xC) & 1)) continue;
            auto* inst = *reinterpret_cast<uint8_t**>(o + 0x2C);
            if (!inst) continue;
            ++units;
            Mix(h, inst + 0xF4, 12), Mix(h, inst + 0x10C, 36), Mix(h, o + 0x54, 4);
            if (g_tick == 1 || g_tick % 10 == 0)
                features::DiagUnit(g_tick, id, *reinterpret_cast<uint32_t*>(o + 4), reinterpret_cast<float*>(inst + 0xF4), reinterpret_cast<float*>(inst + 0x10C), *reinterpret_cast<uint32_t*>(o + 0x54));
            if (detail) {
                auto* p = reinterpret_cast<float*>(inst + 0xF4);
                if (t <= track && *reinterpret_cast<uint32_t*>(*reinterpret_cast<uint32_t*>(inst + 0xC8) + 8) == 4) {
                    // a character: flag, detail, animation state, and its bones in the world (b), local pose (l) and last pose (m)
                    const uint32_t bones = *reinterpret_cast<uint32_t*>(inst + 0x214);
                    auto hash = [&](uint32_t off, uint32_t size) {
                        const auto* q = *reinterpret_cast<uint32_t**>(inst + off);
                        uint32_t v = 2166136261u;
                        for (uint32_t k = 0; q && bones < 200 && k < bones * size / 4; ++k) v = (v ^ q[k]) * 16777619u;
                        return v;
                    };
                    uint32_t anim = 2166136261u;
                    for (int k = 0x248; k < 0x2A0; k += 4) {
                        const uint32_t v = *reinterpret_cast<uint32_t*>(inst + k);
                        if (v < 0x800000 || v > 0x30000000) anim = (anim ^ v) * 16777619u;
                    }
                    fprintf(g_out, "c %u %d done %X lod %X n %u anim %08X b %08X l %08X m %08X\n", g_tick, id, *reinterpret_cast<uint32_t*>(inst + 0x220),
                            *reinterpret_cast<uint32_t*>(inst + 0x1AC), bones, anim, hash(0x22C, 0x44), hash(0x234, 0x34), hash(0x23C, 0x34));
                }
                if (close) {   // the object and its model instance, in parts, so a difference can be placed
                    fprintf(g_out, "o %u %d", g_tick, id);
                    for (int k = 0; k < 0x240; k += 4) fprintf(g_out, " %X", *reinterpret_cast<uint32_t*>(o + k));
                    fprintf(g_out, "\ni %u %d", g_tick, id);
                    for (int k = 0; k < 0x200; k += 4) fprintf(g_out, " %X", *reinterpret_cast<uint32_t*>(inst + k));
                    fputc('\n', g_out);
                }
                fprintf(g_out, "u %u %d %u %.9g %.9g %.9g %08X\n", g_tick, id, *reinterpret_cast<uint32_t*>(o + 4), p[0], p[1], p[2], *reinterpret_cast<uint32_t*>(o + 0x54));
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) { units = -1; }
    Mix(h, reinterpret_cast<void*>(kSeed), 4), Mix(h, reinterpret_cast<void*>(0x61DFE4), 8);
    if (g_sync) NetRounding();
    MathTest();
    if (g_tick <= 20) {   // which part differs first
        dslog::Write("State: frame %u, control %X/%X, %d units, all %08X, dice %08X %u %u, screen %X", g_tick, Control(), Sse(), units, h, *reinterpret_cast<uint32_t*>(kSeed),
                     *reinterpret_cast<uint32_t*>(0x61DFE4), *reinterpret_cast<uint32_t*>(0x61DFE8), *reinterpret_cast<uint32_t*>(0x617C18));
        if (g_tick == 1 || g_tick == 10) features::DiagShow(g_tick, "the start");
    }
    features::NetFrame(h, g_tick % 10 == 0);
    if (g_out && g_tick % 10 == 0) fprintf(g_out, "t %u %d %08X %08X\n", g_tick, units, h, *reinterpret_cast<uint32_t*>(kSeed) ^ *reinterpret_cast<uint32_t*>(0x61DFE4) * 65537u ^ *reinterpret_cast<uint32_t*>(0x61DFE8) * 257u), detail ? fflush(g_out) : 0;
}

uint32_t features::ProbeTick() { return g_tick; }
