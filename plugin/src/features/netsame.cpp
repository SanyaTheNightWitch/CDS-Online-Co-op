// Online co-op runs the same game on both PCs from the same inputs, so nothing in it may depend on the PC. These did:
//
// - Draw distance (launcher). The level loader (0x40B5B0) puts it into 0x6406A0, the far plane follows, and a smoke or dust
//   source starts working within 1.4 x the far plane of a camera (0x4F2930) - rolling the dice that the soldiers use too.
//   The game's own LAN mode turns the option off for the session (0x45FF92). Here both get the long distance.
//   Thinner shrubs (0x50AC60, from the same page) are left out for the same reason.
// - Decals (launcher): bullet marks have buffers in the game's memory, which a resync (netmend.cpp) needs laid out alike. On for both.
// - The physics engine (0x591E40) and the D3DX maths (0x4AB8CD) pick SSE versions, and those use approximate instructions
//   (rcpps, rsqrtps) whose results differ between processor makes. The plain versions are exact everywhere.
// - The rounding of the floating point unit, which drivers and overlays may change: set again for every frame.
//
// - Settings kept on each PC that the game runs by: cheats, time of day. The host sends his with START, and both players' for tanks.
//
// All of it only during an online session; the maths table is put back after it.
#include <xmmintrin.h>

#include <cfloat>
#include <cstdlib>
#include <cstring>

#include "core/log.h"
#include "core/patch.h"
#include "features/features.h"
#include "features/netlink.h"

namespace {
constexpr uint32_t kLongCall = 0x40B5B0, kSetLong = 0x4EC310, kPhysicsCall = 0x58CC9F, kPhysicsPick = 0x591E40;
constexpr uint32_t kShrubCalls[] = {0x40DFC2, 0x4100B9}, kSetShrubs = 0x50AC60, kMarksCall = 0x40BC48, kStartMarks = 0x521A70;
constexpr uint32_t kMaths = 0x5F5738, kMathsState = 0x5F5908, kMathsPick = 0x4AB8CD, kDevice = 0x63C924;
constexpr int kMathsCount = 57;
constexpr uint32_t kTrooper = 0x606364, kEnemyZero = 0x606360;   // cheats.cpp
uint32_t g_maths[kMathsCount], g_mathsState = 0;
bool g_plain = false, g_ready = false;
// Tests: DS_DIFF = the parts left as they are on this PC (l long distance, s shrubs, p physics, m maths, r rounding).
bool Same(char part) {
    static const char* const diff = testenv("DS_DIFF");
    return net::Active() && !(diff && strchr(diff, part));
}

void __cdecl SetLong(int on) {
    if (!Same('l')) return reinterpret_cast<void(__cdecl*)(int)>(kSetLong)(on);
    features::NetRounding();   // (the level is loaded from here on)
    reinterpret_cast<void(__cdecl*)(int)>(kSetLong)(1);
    if (const char* at = testenv("DS_TRAP")) {   // tests: stop at any approximate instruction that still runs ("59368A,...")
        int count = 0;
        for (char* end; *at; at = *end ? end + 1 : end) {
            const uint32_t va = strtoul(at, &end, 16);
            if (end == at) break;
            count += patch::Write(va, "\xCC", 1);
        }
        dslog::Write("Net: %d traps", count);
    }
    dslog::Write("Net: long draw distance");
}
void __fastcall SetShrubs(void* shrubs, void*, float part) {
    if (!Same('s')) reinterpret_cast<void(__thiscall*)(void*, float)>(kSetShrubs)(shrubs, part);
}
int __fastcall StartMarks(uint8_t* marks, void*) {
    static int own = -1;
    int& on = *reinterpret_cast<int*>(marks + 0x44);
    if (Same('d')) {
        if (own < 0) own = on;
        on = 1;
    } else if (own >= 0) {
        on = own, own = -1;
    }
    return reinterpret_cast<int(__thiscall*)(void*)>(kStartMarks)(marks);
}
int __cdecl PickPhysics() {
    const int kind = reinterpret_cast<int(__cdecl*)()>(kPhysicsPick)();
    if (!Same('p')) return kind;
    dslog::Write("Net: plain physics (%d)", kind);
    return 1;
}
}  // namespace

