// Statistics. The game itself counts nine things for each soldier (+0x2C74..+0x2C94: shots, hits, kills ...) and carries them through
// the campaign, but shows them only between missions. Here they are read, never written: what they have grown by since the mission began
// is this mission's; that is added to the sum of all missions, which the registry keeps.
// Online both PCs count the same, so both players see the whole squad.
#include "features/stats.h"

#include <windows.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "core/log.h"
#include "core/patch.h"
#include "features/click.h"
#include "features/features.h"
#include "features/overlay.h"

namespace {
constexpr uint32_t kObjectManager = 0x63C9A0, kSquadTeam = 0x5F9B94, kFrontEndState = 0x617C18, kDispatchMode = 0x60EC8C, kLevelName = 0x606880;
constexpr uint32_t kCounters = 0x2C74, kMultiplayer = 0x4608E0;
constexpr int kMen = 4, kCounts = 9;
const char* const kNames[kMen] = {"BRADLEY", "FOLEY", "CONNORS", "JONES"};
enum Count { kShots, kHits, kHead, kTorso, kSoldiers, kVehicles, kHitsTaken, kDown, kTime };

struct Sheet {
    uint32_t count[kMen][kCounts], seconds, missions, won;
};
struct Saved {
    uint32_t version;
    Sheet mission, all;
} g_saved = {1};
uint32_t g_before[kMen][kCounts];   // as read last
bool g_known[kMen];                 // this man has been read since the level began
int g_owner[kMen] = {-1, -1, -1, -1};
bool g_new = true, g_dirty = false, g_loaded = false;
ULONGLONG g_clock = 0, g_part = 0, g_savedAt = 0;

template <class T>
T& At(void* base, uint32_t offset) { return *reinterpret_cast<T*>(static_cast<uint8_t*>(base) + offset); }

// Test runs keep theirs apart from the user's (and only when asked to).
constexpr char kKey[] = "SOFTWARE\\Pivotal Games\\Conflict Desert Storm\\Enhancements", kTestKey[] = "Software\\CDSModTest", kValue[] = "Statistics";
bool Place(HKEY& root, const char*& key) {
    root = HKEY_LOCAL_MACHINE, key = kKey;
    if (!features::ProbeTest()) return true;
    root = HKEY_CURRENT_USER, key = kTestKey;
    return testenv("DS_STATKEY") != nullptr;
}
void Load() {
    if (g_loaded) return;
    g_loaded = true;
    HKEY root;
    const char* key;
    Saved s{};
    DWORD size = sizeof s;
    if (Place(root, key) && RegGetValueA(root, key, kValue, RRF_RT_REG_BINARY, nullptr, &s, &size) == ERROR_SUCCESS && size == sizeof s && s.version == 1) g_saved = s;
    dslog::Write("Statistics: %u missions so far, %u won, %u s", g_saved.all.missions, g_saved.all.won, g_saved.all.seconds);
}

bool InMission() {
    const char* level = reinterpret_cast<const char*>(kLevelName);
    return *reinterpret_cast<uint32_t*>(kFrontEndState) == 0xE && !*reinterpret_cast<int*>(kDispatchMode) && level[0] && _strnicmp(level, "frontend", 8) != 0 &&
           !reinterpret_cast<int(__cdecl*)()>(kMultiplayer)();   // (versus counts nothing)
}
// By his part in the squad, not by his name: that is another one as soon as a player gives him another SOLDIER on the loadout screen.
// (The same rule as FindSquad in customise.cpp: people under escort are in the team too, but have no entry of their own.)
int ManOf(uint8_t* soldier) {
    auto* def = At<uint8_t*>(soldier, 0x24);
    const int role = def ? At<int8_t>(def, 0x1C7) : -1;
    return role >= 0 && role < kMen && At<void*>(soldier, 0x2A68) ? role : -1;
}

void Read() {
    auto* mgr = *reinterpret_cast<uint8_t**>(kObjectManager);
    const uint8_t team = *reinterpret_cast<const uint8_t*>(kSquadTeam);
    if (!mgr || team >= mgr[0x10] || 1 >= mgr[0x11]) return;
    auto* lists = At<uintptr_t*>(mgr, 4);
    if (!lists) return;
    for (uintptr_t p = lists[team * mgr[0x11] + 1]; p; p = *reinterpret_cast<uintptr_t*>(p + 0x14)) {
        auto* soldier = reinterpret_cast<uint8_t*>(p);
        const int man = ManOf(soldier);
        if (man < 0) continue;
        if (g_new) {
            g_new = false, g_part = 0;
            memset(&g_saved.mission, 0, sizeof g_saved.mission), memset(g_known, 0, sizeof g_known);
            g_saved.mission.missions = 1, ++g_saved.all.missions, g_dirty = true;
            std::fill(g_owner, g_owner + kMen, -1);
        }
        g_owner[man] = features::NetPlayers() >= 2 ? At<int>(soldier, 0x2B00) : -1;
        for (int c = 0; c < kCounts; ++c) {
            const uint32_t now = At<uint32_t>(soldier, kCounters + c * 4);
            const uint32_t more = g_known[man] && now > g_before[man][c] ? now - g_before[man][c] : 0;
            g_before[man][c] = now;
            if (more && more < 100000) g_saved.mission.count[man][c] += more, g_saved.all.count[man][c] += more, g_dirty = true;
        }
        g_known[man] = true;
    }
}

constexpr uint32_t kWonCall = 0x4578AC, kWon = 0x458100;   // the campaign object: this mission is won
void __fastcall Won(void* campaign, void*) {
    if (!g_new) ++g_saved.mission.won, ++g_saved.all.won, g_dirty = true;
    dslog::Write("Statistics: mission won");
    reinterpret_cast<void(__thiscall*)(void*)>(kWon)(campaign);
}

// ---- the table ----
std::string Label(int row) {
    // The game's own words for them, in its language; ours where it has none.
    static const struct { uint32_t hash; const char* own; } kLabels[] = {
        {0xBC2B1A19, "SHOTS"}, {0x1271967B, "HITS"}, {0x7652A233, "HEAD"}, {0x9BC959A0, "TORSO"}, {0x3EC3697C, "LIMBS"}, {0x8C748AC2, "ACCURACY"},
        {0x39996243, "KILLS"}, {0x403062E2, "SOLDIERS"}, {0xCDE54066, "VEHICLES"}, {0xFD81DB78, "HITS TAKEN"}, {0xFD6C6D41, "TIMES DOWN"}};
    const char* text = features::GameText(kLabels[row].hash);
    std::string s = text && *text ? text : kLabels[row].own;
    while (!s.empty() && (s.back() == ' ' || s.back() == ':')) s.pop_back();
    return s;
}
std::string Clock(uint32_t s) {
    char text[32];
    if (s >= 3600) snprintf(text, sizeof text, "%u:%02u:%02u", s / 3600, s / 60 % 60, s % 60);
    else snprintf(text, sizeof text, "%u:%02u", s / 60, s % 60);
    return text;
}
}  // namespace

