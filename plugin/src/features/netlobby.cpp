// Main menu ONLINE CO-OP: one player hosts and picks the mission, the other types the host's address. Direct from PC to
// PC (UDP, port 41700 at the host) - the same home network, a forwarded port, or a VPN tool such as Tailscale. Nothing is
// opened before HOST A GAME or JOIN A GAME is chosen. Or through Steam (steam.cpp): the host invites a friend who is online,
// and accepting the invite leads right here - no address, no port.
//
// The two talk in small packets (Lobby): the joining PC says hello four times a second, the host answers with the mission
// it has picked. Both must have the same version of the mod and the same mods, checked by a checksum of the files; the
// mission is sent as its number in the campaign list. START: the host sends it until the other PC answers or its game's
// packets arrive (netlink.cpp takes over there).
//
// The screen (state 0x47, main menu item 0x403) is an Options sub-screen object with a copied vtable, like modsmenu.cpp's.
#ifdef DS_CLEANTEST   // (CMakeLists.txt)
#undef DS_DIST
#endif
#include "features/netlink.h"

#include <iphlpapi.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

#include "source_id.h"
#include "core/log.h"
#include "core/patch.h"
#include "features/click.h"
#include "features/features.h"
#include "features/overlay.h"
#include "features/steam.h"

extern "C" BOOLEAN NTAPI SystemFunction036(PVOID, ULONG);   // RtlGenRandom