// The host's cheats and time of day, and each player's tank settings hold for both while the session lasts.
net::Rules net::OwnRules() {
    Rules r{};
    for (int p = 0; p < kMaxPlayers; ++p) {
        int tank[8];
        features::TankPercents(p, tank);
        for (int i = 0; i < 8; ++i) r.tank[p][i] = static_cast<uint16_t>(tank[i]);
    }
    r.cheats = static_cast<uint8_t>(features::CheatBits());
    r.trooper = static_cast<uint16_t>(*reinterpret_cast<int*>(kTrooper)), r.enemyZero = *reinterpret_cast<int*>(kEnemyZero) != 0;
    r.time = static_cast<uint8_t>(features::TimeOfDay()), r.flow = static_cast<uint8_t>(features::TimeFlow());
    return r;
}
void net::UseRules(const Rules* rules, int me, bool host) {
    static Rules own;
    static bool changed = false, hosted = false;
    static int mine = 0;   // which player this PC was
    if (!rules && !changed) return;
    if (rules && !changed) own = OwnRules();
    if (rules) mine = me, hosted = host;
    else {
        const Rules last = OwnRules();
        if (hosted) own = last;                                              // what the host changed on the way stays
        memcpy(own.tank[0], last.tank[mine], sizeof own.tank[0]);            // this player's own, as he left them
    }
    const Rules r = rules ? *rules : own;
    changed = rules != nullptr;
    int tank[kMaxPlayers][8];
    for (int p = 0; p < kMaxPlayers; ++p) {
        for (int i = 0; i < 8; ++i) tank[p][i] = r.tank[p][i];
        features::SetTankPercents(p, tank[p]);
    }
    features::SetCheatBits(r.cheats);
    *reinterpret_cast<int*>(kTrooper) = r.trooper > 9 ? 0 : r.trooper, *reinterpret_cast<int*>(kEnemyZero) = r.enemyZero != 0;
    if (r.time < features::kTimeOfDayCount && r.flow < features::kTimeFlowCount) features::SetTimeForNow(r.time, r.flow);
    dslog::Write("Net: %s rules: tank %d %d %d %d %d %d stick %d aim %d (player 2 %d %d %d %d %d %d stick %d aim %d), cheats %X, trooper %d, enemy level 0 %d, time %d %d", rules ? "the session's" : "own", tank[0][0], tank[0][1],
                 tank[0][2], tank[0][3], tank[0][4], tank[0][5], tank[0][6], tank[0][7], tank[1][0], tank[1][1], tank[1][2], tank[1][3], tank[1][4], tank[1][5], tank[1][6], tank[1][7], r.cheats, r.trooper, r.enemyZero, r.time, r.flow);
}

void features::NetRounding() {
    if (!Same('r')) return;
    _controlfp(_PC_53 | _RC_NEAR, _MCW_PC | _MCW_RC);
    _mm_setcsr((_mm_getcsr() & 0x3F) | 0x1F80);
}

void features::NetSame(bool on) {
    if (!g_ready || on == g_plain) return;
    g_plain = on;
    auto* table = reinterpret_cast<uint32_t*>(kMaths);
    auto& state = *reinterpret_cast<uint32_t*>(kMathsState);
    if (on) {
        NetRounding();
        memcpy(g_maths, table, sizeof g_maths), g_mathsState = state;
        if (Same('m')) reinterpret_cast<uint32_t(__stdcall*)(int)>(kMathsPick)(0);
        const auto* dev = *reinterpret_cast<const uint8_t* const*>(kDevice);
        dslog::Write("Net: maths %X (was %X); launcher options here: draw distance %d, thin shrubs %d, texture size %u", state, g_mathsState,
                     dev ? dev[0x40A9C] : -1, dev ? dev[0x40A9D] : -1, dev ? *reinterpret_cast<const uint32_t*>(dev + 0x40AA0) : 0);
    } else {
        memcpy(table, g_maths, sizeof g_maths), state = g_mathsState;
    }
}

bool features::InstallNetSame() {
    g_ready = patch::HookCall(kLongCall, reinterpret_cast<const void*>(&SetLong), kSetLong) &
              patch::HookCall(kMarksCall, reinterpret_cast<const void*>(&StartMarks), kStartMarks) &
              patch::HookCall(kPhysicsCall, reinterpret_cast<const void*>(&PickPhysics), kPhysicsPick);
    for (uint32_t site : kShrubCalls) g_ready &= patch::HookCall(site, reinterpret_cast<const void*>(&SetShrubs), kSetShrubs);
    return g_ready;
}