void stats::Draw(bool allTime, float x, float y, float w, float h) {
    Load();
    void* font = overlay::MenuFont();
    if (!font) return;
    const Sheet& sheet = allTime ? g_saved.all : g_saved.mission;
    constexpr uint32_t kWhite = 0xFFFFFFFF, kDim = 0xFFA0A8B0, kGold = 0xFFE8C060;
    constexpr int kRows = 11;
    const float row = h / (kRows + 2.6f), names = w * 0.34f, column = (w - names) / (kMen + 1);
    auto fill = [](float fx, float fy, float fw, float fh, uint32_t argb) {
        const float r[1][4] = {{fx, fy, fw, fh}};
        overlay::FillRects(r, 1, argb);
    };
    auto text = [&](const std::string& s, float tx, float ty, uint32_t argb, bool right) {
        if (right) tx -= overlay::TextWidth(font, s.c_str());
        overlay::DrawLabel(font, s.c_str(), static_cast<int>(tx), static_cast<int>(ty), argb);
    };
    const bool shared = !allTime && std::any_of(g_owner, g_owner + kMen, [](int o) { return o >= 0; });
    for (int m = 0; m <= kMen; ++m) {
        const bool own = shared && m < kMen && g_owner[m] == features::NetMe();
        text(m < kMen ? kNames[m] : "SQUAD", x + names + column * (m + 1) - w * 0.015f, y + row * 0.7f, own || m == kMen ? kGold : kWhite, true);
    }
    for (int r = 0; r < kRows; ++r) {
        const float ry = y + row * (r + 1);
        if (r % 2 == 0) fill(x, ry, w, row, 0xFF1C2228);
        text(Label(r), x + w * 0.015f, ry + row * 0.68f, kDim, false);
        for (int m = 0; m <= kMen; ++m) {
            uint32_t c[kCounts] = {};
            for (int man = 0; man < kMen; ++man)
                if (man == m || m == kMen)
                    for (int i = 0; i < kCounts; ++i) c[i] += sheet.count[man][i];
            char s[24];
            const uint32_t limbs = c[kHits] - std::min(c[kHits], c[kHead] + c[kTorso]), rate = c[kShots] ? std::min(100u, c[kHits] * 100u / c[kShots]) : 0;
            const uint32_t values[kRows] = {c[kShots], c[kHits], c[kHead], c[kTorso], limbs, rate, c[kSoldiers] + c[kVehicles], c[kSoldiers], c[kVehicles], c[kHitsTaken], c[kDown]};
            snprintf(s, sizeof s, r == 5 ? "%u%%" : "%u", values[r]);
            text(s, x + names + column * (m + 1) - w * 0.015f, ry + row * 0.68f, m == kMen ? kGold : kWhite, true);
        }
    }
    char line[96];
    if (allTime) snprintf(line, sizeof line, "MISSIONS PLAYED: %u     WON: %u     TIME: %s", sheet.missions, sheet.won, Clock(sheet.seconds).c_str());
    else snprintf(line, sizeof line, shared ? "TIME: %s     YOUR SOLDIERS IN GOLD" : "TIME: %s", Clock(sheet.seconds).c_str());
    text(line, x + (w - overlay::TextWidth(font, line)) / 2, y + row * (kRows + 2.1f), kDim, false);
}