namespace {
constexpr uint32_t kSetState = 0x47EF20, kBackPressed = 0x478380, kListSelected = 0x4E5D80;
constexpr uint32_t kAlloc = 0x4B83D0, kListCtor = 0x4E5B10, kListReserve = 0x4E56C0, kListAddToPool = 0x4E58C0;
constexpr uint32_t kItemCtor = 0x4E4F90, kItemSet = 0x4E4FB0, kDrawPanel = 0x456EB0, kDrawTitle = 0x456F40;
constexpr uint32_t kLargeFont = 0x60EDB8, kHudSheet = 0x60EE18, kMainMenuScreen = 0x617A00, kMainMenuEnter = 0x4153B0;
constexpr uint32_t kOptCtor = 0x409B90, kOptVtable = 0x5D8510, kOptSetup = 0x409C90, kOptItemDrawCb = 0x409E90;
constexpr uint32_t kFrontEndState = 0x617C18, kCampaign = 0x60EDC0, kNextLevel = 0x5E7028, kDifficulty = 0x63C9E0;
constexpr uint32_t kState = 0x47, kStateMainMenu = 1;
constexpr int kVtableEntries = 21, kRows = 7, kPort = 41700;
constexpr uint16_t kItemRow0 = 0x870;
constexpr char kKey[] = "SOFTWARE\\Pivotal Games\\Conflict Desert Storm\\Enhancements";
enum : uint32_t { kTextItem = 0xC0120001, kTextTitle, kTextRow0 = 0xC0120010 };

enum class Page { Choose, Host, Join };
Page g_page = Page::Choose;
uint8_t g_screen[0x20];
void* g_vtable[kVtableEntries];
bool g_built = false, g_refill = false, g_startNow = false;
bool g_local = false, g_startWhenHere = false;   // TEST ON THIS PC (localtest.cpp)
int TestPort() { const char* p = testenv("DS_TESTPORT"); return p ? atoi(p) : 41760; }
int g_distance = 0;                   // round trip to imitate there, ms
constexpr int kDistances[] = {0, 40, 80, 160};

std::vector<features::CampaignLevel> g_levels;
int g_mission = 0, g_difficulty = 1, g_port = kPort;   // (g_port: test runs only change it)
std::string g_address, g_ownAddresses;   // typed on the join page; this PC's, shown on the host page
char g_status[128] = "";
std::vector<steam::Friend> g_friends; // to invite
uint64_t g_friend = 0, g_invited = 0, g_steamLobby = 0;   // the one shown; the lobby this PC was invited to
DWORD g_joinAt = 0;
// The host page's rows.
enum Row { Mission, Difficulty, Team, Who, Distance, Invite, Address, Go, NoRow };
Row RowAt(int i) {
    static constexpr Row kHere[] = {Mission, Difficulty, Team, Distance, Go}, kOnline[] = {Mission, Difficulty, Team, Who, Invite, Address, Go};
    return g_local ? (i >= 0 && i < 5 ? kHere[i] : NoRow) : i >= 0 && i < 7 ? kOnline[i] : NoRow;
}

template <class T>
T& At(void* base, uint32_t offset) { return *reinterpret_cast<T*>(static_cast<uint8_t*>(base) + offset); }
template <class T>
T& Global(uint32_t at) { return *reinterpret_cast<T*>(at); }
void SetState(uint32_t s) { reinterpret_cast<void(__cdecl*)(uint32_t)>(kSetState)(s); }
void Say(const char* text) {
    if (strcmp(g_status, text)) dslog::Write("Online co-op: %s", text);
    snprintf(g_status, sizeof g_status, "%s", text);
}

// ---- the lobby's packets ----
constexpr uint32_t kMagic = 0x4C434431;
constexpr uint32_t kVersion = 25;   // the release, 0.21 (2.14 = 214): each one only plays with itself; clean and debug versions of one do. build_release.sh checks it
enum Kind : uint8_t { Hello = 1, Welcome, Refuse, Start, Started, Bye };
enum Reason : uint8_t { Full = 1, OtherVersion, OtherMods };
#pragma pack(push, 1)
struct Lobby {
    uint32_t magic, version;
    uint8_t kind, reason, difficulty, delay;   // reason: why refused; else the distance to imitate, ms (TEST ON THIS PC)
    uint32_t mission, clock;     // clock: the host's, sent back in the next hello, plus the time it lay there - how long the way there and back takes
    uint64_t guest, session;     // random numbers: which joining PC, which game
    uint64_t mods;
    net::Look look, hostLook;    // mouse settings: the sender's; in Start both players'
    uint16_t tank[8];            // the sender's tank settings
    uint8_t team, hostPlays;     // the host's choices; he plays player 1 (0) or 2 (1)
    char kits[4][features::kKitText];   // the sender's last uniforms and kits; in Start all four as they will be
    net::Rules rules;            // in Start: the host's, with both players' tank settings
};
#pragma pack(pop)

uint64_t g_guest = 0, g_session = 0, g_mods = 0;
uint32_t g_clock = 0, g_clockAt = 0;   // the host's clock, and when it came in
sockaddr_in g_from{};
bool g_linked = false, g_starting = false;
DWORD g_heardAt = 0, g_sentAt = 0, g_startAt = 0;
double g_roundTrip = 0;
net::Look g_guestLook{};
uint16_t g_guestTank[8] = {};
int g_delay = 4;
int g_team = 0;                       // 0 SAS, 1 US Delta Force
bool g_swap = false;                  // the host is player 2, the one who joins player 1
int HostPlayer() { return g_swap && !g_local && !features::LocalTest() ? 1 : 0; }   // 0 or 1: only who is who in the game
char g_guestKits[4][features::kKitText] = {}, g_kits[4][features::kKitText] = {};
// Every soldier as his player had him last: Bradley and Connors are the player 1's, Foley and Jones player 2's.
void MergeKits() {
    features::OwnKits(g_kits);
    for (int role = 0; role < 4; ++role)
        if (role % 2 != HostPlayer()) memcpy(g_kits[role], g_guestKits[role], sizeof g_kits[role]);
}

uint64_t Random() {
    uint64_t v = 0;
    SystemFunction036(&v, sizeof v);
    return v ? v : 1;
}
bool Test() { static const bool on = testenv("DS_LOBBY") != nullptr && features::LocalTest() != 2; return on; }
bool Same(const sockaddr_in& a, const sockaddr_in& b) { return a.sin_addr.s_addr == b.sin_addr.s_addr && a.sin_port == b.sin_port; }
void SendTo(const sockaddr_in& to, Kind kind, Reason reason = Reason(0)) {
    if (net::sock == INVALID_SOCKET) return;
    Lobby p{};
    p.magic = kMagic, p.version = kVersion, p.kind = kind, p.reason = reason;
    p.difficulty = static_cast<uint8_t>(g_difficulty), p.delay = static_cast<uint8_t>(g_delay), p.mission = g_mission;
    p.clock = g_page == Page::Host ? GetTickCount() : g_clock ? g_clock + (GetTickCount() - g_clockAt) : 0;
    p.guest = g_guest, p.session = g_session, p.mods = g_mods, p.look = net::OwnLook();
    if (kind != Refuse) p.reason = static_cast<uint8_t>(g_distance);
    int tank[8];
    features::TankPercents(0, tank);
    for (int i = 0; i < 8; ++i) p.tank[i] = static_cast<uint16_t>(tank[i]);
    p.team = static_cast<uint8_t>(g_team), p.hostPlays = static_cast<uint8_t>(HostPlayer());
    if (kind == Hello) features::OwnKits(p.kits);
    if (kind == Start) {
        MergeKits(), memcpy(p.kits, g_kits, sizeof p.kits);
        p.hostLook = net::OwnLook(), p.look = g_guestLook, p.rules = net::OwnRules();
        memcpy(p.rules.tank[HostPlayer()], p.tank, sizeof p.tank), memcpy(p.rules.tank[1 - HostPlayer()], g_guestTank, sizeof g_guestTank);
    }
    net::Put(to, &p, sizeof p);
}
// (from another PC: only sensible values)
bool SaneLook(const net::Look& l) {
    float x, y;
    memcpy(&x, &l.v[0], 4), memcpy(&y, &l.v[1], 4);
    return std::isfinite(x) && std::isfinite(y) && std::fabs(x) < 1000 && std::fabs(y) < 1000 && l.v[2] <= 1 && l.v[3] <= 1;
}

// Checksum of the source this DLL was made from (CMakeLists.txt) and of every file of the mods in use.
uint64_t Checksum() {
    uint64_t h = 14695981039346656037ull;
    auto add = [&](const void* p, size_t n) {
        for (size_t i = 0; i < n; ++i) h = (h ^ static_cast<const uint8_t*>(p)[i]) * 1099511628211ull;
    };
    auto file = [&](const std::filesystem::path& path, std::string name) {
        for (char& c : name) c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
        add(name.c_str(), name.size() + 1);
        FILE* f = _wfopen(path.c_str(), L"rb");
        if (!f) return;
        static uint8_t buffer[65536];
        for (size_t n; (n = fread(buffer, 1, sizeof buffer, f)) > 0;) add(buffer, n);
        fclose(f);
    };
    wchar_t exe[MAX_PATH] = L"";
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    add(DS_SOURCE_ID, sizeof DS_SOURCE_ID);
    std::vector<std::string> mods = features::LoadedMods();
    for (std::string& m : mods)
        for (char& c : m) c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
    std::sort(mods.begin(), mods.end());
    for (const std::string& mod : mods) {
        const auto root = std::filesystem::path(exe).parent_path() / "Mods" / mod;
        std::vector<std::pair<std::string, std::filesystem::path>> files;
        std::error_code e;
        for (std::filesystem::recursive_directory_iterator i(root, e), end; !e && i != end; i.increment(e)) {
            std::error_code e2;
            if (!i->is_regular_file(e2)) continue;
            const auto u8 = i->path().lexically_relative(root).generic_u8string();
            files.emplace_back(mod + "/" + std::string(u8.begin(), u8.end()), i->path());
        }
        std::sort(files.begin(), files.end());
        for (const auto& f : files) file(f.second, f.first);
    }
    return h;
}

// This PC's IPv4 addresses, for the other player to type.
std::string OwnAddresses() {
    ULONG size = 32768;
    std::vector<uint8_t> buffer(size);
    auto* a = reinterpret_cast<IP_ADAPTER_ADDRESSES*>(buffer.data());
    constexpr ULONG flags = GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER | GAA_FLAG_INCLUDE_GATEWAYS;
    ULONG r = GetAdaptersAddresses(AF_INET, flags, nullptr, a, &size);
    if (r == ERROR_BUFFER_OVERFLOW) {
        buffer.resize(size);
        a = reinterpret_cast<IP_ADAPTER_ADDRESSES*>(buffer.data());
        r = GetAdaptersAddresses(AF_INET, flags, nullptr, a, &size);
    }
    if (r != NO_ERROR) return "?";
    std::string lan, vpn;   // with a gateway: the home network; without one: VPN tools (and virtual machines' networks)
    for (; a; a = a->Next) {
        if (a->OperStatus != IfOperStatusUp || a->IfType == IF_TYPE_SOFTWARE_LOOPBACK) continue;
        for (auto* u = a->FirstUnicastAddress; u; u = u->Next) {
            char text[32] = "";
            inet_ntop(AF_INET, &reinterpret_cast<sockaddr_in*>(u->Address.lpSockaddr)->sin_addr, text, sizeof text);
            if (strncmp(text, "169.254.", 8) == 0) continue;
            std::string& list = a->FirstGatewayAddress ? lan : vpn;
            if (list.empty()) list = text;
        }
    }
    if (lan.empty()) return vpn.empty() ? "NO NETWORK" : vpn;
    return vpn.empty() ? lan : lan + " / " + vpn;
}

void LoadAddress() {
    char v[64] = "";
    DWORD size = sizeof v;
    if (RegGetValueA(HKEY_LOCAL_MACHINE, kKey, "OnlineAddress", RRF_RT_REG_SZ, nullptr, v, &size) == ERROR_SUCCESS) g_address = v;
}
void SaveAddress() {
    HKEY key;
    if (Test() || features::LocalTest() == 2 || RegCreateKeyExA(HKEY_LOCAL_MACHINE, kKey, 0, nullptr, 0, KEY_SET_VALUE, nullptr, &key, nullptr) != ERROR_SUCCESS) return;
    RegSetValueExA(key, "OnlineAddress", 0, REG_SZ, reinterpret_cast<const BYTE*>(g_address.c_str()), static_cast<DWORD>(g_address.size() + 1));
    RegCloseKey(key);
}

// ---- hosting and joining ----
void Leave() {
    if (g_linked || (g_page == Page::Join && g_guest)) SendTo(net::peer, Bye), SendTo(net::peer, Bye);
    net::CloseSocket();
    g_linked = g_starting = false, g_guest = 0;
}

void Host() {
    g_levels = features::CampaignLevels();
    g_mission = std::clamp(g_mission, 0, std::max(0, static_cast<int>(g_levels.size()) - 1));
    g_mods = Checksum(), g_ownAddresses = OwnAddresses();
    g_page = Page::Host, g_session = Random(), g_guest = 0, g_linked = g_starting = false;
    if (g_levels.empty()) return Say("NO CAMPAIGN MOD IS SWITCHED ON (MAIN MENU, MODS)");
    if (!net::OpenSocket(g_local ? TestPort() : g_port, g_local || Test())) return Say("PORT 41700 IS IN USE - IS ANOTHER COPY OF THE GAME HOSTING?");
    if (!g_local) steam::Host();
    Say("WAITING FOR THE OTHER PLAYER ...");
}

// The friends change while the screen is open; the one chosen stays.
void ShowFriends(int step) {
    static DWORD at = 0;
    if (step || g_friends.empty() || GetTickCount() - at > 2000) at = GetTickCount(), g_friends = steam::Friends();
    if (g_friends.empty()) { g_friend = 0; return; }
    int i = 0;
    const int n = static_cast<int>(g_friends.size());
    while (i < n && g_friends[i].id != g_friend) ++i;
    g_friend = g_friends[i == n ? 0 : (i + step + n) % n].id;
}
void InviteFriend() {
    if (!steam::Start()) return Say(steam::WhyNot());
    if (!steam::CanInvite()) return steam::Host(), Say("STEAM ISN'T READY YET - TRY AGAIN IN A MOMENT");
    for (const auto& f : g_friends)
        if (f.id == g_friend) {
            const std::string text = steam::Invite(f.id) ? "INVITED " + f.name + " - WAITING ..." : "STEAM COULDN'T SEND THE INVITE";
            g_invited = f.id;
            return Say(text.c_str());
        }
    Say("NONE OF YOUR STEAM FRIENDS IS ONLINE");
}

void Greet() {
    g_levels = features::CampaignLevels();
    g_mods = Checksum(), g_guest = Random(), g_session = 0, g_clock = 0;
    g_heardAt = GetTickCount(), g_sentAt = 0;
    Say("CONNECTING ...");
}
void Connect() {
    Leave(), g_steamLobby = 0;
    std::string name = g_address;
    int port = kPort;
    if (const size_t colon = name.find(':'); colon != std::string::npos) port = atoi(name.c_str() + colon + 1), name.resize(colon);
    if (name.empty() || port < 1 || port > 65535) return Say("TYPE THE HOST'S ADDRESS FIRST");
    if (!net::OpenSocket(0, Test() || features::LocalTest() == 2)) return Say("THE NETWORK CAN'T BE USED");
    addrinfo want{}, *found = nullptr;
    want.ai_family = AF_INET, want.ai_socktype = SOCK_DGRAM;
    if (getaddrinfo(name.c_str(), nullptr, &want, &found) || !found) {
        net::CloseSocket();
        return Say("THERE IS NO SUCH ADDRESS");
    }
    net::peer = *reinterpret_cast<sockaddr_in*>(found->ai_addr);
    net::peer.sin_port = htons(static_cast<u_short>(port));
    freeaddrinfo(found);
    SaveAddress();
    Greet();
}
// An invite was accepted: into the host's lobby, then the same way as with an address.
void ConnectSteam(uint64_t lobby) {
    Leave();
    if (!net::OpenSocket(0, true)) return Say("THE NETWORK CAN'T BE USED");
    g_steamLobby = lobby;
    steam::Join(lobby), g_joinAt = GetTickCount();
    Say("JOINING THROUGH STEAM ...");
}

void StartLevel(int me, const net::Look& host, const net::Look& guest, const net::Rules* rules = nullptr) {
    const int first = HostPlayer(), mine = me ? 1 - first : first;
    const net::Look looks[2] = {first ? guest : host, first ? host : guest};
    if (!rules) MergeKits();
    net::SetLine(features::LocalTest() ? g_distance : 0);
    net::Begin(mine, g_delay, g_session, looks);
    net::Rules own;
    if (!rules) {   // the host: his own, and the other player's tank settings
        own = net::OwnRules();
        uint16_t tank[8];
        memcpy(tank, own.tank[0], sizeof tank);
        memcpy(own.tank[first], tank, sizeof tank), memcpy(own.tank[1 - first], g_guestTank, sizeof g_guestTank);
    }
    net::UseRules(rules ? rules : &own, mine, !rules);
    features::UseKits(g_kits, g_team);
    if (features::LocalTest()) net::notice = me ? "THIS IS PLAYER 2 - F10: BACK TO PLAYER 1" : "THIS IS PLAYER 1 - F10: GO TO PLAYER 2", net::noticeAt = GetTickCount64() + 20000;   // (the level loads first)
    strcpy_s(Global<char*>(kNextLevel), 256, g_levels[g_mission].file.c_str());
    Global<int>(0x606424) = 0;   // not a loaded game
    Global<int>(0x60EE14) = 1;   // started from a list, not from the mission before (0x459622)
    reinterpret_cast<void(__thiscall*)(void*, int)>(0x4F0060)(Global<void*>(kDifficulty), g_difficulty);
    // (as the difficulty screen does: uniform, new campaign, start - coop.cpp's DifficultyPicked)
    reinterpret_cast<void(__cdecl*)(int)>(0x40A320)(g_team);
    void* campaign = Global<void*>(kCampaign);
    reinterpret_cast<void(__thiscall*)(void*)>(0x4576C0)(campaign);
    reinterpret_cast<void(__thiscall*)(void*)>(0x457750)(campaign);
    reinterpret_cast<void(__cdecl*)(int)>(0x4475B0)(1);
    g_linked = g_starting = false, g_startNow = true;
    dslog::Write("Online co-op: %s, difficulty %d", g_levels[g_mission].file.c_str(), g_difficulty);
}

void PressStart() {
    if (!g_linked || g_starting) return;
    // One way takes half the round trip; a little more for uneven lines.
    if (g_local) g_roundTrip += g_distance;
    g_delay = std::clamp(static_cast<int>(std::ceil(g_roundTrip / 2 / (1000.0 / 60))) + 1, 2, 8);   // to begin with (netlink.cpp Adapt)
    if (const char* d = testenv("DS_NETDELAY")) g_delay = atoi(d);
    g_starting = true, g_startAt = GetTickCount(), g_sentAt = 0;
    dslog::Write("Online co-op: round trip %.0f ms, %d frames of delay", g_roundTrip, g_delay);
    Say("STARTING ...");
}

void HostPacket(const Lobby& p, const DWORD now) {
    if (p.kind == Hello) {
        if (p.version != kVersion) {
            if (!g_linked) Say("SOMEBODY WITH ANOTHER VERSION OF THE MOD TRIED TO JOIN");
            return SendTo(g_from, Refuse, OtherVersion);
        }
        if (p.mods != g_mods) {
            if (!g_linked) Say("SOMEBODY WITH OTHER MODS OR ANOTHER VERSION TRIED TO JOIN");
            return SendTo(g_from, Refuse, OtherMods);
        }
        if (g_linked && p.guest != g_guest) return SendTo(g_from, Refuse, Full);
        if (g_starting || !SaneLook(p.look)) return;
        if (!g_linked) g_roundTrip = 0, Say("THE OTHER PLAYER IS HERE - START WHEN YOU ARE READY");
        g_linked = true, g_guest = p.guest, net::peer = g_from, g_guestLook = p.look, g_heardAt = now;
        memcpy(g_guestKits, p.kits, sizeof g_guestKits);
        for (auto& k : g_guestKits) k[features::kKitText - 1] = 0;
        if (!g_starting) memcpy(g_guestTank, p.tank, sizeof g_guestTank);
        if (p.clock && now - p.clock < 5000) g_roundTrip = std::min<double>(g_roundTrip > 0 ? g_roundTrip : 1e9, std::max<DWORD>(now - p.clock, 1));   // the shortest: a paused window makes the others long
        return SendTo(net::peer, Welcome);
    }
    if (!g_linked || p.guest != g_guest || p.session != g_session || !Same(g_from, net::peer)) return;
    if (p.kind == Bye) {
        g_linked = g_starting = false;
        Say("THE OTHER PLAYER LEFT - WAITING ...");
    } else if (p.kind == Started && g_starting) {
        StartLevel(0, net::OwnLook(), g_guestLook);
    }
}

void JoinPacket(const Lobby& p, const DWORD now) {
    if (!Same(g_from, net::peer) || p.guest != g_guest || !g_guest) return;
    if (p.kind == Refuse) {
        net::CloseSocket();
        g_linked = false, g_guest = 0;
        return Say(p.reason == Full ? "THAT GAME IS FULL"
                   : p.reason == OtherMods ? "YOU TWO DON'T HAVE THE SAME MODS AND VERSION - INSTALL THE SAME PACKAGE"
                                           : "THE HOST HAS ANOTHER VERSION OF THE MOD - YOU BOTH NEED THE SAME ONE");
    }
    if (p.version != kVersion) return;
    if (p.kind == Bye) {
        if (p.session != g_session) return;
        net::CloseSocket();
        g_linked = false, g_guest = 0;
        return Say("THE HOST CLOSED THE GAME");
    }
    if ((p.kind != Welcome && p.kind != Start) || p.mission >= g_levels.size() || p.difficulty > 2) return;
    if (p.kind == Start && p.session != g_session) return;
    g_session = p.session, g_mission = static_cast<int>(p.mission), g_difficulty = p.difficulty, g_clock = p.clock, g_clockAt = now;
    g_linked = true, g_heardAt = now;
    if (features::LocalTest() == 2) g_distance = p.reason;
    if (p.kind == Start && p.delay >= 1 && p.delay <= 30 && SaneLook(p.hostLook) && SaneLook(p.look)) {
        g_delay = p.delay, g_team = p.team == 1, g_swap = p.hostPlays == 1, memcpy(g_kits, p.kits, sizeof g_kits);
        for (int i = 0; i < 5; ++i) SendTo(net::peer, Started);   // if all of them get lost, the game's packets tell
        return StartLevel(1, p.hostLook, p.look, &p.rules);
    }
    char text[128];
    snprintf(text, sizeof text, "CONNECTED: %s - YOU ARE PLAYER %d - WAITING FOR THE HOST TO START", g_levels[g_mission].title.c_str(), p.hostPlays == 1 ? 1 : 2);
    Say(text);
}

void Talk() {
    if (net::sock == INVALID_SOCKET || g_page == Page::Choose) return;
    if (g_page == Page::Join && !g_guest && g_steamLobby) {
        const auto state = steam::State();
        if (state == steam::Joining::Done) net::peer = steam::HostOfLobby(), Greet();
        if (state == steam::Joining::Yes && GetTickCount() - g_joinAt > 20000) return net::CloseSocket(), Say("STEAM DOESN'T ANSWER - ASK FOR A NEW INVITE");
        if (state == steam::Joining::Failed) net::CloseSocket(), Say("THAT GAME IS OVER OR FULL - ASK FOR A NEW INVITE");
        return;
    }
    const DWORD now = GetTickCount();
    for (int k = 0; k < 64 && net::sock != INVALID_SOCKET && !g_startNow; ++k) {
        uint8_t buffer[2048];
        const int n = net::Get(buffer, sizeof buffer, g_from);
        if (n == SOCKET_ERROR && WSAGetLastError() == WSAECONNRESET) continue;   // nobody there (yet)
        if (n <= 0) break;
        if (g_page == Page::Host && g_starting && Same(g_from, net::peer) && net::IsGamePacket(buffer, n, g_session)) {
            StartLevel(0, net::OwnLook(), g_guestLook);
            break;
        }
        Lobby p;
        if (n != sizeof p) continue;
        memcpy(&p, buffer, sizeof p);
        if (p.magic != kMagic) continue;
        if (g_page == Page::Host) HostPacket(p, now);
        else JoinPacket(p, now);
    }
    if (g_startNow || net::sock == INVALID_SOCKET) return;
    if (g_page == Page::Host) {
        if (g_starting && now - g_sentAt >= 50) g_sentAt = now, SendTo(net::peer, Start);
        if (g_starting ? now - g_startAt > 8000 : g_linked && now - g_heardAt > 5000) {
            g_linked = g_starting = false;
            Say("THE OTHER PLAYER IS GONE - WAITING ...");
        }
    } else if (g_guest) {
        if (now - g_sentAt >= 250) g_sentAt = now, SendTo(net::peer, Hello);
        if (now - g_heardAt > (g_linked ? 5000u : g_steamLobby ? 25000u : 10000u)) {
            const bool was = g_linked;
            Leave();
            Say(was ? "THE HOST NO LONGER ANSWERS" : g_steamLobby ? "NO ANSWER - ASK FOR A NEW INVITE" : "NO ANSWER - IS THE HOST'S SCREEN OPEN, AND UDP PORT 41700?");
        }
    }
}

// ---- the screen ----
void* ItemAt(void* list, int i) { return At<void**>(list, 0x2C)[i]; }
void SetItem(void* item, uint16_t id, uint32_t hash) {
    using Fn = void(__thiscall*)(void*, int, uint32_t, int, int, int, int, uint32_t, int);
    reinterpret_cast<Fn>(kItemSet)(item, id, hash, 0, 0x24, 0, 0, kOptItemDrawCb, 0);
}

bool __fastcall Create(void* screen, void*) {
    using Alloc = void*(__cdecl*)(uint32_t, uint32_t);
    void* list = reinterpret_cast<Alloc>(kAlloc)(0xA4, 0x1E);
    if (!list) return false;
    reinterpret_cast<void*(__thiscall*)(void*, void*, void*, int)>(kListCtor)(list, Global<void*>(kLargeFont), Global<void*>(kHudSheet), 1);
    At<void*>(screen, 8) = list;
    if (!reinterpret_cast<int(__thiscall*)(void*, int)>(kListReserve)(list, kRows)) return false;
    for (int i = 0; i < kRows; ++i) {
        void* item = reinterpret_cast<Alloc>(kAlloc)(0x24, 0x1E);
        if (item) reinterpret_cast<void*(__thiscall*)(void*)>(kItemCtor)(item);
        reinterpret_cast<void(__thiscall*)(void*, void*)>(kListAddToPool)(list, item);
    }
    return true;
}

// TEST ON THIS PC (localtest.cpp) is for whoever works on the mod: in the clean version only with the start option +testcoop.
bool TestShown() {
    static const bool shown = !kClean || wcsstr(GetCommandLineW(), L"+testcoop") != nullptr;
    return shown;
}

void Fill(void* screen) {
    reinterpret_cast<void(__thiscall*)(void*)>(kOptSetup)(screen);
    void* list = At<void*>(screen, 8);
    const int rows = g_page == Page::Host ? (g_local ? 5 : 7) : g_page == Page::Choose && TestShown() ? 3 : 2;
    for (int i = 0; i < rows; ++i) SetItem(ItemAt(list, i), static_cast<uint16_t>(kItemRow0 + i), kTextRow0 + i);
    for (int i = 2; i < rows; ++i)
        reinterpret_cast<void(__thiscall*)(void*, void*)>((*reinterpret_cast<void***>(list))[1])(list, ItemAt(list, i));
    At<int16_t>(list, 0x40) = static_cast<int16_t>(At<int16_t>(list, 0x40) + (rows - 2) * At<int16_t>(list, 0x38));
    At<int16_t>(list, 0x42) = static_cast<int16_t>(rows);
    using Layout = void(__thiscall*)(void*, uint32_t, int, int, int);
    reinterpret_cast<Layout>((*reinterpret_cast<void***>(screen))[20])(screen, kTextTitle, 0, 0, 0x7FFF);
}

void __fastcall Setup(void* screen, void*) {
    g_page = Page::Choose, g_status[0] = 0, g_startNow = g_local = g_startWhenHere = false;
    if (!net::Active()) features::LocalTestEnd();
    if (g_address.empty()) LoadAddress();
    Fill(screen);
}

bool Edge(int vk) {   // pressed since the last frame
    static bool was[256];
    const bool now = features::GameFocused() && features::KeyHeld(vk), pressed = now && !was[vk];
    was[vk] = now;
    return pressed;
}
bool Allowed(char c) { return isalnum(static_cast<unsigned char>(c)) || c == '.' || c == '-' || c == ':'; }

void Paste() {
    if (!OpenClipboard(nullptr)) return;
    if (HANDLE h = GetClipboardData(CF_TEXT))
        if (const char* t = static_cast<const char*>(GlobalLock(h))) {
            std::string s;
            for (; *t && s.size() < 48; ++t)
                if (Allowed(*t)) s += *t;
            if (!s.empty()) g_address = s;
            GlobalUnlock(h);
        }
    CloseClipboard();
}
void Copy(const std::string& text) {
    HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, text.size() + 1);
    if (!h) return;
    memcpy(GlobalLock(h), text.c_str(), text.size() + 1);
    GlobalUnlock(h);
    if (OpenClipboard(nullptr)) {
        EmptyClipboard();
        if (SetClipboardData(CF_TEXT, h)) h = nullptr;
        CloseClipboard();
    }
    if (h) GlobalFree(h);
}

