// Main menu ONLINE CO-OP: one player hosts and picks the mission, the other types the host's address. Direct from PC to
// PC (UDP, port 41700 at the host) - the same home network, a forwarded port, or a VPN tool such as Tailscale. Nothing is
// opened before HOST A GAME or JOIN A GAME is chosen. Or through Steam (steam.cpp): the host invites a friend who is online,
// and accepting the invite leads right here - no address, no port.
//
// Up to three can join; everybody talks to the host alone (netlink.cpp).
// They talk in small packets (Lobby): the joining PC says hello four times a second, the host answers with the mission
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
#include "features/translate.h"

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
std::string g_address;
std::vector<std::string> g_ownAddresses;
size_t g_addressIndex = 0;
std::string g_name;                   // typed; empty: the one Steam has
char g_status[128] = "";
std::vector<steam::Friend> g_friends; // to invite
uint64_t g_friend = 0, g_steamLobby = 0;   // the one shown; the lobby this PC was invited to
std::vector<uint64_t> g_invited;
DWORD g_joinAt = 0;
bool g_linked = false, g_starting = false;
// The screen's rows. The host sees the players, and behind two of the rows the settings and who plays which soldier; a guest the
// players as well, once he is in.
enum Row { Mission, Difficulty, Team, Later, Soldier0, Soldier1, Soldier2, Soldier3, Distance, Invite, Address, Name, Go, Settings, Player0, Player1, Player2, Player3, Game, Ready, Remove, Back, NoRow };
enum class Sub { Players, Settings, Soldiers } g_sub = Sub::Players;
uint64_t g_about = 0;                 // the guest whose row the host opened; 0 = his own
const Row* Rows() {
    static constexpr Row kNone[] = {NoRow}, kHere[] = {Mission, Difficulty, Team, Distance, Go, NoRow}, kHost[] = {Player0, Player1, Player2, Player3, Settings, Invite, Go, NoRow},
                         kSettings[] = {Mission, Difficulty, Team, Later, Address, Name, Back, NoRow}, kWho[] = {Soldier0, Soldier1, Soldier2, Soldier3, Back, NoRow},
                         kWhoGuest[] = {Soldier0, Soldier1, Soldier2, Soldier3, Remove, Back, NoRow}, kJoin[] = {Address, Name, Go, NoRow},
                         kGuest[] = {Player0, Player1, Player2, Player3, Game, Ready, NoRow};
    if (g_page == Page::Choose) return kNone;
    if (g_page == Page::Join) return g_linked ? kGuest : kJoin;
    return g_local ? kHere : g_sub == Sub::Settings ? kSettings : g_sub == Sub::Players ? kHost : g_about ? kWhoGuest : kWho;
}
const Row* g_filled = nullptr;        // what the list on the screen was made from
Row RowAt(int i) {
    const Row* rows = Rows();
    for (int k = 0; k <= i; ++k)
        if (rows[k] == NoRow || k == i) return rows[k];
    return NoRow;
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
constexpr uint32_t kMagic = 0x4C344431;   // the four-player test's own: the main mod's packets are not even looked at
constexpr uint32_t kVersion = 303;  // 0.3.3: 10000 * major + 100 * minor + patch; each one only plays with itself; clean and debug versions of one do
enum Kind : uint8_t { Hello = 1, Welcome, Refuse, Start, Started, Bye };
enum Reason : uint8_t { Full = 1, OtherVersion, OtherMods, Removed, Closed };
#pragma pack(push, 1)
enum Way : uint8_t { Nobody, IsHost, BySteam, ByAddress };
struct Person { char name[net::kNameText]; uint8_t way, ready; uint16_t ping; };   // a row of the lobby
struct Lobby {
    uint32_t magic, version;
    uint8_t kind, reason, difficulty, delay;   // reason: why refused; else the distance to imitate, ms (TEST ON THIS PC)
    uint32_t mission, clock;     // clock: the host's, sent back in the next hello, plus the time it lay there - how long the way there and back takes
    uint64_t guest, session;     // random numbers: which joining PC, which game
    uint64_t mods;
    net::Look look, looks[net::kMaxPlayers];   // mouse settings: the sender's; in Start every player's
    uint16_t tank[8];            // the sender's tank settings
    uint8_t team, owner[4];      // the host's choices; owner: which player each soldier is (Bradley, Foley, Connors, Jones)
    uint8_t players, you;        // the host's: how many there are, which of them the receiver is (from 0)
    uint8_t seats, running;      // how many the level is set up for; the game runs already: 1 a level, 2 between two
    char name[net::kNameText];   // the sender's
    uint8_t ready;
    Person people[net::kMaxPlayers];   // the host's: who is there
    char kits[4][features::kKitText];   // the sender's last uniforms and kits; in Start all four as they will be
    net::Rules rules;            // in Start: the host's, with every player's tank settings
};
#pragma pack(pop)

bool g_later = true;                   // the host's choice: free seats can be taken while the game runs
uint64_t g_guest = 0, g_session = 0, g_mods = 0;   // g_guest: this PC's own number, when it joins
struct Guest {                         // the host's: who has joined, in that order
    uint64_t id;
    sockaddr_in at;
    bool started;                      // has answered Start
    DWORD heardAt;
    double roundTrip;
    net::Look look;
    uint16_t tank[8];
    char kits[4][features::kKitText];
    char name[net::kNameText];
    bool ready;
};
std::vector<Guest> g_guests;
std::vector<uint64_t> g_removed;       // the host's: those he sent away, by their number, and by account
std::vector<uint32_t> g_removedAccounts;
Person g_people[net::kMaxPlayers] = {};   // a guest's: what the host says
uint8_t g_theirOwners[4] = {};
int g_you = 0, g_there = 0;
bool g_ready = false;
size_t MostGuests();
uint32_t g_clock = 0, g_clockAt = 0;   // the host's clock, and when it came in
sockaddr_in g_from{};
DWORD g_heardAt = 0, g_sentAt = 0, g_startAt = 0;
double g_roundTrip = 0;                // the longest
int g_delay = 4;
int g_team = 0;                       // 0 SAS, 1 US Delta Force
int PlayerOfGuest(size_t i) { return static_cast<int>(i) + 1; }   // the host is player 1, the others in the order they came
char g_kits[4][features::kKitText] = {};
size_t MostGuests() { return g_local ? 1 : net::kMaxPlayers - 1; }
// Who plays which soldier (Bradley, Foley, Connors, Jones): the host's choice, one for each number of players. To begin with as the
// game does it (FUN_00436f70): with three, Foley and Jones are player 1's.
constexpr const char* kSoldiers[4] = {"BRADLEY", "FOLEY", "CONNORS", "JONES"};
constexpr uint8_t kGameOwners[3][4] = {{0, 1, 0, 1}, {1, 0, 2, 0}, {0, 1, 2, 3}};
uint8_t g_owners[3][4] = {{0, 1, 0, 1}, {1, 0, 2, 0}, {0, 1, 2, 3}};   // [players - 2][soldier]
int PlayersNow() { return std::max(2, static_cast<int>(g_guests.size()) + 1); }
const uint8_t* Owners(int players) {
    static constexpr uint8_t kAlone[4] = {};
    if (players < 2) return kAlone;
    return g_local || features::LocalTest() ? kGameOwners[players - 2] : g_owners[players - 2];
}
// Everybody has somebody; two players share Bradley and Foley, the only ones there in the first missions.
bool GoodOwners(const uint8_t* owner, int players) {
    int has = 0;
    for (int r = 0; r < 4; ++r) {
        if (owner[r] >= players) return false;
        has |= 1 << owner[r];
    }
    return has == (1 << players) - 1 && (players > 2 || owner[0] != owner[1]);
}
void KeepOwners(int players) {
    char name[] = "OnlineSoldiers2";
    name[sizeof name - 2] = static_cast<char>('0' + players);
    uint32_t v = 0;
    for (int r = 0; r < 4; ++r) v |= g_owners[players - 2][r] << r * 2;
    keep::Set(name, v);
}
void LoadOwners() {
    for (int players = 2; players <= 4; ++players) {
        char name[] = "OnlineSoldiers2";
        name[sizeof name - 2] = static_cast<char>('0' + players);
        uint32_t v = 0;
        if (!keep::Get(name, v)) continue;
        uint8_t owner[4];
        for (int r = 0; r < 4; ++r) owner[r] = v >> r * 2 & 3;
        if (GoodOwners(owner, players)) memcpy(g_owners[players - 2], owner, 4);
    }
}
// Gives a soldier to another player. Whoever would be left with none gets one of that player's for him.
void GiveTo(int soldier, int player) {
    const int players = PlayersNow();
    uint8_t* owner = g_owners[players - 2];
    const uint8_t from = owner[soldier];
    if (from == player) return;
    int back = -1;
    if (players == 2 && soldier < 2) back = 1 - soldier;
    else if (std::count(owner, owner + 4, from) == 1)
        for (int r = 3; r >= 0; --r)
            if (owner[r] == player) back = r;
    owner[soldier] = static_cast<uint8_t>(player);
    if (back >= 0) owner[back] = from;
    KeepOwners(players);
}
// Every soldier as his player had him last.
void MergeKits() {
    features::OwnKits(g_kits);
    const int players = static_cast<int>(g_guests.size()) + 1;
    for (int role = 0; role < 4; ++role)
        for (size_t i = 0; i < g_guests.size(); ++i)
            if (Owners(players)[role] == PlayerOfGuest(i)) memcpy(g_kits[role], g_guests[i].kits[role], sizeof g_kits[role]);
}
net::Rules SessionRules() {   // the host's own, with every player's tank settings
    net::Rules r = net::OwnRules();
    for (int p = 1; p < net::kMaxPlayers; ++p) memcpy(r.tank[p], r.tank[0], sizeof r.tank[0]);   // (a free seat: as the host has it)
    for (size_t i = 0; i < g_guests.size(); ++i) memcpy(r.tank[PlayerOfGuest(i)], g_guests[i].tank, sizeof g_guests[i].tank);
    return r;
}
void SessionLooks(net::Look (&looks)[net::kMaxPlayers]) {
    for (auto& l : looks) l = net::OwnLook();
    for (size_t i = 0; i < g_guests.size(); ++i) looks[PlayerOfGuest(i)] = g_guests[i].look;
}
bool ForTwoOnly();
bool Later4() { return g_later && !g_local && !features::LocalTest(); }
int Seats() { return !Later4() ? static_cast<int>(g_guests.size()) + 1 : ForTwoOnly() ? 2 : net::kMaxPlayers; }

uint64_t Random() {
    uint64_t v = 0;
    SystemFunction036(&v, sizeof v);
    return v ? v : 1;
}
bool Test() { static const bool on = testenv("DS_LOBBY") != nullptr && features::LocalTest() != 2; return on; }
bool Same(const sockaddr_in& a, const sockaddr_in& b) { return a.sin_addr.s_addr == b.sin_addr.s_addr && a.sin_port == b.sin_port; }
// Names: the menu's letters, whatever comes in.
void SafeName(char (&to)[net::kNameText], const char* from, size_t most) {
    size_t n = 0;
    for (size_t i = 0; i < most && from[i] && n < sizeof to - 1; ++i)
        if (from[i] >= ' ' && from[i] < 127) to[n++] = static_cast<char>(toupper(static_cast<unsigned char>(from[i])));
        else to[n++] = '?';
    while (n && to[n - 1] == ' ') --n;
    memset(to + n, 0, sizeof to - n);
}
void OwnName(char (&to)[net::kNameText]) {
    const std::string name = g_name.empty() && !g_local ? steam::OwnName() : g_name;
    SafeName(to, name.c_str(), name.size());
}
void People(Person (&all)[net::kMaxPlayers]) {   // the host's list
    memset(all, 0, sizeof all);
    OwnName(all[0].name), all[0].way = IsHost, all[0].ready = 1;
    for (size_t i = 0; i < g_guests.size() && i < net::kMaxPlayers - 1; ++i) {
        const Guest& g = g_guests[i];
        if (!g.id) continue;
        Person& p = all[PlayerOfGuest(i)];
        memcpy(p.name, g.name, sizeof p.name);
        p.way = steam::Is(g.at) ? BySteam : ByAddress, p.ready = g.ready, p.ping = static_cast<uint16_t>(std::min(g.roundTrip, 9999.0));
    }
}
std::string NameOnRow(int player) {   // "" = nobody there
    Person all[net::kMaxPlayers];
    if (g_page == Page::Host) People(all);
    else memcpy(all, g_people, sizeof all);
    if (player < 0 || player >= net::kMaxPlayers || all[player].way == Nobody) return "";
    return all[player].name[0] ? all[player].name : "PLAYER " + std::to_string(player + 1);
}

// To a guest (the host), or to the host (guest = -1). Refuse goes to somebody who isn't one, back to where his packet came from.
void SendTo(int guest, Kind kind) {
    if (net::sock == INVALID_SOCKET || guest >= static_cast<int>(g_guests.size()) || (guest >= 0 && !g_guests[guest].id)) return;
    const DWORD now = GetTickCount();
    Lobby p{};
    p.magic = kMagic, p.version = kVersion, p.kind = kind, p.reason = static_cast<uint8_t>(g_distance);
    p.difficulty = static_cast<uint8_t>(g_difficulty), p.delay = static_cast<uint8_t>(g_delay), p.mission = g_mission;
    p.clock = guest >= 0 ? now : g_clock ? g_clock + (now - g_clockAt) : 0;
    p.guest = guest >= 0 ? g_guests[guest].id : g_guest, p.session = g_session, p.mods = g_mods, p.look = net::OwnLook();
    int tank[8];
    features::TankPercents(0, tank);
    for (int i = 0; i < 8; ++i) p.tank[i] = static_cast<uint16_t>(tank[i]);
    p.team = static_cast<uint8_t>(g_team), memcpy(p.owner, Owners(PlayersNow()), sizeof p.owner);
    if (guest >= 0) p.players = static_cast<uint8_t>(g_guests.size() + 1), p.you = static_cast<uint8_t>(PlayerOfGuest(guest)), People(p.people);
    OwnName(p.name), p.ready = g_ready;
    if (kind == Hello) features::OwnKits(p.kits);
    if (kind == Start) {
        MergeKits(), memcpy(p.kits, g_kits, sizeof p.kits);
        SessionLooks(p.looks), p.rules = SessionRules(), p.seats = static_cast<uint8_t>(Seats());
    }
    net::Put(guest >= 0 ? g_guests[guest].at : net::peer, &p, sizeof p);
}
void RefuseHim(Reason reason, uint64_t id, const sockaddr_in& at = g_from) {
    Lobby p{};
    p.magic = kMagic, p.version = kVersion, p.kind = Refuse, p.reason = reason, p.guest = id, p.session = g_session;
    net::Put(at, &p, sizeof p);
}
void SayToAll(Kind kind, int times) {   // the host: to every guest; a guest: to the host
    for (int k = 0; k < times; ++k) {
        if (g_guest) SendTo(-1, kind);
        for (int i = 0; i < static_cast<int>(g_guests.size()); ++i) SendTo(i, kind);
    }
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
std::vector<std::string> OwnAddresses() {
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
    if (r != NO_ERROR) return {};
    std::vector<std::string> addresses;
    for (; a; a = a->Next) {
        if (a->OperStatus != IfOperStatusUp || a->IfType == IF_TYPE_SOFTWARE_LOOPBACK) continue;
        for (auto* u = a->FirstUnicastAddress; u; u = u->Next) {
            char text[32] = "";
            if (!inet_ntop(AF_INET, &reinterpret_cast<sockaddr_in*>(u->Address.lpSockaddr)->sin_addr, text, sizeof text)) continue;
            if (strncmp(text, "169.254.", 8) == 0) continue;
            if (std::find(addresses.begin(), addresses.end(), text) == addresses.end()) addresses.emplace_back(text);
        }
    }
    return addresses;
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
void LoadName() {
    char v[64] = "";
    DWORD size = sizeof v;
    static bool loaded = false;
    if (loaded || Test()) return;
    loaded = true;
    if (RegGetValueA(HKEY_LOCAL_MACHINE, kKey, "OnlineName", RRF_RT_REG_SZ, nullptr, v, &size) == ERROR_SUCCESS) g_name = std::string(v).substr(0, net::kNameText - 1);
}
void SaveName() {
    HKEY key;
    if (Test() || features::LocalTest() == 2 || RegCreateKeyExA(HKEY_LOCAL_MACHINE, kKey, 0, nullptr, 0, KEY_SET_VALUE, nullptr, &key, nullptr) != ERROR_SUCCESS) return;
    RegSetValueExA(key, "OnlineName", 0, REG_SZ, reinterpret_cast<const BYTE*>(g_name.c_str()), static_cast<DWORD>(g_name.size() + 1));
    RegCloseKey(key);
}
void Leave() {
    SayToAll(Bye, 2);
    net::CloseSocket();
    g_linked = g_starting = g_ready = false, g_guest = g_about = 0, g_sub = Sub::Players, g_guests.clear();
}

void Host() {
    g_levels = features::CampaignLevels();
    g_mission = std::clamp(g_mission, 0, std::max(0, static_cast<int>(g_levels.size()) - 1));
    g_mods = Checksum(), g_ownAddresses = OwnAddresses(), g_addressIndex = 0;
    g_page = Page::Host, g_session = Random(), g_guest = 0, g_linked = g_starting = g_ready = false, g_guests.clear();
    g_sub = Sub::Players, g_about = 0, g_invited.clear(), g_removed.clear(), g_removedAccounts.clear();
    if (g_levels.empty()) return Say("NO CAMPAIGN MOD IS SWITCHED ON (MAIN MENU, MODS)");
    if (!net::OpenSocket(g_local ? TestPort() : g_port, g_local || Test())) return Say("PORT 41700 IS IN USE - IS ANOTHER COPY OF THE GAME HOSTING?");
    if (!g_local) steam::Host();
    Say(g_local ? "WAITING FOR THE OTHER PLAYER ..." : "WAITING FOR PLAYERS ...");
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
            g_invited.push_back(f.id), std::erase(g_removedAccounts, static_cast<uint32_t>(f.id));
            return Say(text.c_str());
        }
    Say("NONE OF YOUR STEAM FRIENDS IS ONLINE");
}

void InviteText(char* out, size_t size) {
    const char* name = nullptr;
    bool here = false;
    for (const auto& f : g_friends)
        if (f.id == g_friend) name = f.name.c_str(), here = f.here;
    if (name) snprintf(out, size, "INVITE:  < %s%s >", name, std::count(g_invited.begin(), g_invited.end(), g_friend) ? " - INVITED" : here ? " - IN THIS GAME" : "");
    else snprintf(out, size, "INVITE:  %s", steam::CanInvite() ? "NO STEAM FRIEND IS ONLINE" : "THROUGH STEAM");
}

void Greet() {
    g_levels = features::CampaignLevels();
    g_mods = Checksum(), g_guest = Random(), g_session = 0, g_clock = 0, g_ready = testenv("DS_READY") != nullptr, g_guests.clear();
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
    SaveAddress(), SaveName();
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

// `s` is filled in as far as the two sides know different things: the players, their looks and addresses.
void StartLevel(net::Session& s, const net::Rules& rules, const char* file) {
    const bool host = s.me == s.host;
    s.delay = g_delay, s.token = g_session;
    net::SetLine(features::LocalTest() ? g_distance : 0);
    net::Begin(s);
    net::UseRules(&rules, s.me, host);
    features::UseKits(g_kits, g_team);
    if (features::LocalTest()) net::notice = host ? "THIS IS PLAYER 1 - F10: GO TO PLAYER 2" : "THIS IS PLAYER 2 - F10: BACK TO PLAYER 1", net::noticeAt = GetTickCount64() + 20000;   // (the level loads first)
    strcpy_s(Global<char*>(kNextLevel), 256, file);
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
    dslog::Write("Online co-op: %s, difficulty %d, %d players%s", file, g_difficulty, s.players, s.epoch ? ", running already" : s.open ? ", others may join later" : "");
}
void HostStarts() {   // once every guest has answered
    for (const Guest& g : g_guests)
        if (!g.started) return;
    net::Session s{};
    const int here = static_cast<int>(g_guests.size()) + 1;
    s.players = Seats(), s.me = s.host = 0, s.here = static_cast<uint8_t>((1 << here) - 1), s.open = Later4(), SessionLooks(s.looks), memcpy(s.owner, Owners(here), sizeof s.owner);
    for (size_t i = 0; i < g_guests.size(); ++i) s.at[PlayerOfGuest(i)] = g_guests[i].at;
    Person all[net::kMaxPlayers];
    People(all);
    for (int i = 0; i < net::kMaxPlayers; ++i) memcpy(s.names[i], all[i].name, sizeof s.names[i]);
    MergeKits();
    const net::Rules rules = SessionRules();
    g_guests.resize(s.players - 1);            // (the free seats: for who comes later)
    StartLevel(s, rules, g_levels[g_mission].file.c_str());
}

void StopStarting() {   // somebody is gone: whoever has begun already hears it in the game
    SayToAll(Bye, 4);
    g_guests.clear(), g_linked = g_starting = false;
    Say("THE OTHER PLAYER IS GONE - WAITING ...");
}

// Missions 1 and 2 are made for one or two (coop.cpp, StateOf).
bool ForTwoOnly() {
    const char* f = g_levels[g_mission].file.c_str();
    if (!_strnicmp(f, "vs_", 3)) f += 3;
    return !_strnicmp(f, "mission1.", 9) || !_strnicmp(f, "mission2.", 9);
}
void PressStart() {
    if ((!g_linked && !Later4()) || g_starting) return;
    if (g_guests.size() > 1 && ForTwoOnly()) return Say("THIS MISSION IS FOR TWO PLAYERS - CHOOSE ANOTHER ONE");
    // One way takes half the round trip; a little more for uneven lines. From guest to guest it is two such ways.
    double longest[2] = {0, 0};
    for (const Guest& g : g_guests) {
        const double r = g.roundTrip + (g_local ? g_distance : 0);
        if (r > longest[0]) longest[1] = longest[0], longest[0] = r;
        else longest[1] = std::max(longest[1], r);
    }
    g_roundTrip = longest[0];
    g_delay = std::clamp(static_cast<int>(std::ceil((longest[0] + longest[1]) / 2 / (1000.0 / 60))) + 1, 2, g_guests.size() > 1 ? 12 : 8);   // to begin with (netlink.cpp Adapt)
    if (g_guests.empty()) g_delay = 4;
    if (const char* d = testenv("DS_NETDELAY")) g_delay = atoi(d);
    g_starting = true, g_startAt = GetTickCount(), g_sentAt = 0;
    for (Guest& g : g_guests) g.started = false;
    dslog::Write("Online co-op: %d guests, longest round trips %.0f and %.0f ms, %d frames of delay", static_cast<int>(g_guests.size()), longest[0], longest[1], g_delay);
    Say("STARTING ...");
    if (g_guests.empty()) HostStarts();
}

void SayWhoIsHere() {
    g_linked = !g_guests.empty();
    if (g_guests.empty()) return Say("THE OTHER PLAYER LEFT - WAITING ...");
    if (g_guests.size() == 1) return Say("THE OTHER PLAYER IS HERE - START WHEN YOU ARE READY");
    char text[96];
    snprintf(text, sizeof text, "%d PLAYERS ARE HERE - START WHEN YOU ARE READY", static_cast<int>(g_guests.size()) + 1);
    Say(text);
}
void RemoveGuest(uint64_t id) {
    for (size_t i = 0; i < g_guests.size(); ++i) {
        const Guest g = g_guests[i];
        if (g.id != id || g_starting) continue;
        for (int k = 0; k < 3; ++k) RefuseHim(Removed, id, g.at);   // (and again whenever he asks)
        g_removed.push_back(id);
        if (steam::Is(g.at)) g_removedAccounts.push_back(g.at.sin_addr.s_addr);
        g_guests.erase(g_guests.begin() + i), g_about = 0;
        dslog::Write("Online co-op: the host removed player %d", static_cast<int>(i) + 2);
        SayWhoIsHere();
        return Say("REMOVED FROM THE GAME");
    }
}
void HostPacket(const Lobby& p, const DWORD now) {
    size_t i = 0;
    while (i < g_guests.size() && g_guests[i].id != p.guest) ++i;
    const bool known = i < g_guests.size();
    if (p.kind == Hello) {
        if (p.version != kVersion) {
            if (!g_linked) Say("SOMEBODY WITH ANOTHER VERSION OF THE MOD TRIED TO JOIN");
            return RefuseHim(OtherVersion, p.guest);
        }
        if (p.mods != g_mods) {
            if (!g_linked) Say("SOMEBODY WITH OTHER MODS OR ANOTHER VERSION TRIED TO JOIN");
            return RefuseHim(OtherMods, p.guest);
        }
        if (std::count(g_removed.begin(), g_removed.end(), p.guest) || (steam::Is(g_from) && std::count(g_removedAccounts.begin(), g_removedAccounts.end(), g_from.sin_addr.s_addr))) return RefuseHim(Removed, p.guest);
        if (!known && (g_guests.size() >= MostGuests() || g_starting)) return RefuseHim(Full, p.guest);
        if (g_starting || !SaneLook(p.look)) return;
        if (!known) g_guests.push_back(Guest{p.guest});
        Guest& g = g_guests[i];
        g.at = g_from, g.look = p.look, g.heardAt = now, g.ready = p.ready != 0;
        SafeName(g.name, p.name, sizeof p.name);
        memcpy(g.kits, p.kits, sizeof g.kits), memcpy(g.tank, p.tank, sizeof g.tank);
        for (auto& k : g.kits) k[features::kKitText - 1] = 0;
        if (p.clock && now - p.clock < 5000) g.roundTrip = std::min<double>(g.roundTrip > 0 ? g.roundTrip : 1e9, std::max<DWORD>(now - p.clock, 1));   // the shortest: a paused window makes the others long
        g_roundTrip = 0;
        for (const Guest& one : g_guests) g_roundTrip = std::max(g_roundTrip, one.roundTrip);
        net::peer = g_guests[0].at;
        if (!known) SayWhoIsHere();
        return SendTo(static_cast<int>(i), Welcome);
    }
    if (!known || p.session != g_session || !Same(g_from, g_guests[i].at)) return;
    if (p.kind == Bye) {
        if (g_starting) return StopStarting();
        g_guests.erase(g_guests.begin() + i);
        SayWhoIsHere();
    } else if (p.kind == Started && g_starting) {
        g_guests[i].started = true;
        HostStarts();
    }
}

// The game runs already. First what has been so far is fetched (netjoin.cpp), and once its beginning is here the level starts on this PC.
void PeopleOf(const Lobby& p) {
    g_you = p.you, memcpy(g_theirOwners, p.owner, sizeof g_theirOwners);
    for (int i = 0; i < net::kMaxPlayers; ++i) {
        g_people[i] = p.people[i], g_people[i].way = std::min<uint8_t>(p.people[i].way, ByAddress);
        SafeName(g_people[i].name, p.people[i].name, sizeof p.people[i].name);
    }
}
void RunningPacket(const Lobby& p, const DWORD now) {
    if (p.seats < 2 || p.seats > net::kMaxPlayers || !p.you || p.you >= p.seats) return;
    g_session = p.session, g_clock = p.clock, g_clockAt = now, g_linked = true, g_heardAt = now, g_there = p.seats, g_team = p.team == 1, g_difficulty = std::min<int>(p.difficulty, 2);
    if (p.mission < g_levels.size()) g_mission = static_cast<int>(p.mission);
    PeopleOf(p);
    if (p.running == 2) return net::TapeDone(), Say("THE HOST IS BETWEEN TWO MISSIONS - YOU JOIN WITH THE NEXT ONE");
    net::TapeFetch(p.session, g_guest, net::peer);
    Say("THE GAME IS RUNNING ALREADY - JOINING ...");
}
void StartRunning(const net::Head& h) {
    bool good = h.epoch && h.players == g_there && h.delay >= 1 && h.delay <= 30 && h.level[0] && memchr(h.level, 0, sizeof h.level);
    for (const char* c = h.level; good && *c; ++c) good = isalnum(static_cast<unsigned char>(*c)) || *c == '_' || *c == '.' || *c == '-';
    for (int i = 0; good && i < net::kMaxPlayers; ++i) good = h.owner[i] < h.players && SaneLook(h.looks[i]);
    if (!good) return Leave(), Say("THE GAME COULDN'T BE JOINED");
    net::Session s{};
    s.players = h.players, s.me = g_you, s.host = 0, s.at[0] = net::peer, s.epoch = h.epoch, memcpy(s.owner, h.owner, sizeof s.owner), memcpy(s.looks, h.looks, sizeof s.looks);
    for (int i = 0; i < s.players; ++i) memcpy(s.names[i], g_people[i].name, sizeof s.names[i]);
    OwnName(s.names[g_you]);
    g_delay = h.delay, memcpy(g_kits, h.carry.kits, sizeof g_kits);
    StartLevel(s, h.rules, h.level);
}
void JoinPacket(const Lobby& p, const DWORD now) {
    if (!Same(g_from, net::peer) || p.guest != g_guest || !g_guest) return;
    if (p.kind == Refuse) {
        net::CloseSocket();
        g_linked = g_ready = false, g_guest = 0;
        return Say(p.reason == Full ? "THAT GAME IS FULL"
                   : p.reason == Removed ? "THE HOST REMOVED YOU FROM THE GAME"
                   : p.reason == Closed ? "THAT GAME HAS STARTED - NOBODY CAN JOIN ANY MORE"
                   : p.reason == OtherMods ? "YOU TWO DON'T HAVE THE SAME MODS AND VERSION - INSTALL THE SAME PACKAGE"
                                           : "THE HOST HAS ANOTHER VERSION OF THE MOD - YOU BOTH NEED THE SAME ONE");
    }
    if (p.version != kVersion) return;
    if (p.kind == Bye) {
        if (p.session != g_session) return;
        net::CloseSocket();
        g_linked = g_ready = false, g_guest = 0;
        return Say("THE HOST CLOSED THE GAME");
    }
    if (p.kind == Welcome && p.running) return RunningPacket(p, now);
    if ((p.kind != Welcome && p.kind != Start) || p.mission >= g_levels.size() || p.difficulty > 2) return;
    if (p.players < 2 || p.players > net::kMaxPlayers || p.you >= p.players || !p.you || !GoodOwners(p.owner, p.players)) return;
    if (p.kind == Start && (p.session != g_session || p.seats < p.players || p.seats > net::kMaxPlayers)) return;
    g_session = p.session, g_mission = static_cast<int>(p.mission), g_difficulty = p.difficulty, g_clock = p.clock, g_clockAt = now;
    g_linked = true, g_heardAt = now;
    g_you = p.you, g_there = p.players, g_team = p.team == 1, memcpy(g_theirOwners, p.owner, sizeof g_theirOwners);
    for (int i = 0; i < net::kMaxPlayers; ++i) {
        g_people[i] = p.people[i], g_people[i].way = std::min<uint8_t>(p.people[i].way, ByAddress);
        SafeName(g_people[i].name, p.people[i].name, sizeof p.people[i].name);
    }
    if (features::LocalTest() == 2) g_distance = p.reason;
    if (p.kind == Start && p.delay >= 1 && p.delay <= 30) {
        net::Session s{};
        s.players = p.seats, s.here = static_cast<uint8_t>((1 << p.players) - 1), s.me = p.you, s.host = 0, s.at[0] = net::peer, memcpy(s.owner, p.owner, sizeof s.owner);
        for (int i = 0; i < s.players; ++i) {
            if (!SaneLook(p.looks[i])) return;
            s.looks[i] = p.looks[i], memcpy(s.names[i], g_people[i].name, sizeof s.names[i]);
        }
        g_delay = p.delay, g_team = p.team == 1, memcpy(g_kits, p.kits, sizeof g_kits);
        for (int i = 0; i < 5; ++i) SendTo(-1, Started);   // if all of them get lost, the game's packets tell
        return StartLevel(s, p.rules, g_levels[g_mission].file.c_str());
    }
    Say(g_ready ? "CONNECTED - WAITING FOR THE HOST TO START" : "CONNECTED - SAY WHEN YOU ARE READY");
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
        if (g_page == Page::Host && g_starting && net::IsGamePacket(buffer, n, g_session)) {
            for (Guest& g : g_guests) g.started |= Same(g_from, g.at);
            HostStarts();
            continue;
        }
        if (g_page == Page::Join && net::OnTapePacket(buffer, n, g_from)) { g_heardAt = now; continue; }
        Lobby p;
        if (n != sizeof p) continue;
        memcpy(&p, buffer, sizeof p);
        if (p.magic != kMagic) continue;
        if (g_page == Page::Host) HostPacket(p, now);
        else JoinPacket(p, now);
    }
    if (g_startNow || net::sock == INVALID_SOCKET) return;
    if (g_page == Page::Host) {
        if (g_starting && now - g_sentAt >= 50) {
            g_sentAt = now;
            for (int i = 0; i < static_cast<int>(g_guests.size()); ++i)
                if (!g_guests[i].started) SendTo(i, Start);
        }
        if (g_starting && now - g_startAt > 8000) return StopStarting();
        const size_t before = g_guests.size();
        if (!g_starting) std::erase_if(g_guests, [now](const Guest& g) { return now - g.heardAt > 5000 && now >= g.heardAt; });
        if (g_guests.size() < before) {
            SayWhoIsHere();
            if (g_guests.empty()) Say("THE OTHER PLAYER IS GONE - WAITING ...");
        }
    } else if (g_guest) {
        if (const net::Head* h = net::TapeHead()) return StartRunning(*h);
        if (net::TapeOver()) net::TapeDone();
        net::TapePull(0);
        if (now - g_sentAt >= 250) g_sentAt = now, SendTo(-1, Hello);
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
    int rows = 0;
    g_filled = Rows();
    while (g_filled[rows] != NoRow) ++rows;
    if (g_page == Page::Choose) rows = TestShown() ? 3 : 2;
    for (int i = 0; i < rows; ++i) SetItem(ItemAt(list, i), static_cast<uint16_t>(kItemRow0 + i), kTextRow0 + i);
    for (int i = 2; i < rows; ++i)
        reinterpret_cast<void(__thiscall*)(void*, void*)>((*reinterpret_cast<void***>(list))[1])(list, ItemAt(list, i));
    At<int16_t>(list, 0x40) = static_cast<int16_t>(At<int16_t>(list, 0x40) + (rows - 2) * At<int16_t>(list, 0x38));
    At<int16_t>(list, 0x42) = static_cast<int16_t>(rows);
    using Layout = void(__thiscall*)(void*, uint32_t, int, int, int);
    reinterpret_cast<Layout>((*reinterpret_cast<void***>(screen))[20])(screen, kTextTitle, 0, 0, 0x7FFF);
}

void __fastcall Setup(void* screen, void*) {
    g_page = Page::Choose, g_sub = Sub::Players, g_status[0] = 0, g_startNow = g_local = g_startWhenHere = false;
    if (!net::Active()) features::LocalTestEnd();
    if (g_address.empty()) LoadAddress();
    LoadName();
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

// What is typed goes into the address, or on the name's row into the name.
void Type(bool name) {
    std::string& text = name ? g_name : g_address;
    const std::string before = text;
    const size_t most = name ? net::kNameText - 1 : 48;
    const bool control = features::KeyHeld(VK_CONTROL), shift = features::KeyHeld(VK_SHIFT);
    auto add = [&](char c) { if (text.size() < most) text += c; };
    for (int vk = '0'; vk <= 'Z'; ++vk) {
        if (vk > '9' && vk < 'A') continue;
        if (!Edge(vk)) continue;
        if (control) { if (vk == 'V' && !name) Paste(); }
        else if (!shift || vk > '9') add(static_cast<char>(name ? vk : tolower(vk)));
    }
    for (int i = 0; i < 10; ++i)
        if (Edge(VK_NUMPAD0 + i)) add(static_cast<char>('0' + i));
    const bool dot = Edge(VK_OEM_PERIOD), dot2 = Edge(VK_DECIMAL), colon = Edge(VK_OEM_1), minus = Edge(VK_OEM_MINUS);
    if (dot || dot2) add('.');
    if (minus) add('-');
    if (colon && shift && !name) add(':');
    if (Edge(VK_BACK) && !text.empty()) text.pop_back();
    if (!name && text != before && g_guest) Leave(), Say("");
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
extern std::string g_comeAddress;
extern uint64_t g_comeLobby;
extern bool g_comeTold;
void SteamInvites() {
    uint64_t& lobby = g_comeLobby;
    std::string& join = g_comeAddress;
    static uint32_t before = 0;
    static DWORD at = 0;
    bool& told = g_comeTold;
    const uint32_t state = Global<uint32_t>(kFrontEndState);
    if (state != before) before = state, at = GetTickCount();
    static bool started = false;
    if (state == kStateMainMenu && !started) started = true, steam::Start();
    steam::Frame();
    if (const uint64_t l = steam::Accepted()) lobby = l, told = false;
    if (static bool first = true; first) {   // started with "+join <address>": straight to that host
        const wchar_t* c = wcsstr(GetCommandLineW(), L"+join ");
        for (c = c ? c + 6 : L""; *c > ' ' && *c < 127 && *c != '"' && join.size() < 60; ++c) join += static_cast<char>(*c);
        first = false;
    }
    if ((!lobby && join.empty()) || !g_built) return;
    if (net::Active() || (state != kStateMainMenu && state != kState && state != features::kStateMultiplayer)) {
        if (!told && state != 0) told = true, net::notice = "STEAM INVITE: GO TO THE MAIN MENU TO JOIN", net::noticeAt = GetTickCount64();
        return;
    }
    if (GetTickCount() - at < 700) return;                  // (the menus set themselves up first)
    if (state != kState) return SetState(kState);
    if (g_local || g_startNow || g_starting) return;
    if (!lobby) {
        dslog::Write("Online co-op: joining %s", join.c_str());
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
    const int at = At<int16_t>(list, 0x28);
    if (page == Page::Host || (page == Page::Join && g_linked)) {
        if (const int arrow = click::Arrow()) (arrow < 0 ? left : right) = true, row = -1;   // clicked beside the value: like the key
        if (RowAt(at) == Name) Type(true);
        else {
            if (Edge('A')) left = true;
            if (Edge('D')) right = true;
        }
    }
    if (page == Page::Choose) {
        if (uint32_t v = 0; row != 1 && !Test() && keep::Get("OnlineDifficulty", v) && v < 3) g_difficulty = static_cast<int>(v);
        if (uint32_t v = 0; row != 1 && keep::Get("OnlineTeam", v) && v < 2) g_team = static_cast<int>(v);
        if (uint32_t v = 0; row != 1 && keep::Get("OnlineLater", v) && v < 2) g_later = v != 0;
        if (static bool loaded = false; !loaded && !Test()) loaded = true, LoadOwners();
        if (row == 0) Host();
        if (row == 1) g_page = Page::Join, Say("");
        if (row == 2 && TestShown()) TestHere();
    } else if (page == Page::Host && !g_starting) {
        const int n = static_cast<int>(g_levels.size());
        const int step = (left ? -1 : 0) + (right ? 1 : 0);
        const Row picked = RowAt(row), on = RowAt(at);
        if (n && (picked == Mission || (step && on == Mission))) g_mission = (g_mission + (picked == Mission ? 1 : step) + n) % n;
        if (picked == Difficulty || (step && on == Difficulty)) g_difficulty = (g_difficulty + (picked == Difficulty ? 1 : step) + 3) % 3, keep::Set("OnlineDifficulty", static_cast<uint32_t>(g_difficulty));
        if (picked == Team || (step && on == Team)) g_team = 1 - g_team, keep::Set("OnlineTeam", static_cast<uint32_t>(g_team));
        for (int r = 0; r < 4; ++r)
            if (const Row it = static_cast<Row>(Soldier0 + r); picked == it || (step && on == it)) GiveTo(r, (Owners(PlayersNow())[r] + (picked == it ? 1 : step) + PlayersNow()) % PlayersNow());
        if (picked == Later || (step && on == Later)) g_later = !g_later, keep::Set("OnlineLater", g_later);
        if (picked == Settings) g_sub = Sub::Settings;
        if (picked == Back) g_sub = Sub::Players, SaveName();
        if (picked == Remove) RemoveGuest(g_about), g_sub = Sub::Players;
        if (picked >= Player0 && picked <= Player3) {
            const size_t who = picked - Player0;
            if (who <= g_guests.size()) g_sub = Sub::Soldiers, g_about = who ? g_guests[who - 1].id : 0;
            else Say("THIS PLACE IS FREE - INVITE A FRIEND");
        }
        if (!g_local) ShowFriends(on == Invite ? step : 0);
        if (picked == Invite) InviteFriend();
        if (picked == Distance || (step && on == Distance)) {
            int d = 0;
            while (kDistances[d] != g_distance) ++d;
            g_distance = kDistances[(d + (picked == Distance ? 1 : step) + 4) % 4];
        } else if (!g_ownAddresses.empty()) {
            if (on == Address && step) g_addressIndex = (g_addressIndex + (step < 0 ? g_ownAddresses.size() - 1 : 1)) % g_ownAddresses.size();
            if (picked == Address) Copy(g_ownAddresses[g_addressIndex]), Say("ADDRESS COPIED");
        }
        if (picked == Go) {
            static DWORD asked = 0;
            const bool ready = g_local || std::all_of(g_guests.begin(), g_guests.end(), [](const Guest& g) { return g.ready; });
            if (g_linked && !ready && (!asked || GetTickCount() - asked > 6000)) asked = GetTickCount() | 1, Say("NOT EVERYBODY IS READY - PRESS AGAIN TO START ANYWAY");
            else if (g_linked) PressStart();
            else if (g_local) {
                if (features::LocalTestOtherRuns()) g_startWhenHere = true, Say("STARTS AS SOON AS PLAYER 2'S WINDOW IS READY ...");
                else TestHere();
            }
            else if (net::sock == INVALID_SOCKET) Host();
            else if (!g_later) Say("NOBODY HAS JOINED YET");
            else if (!asked || GetTickCount() - asked > 6000) asked = GetTickCount() | 1, Say("NOBODY HAS JOINED YET - PRESS AGAIN TO START ALONE, OTHERS CAN JOIN LATER");
            else PressStart();
        }
    } else if (page == Page::Join && g_linked) {
        if (RowAt(row) == Ready || ((left || right) && RowAt(at) == Ready)) g_ready = !g_ready, g_sentAt = 0;
    } else if (page == Page::Join) {
        const Row on = RowAt(at);
        if (!g_steamLobby || on == Name) Type(on == Name);
        if (RowAt(row) == Go || RowAt(row) == Address)
            if (!(g_steamLobby && net::sock != INVALID_SOCKET)) g_steamLobby ? ConnectSteam(g_steamLobby) : Connect();
    }
    Talk();
    if (g_local && g_startWhenHere && g_linked) g_startWhenHere = false, PressStart();
    if (g_startNow) {
        g_startNow = false;
        return 3;   // the game's "start the level"
    }
    if (reinterpret_cast<int(__cdecl*)(int)>(kBackPressed)(0) && !features::KeyHeld(VK_BACK)) {
        if (g_page == Page::Choose) SetState(features::kStateMultiplayer);
        else if (g_page == Page::Host && g_sub != Sub::Players) g_sub = Sub::Players, SaveName();
        else {
            Leave(), g_page = Page::Choose, g_steamLobby = 0, Say("");
            if (g_local) g_local = g_startWhenHere = false, features::LocalTestEnd();
        }
    }
    if (g_sub == Sub::Soldiers && g_about && std::none_of(g_guests.begin(), g_guests.end(), [](const Guest& g) { return g.id == g_about; })) g_sub = Sub::Players, g_about = 0;
    if (g_page != page || Rows() != g_filled) Fill(screen);
    return 0;
}

// The players' rows: number, name, soldiers, how he is connected, ready.
void DrawPlayers(void* list, void* font) {
    Person all[net::kMaxPlayers];
    if (g_page == Page::Host) People(all);
    else memcpy(all, g_people, sizeof all);
    const int players = g_page == Page::Host ? PlayersNow() : g_there, you = g_page == Page::Host ? 0 : g_you;
    const uint8_t* owner = g_page == Page::Host ? Owners(players) : g_theirOwners;
    static constexpr uint32_t kColours[4] = {0xFF40E040, 0xFFFFE040, 0xFF40C0FF, 0xFFFF80C0};   // (as on the map)
    const auto s = [&](int o) { return static_cast<float>(At<int16_t>(list, o)); };
    const float w = s(0x32), h = s(0x34), x = s(0x3A), cap = static_cast<float>(overlay::TextWidth(font, "M"));
    for (int i = 0; RowAt(i) != NoRow; ++i) {
        const int p = RowAt(i) - Player0;
        if (p < 0 || p > 3) continue;
        const float y = s(0x3C) + s(0x38) * i;
        const int base = static_cast<int>(y + h * 0.5f + cap * 0.5f);
        const bool there = all[p].way != Nobody;
        const auto column = [&](float from, float to, const std::string& text, uint32_t colour) {
            overlay::DrawLabel(font, overlay::Fit(font, text, w * (to - from)).c_str(), static_cast<int>(x + w * from), base, colour);
        };
        const float mark[1][4] = {{x + w * 0.03f, y + h * 0.5f - cap * 0.4f, cap * 0.8f, cap * 0.8f}};
        overlay::FillRects(mark, 1, there ? kColours[p] : 0xFF606858);
        const std::string own = p == you ? std::string(" (") + lang::Tr("YOU") + ")" : "";
        column(0.06f, 0.36f, there ? overlay::Fit(font, NameOnRow(p), w * 0.3f - overlay::TextWidth(font, own.c_str())) + own : "FREE", !there ? 0xFF909880 : p == you ? 0xFFE0D878 : 0xFFFFFFFF);
        if (!there) continue;
        std::string who;
        for (int r = 0; r < 4; ++r)
            if (owner[r] == p) who += (who.empty() ? "" : ", ") + std::string(kSoldiers[r]);
        column(0.37f, 0.66f, who, 0xFFC8C8C8);
        char way[32] = "HOST";
        if (all[p].way != IsHost) snprintf(way, sizeof way, "%s %d MS", all[p].way == BySteam ? "STEAM" : "IP", all[p].ping);
        column(0.67f, 0.85f, way, all[p].ping > 180 ? 0xFFFF8070 : all[p].ping > 100 ? 0xFFFFC83C : 0xFFC8C8C8);
        if (all[p].way != IsHost && all[p].ready) column(0.86f, 0.98f, "READY", 0xFF70E070);
    }
#ifndef DS_DIST
    static const Row* told = nullptr;
    if (Test() && told != Rows()) told = Rows(), dslog::Write("Test: lobby rows from %.0f %.0f, %.0f x %.0f, one every %.0f", x, s(0x3C), w, h, s(0x38));
#endif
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
    if (RowAt(0) == Player0) DrawPlayers(list, font);
    const char* help = g_page == Page::Choose ? "ONE PLAYER HOSTS AND INVITES UP TO THREE OTHERS THROUGH STEAM - NOTHING ELSE TO SET UP"
                       : g_page == Page::Host && g_sub == Sub::Soldiers ? "LEFT AND RIGHT GIVE A SOLDIER TO ANOTHER PLAYER - EVERYBODY KEEPS AT LEAST ONE"
                       : g_local ? "TWO WINDOWS ON THIS PC: F10 GOES FROM ONE PLAYER TO THE OTHER"
                       : g_page == Page::Host && g_sub == Sub::Settings ? "WITHOUT STEAM THE OTHERS TYPE YOUR ADDRESS. YOUR NAME: JUST TYPE IT"
                       : g_page == Page::Join && (g_steamLobby || g_linked) ? "THE HOST CHOOSES THE MISSION AND STARTS"
                       : g_page == Page::Join ? "INVITED THROUGH STEAM? JUST ACCEPT THERE. OR TYPE THE HOST'S ADDRESS OR PRESS CTRL+V, THEN CONNECT"
                                              : "ENTER ON A PLAYER: SOLDIERS, REMOVE. INVITE: LEFT AND RIGHT, THEN ENTER";
    // Below the panel, in a box of its own as big as the text needs, between the game's SELECT and BACK in the corners.
    int rows = 0;
    while (RowAt(rows) != NoRow) ++rows;
    const float cap = static_cast<float>(overlay::TextWidth(font, "M")), step = cap * 1.65f, top = At<int16_t>(list, 0x3C) + At<int16_t>(list, 0x38) * (rows - 1.0f) + At<int16_t>(list, 0x34) + H * 0.054f;   // (the panel's lower edge)
    const auto even = [&](const char* text) {   // lines about as long as each other, not one word left over
        auto lines = overlay::Wrap(font, text, W * 0.66f);
        for (float part = 0.62f; lines.size() > 1 && part > 0.34f; part -= 0.04f) {
            auto next = overlay::Wrap(font, text, W * part);
            if (next.size() > lines.size()) break;
            lines.swap(next);
        }
        return lines;
    };
    const auto lines = even(help), status = g_status[0] ? even(g_status) : std::vector<std::string>();
    float wide = 0;
    for (const auto* all : {&lines, &status})
        for (const std::string& l : *all) wide = std::max(wide, static_cast<float>(overlay::TextWidth(font, l.c_str())));
    const float high = step * static_cast<float>(lines.size() + status.size()) + cap * 0.9f, from = std::min(std::max(top, H * 0.82f), H * 0.995f - high);
    const float box[1][4] = {{(W - wide) / 2 - cap, from, wide + cap * 2, high}};
    overlay::FillRects(box, 1, 0xA0101408);
    float y = from + cap * 0.45f + step * 0.8f;
    for (const auto* all : {&lines, &status})
        for (const std::string& l : *all) overlay::DrawLabel(font, l.c_str(), static_cast<int>((W - overlay::TextWidth(font, l.c_str())) / 2), static_cast<int>(y), all == &status ? 0xFFE0D878 : 0xFFC8C8C8), y += step;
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
    Panel(net::Lines() > 1 ? "ESC: PLAY ON WITHOUT THEM" : "ESC: PLAY ON ALONE", 0.56f);
    const float s = h * 0.012f;   // something that moves
    const int on = static_cast<int>(GetTickCount64() / 250 % 5);
    for (int i = 0; i < 5; ++i) {
        const float dot[1][4] = {{w / 2 + (i - 2) * s * 2.5f - s / 2, h * 0.525f, s, s}};
        overlay::FillRects(dot, 1, i == on ? 0xFFE0D878 : 0xFF403C24);
    }
}
// Catching up with a running game: how far, and a way out.
float g_share = 0;
void DrawJoining() {
    const auto* r = Global<const uint8_t*>(0x63C924);
    if (!r) return;
    const float w = static_cast<float>(*reinterpret_cast<const int*>(r + 0x40688)), h = static_cast<float>(*reinterpret_cast<const int*>(r + 0x4068C));
    const float all[1][4] = {{0, 0, w, h}}, bar[1][4] = {{w * 0.3f, h * 0.52f, w * 0.4f, h * 0.02f}}, done[1][4] = {{w * 0.3f, h * 0.52f, w * 0.4f * g_share, h * 0.02f}};
    overlay::FillRects(all, 1, 0xFF000000), overlay::FillRects(bar, 1, 0xFF403C24), overlay::FillRects(done, 1, 0xFFE0D878);
    Panel("JOINING THE GAME - CATCHING UP WITH THE OTHERS", 0.42f);
    Panel("ESC: BACK TO THE MENU", 0.56f);
}
// Back to the main menu, at the end of a frame, when the game itself does such things (as its own QUIT does, 0x480B0A and 0x40FCE5).
bool g_toMenu = false;
std::string g_comeAddress;             // from there on to this host, or into this lobby of Steam's
uint64_t g_comeLobby = 0;
bool g_comeTold = false;
void Menu() {
    if (!g_toMenu || Global<uint8_t>(0x60EC8C)) return;
    g_toMenu = false;
    strcpy_s(Global<char*>(kNextLevel), 256, "FrontEnd.dll");
    reinterpret_cast<void(__cdecl*)(int)>(0x40A320)(0);
    reinterpret_cast<void(__thiscall*)(void*)>(0x4576C0)(Global<void*>(kCampaign));
    reinterpret_cast<void(__cdecl*)(int)>(0x4475B0)(1);
    reinterpret_cast<void(__thiscall*)(void*)>(0x457840)(Global<void*>(kCampaign));
    Global<uint8_t>(0x60EC8C) = 1;
    SetState(1);
}
void LateDraw() {
    Menu();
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
        if (const char* t = testenv("DS_TEAM")) {   // 1 = US, 2 = the host has Foley and Jones
            g_team = atoi(t) & 1;
            if (atoi(t) & 2) for (int r = 0; r < 4; ++r) g_owners[0][r] = static_cast<uint8_t>(1 - r % 2);
        }
        if (const char* t = testenv("DS_SOLDIERS"); t && strlen(t) >= 5 && *t >= '2' && *t <= '4')   // "31020": three players, Bradley player 2's, Foley player 1's ...
            for (int r = 0; r < 4; ++r) g_owners[*t - '2'][r] = static_cast<uint8_t>(t[1 + r] - '0');
        if (const char* o = testenv("DS_LATER")) g_later = *o != '0';
        if (const char* c = testenv("DS_CHEATS")) features::SetCheatBits(atoi(c));
        SetState(kState), step = 1, wait = 0;
    } else if (step == 1 && state == kState) {
        if (sscanf(v, "host,%d,%d,%d", &g_mission, &g_difficulty, &g_port) >= 2) Host();
        else if (sscanf(v, "here,%d,%d,%d", &g_mission, &g_difficulty, &g_distance) == 3) TestHere(), g_startWhenHere = features::LocalTestOtherRuns();
        else if (strncmp(v, "join,", 5) == 0) g_page = Page::Join, g_address = v + 5, Connect();
        if (const char* n = testenv("DS_NAME")) g_name = n;
        if (const char* sub = testenv("DS_SUB"); sub && g_page == Page::Host) g_sub = *sub == 's' ? Sub::Settings : Sub::Soldiers;
        Fill(g_screen);
        step = 2, wait = 0;
    } else if (static bool sent = false; step == 2 && g_page == Page::Host && !sent && testenv("DS_STEAM") && !strcmp(testenv("DS_STEAM"), "invite") && steam::CanInvite() && g_friend) {
        sent = true;                                        // (only ever with the stand-in for Steam)
        for (int i = 0, n = testenv("DS_INVITES") ? atoi(testenv("DS_INVITES")) : 1; i < n && i < static_cast<int>(g_friends.size()); ++i) g_friend = g_friends[i].id, InviteFriend();
        dslog::Write("Test: invited");
    } else if (step == 2 && g_page == Page::Host && !g_local && static_cast<int>(g_guests.size()) >= (testenv("DS_GUESTS") ? atoi(testenv("DS_GUESTS")) : 1) && wait > 240) {
        if (static bool done = false; !done && testenv("DS_REMOVE")) done = true, wait = 0, RemoveGuest(g_guests[atoi(testenv("DS_REMOVE")) - 2].id);
        else PressStart(), step = -1;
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
    began |= net::Started() || !testenv("DS_LOBBY") || !strcmp(testenv("DS_LOBBY"), "menu");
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
    SayToAll(Bye, 4);
}
void net::SayGoodbye(int player) {   // the host: to this one
    for (size_t i = 0; i < g_guests.size(); ++i)
        for (int n = 0; n < 4 && PlayerOfGuest(i) == player; ++n) SendTo(static_cast<int>(i), Bye);
}
void net::OnLobbyPacket(const void* data, int size) {
    Lobby p;
    if (size != sizeof p) return;
    memcpy(&p, data, sizeof p);
    if (p.magic != kMagic || p.kind != Bye || p.session != g_session) return;
    constexpr const char* kLeft = "THE OTHER PLAYER LEFT - YOU PLAY ON ALONE";
    if (g_guest && p.guest == g_guest) return GoAlone(kLeft, false);
    for (size_t i = 0; i < g_guests.size(); ++i)
        if (g_guests[i].id == p.guest && p.guest) return LinkLost(PlayerOfGuest(i), kLeft);
}
// The host, while playing: somebody who isn't in the game (yet) says hello. The first free seat is kept for him, and he is told where the
// game is; the rest is between his netjoin.cpp and ours.
void net::OnStranger(const void* data, int size, const sockaddr_in& from) {
    Lobby p;
    if (size != sizeof p) return;
    memcpy(&p, data, sizeof p);
    if (p.magic != kMagic || !p.guest) return;
    g_from = from;
    size_t i = 0;
    while (i < g_guests.size() && g_guests[i].id != p.guest) ++i;
    const bool known = i < g_guests.size();
    if (p.kind == Bye && known && p.session == g_session && Same(from, g_guests[i].at)) return SeatFree(PlayerOfGuest(i));
    if (p.kind != Hello) return;
    if (p.version != kVersion) return RefuseHim(OtherVersion, p.guest);
    if (p.mods != g_mods) return RefuseHim(OtherMods, p.guest);
    if (std::count(g_removed.begin(), g_removed.end(), p.guest) || (steam::Is(from) && std::count(g_removedAccounts.begin(), g_removedAccounts.end(), from.sin_addr.s_addr))) return RefuseHim(Removed, p.guest);
    if (!OpenGame()) return RefuseHim(Closed, p.guest);
    if (!SaneLook(p.look)) return;
    if (!known) {
        for (i = 0; i < g_guests.size() && (g_guests[i].id || Occupied(PlayerOfGuest(i))); ++i) {}
        if (i == g_guests.size()) return RefuseHim(Full, p.guest);
        g_guests[i] = Guest{p.guest};
        notice = "A PLAYER IS JOINING", noticeAt = GetTickCount64();
        dslog::Write("Online co-op: somebody joins the running game as player %d", PlayerOfGuest(i) + 1);
    }
    Guest& g = g_guests[i];
    g.at = from, g.look = p.look;
    ComerHere(PlayerOfGuest(i));
    SafeName(g.name, p.name, sizeof p.name), SetName(PlayerOfGuest(i), g.name);
    Lobby a{};
    a.magic = kMagic, a.version = kVersion, a.kind = Welcome, a.running = TapeRuns() ? 1 : 2, a.guest = p.guest, a.session = g_session, a.clock = steam::Ticks();
    a.difficulty = static_cast<uint8_t>(g_difficulty), a.team = static_cast<uint8_t>(g_team), a.seats = a.players = static_cast<uint8_t>(features::NetPlayers()), a.you = static_cast<uint8_t>(PlayerOfGuest(i));
    a.mission = static_cast<uint32_t>(g_mission), memcpy(a.owner, Owners(1), sizeof a.owner), People(a.people);
    Put(from, &a, sizeof a);
}
int net::SeatOf(uint64_t guest, const sockaddr_in& from) {
    for (size_t i = 0; guest && i < g_guests.size(); ++i)
        if (g_guests[i].id == guest && Same(g_guests[i].at, from)) return PlayerOfGuest(i);
    return 0;
}
bool net::ComerAt(int seat, sockaddr_in& at) {
    if (seat < 1 || seat > static_cast<int>(g_guests.size()) || !g_guests[seat - 1].id) return false;
    at = g_guests[seat - 1].at;
    return true;
}
void net::SeatFree(int player) {
    if (player < 1 || player > static_cast<int>(g_guests.size())) return;
    g_guests[player - 1] = Guest{}, SetName(player, "");
}
void net::Sweep() {
    for (int seat = 1; seat <= static_cast<int>(g_guests.size()); ++seat)
        if (g_guests[seat - 1].id && !Occupied(seat) && ComerSilence(seat) > 90000) dslog::Write("Online co-op: player %d never arrived", seat + 1), SeatFree(seat);
}
void net::ToMenu(const char* why, bool again) {
    if (why) notice = why, noticeAt = GetTickCount64();
    g_toMenu = true, g_comeTold = true;
    if (again) g_comeLobby = g_steamLobby, g_comeAddress = g_steamLobby ? "" : g_address;
    dslog::Write("Online co-op: back to the menu%s", again ? ", and once more to the same host" : "");
}
void net::Joining(uint32_t frame, uint32_t of) {
    g_share = of ? std::clamp(static_cast<float>(frame) / of, 0.0f, 1.0f) : 0.0f;
    features::DrawNothing(false);
    features::StillPicture(&DrawJoining);
}

void* features::OnlineScreen() { return g_built ? g_screen : nullptr; }
features::Online features::OnlineNow() {
    Online o;
    o.open = net::Active() || g_page != Page::Choose || g_linked;
    if (!o.open) return o;
    o.playing = net::Playing(), o.alone = o.playing && net::Alone();
    o.me = net::Active() ? NetMe() : g_page == Page::Join ? g_you : 0, o.here = !o.alone && (net::Active() || g_linked);
    o.ping = net::Active() ? net::Ping() : g_linked && g_roundTrip > 0 ? g_roundTrip : -1.0;
    o.delay = net::Active() ? net::Delay() : 0;
    o.players = !o.here ? 1 : net::Active() ? NetPlayers() : g_page == Page::Join ? g_there : PlayersNow();
    o.count = o.players;
    for (int i = 0; net::Active() && i < o.players; ++i) o.count -= SeatEmpty(i);
    const sockaddr_in& at = net::Active() ? net::peer : g_from;
    if (o.here) o.way = steam::Is(at) ? steam::Relayed(at) ? "Steam relay" : "Steam, direct" : "direct";
    for (int i = 0; i < o.players; ++i) o.names[i] = net::Active() ? net::NameOf(i) : NameOnRow(i);
    return o;
}
std::string features::InviteRow(int step, bool send) {
    bool room = false;
    for (int i = 1; net::OpenGame() && i < NetPlayers(); ++i) room |= !net::Occupied(i);
    if (!room || !steam::CanInvite()) return "";
    ShowFriends(step);
    if (send) InviteFriend();
    char text[128];
    InviteText(text, sizeof text);
    return text;
}
uint32_t features::OnlineItemText() { return kTextItem; }
const char* features::OnlineText(uint32_t hash) {
    if (hash == kTextItem) return "ONLINE CO-OP";
    if (hash == kTextTitle) return g_local ? "TEST ON THIS PC" : g_page == Page::Host && g_sub == Sub::Soldiers ? "WHO PLAYS WHOM" : g_page == Page::Host && g_sub == Sub::Settings ? "SETTINGS" : g_page == Page::Host ? "HOST A GAME" : g_page == Page::Join ? "JOIN A GAME" : "ONLINE CO-OP";
    if (hash < kTextRow0 || hash >= kTextRow0 + kRows) return nullptr;
    static char rows[kRows][128];
    static const char* const kDifficulties[] = {"EASY", "NORMAL", "HARD"};
    const int i = static_cast<int>(hash - kTextRow0);
    char* out = rows[i];
    if (g_page == Page::Choose) return i == 0 ? "HOST A GAME" : i == 1 ? "JOIN A GAME" : "TEST ON THIS PC";
    const Row row = RowAt(i);
    if (row == Mission) snprintf(out, sizeof rows[i], "MISSION:  < %s >", g_levels.empty() ? "NONE" : g_levels[g_mission].title.c_str());
    if (row == Difficulty) snprintf(out, sizeof rows[i], "DIFFICULTY:  < %s >", kDifficulties[g_difficulty]);
    if (row == Later) return g_later ? "OTHERS CAN JOIN LATER:  < YES >" : "OTHERS CAN JOIN LATER:  < NO >";
    if (row == Team) snprintf(out, sizeof rows[i], "TEAM:  < %s >", g_team ? "US DELTA FORCE" : "SAS");
    if (row >= Soldier0 && row <= Soldier3) {
        const int player = Owners(PlayersNow())[row - Soldier0];
        const std::string name = NameOnRow(player);
        snprintf(out, sizeof rows[i], player ? "%s:  < %s >" : "%s:  < %s - YOU >", kSoldiers[row - Soldier0], name.empty() ? "PLAYER 2" : name.c_str());
    }
    if (row == Invite) InviteText(out, sizeof rows[i]);
    if (row == Distance) snprintf(out, sizeof rows[i], g_distance ? "PRETEND DISTANCE:  < %d MS >" : "PRETEND DISTANCE:  < NONE >", g_distance);
    const char* caret = GetTickCount() / 500 % 2 ? "_" : " ";
    const bool typing = g_built && RowAt(At<int16_t>(At<void*>(g_screen, 8), 0x28)) == row;
    if (row >= Player0 && row <= Player3) return " ";   // (DrawPlayers)
    if (row == Settings || row == Game) snprintf(out, sizeof rows[i], "GAME:  %s - %s - %s", g_levels.empty() ? "NONE" : g_levels[g_mission].title.c_str(), kDifficulties[g_difficulty], g_team ? "US DELTA FORCE" : "SAS");
    if (row == Ready) return g_ready ? "READY:  < YES >" : "READY:  < NO >";
    if (row == Remove) {
        std::string name;
        for (size_t g = 0; g < g_guests.size(); ++g)
            if (g_guests[g].id == g_about) name = NameOnRow(PlayerOfGuest(g));
        snprintf(out, sizeof rows[i], "REMOVE:  %s", name.c_str());
    }
    if (row == Name) snprintf(out, sizeof rows[i], "YOUR NAME:  %s%s", g_name.empty() && !typing ? steam::OwnName().c_str() : g_name.c_str(), typing ? caret : "");
    if (g_page == Page::Join && row == Address) {
        if (g_steamLobby) snprintf(out, sizeof rows[i], "THROUGH STEAM:  %s", steam::NameOf(steam::HostOfLobby()).c_str());
        else snprintf(out, sizeof rows[i], "ADDRESS:  %s%s", g_address.c_str(), typing ? caret : " ");
        return out;
    }
    if (g_page == Page::Join && row == Go) return g_guest ? "CONNECTING ..." : "CONNECT";
    if (row == Address) {
        const char* address = g_ownAddresses.empty() ? "NO NETWORK" : g_ownAddresses[g_addressIndex].c_str();
        if (g_ownAddresses.size() > 1) snprintf(out, sizeof rows[i], "YOUR ADDRESS:  < %s >  (%u/%u)", address, static_cast<unsigned>(g_addressIndex + 1), static_cast<unsigned>(g_ownAddresses.size()));
        else snprintf(out, sizeof rows[i], "YOUR ADDRESS:  %s", address);
    }
    if (row == Back) return "BACK";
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