void stats::Save() {
    if (!g_dirty) return;
    g_dirty = false, g_savedAt = GetTickCount64();
    uint32_t c[kCounts] = {};
    for (const auto& man : g_saved.mission.count)
        for (int i = 0; i < kCounts; ++i) c[i] += man[i];
    dslog::Write("Statistics: %u s, %u shots, %u hits (%u head), %u kills, %u vehicles, hit %u times, down %u", g_saved.mission.seconds, c[kShots], c[kHits], c[kHead], c[kSoldiers], c[kVehicles],
                 c[kHitsTaken], c[kDown]);
    HKEY root, key = nullptr;
    const char* path;
    if (!Place(root, path) || RegCreateKeyExA(root, path, 0, nullptr, 0, KEY_SET_VALUE, nullptr, &key, nullptr) != ERROR_SUCCESS) return;
    RegSetValueExA(key, kValue, 0, REG_BINARY, reinterpret_cast<const BYTE*>(&g_saved), sizeof g_saved);
    RegCloseKey(key);
}
void stats::LevelStart() {
    Save();
    g_new = true, memset(g_known, 0, sizeof g_known);
}

// ---- the main menu's STATISTICS: a screen of its own, built like the CONTROLLER screen (controls.cpp) ----
namespace {
constexpr uint32_t kSetState = 0x47EF20, kMainMenuScreen = 0x617A00, kMainMenuEnter = 0x4153B0;
constexpr uint32_t kOptCtor = 0x409B90, kOptVtable = 0x5D8510, kAlloc = 0x4B83D0, kListCtor = 0x4E5B10, kListReserve = 0x4E56C0, kListAddToPool = 0x4E58C0, kItemCtor = 0x4E4F90;
uint8_t g_screen[0x20];
void* g_vtable[21];
bool g_built = false, g_all = false;
uint32_t g_held = 0;

bool __fastcall Create(void* screen, void*) {
    using Alloc = void*(__cdecl*)(uint32_t, uint32_t);
    void* list = reinterpret_cast<Alloc>(kAlloc)(0xA4, 0x1E);
    if (!list) return false;
    reinterpret_cast<void*(__thiscall*)(void*, void*, void*, int)>(kListCtor)(list, *reinterpret_cast<void**>(0x60EDB8), *reinterpret_cast<void**>(0x60EE18), 1);
    At<void*>(screen, 8) = list;
    if (!reinterpret_cast<int(__thiscall*)(void*, int)>(kListReserve)(list, 1)) return false;
    void* item = reinterpret_cast<Alloc>(kAlloc)(0x24, 0x1E);
    if (item) reinterpret_cast<void*(__thiscall*)(void*)>(kItemCtor)(item);
    reinterpret_cast<void(__thiscall*)(void*, void*)>(kListAddToPool)(list, item);
    return true;
}
enum : uint32_t { kSide = 1, kBack = 2 };
uint32_t Held() {
    uint32_t in = 0;
    if (!features::GameFocused()) return 0;
    for (int k : {VK_LEFT, VK_RIGHT, static_cast<int>('A'), static_cast<int>('D'), VK_TAB, VK_RETURN, VK_SPACE})
        if (features::KeyHeld(k)) in |= kSide;
    if (features::KeyHeld(VK_ESCAPE)) in |= kBack;
    for (int j = 0; j < std::min(*reinterpret_cast<int*>(0x754BE8), 8); ++j) {
        const uint32_t b = features::ReadJoystick(j);
        if (b & (1u << 13 | 1u << 15 | 1u << 17 | 1u << 19 | 1u << 2 | 1u << 6 | 1u << 7)) in |= kSide;
        if (b & (1u << 1)) in |= kBack;
    }
    return in;
}
void __fastcall Setup(void*, void*) { g_all = false, g_held = ~0u; }
int __fastcall Update(void*, void*) {
    const uint32_t held = Held(), in = held & ~g_held;
    g_held = held;
    if (in & kSide || (click::Pressed() && click::Arrow())) g_all = !g_all;
    if (in & kBack) reinterpret_cast<void(__cdecl*)(uint32_t)>(kSetState)(1);
    return 0;
}
void __fastcall DrawScreen(void*, void*) {
    const auto* r = *reinterpret_cast<const uint8_t* const*>(0x63C924);
    const float w = static_cast<float>(*reinterpret_cast<const int*>(r + 0x40688)), h = static_cast<float>(*reinterpret_cast<const int*>(r + 0x4068C));
    void *font = overlay::MenuFont(), *large = *reinterpret_cast<void**>(0x60EDB8);
    if (!font || !large) return;
    const float wide = std::min(w * 0.84f, h * 1.25f), edge = std::max(2.0f, h / 480.0f), left = (w - wide) / 2 - h * 0.03f, all = wide + h * 0.06f;
    const float frame[1][4] = {{left - edge, h * 0.08f - edge, all + edge * 2, h * 0.83f + edge * 2}}, panel[1][4] = {{left, h * 0.08f, all, h * 0.83f}};
    overlay::FillRects(frame, 1, 0xFFC8A040), overlay::FillRects(panel, 1, 0xFF12161A);
    overlay::DrawLabel(large, "STATISTICS", static_cast<int>((w - overlay::TextWidth(large, "STATISTICS")) / 2), static_cast<int>(h * 0.15f), 0xFFE8C060);
    const char* page = g_all ? "<  ALL MISSIONS  >" : "<  LAST MISSION  >";
    const int x = static_cast<int>((w - overlay::TextWidth(font, page)) / 2), y = static_cast<int>(h * 0.21f);
    overlay::DrawLabel(font, page, x, y, 0xFFFFD040);
    click::Note(font, page, x, y);
    stats::Draw(g_all, (w - wide) / 2, h * 0.235f, wide, h * 0.57f);
    const char* keys = "LEFT / RIGHT: PAGE     ESC / B: BACK";
    overlay::DrawLabel(font, keys, static_cast<int>((w - overlay::TextWidth(font, keys)) / 2), static_cast<int>(h * 0.865f), 0xFFC8C8C8);
}
uint32_t __fastcall NoPrompt(void*, void*) { return 0; }
void Build() {
    reinterpret_cast<void(__thiscall*)(void*)>(kOptCtor)(g_screen);
    memcpy(g_vtable, reinterpret_cast<void*>(kOptVtable), sizeof g_vtable);
    At<void**>(g_screen, 0) = g_vtable;
    g_vtable[1] = reinterpret_cast<void*>(&Create), g_vtable[3] = reinterpret_cast<void*>(&Setup), g_vtable[4] = reinterpret_cast<void*>(&Update);
    g_vtable[5] = reinterpret_cast<void*>(&DrawScreen), g_vtable[6] = reinterpret_cast<void*>(kMainMenuEnter);
    g_vtable[13] = g_vtable[17] = reinterpret_cast<void*>(&NoPrompt);
    g_built = Create(g_screen, nullptr);
    dslog::Write(g_built ? "Statistics: screen built" : "[fail] Statistics: screen not built");
}
}  // namespace

void* stats::Screen() { return g_built ? g_screen : nullptr; }
const char* stats::Text(uint32_t hash) { return hash == kItemText ? "STATISTICS" : nullptr; }
void stats::OnFrame() {
    static bool tried = false;
    if (!tried && *reinterpret_cast<void**>(kMainMenuScreen)) tried = true, Load(), Build();
    const ULONGLONG now = GetTickCount64();
    if (!InMission()) {
        g_clock = 0;
        if (g_dirty) Save();
        return;
    }
    static int skip = 0;
    if (++skip % 15 == 0) Load(), Read();
    if (g_clock && !g_new) {
        g_part += std::min<ULONGLONG>(now - g_clock, 1000);
        const uint32_t s = static_cast<uint32_t>(g_part / 1000);
        g_part %= 1000, g_saved.mission.seconds += s, g_saved.all.seconds += s;
    }
    g_clock = now;
    if (now - g_savedAt > (features::ProbeTest() ? 10000u : 60000u)) g_dirty = true, Save();
}
void stats::Apply() {
    dslog::Write(patch::HookCall(kWonCall, reinterpret_cast<const void*>(&Won), kWon) ? "[ok]   Statistics" : "[fail] Statistics: missions won aren't counted");
}