// Returns whether the address changed. Every key is looked at each frame, so that none counts as new later.
void Type() {
    const std::string before = g_address;
    const bool control = features::KeyHeld(VK_CONTROL), shift = features::KeyHeld(VK_SHIFT);
    auto add = [&](char c) { if (g_address.size() < 48) g_address += c; };
    for (int vk = '0'; vk <= 'Z'; ++vk) {
        if (vk > '9' && vk < 'A') continue;
        if (!Edge(vk)) continue;
        if (control) { if (vk == 'V') Paste(); }
        else if (!shift || vk > '9') add(static_cast<char>(tolower(vk)));
    }
    for (int i = 0; i < 10; ++i)
        if (Edge(VK_NUMPAD0 + i)) add(static_cast<char>('0' + i));
    const bool dot = Edge(VK_OEM_PERIOD), dot2 = Edge(VK_DECIMAL), colon = Edge(VK_OEM_1), minus = Edge(VK_OEM_MINUS);
    if (dot || dot2) add('.');
    if (minus) add('-');
    if (colon && shift) add(':');
    if (Edge(VK_BACK) && !g_address.empty()) g_address.pop_back();
    if (g_address != before && g_guest) Leave(), Say("");
}

// Both players on this PC: the second window joins by itself.
void TestHere() {
    g_local = true, g_startWhenHere = false;
    Host();
    if (net::sock == INVALID_SOCKET) return;
    if (const char* wrong = features::LocalTestStart(TestPort())) return Say(wrong);
    Say("PLAYER 2'S WINDOW IS STARTING - CHOOSE THE MISSION MEANWHILE");
}
// Player 2's window goes to the menu and joins; it tries again until the host's screen is there, and ends when that goes.
void JoinHere() {
    static DWORD at = 0;            // since when this state
    static uint32_t before = 0;
    static bool joined = false;
    const uint32_t state = Global<uint32_t>(kFrontEndState);
    if (net::Active() || !g_built) return;
    if (state != before) before = state, at = GetTickCount();
    const DWORD here = GetTickCount() - at;
    if (state == kStateMainMenu && here > 1000) {           // (the game sets its first state more than once)
        SetState(kState), joined = false;
    } else if (state == kState && !joined && here > 500) {  // (the screen sets itself up first)
        char address[32];
        snprintf(address, sizeof address, "127.0.0.1:%d", features::LocalTestPort());
        g_page = Page::Join, g_address = address, joined = true;
        Connect(), Fill(g_screen);
    } else if (state == kState && joined && !g_startNow && net::sock == INVALID_SOCKET) {
        TerminateProcess(GetCurrentProcess(), 0);           // refused, no answer, or the host closed the game
    }
}

