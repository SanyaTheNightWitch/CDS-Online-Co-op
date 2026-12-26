// Steam for the online co-op. The game itself knows nothing of Steam, so this uses Valve's steam_api.dll (from the Steamworks SDK,
// in the DesertStormMod folder) under the game's own number: friends see the game's name, and an invite starts the game.
//
// The host opens a lobby for four that friends can be invited to. Who accepts gets the lobby's number: from Steam directly while the
// game runs, or with "+connect_lobby <number>" when Steam starts it. In the lobby they learn each other's accounts, and from there on
// the same packets as with an address go through Steam (ISteamNetworkingMessages): no address, no open port.
//
// Without Steam, or without the file, everything else works as before.
#include "steam.h"

#include "../core/log.h"
#include "features.h"

#include <windows.h>
#include <mmsystem.h>

#include <algorithm>
#include <cstdlib>
#include <cstring>

namespace {
constexpr char kGame[] = "211780";
constexpr uint64_t kPerson = 0x0110000100000000ull;   // an account number's upper half: a person's ordinary account
#pragma pack(push, 1)
struct Identity { int type = 16, size = 8; uint64_t id = 0; uint8_t rest[120] = {}; };   // 16: a Steam account
#pragma pack(pop)
static_assert(sizeof(Identity) == 136);
struct Callback { int user, kind; uint8_t* data; int size; };
struct Message { void* data; int size; uint32_t connection; Identity from; };              // (the first part of it)
enum { kLobbyJoinRequested = 333, kLobbyEnter = 504, kLobbyCreated = 513, kCallCompleted = 703, kSessionRequest = 1251, kSessionFailed = 1252 };

#define STEAM_FUNCTIONS(X)                                                                                           \
    X(int, InitFlat, (char*)) X(int, GetHSteamPipe, ()) X(void, ManualDispatch_Init, ())                              \
    X(void, ManualDispatch_RunFrame, (int)) X(bool, ManualDispatch_GetNextCallback, (int, Callback*))                 \
    X(void, ManualDispatch_FreeLastCallback, (int))                                                                  \
    X(bool, ManualDispatch_GetAPICallResult, (int, uint64_t, void*, int, int, bool*))                                 \
    X(void*, SteamUser_v023, ()) X(uint64_t, ISteamUser_GetSteamID, (void*))                                          \
    X(void*, SteamFriends_v018, ()) X(int, ISteamFriends_GetFriendCount, (void*, int))                               \
    X(uint64_t, ISteamFriends_GetFriendByIndex, (void*, int, int)) X(int, ISteamFriends_GetFriendPersonaState, (void*, uint64_t)) \
    X(const char*, ISteamFriends_GetFriendPersonaName, (void*, uint64_t)) X(const char*, ISteamFriends_GetPersonaName, (void*)) \
    X(bool, ISteamFriends_GetFriendGamePlayed, (void*, uint64_t, void*))                                              \
    X(void*, SteamMatchmaking_v009, ()) X(uint64_t, ISteamMatchmaking_CreateLobby, (void*, int, int))                 \
    X(uint64_t, ISteamMatchmaking_JoinLobby, (void*, uint64_t)) X(void, ISteamMatchmaking_LeaveLobby, (void*, uint64_t)) \
    X(bool, ISteamMatchmaking_InviteUserToLobby, (void*, uint64_t, uint64_t))                                         \
    X(int, ISteamMatchmaking_GetNumLobbyMembers, (void*, uint64_t))                                                  \
    X(uint64_t, ISteamMatchmaking_GetLobbyMemberByIndex, (void*, uint64_t, int))                                      \
    X(uint64_t, ISteamMatchmaking_GetLobbyOwner, (void*, uint64_t))                                                  \
    X(void*, SteamNetworkingMessages_SteamAPI_v002, ())                                                              \
    X(int, ISteamNetworkingMessages_SendMessageToUser, (void*, const Identity&, const void*, uint32_t, int, int))     \
    X(int, ISteamNetworkingMessages_ReceiveMessagesOnChannel, (void*, int, Message**, int))                           \
    X(bool, ISteamNetworkingMessages_AcceptSessionWithUser, (void*, const Identity&))                                 \
    X(bool, ISteamNetworkingMessages_CloseSessionWithUser, (void*, const Identity&))                                  \
    X(int, ISteamNetworkingMessages_GetSessionConnectionInfo, (void*, const Identity&, void*, void*))                 \
    X(bool, ISteamUser_BLoggedOn, (void*)) X(void*, SteamUtils_v011, ()) X(bool, ISteamUtils_IsOverlayEnabled, (void*)) \
    X(void*, SteamNetworkingUtils_SteamAPI_v004, ()) X(void, ISteamNetworkingUtils_InitRelayNetworkAccess, (void*))   \
    X(bool, ISteamNetworkingUtils_SetGlobalConfigValueInt32, (void*, int, int)) X(void, SteamNetworkingMessage_t_Release, (Message*))
#define X(result, name, arguments) result(__cdecl* name) arguments = nullptr;
struct { STEAM_FUNCTIONS(X) } api;
#undef X

bool g_on = false;
const char* g_why = "STEAM ISN'T RUNNING";
int g_pipe = 0;
void *g_user = nullptr, *g_friends = nullptr, *g_match = nullptr, *g_talk = nullptr;
uint64_t g_me = 0, g_lobby = 0, g_accepted = 0, g_creating = 0, g_entering = 0, g_host = 0;   // g_host: of the lobby this PC was invited to
struct Talking { uint64_t id; int was = -1, seconds = 0; bool relayed = false; };
std::vector<Talking> g_talking;        // the accounts packets go to
Talking& With(uint64_t id) {
    for (Talking& t : g_talking)
        if (t.id == id) return t;
    return g_talking.emplace_back(Talking{id});
}
bool Known(uint64_t id) { return std::any_of(g_talking.begin(), g_talking.end(), [id](const Talking& t) { return t.id == id; }); }
steam::Joining g_joining = steam::Joining::No;

bool Load() {
    static bool tried = false, good = false;
    if (tried) return good;
    tried = true;
    wchar_t path[MAX_PATH] = L"";
    GetModuleFileNameW(nullptr, path, MAX_PATH);
    if (wchar_t* slash = wcsrchr(path, L'\\')) slash[1] = 0;
    wcscat_s(path, L"DesertStormMod\\steam_api.dll");
    HMODULE dll = LoadLibraryW(path);
    if (!dll) return dslog::Write("Steam: DesertStormMod\\steam_api.dll can't be loaded (%lu)", GetLastError()), false;
    good = true;
#define X(result, name, arguments)                                                                          \
    if (!(api.name = reinterpret_cast<result(__cdecl*) arguments>(GetProcAddress(dll, "SteamAPI_" #name)))) \
        good = false, dslog::Write("Steam: steam_api.dll has no " #name);
    STEAM_FUNCTIONS(X)
#undef X
    return good;
}
bool g_self = false;                                        // SelfTest
bool InLobby(uint64_t id) {
    if (!g_lobby) return false;
    for (int i = api.ISteamMatchmaking_GetNumLobbyMembers(g_match, g_lobby); i-- > 0;)
        if (api.ISteamMatchmaking_GetLobbyMemberByIndex(g_match, g_lobby, i) == id) return true;
    return false;
}
#ifndef DS_DIST
// One account only: packets to oneself.
void SelfTest() {
    Identity who;
    who.id = g_me;
    static uint8_t out[1500], in[2048];
    g_self = true, With(g_me);
    for (int i = 0; i < 1500; ++i) out[i] = static_cast<uint8_t>(i * 7);
    dslog::Write("Steam test: %d friends online, %d in the lobby, the owner is %s", static_cast<int>(steam::Friends().size()), api.ISteamMatchmaking_GetNumLobbyMembers(g_match, g_lobby),
                 api.ISteamMatchmaking_GetLobbyOwner(g_match, g_lobby) == g_me ? "this account" : "somebody else");
    int came = 0, good = 0, last = 0;
    for (int i = 0; i < 400; ++i) {
        if (i < 300) last = api.ISteamNetworkingMessages_SendMessageToUser(g_talk, who, out, 1 + i * 5 % 1500, 1 | 32, 0);
        steam::Frame();
        sockaddr_in from{};
        while (const int n = steam::Receive(in, sizeof in, from)) ++came, good += !memcmp(in, out, n) && steam::Is(from) && (kPerson | from.sin_addr.s_addr) == g_me;
        Sleep(5);
    }
    g_talking.clear(), g_self = false;
    dslog::Write("Steam test: 300 packets to this account: %d came, %d right (last result %d)", came, good, last);
}
#endif
void Created(const uint8_t* p, bool failed) {
    int result = 0;
    memcpy(&result, p, 4);
    uint64_t lobby = 0;
    memcpy(&lobby, p + 8, 8);
    if (failed || result != 1) return dslog::Write("Steam: no lobby (%d)", result);
    g_lobby = lobby;
    dslog::Write("Steam: the lobby is open");
}
void Entered(const uint8_t* p, bool failed) {
    uint64_t lobby = 0;
    uint32_t answer = 0;
    memcpy(&lobby, p, 8), memcpy(&answer, p + 16, 4);
    g_joining = steam::Joining::Failed;
    if (failed || answer != 1) return dslog::Write("Steam: the lobby can't be entered (%u)", answer);
    g_lobby = lobby, g_host = api.ISteamMatchmaking_GetLobbyOwner(g_match, lobby);
    if (g_host == g_me || g_host >> 32 != kPerson >> 32) return g_host = 0, dslog::Write("Steam: the host has left the lobby"), steam::Leave();
    With(g_host);
    g_joining = steam::Joining::Done;
    dslog::Write("Steam: in the host's lobby");
}
// How the line to each of the others is, for the log: when it changes, and every 15 s.
void Line() {
    static DWORD at = 0;
    if (steam::Ticks() - at < 1000) return;
    at = steam::Ticks();
    for (Talking& t : g_talking) {
        Identity who;
        who.id = t.id;
        uint8_t info[1024] = {}, now[512] = {};                     // SteamNetConnectionInfo_t (flags at 440), SteamNetConnectionRealTimeStatus_t
        const int state = api.ISteamNetworkingMessages_GetSessionConnectionInfo(g_talk, who, info, now);
        int ping = 0, flags = 0, reason = 0;
        float v[6] = {};
        memcpy(&reason, info + 180, 4), memcpy(&flags, info + 440, 4), memcpy(&ping, now + 4, 4), memcpy(v, now + 8, sizeof v);
        if (state == t.was && ++t.seconds % 15) continue;
        t.relayed = (flags & 16) != 0;
        static const char* const kStates[] = {"none", "connecting", "finding a way", "connected", "closed by the other side", "problem here"};
        dslog::Write("Steam: line %d %s, ping %d ms, %s, arrives %.0f%% here, %.0f%% there, %.0f packets/s (%.0f KB/s) out, %.0f (%.0f KB/s) in%s%.127s", static_cast<int>(&t - g_talking.data()) + 1,
                     state >= 0 && state < 6 ? kStates[state] : "?", ping, flags & 16 ? "by way of Steam's relays" : "direct", v[0] * 100, v[1] * 100, v[2], v[3] / 1024, v[4], v[5] / 1024,
                     reason ? ", " : "", reason ? reinterpret_cast<const char*>(info + 184) : "");
        t.was = state;
    }
}
// The menu's letters: capitals, no others than English ones.
std::string Plain(const char* name) {
    std::string s;
    for (const char* c = name ? name : ""; *c && s.size() < 24; ++c)
        if (*c >= ' ' && *c < 127) s += static_cast<char>(toupper(static_cast<unsigned char>(*c)));
        else if ((*c & 0xC0) != 0x80) s += '?';
    return s;
}
void Told(const Callback& c) {
    if (c.kind == kLobbyJoinRequested && c.size >= 8) {
        memcpy(&g_accepted, c.data, 8);
        dslog::Write("Steam: an invite was accepted");
    } else if (c.kind == kSessionRequest && c.size >= 16) {
        Identity who;
        memcpy(&who, c.data, 16);
        // Only those in the lobby. (Steam asks again with their next packet, should it not know them yet.)
        const bool good = who.type == 16 && (who.id != g_me || g_self) && (Known(who.id) || InLobby(who.id));
        if (good) api.ISteamNetworkingMessages_AcceptSessionWithUser(g_talk, who);
        static int told = 0;
        if (told++ < 40) dslog::Write("Steam: somebody wants to talk: %s", good ? "a player of our lobby" : "not in our lobby, refused");
    } else if (c.kind == kSessionFailed) {
        static DWORD at = 0;
        if (at && steam::Ticks() - at < 2000) return;
        at = steam::Ticks() | 1;
        int reason = 0;
        if (c.size >= 312) memcpy(&reason, c.data + 180, 4);        // SteamNetConnectionInfo_t: m_eEndReason, m_szEndDebug
        dslog::Write("Steam: the connection to the other player failed (%d: %.127s)", reason, c.size >= 312 ? reinterpret_cast<const char*>(c.data + 184) : "");
    } else if (c.kind == kCallCompleted && c.size >= 16) {
        uint64_t call = 0;
        int kind = 0;
        uint32_t size = 0;
        memcpy(&call, c.data, 8), memcpy(&kind, c.data + 8, 4), memcpy(&size, c.data + 12, 4);
        uint8_t data[256] = {};
        bool failed = false;
        if (size > sizeof data || !api.ManualDispatch_GetAPICallResult(g_pipe, call, data, static_cast<int>(size), kind, &failed)) failed = true;
        if (call != g_creating && call != g_entering) {     // given up meanwhile: out again
            uint64_t lobby = 0;
            memcpy(&lobby, data + (kind == kLobbyCreated ? 8 : 0), 8);
            if (!failed && lobby && lobby != g_lobby && (kind == kLobbyCreated || kind == kLobbyEnter)) api.ISteamMatchmaking_LeaveLobby(g_match, lobby);
        } else if (call == g_creating) g_creating = 0, Created(data, failed || kind != kLobbyCreated);
        else g_entering = 0, Entered(data, failed || kind != kLobbyEnter);
    }
}
}  // namespace

const char* steam::WhyNot() { return g_why; }
bool steam::Start() {
    if (g_on) return true;
    if (features::LocalTest() == 2 || ((features::ProbeTest() || testenv("DS_LOBBY")) && !testenv("DS_STEAM"))) return false;   // tests, player 2's window on one PC
    static DWORD tried = 0;
    if (tried && steam::Ticks() - tried < 3000) return false;
    tried = steam::Ticks() | 1;
    if (!Load()) return g_why = "STEAM'S FILE IS MISSING - INSTALL THE MOD AGAIN", false;
    if (!GetEnvironmentVariableA("SteamAppId", nullptr, 0)) SetEnvironmentVariableA("SteamAppId", kGame);   // (Steam sets it when it starts the game)
    char text[1024] = "";
    if (const int r = api.InitFlat(text)) {
        g_why = r == 2 ? "STEAM ISN'T RUNNING" : r == 3 ? "STEAM IS OUT OF DATE" : "STEAM DOESN'T ANSWER - START THE GAME FROM STEAM";
        dslog::Write("Steam: not connected (%d): %s", r, text);
        return false;
    }
    api.ManualDispatch_Init();
    g_pipe = api.GetHSteamPipe();
    timeBeginPeriod(1);                                     // (netlink.cpp waits in steps of 1 ms)
    g_user = api.SteamUser_v023(), g_friends = api.SteamFriends_v018(), g_match = api.SteamMatchmaking_v009(), g_talk = api.SteamNetworkingMessages_SteamAPI_v002();
    void* utils = api.SteamNetworkingUtils_SteamAPI_v004();
    if (!g_user || !g_friends || !g_match || !g_talk || !utils) return g_why = "STEAM IS OUT OF DATE", false;
    api.ISteamNetworkingUtils_InitRelayNetworkAccess(utils);   // takes a few seconds: begin now
    // Room for a resync (netmend.cpp), some hundred packets at once: send buffer, least and greatest rate.
    api.ISteamNetworkingUtils_SetGlobalConfigValueInt32(utils, 9, 4 << 20);
    api.ISteamNetworkingUtils_SetGlobalConfigValueInt32(utils, 10, 512 << 10), api.ISteamNetworkingUtils_SetGlobalConfigValueInt32(utils, 11, 4 << 20);
    g_me = api.ISteamUser_GetSteamID(g_user), g_on = true;
    // (the W one: the game takes the other apart)
    if (const wchar_t* at = wcsstr(GetCommandLineW(), L"+connect_lobby")) g_accepted = wcstoull(at + 14, nullptr, 10);
    void* tools = api.SteamUtils_v011();
    dslog::Write("Steam: connected%s, %s, overlay %s", g_accepted ? ", started by an invite" : "", api.ISteamUser_BLoggedOn(g_user) ? "signed in" : "OFFLINE", tools && api.ISteamUtils_IsOverlayEnabled(tools) ? "on" : "off");
    return true;
}
DWORD steam::Ticks() { return static_cast<DWORD>(GetTickCount64()); }
void steam::Frame() {
    if (!g_on) return;
    api.ManualDispatch_RunFrame(g_pipe);
    Line();
    for (Callback c; api.ManualDispatch_GetNextCallback(g_pipe, &c); api.ManualDispatch_FreeLastCallback(g_pipe)) Told(c);
#ifndef DS_DIST
    static bool tested = false;
    if (const char* t = testenv("DS_STEAM"); t && !strcmp(t, "self") && g_lobby && !tested) tested = true, SelfTest();
#endif
}

std::vector<steam::Friend> steam::Friends() {
    std::vector<Friend> all;
    if (!g_on) return all;
    for (int i = 0, n = api.ISteamFriends_GetFriendCount(g_friends, 4); i < n; ++i) {
        const uint64_t id = api.ISteamFriends_GetFriendByIndex(g_friends, i, 4);
        if (!api.ISteamFriends_GetFriendPersonaState(g_friends, id)) continue;
        uint8_t game[64] = {};
        const bool plays = api.ISteamFriends_GetFriendGamePlayed(g_friends, id, game);
        uint32_t app = 0;
        memcpy(&app, game, 4);
        const std::string name = Plain(api.ISteamFriends_GetFriendPersonaName(g_friends, id));
        all.push_back({id, name, plays && (app & 0xFFFFFF) == static_cast<uint32_t>(atoi(kGame))});
    }
    std::sort(all.begin(), all.end(), [](const Friend& a, const Friend& b) { return a.here != b.here ? a.here : a.name != b.name ? a.name < b.name : a.id < b.id; });
    return all;
}

void steam::Host() {
    Leave();
    if (!Start()) return;
    const bool alone = testenv("DS_STEAM") != nullptr;             // tests: nobody sees the lobby
    dslog::Write("Steam: asking for a lobby");
    g_creating = api.ISteamMatchmaking_CreateLobby(g_match, alone ? 0 : 1, 4);   // friends (and who they are invited by); four
}
bool steam::CanInvite() { return g_on && g_lobby != 0; }
bool steam::Invite(uint64_t id) {
    const bool sent = CanInvite() && api.ISteamMatchmaking_InviteUserToLobby(g_match, g_lobby, id);
    dslog::Write("Steam: invite %s", sent ? "sent" : "NOT sent");
    return sent;
}
uint64_t steam::Accepted() {
    const uint64_t a = g_accepted;
    g_accepted = 0;
    return a;
}
void steam::Join(uint64_t lobby) {
    Leave();
    if (!Start()) { g_joining = Joining::Failed; return; }
    dslog::Write("Steam: entering the host's lobby");
    g_joining = Joining::Yes, g_entering = api.ISteamMatchmaking_JoinLobby(g_match, lobby);
}
steam::Joining steam::State() { return g_joining; }
sockaddr_in steam::HostOfLobby() {
    sockaddr_in a{};
    a.sin_family = kFamily, a.sin_addr.s_addr = static_cast<uint32_t>(g_host);
    return a;
}
std::string steam::OwnName() { return g_on ? Plain(api.ISteamFriends_GetPersonaName(g_friends)) : ""; }
std::string steam::NameOf(const sockaddr_in& player) {
    return g_on && Is(player) && player.sin_addr.s_addr ? Plain(api.ISteamFriends_GetFriendPersonaName(g_friends, kPerson | player.sin_addr.s_addr)) : "";
}
bool steam::Relayed(const sockaddr_in& player) {
    for (const Talking& t : g_talking)
        if (Is(player) && t.id == (kPerson | player.sin_addr.s_addr)) return t.relayed;
    return false;
}
void steam::Leave() {
    if (g_on && g_lobby) api.ISteamMatchmaking_LeaveLobby(g_match, g_lobby), dslog::Write("Steam: left the lobby");
    if (g_on && !g_talking.empty()) Sleep(80);                      // the last packets (a goodbye) are still on their way out
    for (const Talking& t : g_talking) {
        Identity who;
        who.id = t.id;
        api.ISteamNetworkingMessages_CloseSessionWithUser(g_talk, who);
    }
    g_talking.clear();
    g_lobby = g_host = g_creating = g_entering = 0, g_joining = Joining::No;
}

void steam::Send(const sockaddr_in& to, const void* p, int size) {
    if (!g_on) return;
    Identity who;
    who.id = kPerson | to.sin_addr.s_addr;
    // Like UDP: may get lost, not held back; a broken connection is made anew.
    api.ISteamNetworkingMessages_SendMessageToUser(g_talk, who, p, static_cast<uint32_t>(size), 1 | 32, 0);
}
int steam::Receive(void* p, int size, sockaddr_in& from) {
    if (!g_on) return 0;
    Message* m = nullptr;
    while (api.ISteamNetworkingMessages_ReceiveMessagesOnChannel(g_talk, 0, &m, 1) == 1) {
        const int n = m->size;
        const uint64_t id = m->from.type == 16 ? m->from.id : 0;
        const bool good = n > 0 && n <= size && (Known(id) || InLobby(id));
        if (good) memcpy(p, m->data, n);
        api.SteamNetworkingMessage_t_Release(m);
        if (!good) continue;
        With(id);
        from = {};
        from.sin_family = kFamily, from.sin_addr.s_addr = static_cast<uint32_t>(id);
        return n;
    }
    return 0;
}