// Steam is asked from the first main menu on: an invite may come at any time, or have started the game.
void SteamInvites() {
    static uint64_t lobby = 0;
    static uint32_t before = 0;
    static DWORD at = 0;
    static bool told = false;
    const uint32_t state = Global<uint32_t>(kFrontEndState);
    if (state != before) before = state, at = GetTickCount();
    static bool started = false;
    if (state == kStateMainMenu && !started) started = true, steam::Start();
    steam::Frame();
    if (const uint64_t l = steam::Accepted()) lobby = l, told = false;
    static std::string join = [] {   // started with "+join <address>": straight to that host
        const wchar_t* c = wcsstr(GetCommandLineW(), L"+join ");
        std::string s;
        for (c = c ? c + 6 : L""; *c > ' ' && *c < 127 && *c != '"' && s.size() < 60; ++c) s += static_cast<char>(*c);
        return s;
    }();
    if ((!lobby && join.empty()) || !g_built) return;
    if (net::Active() || (state != kStateMainMenu && state != kState && state != features::kStateMultiplayer)) {
        if (!told && state != 0) told = true, net::notice = "STEAM INVITE: GO TO THE MAIN MENU TO JOIN", net::noticeAt = GetTickCount64();
        return;
    }
    if (GetTickCount() - at < 700) return;                  // (the menus set themselves up first)
    if (state != kState) return SetState(kState);
    if (g_local || g_startNow || g_starting) return;
    if (!lobby) {
        dslog::Write("Online co-op: joining %s (start option)", join.c_str());
        g_page = Page::Join, g_address = join, join.clear(), Connect();
        return Fill(g_screen);
    }
    const uint64_t l = lobby;
    lobby = 0, g_page = Page::Join;
    ConnectSteam(l), Fill(g_screen);
}

int __fastcall Update(void* screen, void*) {
    void* list = At<void*>(screen, 8);
    const Page page = g_page;
    int row = reinterpret_cast<short(__thiscall*)(void*)>(kListSelected)(list) - kItemRow0;
    bool left = Edge(VK_LEFT), right = Edge(VK_RIGHT);
    static uint32_t was = ~0u;   // every pad's D-pad and left stick
    uint32_t pad = 0;
    for (int j = 0, n = std::min(*reinterpret_cast<int*>(0x754BE8), 8); features::GameFocused() && j < n; ++j) pad |= features::ReadJoystick(j);
    if (pad & ~was & (1u << 15 | 1u << 19)) left = true;
    if (pad & ~was & (1u << 13 | 1u << 17)) right = true;
    was = pad;
    if (page == Page::Host) {
        if (const int arrow = click::Arrow()) (arrow < 0 ? left : right) = true, row = -1;   // clicked beside the value: like the key
        if (Edge('A')) left = true;
        if (Edge('D')) right = true;
    }
    const int at = At<int16_t>(list, 0x28);
    if (page == Page::Choose) {
        if (uint32_t v = 0; row != 1 && !Test() && keep::Get("OnlineDifficulty", v) && v < 3) g_difficulty = static_cast<int>(v);
        if (uint32_t v = 0; row != 1 && keep::Get("OnlineTeam", v) && v < 2) g_team = static_cast<int>(v);
        if (uint32_t v = 0; row != 1 && keep::Get("OnlineHostIsPlayer2", v)) g_swap = v == 1;   // (a joined game had its host's)
        if (row == 0) Host();
        if (row == 1) g_page = Page::Join, Say("");
        if (row == 2 && TestShown()) TestHere();
    } else if (page == Page::Host && !g_starting) {
        const int n = static_cast<int>(g_levels.size());
        const int step = (left ? -1 : 0) + (right ? 1 : 0);
        const Row picked = RowAt(row), on = RowAt(at);
        if (n && (row == 0 || (step && at == 0))) g_mission = (g_mission + (row == 0 ? 1 : step) + n) % n;
        if (row == 1 || (step && at == 1)) g_difficulty = (g_difficulty + (row == 1 ? 1 : step) + 3) % 3, keep::Set("OnlineDifficulty", static_cast<uint32_t>(g_difficulty));
        if (picked == Team || (step && on == Team)) g_team = 1 - g_team, keep::Set("OnlineTeam", static_cast<uint32_t>(g_team));
        if (picked == Who || (step && on == Who)) g_swap = !g_swap, keep::Set("OnlineHostIsPlayer2", g_swap);
        if (!g_local) ShowFriends(on == Invite ? step : 0);
        if (picked == Invite) InviteFriend();
        if (picked == Distance || (step && on == Distance)) {
            int d = 0;
            while (kDistances[d] != g_distance) ++d;
            g_distance = kDistances[(d + (picked == Distance ? 1 : step) + 4) % 4];
        } else if (picked == Address) Copy(g_ownAddresses.substr(0, g_ownAddresses.find(' '))), Say("ADDRESS COPIED");
        if (picked == Go) {
            if (g_linked) PressStart();
            else if (g_local) {
                if (features::LocalTestOtherRuns()) g_startWhenHere = true, Say("STARTS AS SOON AS PLAYER 2'S WINDOW IS READY ...");
                else TestHere();
            }
            else if (net::sock == INVALID_SOCKET) Host();
            else Say("NOBODY HAS JOINED YET");
        }
    } else if (page == Page::Join) {
        if (!g_steamLobby) Type();
        if (row >= 0 && !g_linked && !(g_steamLobby && net::sock != INVALID_SOCKET)) g_steamLobby ? ConnectSteam(g_steamLobby) : Connect();
    }
    Talk();
    if (g_local && g_startWhenHere && g_linked) g_startWhenHere = false, PressStart();
    if (g_startNow) {
        g_startNow = false;
        return 3;   // the game's "start the level"
    }
    if (reinterpret_cast<int(__cdecl*)(int)>(kBackPressed)(0) && !features::KeyHeld(VK_BACK)) {
        if (g_page == Page::Choose) SetState(features::kStateMultiplayer);
        else {
            Leave(), g_page = Page::Choose, g_steamLobby = 0, Say("");
            if (g_local) g_local = g_startWhenHere = false, features::LocalTestEnd();
        }
    }
    if (g_page != page) Fill(screen);
    return 0;
}

void __fastcall Draw(void* screen, void*) {
    reinterpret_cast<void(__thiscall*)(void*, int, int)>(kDrawPanel)(screen, 6, 0);
    reinterpret_cast<void(__thiscall*)(void*, uint32_t, int)>(kDrawTitle)(screen, kTextTitle, 1);
    void* list = At<void*>(screen, 8);
    reinterpret_cast<void(__thiscall*)(void*)>((*reinterpret_cast<void***>(list))[2])(list);
    const auto* r = Global<const uint8_t*>(0x63C924);
    void* font = overlay::MenuFont();
    if (!r || !font) return;
    const int W = *reinterpret_cast<const int*>(r + 0x40688), H = *reinterpret_cast<const int*>(r + 0x4068C);
    const char* help = g_page == Page::Choose ? "ONE PLAYER HOSTS AND INVITES THE OTHER THROUGH STEAM - NOTHING ELSE TO SET UP"
                       : g_local ? "TWO WINDOWS ON THIS PC: F10 GOES FROM ONE PLAYER TO THE OTHER"
                       : g_page == Page::Join && g_steamLobby ? "THE HOST CHOOSES THE MISSION AND STARTS"
                       : g_page == Page::Join ? "INVITED THROUGH STEAM? JUST ACCEPT THERE. OR TYPE THE HOST'S ADDRESS OR PRESS CTRL+V, THEN CONNECT"
                                              : "INVITE: CHOOSE A STEAM FRIEND WITH LEFT AND RIGHT, THEN ENTER. THE ADDRESS IS ONLY NEEDED WITHOUT STEAM";
    const int line = overlay::TextWidth(font, "M") * 2, step = line * 4 / 5;
    const int more = static_cast<int>(overlay::Wrap(font, help, W * 0.96f).size() + (g_status[0] ? overlay::Wrap(font, g_status, W * 0.96f).size() : 1)) - 2;   // lines more than the two: upwards
    int y = static_cast<int>(H * 0.84f) - std::max(0, more) * step;
    y += (overlay::DrawCentred(font, help, W, y, step, 0xFFC8C8C8) - 1) * step + line;
    if (g_status[0]) overlay::DrawCentred(font, g_status, W, y, step, 0xFFE0D878);
}

void Build() {
    reinterpret_cast<void(__thiscall*)(void*)>(kOptCtor)(g_screen);
    memcpy(g_vtable, reinterpret_cast<void*>(kOptVtable), sizeof g_vtable);
    At<void**>(g_screen, 0) = g_vtable;
    g_vtable[6] = reinterpret_cast<void*>(kMainMenuEnter);
    g_vtable[1] = reinterpret_cast<void*>(&Create);
    g_vtable[3] = reinterpret_cast<void*>(&Setup);
    g_vtable[4] = reinterpret_cast<void*>(&Update);
    g_vtable[5] = reinterpret_cast<void*>(&Draw);
    g_built = Create(g_screen, nullptr);
    dslog::Write(g_built ? "Online co-op: screen built" : "[fail] Online co-op: screen not built");
}

// ---- while playing: messages, and Esc ----

void Panel(const char* text, float top, bool right = false) {
    void* font = Global<void*>(kLargeFont);
    const auto* r = Global<const uint8_t*>(0x63C924);
    if (!font || !r) return;
    const int w = *reinterpret_cast<const int*>(r + 0x40688), h = *reinterpret_cast<const int*>(r + 0x4068C);
    const std::vector<std::string> lines = overlay::Wrap(font, text, w - h * 0.10f);
    int tw = 0;
    for (const std::string& l : lines) tw = std::max(tw, overlay::TextWidth(font, l.c_str()));
    const float more = static_cast<float>(lines.size() - 1) * h * 0.05f;
    const float box[1][4] = {{right ? w - tw - h * 0.10f : (w - tw - h * 0.06f) / 2, h * top, tw + h * 0.06f, h * 0.075f + more}};
    overlay::FillRects(box, 1, 0xC0000000);
    float y = h * (top + 0.05f);
    for (const std::string& l : lines) overlay::DrawLabel(font, l.c_str(), static_cast<int>(right ? box[0][0] + h * 0.03f : (w - overlay::TextWidth(font, l.c_str())) / 2), static_cast<int>(y), 0xFFE0D878), y += h * 0.05f;
}
// The game draws nothing while it waits for the other PC (a Deck loads a level 20 s, a PC 2 s): without this it looks frozen.
bool g_black = false;
void DrawWaiting() {
    const auto* r = Global<const uint8_t*>(0x63C924);
    if (!r) return;
    const float w = static_cast<float>(*reinterpret_cast<const int*>(r + 0x40688)), h = static_cast<float>(*reinterpret_cast<const int*>(r + 0x4068C));
    if (g_black) {
        const float all[1][4] = {{0, 0, w, h}};
        overlay::FillRects(all, 1, 0xFF000000);
    }
    Panel(g_black ? "WAITING FOR THE OTHER PLAYER TO LOAD" : "WAITING FOR THE OTHER PLAYER", 0.42f);
    Panel("ESC: PLAY ON ALONE", 0.56f);
    const float s = h * 0.012f;   // something that moves
    const int on = static_cast<int>(GetTickCount64() / 250 % 5);
    for (int i = 0; i < 5; ++i) {
        const float dot[1][4] = {{w / 2 + (i - 2) * s * 2.5f - s / 2, h * 0.525f, s, s}};
        overlay::FillRects(dot, 1, i == on ? 0xFFE0D878 : 0xFF403C24);
    }
}
void LateDraw() {
    static const char* shown = nullptr;
    const bool show = net::notice && static_cast<LONGLONG>(GetTickCount64() - net::noticeAt) < 8000;
    if (const char* now = show ? net::notice : nullptr; now != shown) dslog::Write("Message: %s", now ? now : "(gone)"), shown = now;
    if (const char* vote = features::FilmVote()) Panel(vote, 0.89f, true);
    if (show) Panel(net::notice, 0.12f);
    else net::notice = nullptr;
}

}   // (namespace)
void net::Waiting(double ms, bool black) {
    static double last = 0;
    if (ms < (black ? 300 : 1000)) { last = 0; return; }
    if (last && ms - last < 60) return;
    if (!last || ms < last) dslog::Write("Net: waiting for the other player (%s)", black ? "loading" : "playing");
    last = ms, g_black = black;
    static bool told = false;
    if (!features::StillPicture(&DrawWaiting) && !told) told = true, dslog::Write("Net: the waiting message can't be drawn now");
}
namespace {
// Hidden test copies: DS_LOBBY = "host,mission number,difficulty" or "join,address" goes through the screen by itself.
void RunTest() {
    static int step = 0, wait = 0;
    static const DWORD begun = GetTickCount(), idle = testenv("DS_IDLE") ? atoi(testenv("DS_IDLE")) : 0;   // that long in the menu first
    if (step == 0 && GetTickCount() - begun < idle) return;
    if ((step < 0 && !testenv("DS_LOBBYTWICE")) || !g_built || Global<uint32_t>(kFrontEndState) == 0 || ++wait < 60) return;
    const char* v = testenv("DS_LOBBY");
    const uint32_t state = Global<uint32_t>(kFrontEndState);
    if (static int screen = 0; sscanf(v, "screen,%x", &screen) == 1) {   // tests: only shows that screen
        if (step == 0 && state == kStateMainMenu) SetState(screen), step = 1;
        return;
    }
    if (int secs = 0, n = 0; sscanf(v, "tour,%d%n", &secs, &n) == 1) {   // "tour,<seconds>,47,40,...": one screen after the other
        static const char* at = v + n;
        static DWORD since = 0;
        if (*at != ',' || GetTickCount() - since < static_cast<DWORD>(secs) * 1000) return;
        char* end = nullptr;
        SetState(strtoul(at + 1, &end, 16)), dslog::Write("Test: screen %.*s", static_cast<int>(end - at - 1), at + 1);
        at = end, since = GetTickCount(), wait = 60;
        return;
    }
    if (!strcmp(v, "menu") || (step == 1 && !strcmp(v, "choose"))) return;
    if (step == 0 && state == kStateMainMenu) {
        if (const char* t = testenv("DS_TEAM")) g_team = atoi(t) & 1, g_swap = atoi(t) & 2;   // 1 = US, 2 = the host is player 2
        if (const char* c = testenv("DS_CHEATS")) features::SetCheatBits(atoi(c));
        SetState(kState), step = 1, wait = 0;
    } else if (step == 1 && state == kState) {
        if (sscanf(v, "host,%d,%d,%d", &g_mission, &g_difficulty, &g_port) >= 2) Host();
        else if (sscanf(v, "here,%d,%d,%d", &g_mission, &g_difficulty, &g_distance) == 3) TestHere(), g_startWhenHere = features::LocalTestOtherRuns();
        else if (strncmp(v, "join,", 5) == 0) g_page = Page::Join, g_address = v + 5, Connect();
        Fill(g_screen);
        step = 2, wait = 0;
    } else if (static bool sent = false; step == 2 && g_page == Page::Host && !g_linked && !sent && testenv("DS_STEAM") && !strcmp(testenv("DS_STEAM"), "invite") && steam::CanInvite() && g_friend) {
        sent = true, InviteFriend(), dslog::Write("Test: %s", g_status);   // (only ever with the stand-in for Steam)
    } else if (step == 2 && g_page == Page::Host && !g_local && g_linked && wait > 240) {
        PressStart(), step = -1;
    }
    static const bool twice = testenv("DS_LOBBYTWICE") != nullptr;   // a second game in the same window
    static bool played = false;
    played |= net::Playing();
    if (twice && played && state == kStateMainMenu && !net::Active()) step = 0, wait = 0, played = false;
}
int g_frames = 0;   // game frames (loading screens draw more often)
// DS_LOBBYDO = "frame:what,frame:what": things a player might do, counted from the last loaded level's first frame.
void RunActions() {
    static const char* const list = testenv("DS_LOBBYDO");
    static int frame = 0, done = 0;
    static uint32_t state = 0;
    static char level[256] = "";
    static bool began = false;
    began |= net::Started() || !testenv("DS_LOBBY");
    static int last = 0, released = 0, key = 0;
    if (released && g_frames >= released) PostMessageA(Global<HWND>(0x606A60), WM_KEYUP, key == 1 ? VK_ESCAPE : key == 0x150 ? VK_DOWN : VK_RETURN, 0xC0000001 | key << 16), released = 0;
    if (!list || !list[0] || !began || last == g_frames || Global<uint8_t>(0x60EC8C)) return;
    last = g_frames;
    const char* now = reinterpret_cast<const char*>(0x606880);
    if (const uint32_t s = Global<uint32_t>(kFrontEndState); s != state) {
        dslog::Write("Test: state %X, level %s, frame %d", s, now, frame);
        state = s;
    }
    static uint32_t epoch = 0;
    if (strcmp(level, now) || epoch != features::NetEpoch()) strcpy_s(level, now), epoch = features::NetEpoch(), frame = 0;
    ++frame;
    const char* at = list;
    for (int i = 0; i < done && at; ++i) at = strchr(at, ','), at = at ? at + 1 : nullptr;
    int when = 0;
    char what[32] = "";
    if (!at || sscanf(at, "%d:%31[^,]", &when, what) != 2 || frame < when) return;
    ++done, frame = 0;
    dslog::Write("Test: %s", what);
    static std::string file = g_mission < static_cast<int>(g_levels.size()) ? g_levels[g_mission].file : "";
    auto load = [](const char* name) {
        file = name;
        strcpy_s(Global<char*>(kNextLevel), 256, name);
        const bool menu = _strnicmp(name, "frontend", 8) == 0;   // (as the game's own QUIT does, 0x480B0A and 0x40FCE5)
        if (menu || Global<uint32_t>(kFrontEndState) == kStateMainMenu) {
            reinterpret_cast<void(__cdecl*)(int)>(0x40A320)(0);
            reinterpret_cast<void(__thiscall*)(void*)>(0x4576C0)(Global<void*>(kCampaign));
            reinterpret_cast<void(__cdecl*)(int)>(0x4475B0)(1);
        }
        reinterpret_cast<void(__thiscall*)(void*)>(0x457840)(Global<void*>(kCampaign));   // the old objectives, as the game's own restart does
        Global<uint8_t>(0x60EC8C) = 1;
        SetState(menu ? 1 : 0xE);
    };
    if (!strcmp(what, "enter") && state == 0x13) {   // MISSION SUCCESSFUL: never on SAVE GAME, the saves are the PC user's own
        void* screen = reinterpret_cast<void*(__cdecl*)(uint32_t)>(0x480930)(state);
        void* rows = screen ? At<void*>(screen, 8) : nullptr;
        if (!rows || At<int16_t>(rows, 0x28) != 1) return dslog::Write("Test: not on CONTINUE");
    }
    if (what[0] == 'k' && isxdigit(static_cast<uint8_t>(what[1]))) {   // "k3F": the key with this scan code
        key = strtoul(what + 1, nullptr, 16);
        dslog::Write("Test: key %X", key);
        PostMessageA(Global<HWND>(0x606A60), WM_KEYDOWN, MapVirtualKeyA(key, MAPVK_VSC_TO_VK), key << 16 | 1), released = g_frames + 5;
    } else if (!strcmp(what, "down")) {
        key = 0x150;
        PostMessageA(Global<HWND>(0x606A60), WM_KEYDOWN, VK_DOWN, 0x1500001), released = g_frames + 5;
    } else if (!strcmp(what, "enter") || !strcmp(what, "esc")) {
        key = what[1] == 'n' ? 0x1C : 1;
        PostMessageA(Global<HWND>(0x606A60), WM_KEYDOWN, key == 1 ? VK_ESCAPE : VK_RETURN, key << 16 | 1), released = g_frames + 5;
    } else if (!strcmp(what, "leave")) net::GoAlone("YOU LEFT - ESC OPENS THE MENU AGAIN", true);
    else if (!strcmp(what, "menu")) load("FrontEnd.dll");
    else if (!strcmp(what, "again")) load(std::string(file).c_str());
    else if (!strcmp(what, "crash")) TerminateProcess(GetCurrentProcess(), 1);
    else if (!strcmp(what, "complete")) reinterpret_cast<void(__cdecl*)()>(0x444DC0)();
    else if (!strncmp(what, "failed", 6)) SetState(0x11);
    else load(what);
}
}  // namespace

void net::SayGoodbye() {
    for (int i = 0; i < 4; ++i) SendTo(peer, Bye);
}
void net::OnLobbyPacket(const void* data, int size) {
    Lobby p;
    if (size != sizeof p) return;
    memcpy(&p, data, sizeof p);
    if (p.magic == kMagic && p.kind == Bye && p.session == g_session && p.guest == g_guest)
        GoAlone("THE OTHER PLAYER LEFT - YOU PLAY ON ALONE", false);
}

void* features::OnlineScreen() { return g_built ? g_screen : nullptr; }
features::Online features::OnlineNow() {
    static ULONGLONG at = 0;
    static std::string name;   // (asking Steam goes through the whole list of friends)
    Online o;
    o.open = net::Active() || g_page != Page::Choose || g_linked;
    if (!o.open) return at = 0, o;
    o.playing = net::Playing(), o.alone = o.playing && net::Alone();
    o.me = net::Active() ? NetMe() : g_page == Page::Join, o.here = !o.alone && (net::Active() || g_linked);
    o.ping = net::Active() ? net::Ping() : g_linked && g_roundTrip > 0 ? g_roundTrip : -1.0;
    o.delay = net::Active() ? net::Delay() : 0;
    const bool through = steam::Is(net::Active() ? net::peer : g_from);
    if (o.here) o.way = through ? steam::Relayed() ? "Steam relay" : "Steam, direct" : "direct";
    if (!at || GetTickCount64() - at > 3000) at = GetTickCount64(), name = o.here && through ? steam::HostName() : "";
    o.name = name;
    return o;
}
uint32_t features::OnlineItemText() { return kTextItem; }
const char* features::OnlineText(uint32_t hash) {
    if (hash == kTextItem) return "ONLINE CO-OP";
    if (hash == kTextTitle) return g_local ? "TEST ON THIS PC" : g_page == Page::Host ? "HOST A GAME" : g_page == Page::Join ? "JOIN A GAME" : "ONLINE CO-OP";
    if (hash < kTextRow0 || hash >= kTextRow0 + kRows) return nullptr;
    static char rows[kRows][128];
    static const char* const kDifficulties[] = {"EASY", "NORMAL", "HARD"};
    const int i = static_cast<int>(hash - kTextRow0);
    char* out = rows[i];
    if (g_page == Page::Choose) return i == 0 ? "HOST A GAME" : i == 1 ? "JOIN A GAME" : "TEST ON THIS PC";
    if (g_page == Page::Join) {
        if (g_steamLobby && i == 0) {
            snprintf(out, sizeof rows[i], "THROUGH STEAM:  %s", steam::HostName().c_str());
            return out;
        }
        if (i == 1) return g_guest && !g_linked ? "CONNECTING ..." : g_linked ? "CONNECTED" : "CONNECT";
        snprintf(out, sizeof rows[i], "ADDRESS:  %s%s", g_address.c_str(), GetTickCount() / 500 % 2 ? "_" : " ");
        return out;
    }
    if (i == 0) snprintf(out, sizeof rows[i], "MISSION:  < %s >", g_levels.empty() ? "NONE" : g_levels[g_mission].title.c_str());
    if (i == 1) snprintf(out, sizeof rows[i], "DIFFICULTY:  < %s >", kDifficulties[g_difficulty]);
    const Row row = RowAt(i);
    if (row == Team) snprintf(out, sizeof rows[i], "TEAM:  < %s >", g_team ? "US DELTA FORCE" : "SAS");
    if (row == Who) snprintf(out, sizeof rows[i], "YOU ARE:  < PLAYER %s >", g_swap ? "2 - FOLEY, JONES" : "1 - BRADLEY, CONNORS");
    if (row == Invite) {
        const char* name = nullptr;
        bool here = false;
        for (const auto& f : g_friends)
            if (f.id == g_friend) name = f.name.c_str(), here = f.here;
        if (name) snprintf(out, sizeof rows[i], "INVITE:  < %s%s >", name, g_friend == g_invited ? " - INVITED" : here ? " - IN THIS GAME" : "");
        else snprintf(out, sizeof rows[i], "INVITE:  %s", steam::CanInvite() ? "NO STEAM FRIEND IS ONLINE" : "THROUGH STEAM");
    }
    if (row == Distance) snprintf(out, sizeof rows[i], g_distance ? "PRETEND DISTANCE:  < %d MS >" : "PRETEND DISTANCE:  < NONE >", g_distance);
    if (row == Address) snprintf(out, sizeof rows[i], "YOUR ADDRESS:  %s", g_ownAddresses.c_str());
    if (row == Go) return "START THE GAME";
    return out;
}

void features::OnFrameOnline() {
    static bool tried = false;
    if (!tried && Global<void*>(kMainMenuScreen)) {
        tried = true;
        Build();
        overlay::AddLateDraw(&LateDraw);
#ifndef DS_DIST
        if (Test()) overlay::AddLateDraw(&RunActions);   // at the end of a frame, when the game itself does such things
#endif
    }
    if (features::LocalTest() == 2) JoinHere();
    else SteamInvites();
#ifndef DS_DIST
    ++g_frames;
    if (Test()) RunTest();
#endif
}
