// Online co-op: two to four PCs run the same level in step. Started from the ONLINE CO-OP screen (netlobby.cpp).
//
// Every PC runs the whole game for all players; only what each player does is sent. Before each frame the local player's
// actions (after their own key bindings, pad and sensitivity) are read and sent for a frame a little later (g_delay); a
// frame starts once every player's actions for it are here. netprobe.cpp keeps the copies the same: clock, random
// numbers, nothing decided by what a screen shows.
//
// Three or four: a star. Guests talk to the host alone; he passes everybody's actions on, and also what each PC says about the
// others' (Report, the pause, "my mission is over"), so a guest works out from one line what it needs to know of all.
//
// Tests start it with the environment variable DS_NET = "player,players,own port,other's address,other's port" (from 0).
// UDP; every packet repeats the inputs the other side may have missed, so lost packets need no extra care. Each carries
// a checksum of the units at a recent frame: the first one that differs is written to the log.
//
// Actions reach the game in three functions, with the player's input block (0x60F5B8 + i * 0x478):
//   0x450770 (action, 2 pressed / 4 held / 8 released), 0x450920 (action, opposite: -1..1, splitscreen.cpp AxisValue),
//   the mouse movement read at 0x44B396 / 0x44F8D7 (splitscreen.cpp MouseRead).
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <unordered_map>
#include <vector>

#include "core/log.h"
#include "core/patch.h"
#include "core/settings.h"
#include "features/click.h"
#include "features/features.h"
#include "features/framerec.h"
#include "features/pausemenu.h"
#include "features/stats.h"
#include "features/steam.h"
#include "features/netlink.h"

void NameFor(int player, char (&name)[net::kNameText]);

namespace {
constexpr uint32_t kBlocks = 0x60F5B8, kBlockSize = 0x478, kButton = 0x450770, kMouseDelta = 0x538080, kSmoother = 0x754BEC;
constexpr uint32_t kPollInput = 0x5385C0, kInputRead = 0x538520;   // the game's own reading of keys, mouse and pads; "just pressed" becomes "held"
constexpr int kActions = 0x50, kAxes = 8, kMaxPlayers = net::kMaxPlayers, kKeep = 256, kRoom = 1040;   // kRoom: bytes of inputs in a packet
constexpr uint32_t kMagic = 0x34434442;   // changes with the packet's layout

#pragma pack(push, 1)
struct Input {
    uint8_t button[3][kActions / 8];   // pressed, held, released
    uint8_t axes, axis[kAxes];
    float value[kAxes], mouseX, mouseY, turretX, turretY;   // turret: a tank's aim, degrees (turret.cpp)
    int8_t wheel;                      // mouse wheel: 1 up, -1 down
    uint8_t keys[6];                   // held keys the mission script or a tank asks for (virtual-key codes)
    uint8_t talk;                      // who is still speaking on this PC (ApiSpeaking), a bit each
    uint8_t pause;                     // this player pauses the game: 1 the menu, 2 the objectives
    uint16_t ui, spot;                 // the loadout screen: keys pressed, what was clicked
    uint16_t cam;                      // free camera (kCam...): what its keys and the pad say
    int8_t camX, camY;                 // sideways, forward, in 1/100
    uint8_t look[3];                   // his mouse settings (PackLook): changed in the pause menu they count from the same frame on both PCs
    uint8_t gone;                      // nobody sits here (any more): the host fills in for him, so it is the same frame for all (Seats)
    uint8_t deal;                      // the host's: 0x80 | soldier's role << 4 | the player who gets him (Deal)
};
struct Report { uint8_t number, late; int8_t spare, calm; };   // how early one player's inputs came at one PC in the last kReportFrames:
                                       // frames that waited; fewest frames in hand; the same without the worst 5 frames
struct Packet {
    uint32_t magic;
    uint64_t token;                    // of this session
    uint8_t player, epoch;             // the sender; levels started in this session
    uint8_t menu;                      // the sender's mission is over
    uint8_t pauseOpen;                 // a menu is still open: the sender's; from the host: his or another guest's
    uint32_t pauseTick;                // the last pause this side has reached (from the host: they all have)
    uint8_t want[kMaxPlayers];         // own delay now; from the host everybody's
    Report report[kMaxPlayers];        // from a guest: of each player's inputs; from the host: of this guest's inputs at each PC
    uint32_t level;                    // its name
    uint32_t need[kMaxPlayers];        // the first frame of each player's the sender still misses
    uint32_t hashTick, hash;
    uint16_t stamp, echo, held;        // for the ping: own clock (ms), theirs as it came last, how long ago
    uint32_t mend;                     // the host's: put right at this frame (netmend.cpp), 0 = nothing
    uint8_t about;                     // the host's: this player's name, one after the other (somebody may have come later)
    char name[net::kNameText];
    uint32_t first[kMaxPlayers];       // the inputs in here: whose, from which frame, how many (Pack)
    uint8_t count[kMaxPlayers];
    uint16_t size;
    uint8_t data[kRoom];
};
#pragma pack(pop)
constexpr int kHeader = offsetof(Packet, data);

int g_me = -1, g_players = 0, g_host = 0, g_delay = 4;   // frames between doing and happening at a level's start (DS_NETDELAY)
int g_levelPlayers = 1;                  // when this level started
uint64_t g_token = 0;
uint8_t g_epoch = 0;
uint32_t g_level = 0;
bool g_active = false, g_alone = false, g_inGame = false;
net::Look g_looks[kMaxPlayers], g_ownLook, g_oldLook[kMaxPlayers];
bool g_haveLooks = false;
int g_deals[4] = {-1, -1, -1, -1};
uint32_t g_dealUntil[4] = {};   // the host's choices in the pause menu, by role (DealNow)
// A line to another PC: the host has one to every guest, a guest only the one to the host.
struct Link {
    bool on = false;
    sockaddr_in to{};
    bool heard = false;                // in this level
    double lastHeard = 0;              // when anything of theirs came in
    uint32_t needs[kMaxPlayers] = {};  // the first frame of each player's they still miss
    bool menu = false, pauseOpen = false;
    uint32_t pauseTick = 0, checked = 0;
    uint16_t stamp = 0;                // the other side's clock in its last packet, which came at
    double stampAt = 0, ping = -1;     // milliseconds there and back, evened out; < 0 = unknown
    int gapSent = 0; double gapHere = 0, gapAt = 0;   // the last break in their packets: how long by their clock, by ours, when
} g_links[kMaxPlayers];
bool Hub() { return g_me >= 0 && g_me == g_host; }
int OnlyOther() { return g_me < 0 ? -1 : 1 - g_me; }   // with two players
template <class F> bool AnyLink(F f) {
    for (Link& l : g_links)
        if (l.on && f(l)) return true;
    return false;
}
int Links() { int n = 0; for (const Link& l : g_links) n += l.on; return n; }
bool g_left[kMaxPlayers] = {};         // the host's: this guest is gone, his seat is filled in for
bool g_toldGone[kMaxPlayers] = {};
bool g_empty[kMaxPlayers] = {};        // in the game: his soldiers are somebody else's (from the same frame on everywhere)
// Joining a running game (netjoin.cpp). The host's side: the game is on tape while seats may be taken; who has nearly caught up is let in
// (Admit): from the next frame on there is a line to him, and his own inputs count from g_seatAt on.
bool g_open = false;
int g_admit = -1, g_letIn = -1;        // to be let in; in the next frame's record on the tape
uint32_t g_seatAt[kMaxPlayers] = {};
bool g_mended = false;                 // in this frame
// The latecomer's: everything so far is played again from the tape.
bool g_catch = false, g_catchNext = false;
uint32_t g_liveFrom = 0, g_fed = 0;    // from this frame on the others count on him (0 = not known yet); the next frame of the tape
uint8_t g_marks[kKeep];                // of the frames on the tape: 1 = put right then
Input g_fedLast[kMaxPlayers];
uint8_t g_asked[32];                   // keys NetKey was asked for
int g_askedCount = 0;
Input g_inputs[kMaxPlayers][kKeep];
uint32_t g_have[kMaxPlayers];          // inputs are here for the frames below this one
uint32_t g_tick = 0;
bool Live() { return !g_catch || (g_liveFrom && g_tick >= g_liveFrom); }
uint32_t g_hashes[kKeep], g_hashTicks[kKeep], g_hashTick = 0;
uint32_t g_lastMenu = 0;               // front-end state before the next level: 9 = LOAD GAME
bool g_menu = false;                   // MISSION COMPLETE and the like: each PC uses its own keys
bool g_over = false;                   // the mission has ended: from here on menus only
bool g_running = false, g_capturing = false, g_drifted = false;
uint32_t g_pauseTick = 0, g_pauseAfter = 0;   // the last pause; none again before this frame
bool g_pauseOpen = false;

// The own delay follows the line (every input says for which frame it is, so the two may differ and change at any time):
// the other side reports how early our inputs are there. Early all the time: one frame less; it had to wait: one more. With more
// players the one where they come latest counts.
constexpr int kLeastDelay = 1, kMostDelay = 15, kReportFrames = 30;
int g_want = 4, g_wants[kMaxPlayers] = {4, 4, 4, 4};
struct Stream {                        // one player's inputs as they come in here, since the last report
    int spare = 127, waitedLong = 0;
    bool waitedOnce = false;           // more than 15 ms, once
    uint8_t inHandNow[kReportFrames] = {};   // how many frames had this many in hand
} g_streams[kMaxPlayers];
uint8_t g_report = 0, g_adapted = 0;   // number of the last report; of the last one of the others' used here
Report g_reports[kMaxPlayers][kMaxPlayers] = {};   // [at whose PC][whose inputs]
double g_holdUntil = 0, g_hold = 10000, g_raised = 0;
constexpr uint8_t kSingle = 200;       // Packet::late: one input came more than 15 ms late, and was the only one
Input g_fold;                          // read for a frame that was left out when the delay shrank: goes with the next
bool g_folded = false;
uint32_t g_waits = 0;
double g_waited = 0, g_longest = 0;
int g_inHand = 0;                      // frames of theirs waiting here, summed up for the log
int g_cushion = 0;                     // frames more than usual the other side should have in hand (Adapt)
constexpr int kMostCushion = 2;

int PlayerOf(const uint8_t* block) {
    const uint32_t off = reinterpret_cast<uint32_t>(block) - kBlocks;
    return off % kBlockSize == 0 && off / kBlockSize < static_cast<uint32_t>(g_players) ? static_cast<int>(off / kBlockSize) : -1;
}
// Tests: DS_FAULT=<frame>:<what>,...: this PC alone goes wrong. i<n> = the players do something else for n frames, r = a random number more,
// m = everybody moved 3 m, h = everybody's health, k = the enemies near player 1 drop dead.
int g_faultFor = 0;
const Input& Current(int player) {
    static Input other;
    if (g_faultFor > 0) {
        memset(&other, 0, sizeof other);
        other.axes = 1, other.axis[0] = 9, other.value[0] = 1.0f, other.mouseX = 4.0f, other.button[1][1] = 2;
        return other;
    }
    return g_inputs[player][g_tick % kKeep];
}
void Fault() {
    static const char* const list = testenv("DS_FAULT");
    if (g_faultFor > 0) --g_faultFor;
    if (!list || !features::ProbeTest()) return;
    for (const char* p = list; p; p = strchr(p, ',') ? strchr(p, ',') + 1 : nullptr) {
        const char* what = strchr(p, ':');
        if (!what || static_cast<uint32_t>(atoi(p)) != g_tick) continue;
        dslog::Write("Test: frame %u, fault %.6s", g_tick, what + 1);
        if (what[1] == 'i') g_faultFor = atoi(what + 2);
        if (what[1] == 'r') ++*reinterpret_cast<uint32_t*>(0x61DFE4);
        if (what[1] != 'm' && what[1] != 'h' && what[1] != 'k') continue;
        void* objects = *reinterpret_cast<void**>(0x63C9A0);
        for (int id = 0; id < 1000; ++id) {
            auto* o = reinterpret_cast<uint8_t*(__thiscall*)(void*, int)>(0x4CA660)(objects, id);
            if (!o || !(*reinterpret_cast<uint32_t*>(o + 0xC) & 1) || !*reinterpret_cast<uint8_t**>(o + 0x2C)) continue;
            if (what[1] == 'm') *reinterpret_cast<float*>(*reinterpret_cast<uint8_t**>(o + 0x2C) + 0xF4) += 300.0f;
            else if (what[1] == 'h' || id > 20) *reinterpret_cast<float*>(o + 0x54) = what[1] == 'h' ? 40.0f : 0.0f;
        }
    }
}
bool Bit(const uint8_t* bits, int i) { return bits[i / 8] >> (i % 8) & 1; }
// What the soldier is told: nothing while his player flies the free camera or has a screen open.
const Input& Given(int player) {
    static const Input nothing{};
    return features::NetHandsOff(player) ? nothing : Current(player);
}

int g_turn = -1;                       // whose keys the game asked for last: the player it is busy with
int(__fastcall* g_button)(uint8_t*, void*, int, uint32_t) = nullptr;   // the game's own 0x450770
// A pad's aim and switch-target buttons (padaim.cpp) travel in the "pressed" / "released" bits of those actions, which the
// game never asks for (it reads "held" and works out the rest).
constexpr int kFilmAction = 0x36;   // MOVIE_CANCEL
constexpr int kAimAction = 20, kSwitchAction = 18;
uint32_t g_padAim[4] = {};
uint32_t PadBits(const Input& in) {
    return (Bit(in.button[0], kAimAction) ? features::kPadAim : 0u) | (Bit(in.button[2], kAimAction) ? features::kPadAimHold : 0u) |
           (Bit(in.button[0], kSwitchAction) ? features::kPadSwitch : 0u) | (Bit(in.button[2], kSwitchAction) ? features::kPadNoAssist : 0u);
}
int __fastcall Button(uint8_t* block, void* edx, int action, uint32_t mode) {
    const int player = PlayerOf(block);
    if (g_running && g_menu && !g_capturing && player >= 0) {   // block 0 with everything this PC has, the other one silent
        if (player > 0) return 0;
        auto& devices = *reinterpret_cast<uint32_t*>(block + 0x38);
        auto& joystick = *reinterpret_cast<int32_t*>(block + 0x3C8);
        const uint32_t d = devices;
        const int32_t j = joystick;
        devices = 3, joystick = 0;
        const int r = g_button(block, edx, action, mode);
        devices = d, joystick = j;
        return r;
    }
    if (g_capturing || !g_running || player < 0) {
        if (!g_capturing && ((action == 0 && (mode & 4)) || *reinterpret_cast<const uint32_t*>(0x617C18) != 0xE)) features::TestPad(*reinterpret_cast<int32_t*>(block + 0x3C8));
        const int r = g_button(block, edx, action, mode);
        const uint32_t slot = (reinterpret_cast<uint32_t>(block) - kBlocks) / kBlockSize;   // also offline, where nobody has a number
        if (g_capturing || action != kAimAction || !(mode & 4) || slot >= 4) return r;
        g_padAim[slot] = features::ReadPadAim(block);
        return features::AimPress(block, g_padAim[slot], r);
    }
    if (action < 0 || action >= kActions) return 0;
    if (action == kFilmAction && !g_alone) return 0;   // skipping a cutscene is put to the vote
    g_turn = player;
    const Input& in = Given(player);
    if (action == kAimAction && (mode & 4)) return features::AimPress(block, PadBits(in), Bit(in.button[1], action));
    return ((mode & 2) && Bit(in.button[0], action)) || ((mode & 4) && Bit(in.button[1], action)) || ((mode & 8) && Bit(in.button[2], action));
}
float Axis(const Input& in, int action) {
    for (int i = 0; i < in.axes && i < kAxes; ++i)
        if (in.axis[i] == action) return in.value[i];
    return 0.0f;
}

// ---- reading the local player ----
// Test runs: DS_BOT=<number>: somebody who runs, looks round, shoots, changes weapons and presses everything.
bool Bot(Input& in) {
    static const char* const seed = testenv("DS_BOT");
    if (!seed || !features::ProbeTest()) return false;
    static uint32_t dice = 0;
    static int until = 0, epoch = -1, button = 0, walk = 8, side = 0;
    static float turn = 0, tilt = 0, pace = 0;
    static bool fire = false, was = false;
    auto roll = [](int n) { return static_cast<int>((dice = dice * 214013 + 2531011) >> 16 & 0x7FFF) % n; };
    memset(&in, 0, sizeof in);
    if (epoch != g_epoch) epoch = g_epoch, until = 0, dice = atoi(seed) * 7919 + g_me * 104729 + g_epoch * 31;
    if (g_tick < 90) return true;
    if (static_cast<int>(g_tick) >= until) {
        until = g_tick + 10 + roll(70);
        walk = 8 + roll(8), pace = roll(4) ? 1.0f : 0.0f, side = 8 + roll(8);
        turn = roll(3) ? 0.0f : (roll(200) - 100) * 0.03f, tilt = roll(4) ? 0.0f : (roll(200) - 100) * 0.01f;
        fire = roll(3) == 0, button = roll(3) ? 0 : 1 + roll(kActions - 1);
        if (button) in.button[0][button / 8] |= 1 << button % 8;
    }
    if (pace > 0) in.axis[0] = static_cast<uint8_t>(walk), in.value[0] = pace, in.axes = 1;
    if (pace > 0 && side != walk) in.axis[1] = static_cast<uint8_t>(side), in.value[1] = pace, in.axes = 2;
    for (int i = 0; i < in.axes; ++i) in.button[1][in.axis[i] / 8] |= 1 << in.axis[i] % 8;
    if (button) in.button[1][button / 8] |= 1 << button % 8;
    in.mouseX = turn, in.mouseY = tilt, in.turretX = turn * 0.1f, in.turretY = tilt * 0.1f;
    in.wheel = static_cast<int8_t>(static_cast<int>(g_tick) == until - 5 && roll(2) ? roll(2) * 2 - 1 : 0);
    *reinterpret_cast<int*>(0x754C2C) = in.wheel * 120;   // as the real mouse would (it is left out of test runs)
    if (fire) in.button[1][0] |= 1, in.button[0][0] |= !was;
    if (!fire && was) in.button[2][0] |= 1;
    was = fire;
    return true;
}
// Test runs: DS_PRESS="<frame>:<action>+<action>,...": all but the last held for 24 frames, the last pressed in the middle for 6.
void Press(Input& in) {
    static const char* const list = testenv("DS_PRESS");
    if (!list || !features::ProbeTest()) return;
    for (const char* p = list; p && *p; p = strchr(p, ',') ? strchr(p, ',') + 1 : nullptr) {
        const int at = static_cast<int>(g_tick) - atoi(p);
        if (at < 0 || at >= 24) continue;
        for (const char* a = strchr(p, ':'); a;) {
            const int action = atoi(a + 1);
            const char* more = a + 1 + strspn(a + 1, "0123456789");
            const bool last = *more != '+';
            const int from = last ? 8 : 0, to = last ? 14 : 23;
            if (action < kActions && at >= from && at <= to) in.button[at == from ? 0 : at == to ? 2 : 1][action / 8] |= 1 << action % 8;
            if (action == kAimAction) in.button[0][action / 8] &= ~(1 << action % 8), in.button[2][action / 8] &= ~(1 << action % 8);
            if (action < kActions && at == from) in.button[1][action / 8] |= 1 << action % 8;
            a = last ? nullptr : more;
        }
    }
}
// Test runs: DS_STRAFE=<frame>: from there on, with every weapon in turn (2 s each): sideways, fire, sideways + fire, the same aimed,
// ahead + fire; the log says how far he got.
void Strafe(Input& in) {
    static const int start = testenv("DS_STRAFE") && features::ProbeTest() ? atoi(testenv("DS_STRAFE")) : 0;
    if (!start || static_cast<int>(g_tick) < start) return;
    constexpr int kPhase = 120, kPhases = 6;
    static const char* const names[kPhases] = {"next weapon", "sideways", "fire", "sideways + fire", "sideways + fire, aimed", "ahead + fire"};
    const int t = static_cast<int>(g_tick) - start, phase = t / kPhase % kPhases, at = t % kPhase, round = t / kPhase / kPhases;
    memset(&in, 0, sizeof in);
    auto* soldier = *reinterpret_cast<uint8_t**>(kBlocks + g_me * kBlockSize + 0x310);
    if (!soldier || !*reinterpret_cast<uint8_t**>(soldier + 0x2C)) return;
    const float* pos = reinterpret_cast<const float*>(*reinterpret_cast<uint8_t**>(soldier + 0x2C) + 0xF4);
    static float from[3];
    if (at == 40) memcpy(from, pos, sizeof from);
    static float kick = 0, drop = 0, sway = 0, last = 0;   // the view's push by shots: most, the largest step back within a frame; the scope's sway
    const float push = *reinterpret_cast<float*>(soldier + 0x29E4);
    if (at == 0) kick = drop = sway = 0;
    if (at) kick = std::fabs(push) > std::fabs(kick) ? push : kick, drop = std::max(drop, std::fabs(last) - std::fabs(push));
    last = push, sway = at < 60 ? 0 : std::max(sway, std::fabs(*reinterpret_cast<float*>(kBlocks + g_me * kBlockSize + 0x334)));
    if (at == kPhase - 10) {
        auto* gun = reinterpret_cast<uint8_t*(__thiscall*)(void*)>((*reinterpret_cast<uint32_t**>(soldier))[0x74 / 4])(soldier);
        auto* def = gun ? *reinterpret_cast<uint8_t**>(gun + 0x24) : nullptr;
        dslog::Write("Strafe: weapon type %d class %d, +C4 %d, %s: %.0f cm in 70 frames, stance %d, aiming %d, busy %d, ammo %u, kick %.2f, back %.2f, sway %.3f, view %d", def ? *reinterpret_cast<int*>(def) : -1, def ? *reinterpret_cast<int*>(def + 0xC0) : -1,
                     def ? def[0xC4] : -1, names[phase], std::sqrt((pos[0] - from[0]) * (pos[0] - from[0]) + (pos[2] - from[2]) * (pos[2] - from[2])), *reinterpret_cast<int*>(soldier + 0x348),
                     *reinterpret_cast<int*>(kBlocks + g_me * kBlockSize + 0x364), *reinterpret_cast<int*>(soldier + 0x2674), gun ? reinterpret_cast<uint32_t(__thiscall*)(void*)>(0x4A4AE0)(gun) : 0, kick, drop, sway,
                     *reinterpret_cast<int*>(kBlocks + g_me * kBlockSize + 0x318));
    }
    static bool up = false;   // stand up first
    if (phase == 0 && at == 5) up = *reinterpret_cast<int*>(soldier + 0x348) < 2;
    if (phase == 0 && up && at >= 10 && at <= 14) in.button[at == 10 ? 0 : at == 14 ? 2 : 1][0] |= 1 << 5, in.button[1][0] |= at < 14 ? 1 << 5 : 0;
    const bool side = phase == 1 || phase == 3 || phase == 4, fire = phase >= 2;
    if (side || phase == 5) {
        const int action = phase == 5 ? 12 : round & 1 ? 9 : 8;
        in.axes = 1, in.axis[0] = static_cast<uint8_t>(action), in.value[0] = 1.0f, in.button[1][action / 8] |= 1 << action % 8;
    }
    if (fire) in.button[1][0] |= 1, in.button[0][0] |= at % 60 == 0, in.button[1][0] &= at % 60 > 55 ? ~1 : ~0, in.button[2][0] |= at % 60 == 56;
    if (phase == 4 && (at < 6 || at > kPhase - 7)) in.button[1][kAimAction / 8] |= 1 << kAimAction % 8;
}
void CaptureAll(Input& in);
void PackLook(Input& in);
// Test runs: DS_SPIN=<x>: the mouse turns the view all the time, now one way, now the other. DS_WHEEL=<n>: next weapon every n frames.
void Capture(Input& in) {
    CaptureAll(in), Press(in), Strafe(in);
    // DS_FLY="<from>-<to>:<bits>,...": the free camera's keys (kCam..., features.h), added up.
    static const char* const fly = features::ProbeTest() ? testenv("DS_FLY") : nullptr;
    for (const char* p = fly; p && *p; p = strchr(p, ',') ? strchr(p, ',') + 1 : nullptr) {
        uint32_t from = 0, to = 0;
        int bits = 0;
        if (sscanf(p, "%u-%u:%d", &from, &to, &bits) == 3 && g_tick >= from && g_tick < to) in.cam |= static_cast<uint16_t>(bits);
    }
    // DS_GUNS="<frame>:<n>": Q n times from there on, then fire 100 frames of every 120.
    static const char* const guns = features::ProbeTest() ? testenv("DS_GUNS") : nullptr;
    if (guns && static_cast<int>(g_tick) >= atoi(guns)) {
        const int t = static_cast<int>(g_tick) - atoi(guns), presses = strchr(guns, ':') ? atoi(strchr(guns, ':') + 1) : 0, at = t % 120;
        if (t < presses * 20 && t % 20 < 6) in.keys[0] = 'Q';
        if (t >= 120 && at <= 100) in.button[at == 0 ? 0 : at == 100 ? 2 : 1][0] |= 1, in.button[1][0] |= at < 100;
    }
    // DS_KEYS="<frame>:<virtual key>,...": held for 6 frames (the vehicle menu's, the free camera's).
    static const char* const keys = features::ProbeTest() ? testenv("DS_KEYS") : nullptr;
    for (const char* p = keys; p && *p; p = strchr(p, ',') ? strchr(p, ',') + 1 : nullptr) {
        uint32_t from = 0;
        int vk = 0;
        if (sscanf(p, "%u:%d", &from, &vk) == 2 && g_tick >= from && g_tick < from + 6) in.keys[1] = static_cast<uint8_t>(vk);
    }
    static const char *const spin = testenv("DS_SPIN"), *const wheel = testenv("DS_WHEEL");
    if (spin && g_tick > 90) in.mouseX = static_cast<float>(atof(spin)) * std::sin(g_tick * 0.05f), in.turretX = in.mouseX * 0.1f;
    if (wheel && atoi(wheel) > 0 && g_tick > 300 && g_tick % atoi(wheel) == 0) in.wheel = 1;
}
// The game divides the mouse's way by the time it took. On the loadout screen time stands nearly still (Freeze in customise.cpp: a
// ten-thousandth), so a quick movement came out as 800000: the other PC refused that, and both waited for each other for good
// (Mission 3 to 4 over the internet, 2026-12-24). Such a frame counts as an ordinary one.
constexpr uint32_t kMouseSample = 0x5381B0, kMouseSampleSite = 0x53873C;
void __fastcall MouseSample(void* smoother, void*, const int32_t* moved, float seconds) {
    reinterpret_cast<void(__thiscall*)(void*, const int32_t*, float)>(kMouseSample)(smoother, moved, seconds > 0.0005f ? seconds : 1.0f / 60);
}
void CaptureAll(Input& in) {
    if (Bot(in)) return;
    memset(&in, 0, sizeof in);
    auto* block = reinterpret_cast<uint8_t*>(kBlocks + g_me * kBlockSize);
    if (!*reinterpret_cast<uint32_t*>(block + 0x310)) return;   // no soldier yet
    if (features::LocalTest() && !features::GameFocused()) return;   // the player is at the other window
    // Reading leaves marks in the block ("pad used last") that the other PC wouldn't have: put it back afterwards.
    static uint8_t saved[kBlockSize];
    memcpy(saved, block, kBlockSize);
    *reinterpret_cast<uint32_t*>(block + 0x38) = 3;       // keyboard, mouse and the first pad
    *reinterpret_cast<int32_t*>(block + 0x3C8) = 0;
    g_capturing = true;
    features::TestPad(0);
    const bool orders = g_button(block, nullptr, 26, 4) != 0;
    for (int a = 0; a < kActions; ++a) {
        for (int m = 0; m < 3; ++m)
            if (g_button(block, nullptr, a, 2u << m)) in.button[m][a / 8] |= 1 << (a % 8);
        // Two sticks move more actions than a packet has room for: only those the soldier or the open orders can use.
        if (a >= 55 || (orders ? a == 15 || a == 21 || a == 22 : a >= 37 && a <= 40)) continue;
        const float v = reinterpret_cast<float(__thiscall*)(void*, int, int)>(0x450920)(block, a, 0x50);
        if (v != 0.0f && in.axes < kAxes) in.axis[in.axes] = static_cast<uint8_t>(a), in.value[in.axes++] = v;
    }
    const uint32_t pad = features::ReadPadAim(block);
    auto put = [&](int m, int a, bool on) { in.button[m][a / 8] = static_cast<uint8_t>((in.button[m][a / 8] & ~(1 << a % 8)) | on << a % 8); };
    put(0, kAimAction, pad & features::kPadAim), put(2, kAimAction, pad & features::kPadAimHold), put(0, kSwitchAction, pad & features::kPadSwitch), put(2, kSwitchAction, pad & features::kPadNoAssist);
    // Tests: DS_MOUSE=<n>: the mouse moves n counts a frame while the loadout screen is open (hidden copies read no mouse).
    static const int counts = features::ProbeTest() && testenv("DS_MOUSE") ? atoi(testenv("DS_MOUSE")) : 0;
    if (counts) {
        const int32_t moved[2] = {features::CustomiseOpen() && g_tick % 60 < 10 ? counts : 0, 0};
        MouseSample(reinterpret_cast<void*>(kSmoother), nullptr, moved, *reinterpret_cast<const float*>(*reinterpret_cast<const uint8_t* const*>(0x63C958) + 0xA8));
    }
    reinterpret_cast<void(__thiscall*)(void*, float*, float*)>(kMouseDelta)(reinterpret_cast<void*>(kSmoother), &in.mouseX, &in.mouseY);
    const int wheel = *reinterpret_cast<const int*>(0x754C2C);
    in.wheel = static_cast<int8_t>((wheel > 0) - (wheel < 0));
    if (features::LocalTest() && features::ProbeTest() && g_tick % 100 == 0) dslog::Write("Net: frame %u, this window is in front", g_tick);
    features::TurretMouseDegrees(block, 1.0f / 60, in.turretX, in.turretY);
    features::ReadFreeCam(in.cam, in.camX, in.camY, in.turretX, in.turretY);
    g_capturing = false;
    memcpy(block, saved, kBlockSize);
    if (features::GameFocused() && !features::CustomiseOpen())
        for (int i = 0, n = 0; i < g_askedCount && n < 6; ++i)
            if (features::KeyHeld(g_asked[i]) || features::PadKey(g_asked[i])) in.keys[n++] = g_asked[i];
    static const bool early = testenv("DS_EARLY") != nullptr;   // the mouse moves from the first frame on, as with real players
    if (early && g_tick <= 300) in.mouseX = 3.0f * std::sin(g_tick * 0.3f + g_me) + 0.7f, in.mouseY = 1.3f * std::cos(g_tick * 0.21f), in.mouseX *= static_cast<float>(atof(testenv("DS_EARLY"))), in.mouseY *= static_cast<float>(atof(testenv("DS_EARLY"))), in.turretX = in.mouseX * 0.1f;
    if (features::ProbeTest() && g_tick > 300) {   // test runs: the players also look around and shoot
        const uint32_t t = (g_tick + g_me * 70) % 240;
        in.mouseX = t < 60 ? 0.25f * t : t < 120 ? -0.2f * (t - 60) : 0.0f;
        in.mouseY = t % 50 < 10 ? 1.0f : t % 50 < 20 ? -1.0f : 0.0f;
        static const bool still = testenv("DS_STILL") != nullptr;
        if (still) in.mouseY = 6.0f * std::sin(g_tick * 0.05f);
        in.turretX = in.mouseX * 0.1f, in.turretY = in.mouseY * 0.05f;
        if (t > 130 && t < 200) in.button[1][0] |= 1, in.button[0][0] |= t == 131;
        if (t == 200) in.button[2][0] |= 1;
        static const float flick = testenv("DS_FLICK") ? static_cast<float>(atof(testenv("DS_FLICK"))) : 1.0f;
        in.mouseX *= flick;
        if (flick < 0) in.mouseX = -flick, in.mouseY = 0;   // round and round
        static const bool sight = testenv("DS_SIGHT") != nullptr;   // player 1 looks through his tank's gun sight from frame 960 on; 2: both
        if (sight && (g_me == 0 || *testenv("DS_SIGHT") == '2') && g_tick >= 960 && g_tick < 966) in.keys[0] = VK_RBUTTON;
    }
}

// ---- the network ----
// Test runs: DS_NETBAD = "ms,jitter ms,percent lost" holds back and drops what we send, like the internet does.
struct Late { double due; sockaddr_in to; int size; Packet p; };
std::vector<Late> g_late;
int g_lag = 0, g_jitter = 0, g_loss = 0;
bool Cut() {   // tests: DS_LINECUT="<from>,<to>": seconds after the start in which nothing gets through
    static const char* const cut = testenv("DS_LINECUT");
    static int from = 0, to = 0;
    static const bool on = cut && sscanf(cut, "%d,%d", &from, &to) == 2;
    static const uint64_t begun = GetTickCount64();
    const int now = static_cast<int>((GetTickCount64() - begun) / 1000);
    return on && now >= from && now < to;
}
uint32_t g_dice = 7, g_dropped = 0, g_sentBytes = 0;
double Ms() {
    LARGE_INTEGER t, f;
    QueryPerformanceCounter(&t), QueryPerformanceFrequency(&f);
    return t.QuadPart * 1000.0 / f.QuadPart;
}
void Describe() {   // what the players' soldiers do: the logs side by side show what went apart
    for (int i = 0; i < g_players; ++i) {
        const auto* block = reinterpret_cast<const uint8_t*>(kBlocks + i * kBlockSize);
        const auto* s = *reinterpret_cast<const uint8_t* const*>(block + 0x310);
        if (!s) continue;
        const auto* at = reinterpret_cast<const float*>(s + 0x30);
        dslog::Write("Net: frame %u, player %d at %.2f %.2f %.2f, health %.1f, look %.4f %.4f, mode %d, in hand %s, vehicle %s", g_tick, i + 1, at[0], at[1], at[2],
                     *reinterpret_cast<const float*>(s + 0x54), *reinterpret_cast<const float*>(s + 0x2A70), *reinterpret_cast<const float*>(s + 0x2A74),
                     *reinterpret_cast<const int*>(block + 0x318), *reinterpret_cast<const uint32_t*>(s + 0x26B0) ? "yes" : "no", *reinterpret_cast<const uint32_t*>(s + 0x267C) ? "yes" : "no");
    }
}
uint32_t g_mendAt = 0, g_mendNext = 0;    // the frame to put the second game right at; not again before this one
int g_mends = 0, g_mendsFailed = 0;       // in a row; without success
struct LateRaw { double due; int to; std::vector<uint8_t> data; sockaddr_in at; };
std::vector<LateRaw> g_lateRaw;
void PostRaw(int to, const void* p, int size) { if (to >= 0 && to < kMaxPlayers && g_links[to].on) net::Put(g_links[to].to, p, size); }
void PostLate() {
    for (size_t i = 0; i < g_lateRaw.size();)
        if (Ms() >= g_lateRaw[i].due) {
            const LateRaw l = std::move(g_lateRaw[i]);
            g_lateRaw.erase(g_lateRaw.begin() + i);
            if (l.to < 0) net::Put(l.at, l.data.data(), static_cast<int>(l.data.size()));
            else PostRaw(l.to, l.data.data(), static_cast<int>(l.data.size()));
        }
        else ++i;
    for (size_t i = 0; i < g_late.size();)
        if (Ms() >= g_late[i].due) net::Put(g_late[i].to, &g_late[i].p, g_late[i].size), g_late.erase(g_late.begin() + i);
        else ++i;
}
int Roll(int n) { return static_cast<int>((g_dice = g_dice * 214013 + 2531011) >> 16) % n; }
// An input as what changed since the one before it: 14 groups of 8 bytes, a bit for each that differs, then a bit for each byte
// that does and those bytes. Somebody walking on takes some 20 bytes instead of 107: the host sends everybody's to everybody.
constexpr int kGroups = (sizeof(Input) + 7) / 8, kMostPacked = 2 + kGroups + sizeof(Input);
static_assert(kGroups <= 16);
int Pack(uint8_t* out, const Input& in, const Input& before) {
    const auto *a = reinterpret_cast<const uint8_t*>(&in), *b = reinterpret_cast<const uint8_t*>(&before);
    uint16_t groups = 0;
    int n = 2;
    for (int g = 0; g < kGroups; ++g) {
        uint8_t bits = 0;
        const int at = n++;
        for (int i = g * 8; i < g * 8 + 8 && i < static_cast<int>(sizeof(Input)); ++i)
            if (a[i] != b[i]) bits |= 1 << i % 8, out[n++] = a[i];
        if (bits) groups |= 1 << g, out[at] = bits;
        else --n;
    }
    memcpy(out, &groups, 2);
    return n;
}
int Unpack(const uint8_t* p, int left, Input& in) {   // in: the one before; how many bytes it took, 0 = nonsense
    if (left < 2) return 0;
    uint16_t groups;
    memcpy(&groups, p, 2);
    int n = 2;
    for (int g = 0; g < 16; ++g) {
        if (!(groups >> g & 1)) continue;
        if (n >= left) return 0;
        const uint8_t bits = p[n++];
        for (int i = 0; i < 8; ++i) {
            if (!(bits >> i & 1)) continue;
            if (n >= left || g * 8 + i >= static_cast<int>(sizeof(Input))) return 0;
            reinterpret_cast<uint8_t*>(&in)[g * 8 + i] = p[n++];
        }
    }
    return n;
}

void SendPacket(int to, const Packet& p) {
    const int size = kHeader + p.size;
    g_sentBytes += size;
    if (!g_lag && !g_loss) return net::Put(g_links[to].to, &p, size);
    if (g_loss && Roll(100) < g_loss) ++g_dropped;
    else {
        // Tests: DS_SPIKES=<ms>: every 4 seconds nothing gets through for that long, then all of it at once.
        static const int spikes = testenv("DS_SPIKES") ? atoi(testenv("DS_SPIKES")) : 0;
        const double into = std::fmod(Ms(), 4000.0);
        g_late.push_back({Ms() + g_lag + (g_jitter ? Roll(g_jitter + 1) : 0) + (into < spikes ? spikes - into : 0.0), g_links[to].to, size, p});
    }
    PostLate();
}
// To one PC: own inputs, from the host also the others', as many as it may have missed.
void SendTo(int to) {
    const Link& l = g_links[to];
    Packet p{};
    p.magic = kMagic, p.token = g_token, p.epoch = g_epoch, p.level = g_level, p.player = static_cast<uint8_t>(g_me);
    p.menu = g_menu, p.pauseTick = g_pauseTick, p.pauseOpen = g_pauseOpen;
    for (int i = 0; i < g_players; ++i) {
        p.need[i] = g_have[i];
        p.want[i] = static_cast<uint8_t>(i == g_me ? g_want : g_wants[i]);
        p.report[i] = Hub() ? g_reports[i][to] : g_reports[g_me][i];
        const Link& o = g_links[i];
        if (!Hub() || i == to || !o.on) continue;   // the host speaks for the other guests as well
        if (o.pauseTick < p.pauseTick) p.pauseTick = o.pauseTick, p.pauseOpen = o.pauseOpen;
        else if (o.pauseTick == p.pauseTick) p.pauseOpen = p.pauseOpen || o.pauseOpen;
    }
    p.hashTick = g_hashTick, p.hash = g_hashes[g_hashTick % kKeep];
    p.mend = Hub() ? g_mendAt : 0;
    if (static uint32_t turn = 0; Hub()) p.about = static_cast<uint8_t>(++turn % g_players), NameFor(p.about, p.name);
    p.stamp = static_cast<uint16_t>(static_cast<uint64_t>(Ms())), p.echo = l.stamp;
    p.held = l.stampAt ? static_cast<uint16_t>(std::min(Ms() - l.stampAt, 60000.0)) : 0xFFFF;
    uint32_t next[kMaxPlayers] = {};
    for (int i = 0; i < g_players; ++i) next[i] = i == to || (i != g_me && !Hub()) ? g_have[i] : std::max(l.needs[i], g_have[i] > kKeep / 2 ? g_have[i] - kKeep / 2 : 0u);
    for (int packets = 0; packets < 6; ++packets) {   // a long line: what doesn't fit in another one
        int room = kRoom, streams = 0;
        bool more = false;
        p.size = 0;
        for (int i = 0; i < g_players; ++i) streams += next[i] < g_have[i];
        for (int i = 0; i < g_players; ++i) {
            p.first[i] = next[i], p.count[i] = 0;
            if (next[i] >= g_have[i]) continue;
            int share = room / streams--;             // (what one player doesn't need is left for the next)
            static const Input nothing{};
            const Input* before = &nothing;
            for (; next[i] < g_have[i] && share >= kMostPacked && p.count[i] < 255; ++next[i], ++p.count[i]) {
                const Input& in = g_inputs[i][next[i] % kKeep];
                const int n = Pack(p.data + p.size, in, *before);
                before = &in, p.size = static_cast<uint16_t>(p.size + n), share -= n, room -= n;
            }
            more |= next[i] < g_have[i];
        }
        SendPacket(to, p);
        if (!more) break;
    }
}

bool Sane(const Input& in) {
    if (in.axes > kAxes || !std::isfinite(in.turretX) || !std::isfinite(in.turretY) || !std::isfinite(in.mouseX) || !std::isfinite(in.mouseY)) return false;
    for (int i = 0; i < in.axes; ++i)
        if (in.axis[i] >= kActions || !std::isfinite(in.value[i]) || std::fabs(in.value[i]) > 1000.0f) return false;
    return std::fabs(in.mouseX) < 1e5f && std::fabs(in.mouseY) < 1e5f;
}

// Never send what the other PC would refuse: it would wait for this frame for good, and this PC for it.
float Within(float v, float most) { return std::isfinite(v) ? std::clamp(v, -most, most) : 0.0f; }
void Tidy(Input& in) {
    const Input was = in;
    in.mouseX = Within(in.mouseX, 5000.0f), in.mouseY = Within(in.mouseY, 5000.0f);
    in.turretX = Within(in.turretX, 5000.0f), in.turretY = Within(in.turretY, 5000.0f);
    in.axes = std::min<decltype(in.axes)>(in.axes, kAxes);
    for (int i = 0; i < in.axes; ++i) {
        if (in.axis[i] >= kActions) in.axis[i] = 0, in.value[i] = 0.0f;
        in.value[i] = Within(in.value[i], 100.0f);
    }
    static int told = 0;
    if (memcmp(&was, &in, sizeof in) && ++told <= 20)
        dslog::Write("Net: frame %u, impossible values here, corrected: mouse %g %g, turret %g %g, %d axes", g_tick, was.mouseX, was.mouseY, was.turretX, was.turretY, was.axes);
}

void Send() {
    if (!Live()) return;               // (still far behind: the others don't know him yet)
    for (int i = 0; i < g_players; ++i)
        if (g_links[i].on) SendTo(i);
}

void Adapt() {
    // Every PC reports after the same frames: the worst of one round counts, once all have said it.
    Report all{};
    int ahead = 127;
    bool any = false;
    for (int i = 0; i < g_players; ++i)
        if (i != g_me && !g_left[i] && !g_empty[i]) ahead = std::min<int>(ahead, static_cast<int8_t>(g_reports[i][g_me].number - g_adapted));
    if (ahead <= 0 || ahead == 127) return;
    for (int i = 0; i < g_players; ++i) {
        if (i == g_me || g_left[i] || g_empty[i]) continue;
        const Report& r = g_reports[i][g_me];
        if (!any) all = r;
        else {
            all.spare = std::min(all.spare, r.spare), all.calm = std::min(all.calm, r.calm);
            const auto weight = [](uint8_t late) { return late == kSingle ? 1.5f : static_cast<float>(late); };
            if (weight(r.late) > weight(all.late)) all.late = r.late;
        }
        any = true;
    }
    g_adapted = static_cast<uint8_t>(g_adapted + ahead);
    // The aim is one frame in hand there, and after an input that came late up to 2 more, for 10 to 60 seconds after the last one. They
    // are counted while the line is calm (Report::calm): a wait moves the games against each other, so the delay alone says little.
    // (Until 2.11 a late packet's frame was given back half a second later, and a single one wasn't counted at all.)
    static const bool old = testenv("DS_OLDHOLD") != nullptr;
    const double now = Ms();
    const bool single = all.late == kSingle, may = now > g_raised + 1000;   // (once a second at most)
    if (all.late >= 2 && !(old && single)) {
        if (!old && may) g_cushion = std::min(g_cushion + 1, kMostCushion);
        if (may && !single) g_want = std::min(g_want + 1, kMostDelay);
        if (may) g_raised = now;
        g_holdUntil = now + g_hold, g_hold = std::min(g_hold * 1.5, 60000.0);
    } else if (g_cushion ? all.calm >= 2 + g_cushion : all.spare >= 2) {   // one in hand is needed: 1.5 tried without it now and then, 40 frames of waiting each time
        g_want = std::max(g_want - 1, kLeastDelay);
    } else if (g_cushion && all.calm < 1 + g_cushion && may) {
        g_want = std::min(g_want + 1, kMostDelay), g_raised = now;
    }
    if (g_cushion && now > g_holdUntil) --g_cushion, g_holdUntil = now + 5000;
}

// Somebody new on this seat: nothing is known of his line yet, and his numbers go on from here.
void ForgetReports(int player) {
    for (int i = 0; i < kMaxPlayers; ++i) g_reports[player][i] = g_reports[i][player] = Report{g_adapted, 0, 127, 0};
    g_wants[player] = g_want;
}
// The inputs of a packet: a guest's own, from the host everybody else's. False = nonsense in them.
bool TakeInputs(const Packet& p, int from, bool& news) {
    int at = 0;
    for (int s = 0; s < g_players; ++s) {
        Input in{};
        for (uint32_t i = 0; i < p.count[s]; ++i) {
            const int n = Unpack(p.data + at, p.size - at, in);
            if (!n) return false;
            at += n;
            if (s == g_me || (Hub() && s != from)) continue;
            const uint32_t tick = p.first[s] + i;
            if (tick != g_have[s] || tick >= g_tick + kKeep / 2) continue;   // had it, or a gap
            if (!Sane(in)) {
                static double told = -1e9;
                if (Ms() - told > 2000) told = Ms(), dslog::Write("Net: refused what came as player %d's input %u: mouse %g %g, turret %g %g, %d axes", s + 1, tick, in.mouseX, in.mouseY, in.turretX, in.turretY, in.axes);
                return false;
            }
            g_inputs[s][tick % kKeep] = in;
            ++g_have[s], news = true;
        }
    }
    return true;
}

// Somebody is gone. With others left the host goes on for him: nothing pressed, as far ahead as its own keys, marked "gone", and the
// others get that like any input. Host and one guest, or the host itself gone: everybody plays on alone (the guests don't know each other).
void FillSeats() {
    if (!g_running || g_alone || !Hub()) return;
    for (int i = 0; i < g_players; ++i)
        while ((g_left[i] || g_have[i] < g_seatAt[i]) && g_have[i] < g_have[g_me]) {
            Input& in = g_inputs[i][g_have[i]++ % kKeep];
            memset(&in, 0, sizeof in), in.gone = 1;
        }
}
void Lost(int who, const char* why) {
    if (!g_links[who].on || g_alone) return;
    if (!Hub() || (Links() < 2 && !g_open)) return net::GoAlone(why, true);
    net::SayGoodbye(who), net::SeatFree(who);
    g_links[who].on = false, g_left[who] = true, g_wants[who] = 0, g_seatAt[who] = 0;
    dslog::Write("Net: frame %u: player %d is gone (%s), %d others play on", g_tick, who + 1, why, Links());
    FillSeats();
}

// True = the host has got inputs the others are waiting for.
bool Receive() {
    if (!g_late.empty() || !g_lateRaw.empty()) PostLate();
    bool news = false;
    for (;;) {
        static uint8_t buffer[2048];
        static Packet p;
        sockaddr_in from{};
        const int n = net::Get(buffer, sizeof buffer, from);
        if (n < 0) {
            if (WSAGetLastError() == WSAECONNRESET) continue;   // the other side isn't listening yet
            break;
        }
        if (net::OnTapePacket(buffer, n, from)) continue;
        int who = 0;
        while (who < kMaxPlayers && !(g_links[who].on && from.sin_addr.s_addr == g_links[who].to.sin_addr.s_addr && from.sin_port == g_links[who].to.sin_port)) ++who;
        if (who == kMaxPlayers) {
            if (Hub()) net::OnStranger(buffer, n, from);
            continue;
        }
        Link& l = g_links[who];
        if (features::IsMendPacket(buffer, n)) {
            l.lastHeard = Ms();
            features::MendPacket(who, buffer, n);
            continue;
        }
        if (n < 4) continue;
        memset(&p, 0, sizeof p), memcpy(&p, buffer, std::min<size_t>(n, sizeof p));
        if (p.magic != kMagic) {
            const bool on = l.on;
            net::OnLobbyPacket(buffer, n);
            if (g_alone) return false;
            news |= on && !l.on;   // (filled in for: the others wait for it)
            continue;
        }
        if (n < kHeader || p.token != g_token || p.player != who || p.size > kRoom || n != kHeader + p.size) continue;
        l.lastHeard = Ms();
        if (p.epoch != g_epoch) continue;   // the level before this one, or they are a level ahead: they send it again
        if (p.level != g_level) {
            Lost(who, "THE OTHER PLAYER STARTED ANOTHER MISSION - YOU PLAY ON ALONE");
            if (g_alone) return false;
            continue;
        }
        l.heard = true, l.menu = p.menu != 0;
        if (!Hub() && p.about < g_players && p.about != g_me) p.name[net::kNameText - 1] = 0, net::SetName(p.about, p.name);
        l.pauseTick = p.pauseTick, l.pauseOpen = p.pauseOpen != 0;
        if (const double here = Ms() - l.stampAt; l.stampAt && here > 26) l.gapSent = static_cast<int16_t>(p.stamp - l.stamp), l.gapHere = here, l.gapAt = Ms();
        l.stamp = p.stamp, l.stampAt = Ms();
        if (p.held < 1000) {
            const uint16_t round = static_cast<uint16_t>(static_cast<uint16_t>(static_cast<uint64_t>(Ms())) - p.echo - p.held);
            if (round < 5000) l.ping = l.ping < 0 ? round : l.ping + (round - l.ping) * 0.05;
        }
        for (int i = 0; i < g_players; ++i) {
            if (i != g_me && (!Hub() || i == who)) g_wants[i] = std::clamp<int>(p.want[i], 0, kMostDelay);
            Report& kept = Hub() ? g_reports[who][i] : g_reports[i][g_me];
            if ((Hub() ? i != who : i != g_me) && static_cast<int8_t>(p.report[i].number - kept.number) > 0) kept = p.report[i];   // (packets overtake each other)
            if (p.need[i] > l.needs[i] && p.need[i] <= g_have[i]) l.needs[i] = p.need[i];
        }
        Adapt();
        if (!TakeInputs(p, who, news)) continue;
        if (p.mend > g_mendAt && !Hub() && p.mend > g_tick && p.mend < g_tick + kKeep) g_mendAt = p.mend;
        if (p.hashTick > l.checked && g_hashTicks[p.hashTick % kKeep] == p.hashTick) {
            l.checked = p.hashTick;
            if (g_hashes[p.hashTick % kKeep] != p.hash && !g_drifted) {
                g_drifted = true;
                dslog::Write("Net: the games differ at frame %u (%08X here, %08X at player %d)", p.hashTick, g_hashes[p.hashTick % kKeep], p.hash, who + 1);
                if (g_mends < 2) features::DiagShow(p.hashTick + 1, "differs"), Describe(), features::DiceShow(p.hashTick > 9 ? p.hashTick - 9 : 0, p.hashTick + 1);
            }
        }
    }
    return news && Hub() && g_players > 2;
}

bool Open() {
    const char* v = testenv("DS_NET");
    if (const char* d = testenv("DS_NETDELAY")) g_delay = std::clamp(atoi(d), 1, 30);
    int port = 0, peerPort = 0;
    char address[64] = "";
    if (!v || sscanf(v, "%d,%d,%d,%63[^,],%d", &g_me, &g_players, &port, address, &peerPort) != 5 || g_players != 2 || g_me < 0 || g_me > 1) {
        g_me = -1, g_players = 0;
        return false;
    }
    Link& l = g_links[1 - g_me];
    g_host = 0, l.on = true;
    l.to.sin_family = AF_INET, l.to.sin_port = htons(static_cast<u_short>(peerPort));
    if (inet_pton(AF_INET, address, &l.to.sin_addr) != 1) return false;
    if (!net::OpenSocket(port, strncmp(address, "127.", 4) == 0)) return false;   // both on this PC: listen to this PC only
    return true;
}
}  // namespace

SOCKET net::sock = INVALID_SOCKET;
uint64_t net::Token() { return g_token; }
void net::SendRaw(int to, const void* p, int size) {
    if (!g_lag && !g_loss) return PostRaw(to, p, size);
    if (g_loss && Roll(100) < g_loss) ++g_dropped;
    else g_lateRaw.push_back({Ms() + g_lag + (g_jitter ? Roll(g_jitter + 1) : 0), to, std::vector<uint8_t>(static_cast<const uint8_t*>(p), static_cast<const uint8_t*>(p) + size)});
    PostLate();
}
void net::PutTo(const sockaddr_in& to, const void* p, int size) {
    if (!g_lag && !g_loss) return Put(to, p, size);
    if (g_loss && Roll(100) < g_loss) ++g_dropped;
    else g_lateRaw.push_back({Ms() + g_lag + (g_jitter ? Roll(g_jitter + 1) : 0), -1, std::vector<uint8_t>(static_cast<const uint8_t*>(p), static_cast<const uint8_t*>(p) + size), to});
    PostLate();
}
void net::Poll() {
    static double sent = 0;
    Idle(2);
    if (Receive() || Ms() - sent > 20) sent = Ms(), Send();
}
void net::Put(const sockaddr_in& to, const void* p, int size) {
    if (Cut()) return;
    if (steam::Is(to)) return steam::Send(to, p, size);
    sendto(sock, static_cast<const char*>(p), size, 0, reinterpret_cast<const sockaddr*>(&to), sizeof to);
}
int net::Get(void* p, int size, sockaddr_in& from) {
    static DWORD told = 0;                                  // (waiting for the other player draws no frames)
    if (steam::Ticks() - told > 50) told = steam::Ticks(), steam::Frame();
    if (const int n = steam::Receive(p, size, from)) return n;
    int fromSize = sizeof from;
    return recvfrom(sock, static_cast<char*>(p), size, 0, reinterpret_cast<sockaddr*>(&from), &fromSize);
}
void net::Idle(int ms) {
    if (AnyLink([](const Link& l) { return steam::Is(l.to); })) return Sleep(1);
    fd_set set;
    FD_ZERO(&set);
    FD_SET(sock, &set);
    timeval wait{0, ms * 1000};
    select(0, &set, nullptr, nullptr, &wait);
}
sockaddr_in net::peer{};
const char* net::notice = nullptr;
ULONGLONG net::noticeAt = 0;

bool net::OpenSocket(int port, bool thisPcOnly) {
    static bool started = false;
    if (!started) {
        WSADATA wsa;
        WSAStartup(MAKEWORD(2, 2), &wsa);
        if (const char* bad = testenv("DS_NETBAD")) sscanf(bad, "%d,%d,%d", &g_lag, &g_jitter, &g_loss);
        g_dice += GetCurrentProcessId();
        started = true;
    }
    CloseSocket();
    sock = socket(AF_INET, SOCK_DGRAM, 0);
    const int room = 1 << 20;   // (netmend.cpp: some hundred packets at once)
    if (sock != INVALID_SOCKET) setsockopt(sock, SOL_SOCKET, SO_RCVBUF, reinterpret_cast<const char*>(&room), sizeof room), setsockopt(sock, SOL_SOCKET, SO_SNDBUF, reinterpret_cast<const char*>(&room), sizeof room);
    sockaddr_in own{};
    own.sin_family = AF_INET, own.sin_port = htons(static_cast<u_short>(port));
    own.sin_addr.s_addr = thisPcOnly ? htonl(INADDR_LOOPBACK) : htonl(INADDR_ANY);
    u_long nonBlocking = 1;
    if (sock == INVALID_SOCKET || bind(sock, reinterpret_cast<sockaddr*>(&own), sizeof own) || ioctlsocket(sock, FIONBIO, &nonBlocking)) {
        dslog::Write("[fail] Net: port %d can't be opened (%d)", port, WSAGetLastError());
        CloseSocket();
        return false;
    }
    return true;
}
// The distance of two real PCs, imitated: this side's share of the round trip, a little unevenness and loss.
void net::SetLine(int roundTrip) {
    if (testenv("DS_NETBAD")) return;
    g_lag = roundTrip / 2, g_jitter = roundTrip / 10, g_loss = roundTrip ? 1 : 0;
}
void net::CloseSocket() {
    steam::Leave();
    if (sock != INVALID_SOCKET) closesocket(sock);
    sock = INVALID_SOCKET;
    g_late.clear();
}
void net::Pump() {
    MSG m;
    while (PeekMessageA(&m, nullptr, 0, 0, PM_REMOVE)) {
        if (m.message == WM_QUIT) {
            PostQuitMessage(static_cast<int>(m.wParam));
            ExitProcess(0);
        }
        TranslateMessage(&m), DispatchMessageA(&m);
    }
}

// The mouse settings the game reads from a player's block (+0x43C sensitivity x, y, invert, acceleration): each player's
// own ones have to be the same on both PCs. Put back at the end.
namespace {
void PackLook(Input& in) {
    float f[2];
    memcpy(f, g_ownLook.v, sizeof f);
    for (int i = 0; i < 2; ++i) in.look[i] = static_cast<uint8_t>(std::clamp((f[i] - 100.0f) / 0.8f + 0.5f, 0.0f, 250.0f));
    in.look[2] = static_cast<uint8_t>(0x80 | (g_ownLook.v[2] ? 1 : 0) | (g_ownLook.v[3] ? 2 : 0));
}
void TakeLooks() {   // in the frame they came with
    for (int i = 0; i < g_players; ++i) {
        const Input& in = g_inputs[i][g_tick % kKeep];
        if (!(in.look[2] & 0x80)) continue;
        net::Look look;
        const float f[2] = {100.0f + 0.8f * std::min<int>(in.look[0], 250), 100.0f + 0.8f * std::min<int>(in.look[1], 250)};
        memcpy(look.v, f, sizeof f), look.v[2] = in.look[2] & 1, look.v[3] = in.look[2] >> 1 & 1;
        if (!memcmp(&look, &g_looks[i], sizeof look)) continue;
        g_looks[i] = look;
        *reinterpret_cast<net::Look*>(kBlocks + i * kBlockSize + 0x43C) = look;
        dslog::Write("Net: frame %u, player %d's mouse: speed %.1f %.1f, invert %u, acceleration %u", g_tick, i + 1, f[0], f[1], look.v[2], look.v[3]);
    }
}
}  // namespace
net::Look net::Choice() { return g_haveLooks ? g_ownLook : OwnLook(); }
void net::Choose(const Look& look) {   // (this PC's block 0 gets it when the session is over)
    if (g_haveLooks) g_ownLook = g_oldLook[0] = look;
    else *reinterpret_cast<Look*>(kBlocks + 0x43C) = look;
}
net::Look net::OwnLook() { return *reinterpret_cast<Look*>(kBlocks + 0x43C); }
void PutLooks(const net::Look (&looks)[kMaxPlayers]) {
    for (int i = 0; i < kMaxPlayers; ++i) *reinterpret_cast<net::Look*>(kBlocks + i * kBlockSize + 0x43C) = looks[i];
}
bool InstallButton();
// Whose soldier: the game's set-up (0x436F70: by the role in the squad and the number of players), then the host's choice instead.
// Called once for each of the squad as a level loads (0x41BA44). Kinds 7 and 8 aren't told apart by role: left to the game.
// A free seat gets one too, as the level is set up for as many players: whoever plays there from the start has him, else he goes on to the one
// the host gave him to (LeaveSeat).
uint8_t g_owner[4] = {0xFF, 0xFF, 0xFF, 0xFF}, g_home[4] = {0xFF, 0xFF, 0xFF, 0xFF};
void Homes() {
    memcpy(g_home, g_owner, sizeof g_home);
    for (int r = 0; r < 4; ++r)
        if (g_owner[r] >= g_players) return;
    for (int p = 0; p < g_players; ++p) {
        if (std::count(g_home, g_home + 4, p)) continue;
        if (g_players == 2) { g_home[0] = g_home[2] = 0, g_home[1] = g_home[3] = 1; break; }   // (Foley: the only other one there in the first missions)
        int men[kMaxPlayers] = {}, most = 0;
        for (uint8_t o : g_home) ++men[o];
        for (int i = 1; i < kMaxPlayers; ++i) if (men[i] > men[most]) most = i;
        for (int r = 3; r >= 0; --r)
            if (g_home[r] == most) { g_home[r] = static_cast<uint8_t>(p); break; }
    }
}
int RoleOf(const uint8_t* soldier) { return *reinterpret_cast<const int8_t*>(*reinterpret_cast<const uint8_t* const*>(soldier + 0x24) + 0x1C7); }
void __fastcall GiveSoldier(uint8_t* soldier, void*) {
    reinterpret_cast<void(__thiscall*)(void*)>(0x436F70)(soldier);
    if (!net::Active() || !*reinterpret_cast<const int*>(0x606410)) return;
    using IsKind = int(__thiscall*)(void*, int);
    const auto kind = reinterpret_cast<IsKind>((*reinterpret_cast<void***>(soldier))[0x4C / 4]);
    if (kind(soldier, 8) || kind(soldier, 7)) return;
    const int role = RoleOf(soldier);
    if (role < 0 || role > 3 || g_home[role] >= g_players) return;
    int& owner = *reinterpret_cast<int*>(soldier + 0x2B00);
    dslog::Write("Net: soldier %d is player %d's (the game: %d)", role + 1, g_home[role] + 1, owner + 1);
    owner = g_home[role];
}
bool InstallSoldiers() { return patch::HookCall(0x41BA44, reinterpret_cast<const void*>(&GiveSoldier), 0x436F70); }

char g_names[kMaxPlayers][net::kNameText] = {};
std::string net::NameOf(int player) {
    if (player < 0 || player >= kMaxPlayers) return "";
    return g_names[player][0] ? g_names[player] : "PLAYER " + std::to_string(player + 1);
}
void NameFor(int player, char (&name)[net::kNameText]) { memcpy(name, g_names[player], sizeof name); }
void net::SetName(int player, const char* name) {
    size_t n = 0;
    char clean[kNameText] = {};
    for (; name[n] && n < sizeof clean - 1; ++n) clean[n] = name[n] >= ' ' && name[n] < 127 ? static_cast<char>(toupper(static_cast<unsigned char>(name[n]))) : '?';
    if (player >= 0 && player < kMaxPlayers) memcpy(g_names[player], clean, sizeof clean);
}
// The game makes the soldiers notice somebody faster the more seats there are (0x407AEC): twice as fast for two, four times for four. Here only
// taken seats count, and more than two make it no harder: with three or four people the soldiers notice as they do with two.
uint32_t g_noticers = 1;
constexpr uint32_t kNoticeSite = 0x407AEE, kSeatCount = 0x610798;
void CountNoticers() {
    uint32_t n = 0;
    for (int i = 0; i < g_players; ++i) n += !g_empty[i];
    n = std::clamp(n, 1u, 2u);
    if (n != g_noticers) dslog::Write("Net: frame %u: the enemies notice as with %u player%s", g_tick, n, n > 1 ? "s" : "");
    g_noticers = n;
}

void net::Begin(const Session& s) {
    if (!InstallButton()) return;
    if (const uint32_t old = kSeatCount; patch::Matches(kNoticeSite, &old, 4)) patch::WriteValue(kNoticeSite, reinterpret_cast<uint32_t>(&g_noticers));
    for (int i = 0; i < kMaxPlayers; ++i) g_oldLook[i] = *reinterpret_cast<Look*>(kBlocks + i * kBlockSize + 0x43C), g_looks[i] = i < s.players ? s.looks[i] : g_oldLook[i];
    g_haveLooks = true, g_ownLook = s.epoch ? g_oldLook[0] : s.looks[s.me], memcpy(g_owner, s.owner, sizeof g_owner), memcpy(g_names, s.names, sizeof g_names);
    g_me = s.me, g_players = s.players, g_host = s.host, g_delay = std::clamp(s.delay, 1, 30), g_token = s.token;
    g_epoch = s.epoch ? static_cast<uint8_t>(s.epoch - 1) : 0, g_active = true, g_running = g_alone = false, notice = nullptr;
    memset(g_empty, 0, sizeof g_empty);
    g_open = Hub() && s.open, g_catch = false, g_catchNext = s.epoch != 0;
    for (int i = 0; i < kMaxPlayers; ++i) {
        const bool there = s.here >> i & 1;
        g_left[i] = Hub() && i < g_players && !there, g_toldGone[i] = !there;
        g_links[i] = Link{};
        g_links[i].on = i < g_players && i != g_me && (Hub() ? there : i == g_host), g_links[i].to = s.at[i];
    }
    Homes();
    features::NetSync(true);
    features::NetSame(true);
    dslog::Write("Net: session begins, player %d of %d, the host is player %d, %d frames of delay", g_me + 1, g_players, g_host + 1, g_delay);
    features::DiagSession();
}
void net::End() {
    if (!g_active) return;
    if (const uint32_t ours = reinterpret_cast<uint32_t>(&g_noticers); patch::Matches(kNoticeSite, &ours, 4)) patch::WriteValue(kNoticeSite, kSeatCount);
    if (!g_alone) SayGoodbye();
    g_active = g_running = false, g_me = -1, g_players = 0;
    g_open = g_catch = g_catchNext = false, TapeStop(), TapeDone();
    features::MendPlace(false);
    if (g_haveLooks) PutLooks(g_oldLook), g_haveLooks = false;
    features::NetSync(false);
    net::UseRules(nullptr);   // (also the host's: his tank settings may have been player 2's)
    features::NetSame(false);
    CloseSocket();
    dslog::Write("Net: session ended");
}
bool net::Active() { return g_active; }
bool net::Started() { return g_active && g_epoch > 0; }
bool net::Playing() { return g_active && g_running; }
bool net::Alone() { return g_alone; }
int net::Lines() { return Links(); }
bool net::Linked(int player) { return player >= 0 && player < kMaxPlayers && g_links[player].on; }
int net::Host() { return g_host; }
void net::LinkLost(int player, const char* why) { Lost(player, why); }
bool net::Hosting() { return g_active && Hub(); }
double net::Ping() {
    double most = -1;
    AnyLink([&](const Link& l) { most = std::max(most, l.ping); return false; });
    return most;
}
int net::Delay() { return g_me >= 0 && g_have[g_me] > g_tick ? static_cast<int>(g_have[g_me] - g_tick) : g_delay; }
bool net::OpenGame() { return g_active && g_open && !g_alone; }
bool net::Occupied(int seat) { return seat >= 0 && seat < g_players && (seat == g_me || (Hub() ? !g_left[seat] : !g_empty[seat])); }
bool net::CatchingUp() { return g_catch; }
void net::Admit(int seat) { if (g_running && !g_menu && g_admit < 0 && g_left[seat]) g_admit = seat; }
void net::GoAlone(const char* why, bool tell) {
    if (g_alone) return;
    if (g_catch) ToMenu(why, false);   // (not there yet: nothing to play on with)
    if (tell) SayGoodbye();
    g_late.clear();
    g_alone = true, notice = why, noticeAt = GetTickCount64();
    *reinterpret_cast<uint32_t*>(0x61079C) = 1;   // the pause menu again
    dslog::Write("Net: frame %u: %s", g_tick, why);
    if (features::LocalTest() == 2) TerminateProcess(GetCurrentProcess(), 0);   // player 2's window is of no use without the other
}
bool net::IsGamePacket(const void* p, int size, uint64_t token) {
    const auto* q = static_cast<const Packet*>(p);
    return size >= kHeader && q->magic == kMagic && q->token == token;
}

// A key of the mission script's (or a tank's): held by the host, whoever's PC asks.
bool features::NetTurret(const uint8_t* block, float& turn, float& tilt) {
    if (!g_running || g_menu || g_capturing) return false;
    const int p = static_cast<int>((reinterpret_cast<uint32_t>(block) - kBlocks) / kBlockSize);
    turn = p >= 0 && p < kMaxPlayers ? Current(p).turretX : 0.0f, tilt = p >= 0 && p < kMaxPlayers ? Current(p).turretY : 0.0f;
    return true;
}

bool features::NetCam(int player, uint16_t& keys, float& side, float& ahead, float& turn, float& tilt) {
    if (!g_running || g_menu || g_capturing || player < 0 || player >= kMaxPlayers) return false;
    const Input& in = Current(player);
    keys = in.cam, side = in.camX / 100.0f, ahead = in.camY / 100.0f, turn = in.turretX, tilt = in.turretY;
    return true;
}
// How far the own mouse has moved that isn't played yet: for the picture alone.
bool features::NetScreen(int player, uint16_t& keys, uint16_t& spot) {
    if (!g_running || g_menu || g_capturing || player < 0 || player >= kMaxPlayers) return false;
    keys = Current(player).ui, spot = Current(player).spot;
    return true;
}
void features::NetAhead(float& turn, float& tilt) {
    turn = tilt = 0.0f;
    if (!g_running || g_menu || g_me < 0) return;
    for (uint32_t t = g_tick + 1; t < g_have[g_me]; ++t) turn += g_inputs[g_me][t % kKeep].turretX, tilt += g_inputs[g_me][t % kKeep].turretY;
}

bool features::NetKey(int vk, const uint8_t* block) {
    bool known = false;
    for (int i = 0; i < g_askedCount; ++i) known |= g_asked[i] == vk;
    if (!known && g_askedCount < 32 && vk > 0 && vk < 256) g_asked[g_askedCount++] = static_cast<uint8_t>(vk);
    if (!g_running || g_menu) return false;
    const int p = block ? static_cast<int>((reinterpret_cast<uint32_t>(block) - kBlocks) / kBlockSize) : 0;
    if (p < 0 || p >= kMaxPlayers) return false;
    for (uint8_t k : Current(p).keys)
        if (k == vk) return true;
    return false;
}

// The own view, turned at once by the mouse movement that is read already but not played yet (g_want frames). Only the drawn
// picture: the game gets the same movement when its frame comes, so a shot goes where the crosshair was when it was fired.
// Degrees per unit of mouse movement, divided by the sensitivity (block +0x43C / +0x440). On foot (measured) a frame turns by
// the average of the last six frames' movement; shown is where that will have him when all that is read is played. Aiming (block +0x318 = 1): 3 * 0.5 * 130 (tilt 169) / 60 a frame, times the
// camera's field of view / 70 (0x44F7B8, 0x44FB1F, 0x44FC3D), all of it in the next frame.
constexpr uint32_t kTurnFrames = 6;
constexpr float kFootTurn = 6.0f, kFootTilt = 10.0f, kAimTurn = 3.25f, kAimTilt = 4.225f;
float Turn(float a) { return a - 360.0f * std::floor((a + 180.0f) / 360.0f); }
//
// The soldier himself still stands as the game has him: drawn like that he is turned aside until his frame comes. So he and what
// he carries are drawn with the view the game would have had (DrawOne): on the screen he keeps his place in front of the camera.
namespace {
constexpr uint32_t kDrawOne = 0x4D0090, kDrawSites[] = {0x4D039E, 0x4D0831, 0x51AA20, 0x51AA2A};   // one model: soldier, weapon, crate
const uint8_t* g_turned = nullptr;            // our soldier, while the view is turned ahead of him
alignas(16) uint8_t g_behind[0x200];          // the game's kind of view (matrix at +0x5C)
bool Ours(const uint8_t* model) {
    auto has = [model](const uint8_t* thing) { return thing && *reinterpret_cast<const uint8_t* const*>(thing + 0x2C) == model; };
    if (has(g_turned) || has(*reinterpret_cast<const uint8_t* const*>(g_turned + 0x26B0))) return true;
    const auto* carried = *reinterpret_cast<const uint8_t* const* const*>(g_turned + 0x26B8);
    for (int i = 0; carried && i < 25; ++i)
        if (has(carried[i])) return true;
    return false;
}
void __fastcall DrawOne(uint8_t* model, void*, void* frustum, int test) {
    auto draw = reinterpret_cast<void(__thiscall*)(void*, void*, int)>(kDrawOne);
    if (!g_turned || !model || !Ours(model)) return draw(model, frustum, test);
    auto* renderer = *reinterpret_cast<uint8_t**>(0x755054);
    auto view = reinterpret_cast<void(__thiscall*)(void*, const void*)>(0x546D80);
    uint8_t shown[0x44];
    memcpy(shown, renderer + 0x40700, sizeof shown);
    view(renderer, g_behind + 0x5C);
    draw(model, frustum, test);
    view(renderer, shown);
}
}  // namespace
void features::NetView(float* eye, float* angles) {
    g_turned = nullptr;
    if (!g_running || g_menu || g_me < 0 || g_tick < 2) return;
    const auto* cameras = *reinterpret_cast<const uint8_t* const*>(0x63C9D8);   // camera on show now; each view's camera
    if (!cameras || *reinterpret_cast<const int*>(cameras + 0xEEE8) != *reinterpret_cast<const int*>(cameras + 0xEC0C + g_me * 4)) return;
    const auto* block = reinterpret_cast<const uint8_t*>(kBlocks + g_me * kBlockSize);
    const auto* soldier = *reinterpret_cast<const uint8_t* const*>(block + 0x310);
    if (!soldier) return;
    auto number = [block](uint32_t at) { return *reinterpret_cast<const float*>(block + at); };
    const Input &now = g_inputs[g_me][g_tick % kKeep], &last = g_inputs[g_me][(g_tick - 1) % kKeep];
    const float sx = number(0x43C), sy = number(0x440), up = *reinterpret_cast<const int*>(block + 0x444) ? -1.0f : 1.0f;
    const int mode = *reinterpret_cast<const int*>(block + 0x318);
    static int lastMode = -1;
    float gain[2] = {0.0f, 0.0f};
    if (sx > 0.0f && sy > 0.0f && !*reinterpret_cast<void* const*>(soldier + 0x267C)) {   // in a vehicle the view has its own mind
        if (mode == 0) gain[0] = kFootTurn / sx, gain[1] = up * kFootTilt / sy;
        if (mode == 1) {
            const float fov = reinterpret_cast<float(__thiscall*)(const void*, int)>(0x4D83D0)(cameras, *reinterpret_cast<const int*>(cameras + 0xEC0C + g_me * 4));
            const float zoom = fov > 0.5f && fov < 170.0f ? fov / 70.0f : 0.0f;
            gain[0] = kAimTurn * zoom / sx, gain[1] = up * kAimTilt * zoom / sy;
        }
    }
    float ahead[2] = {0.0f, 0.0f}, moved[2] = {0.0f, 0.0f};                 // still to come; what this frame should have turned
    if (mode == 1) {
        ahead[0] = now.mouseX, ahead[1] = now.mouseY, moved[0] = last.mouseX, moved[1] = last.mouseY;
        for (uint32_t t = g_tick + 1; t < g_have[g_me]; ++t) ahead[0] += g_inputs[g_me][t % kKeep].mouseX, ahead[1] += g_inputs[g_me][t % kKeep].mouseY;
        if (g_folded) ahead[0] += g_fold.mouseX, ahead[1] += g_fold.mouseY;
    } else {
        auto average = [](uint32_t t, float* sum) {
            for (uint32_t i = 0; i < kTurnFrames && i < t; ++i) {
                const Input& in = t - i < g_have[g_me] ? g_inputs[g_me][(t - i) % kKeep] : g_fold;
                sum[0] += in.mouseX / kTurnFrames, sum[1] += in.mouseY / kTurnFrames;
            }
        };
        average(g_tick, moved);
        for (uint32_t t = g_tick + 1; t < g_have[g_me] + (g_folded ? 1 : 0); ++t) average(t, ahead);
    }
    // The game doesn't always follow the mouse (looking straight up, a scripted camera): then neither does this.
    static uint32_t seen = 0;
    static float before[2];
    static bool follows[2] = {true, true};
    static int against[2] = {0, 0};                                         // frames in a row it didn't; a turn beginning or ending is no sign
    const float real[2] = {angles[1], angles[0]};
    if (g_tick != seen) {
        for (int k = 0; k < 2; ++k)
            if (const float expected = gain[k] * moved[k]; std::fabs(expected) > 0.05f) {
                const bool fine = g_tick != seen + 1 || mode != lastMode || Turn(real[k] - before[k]) / expected > 0.3f;
                against[k] = fine ? 0 : against[k] + 1;
                follows[k] = against[k] < 4;
            }
        seen = g_tick, before[0] = real[0], before[1] = real[1], lastMode = mode;
    }
    const float yaw = follows[0] ? std::clamp(gain[0] * ahead[0], -90.0f, 90.0f) : 0.0f;
    const float pitch = follows[1] ? std::clamp(gain[1] * ahead[1], -45.0f, 45.0f) : 0.0f;
    static const bool aside = [] {                                          // test: DS_ASIDE = the copies that draw as before 1.6
        char here[MAX_PATH] = "";
        const char* which = testenv("DS_ASIDE");
        const DWORD n = GetCurrentDirectoryA(sizeof here, here);
        return which && n > 2 && strstr(which, here + n - 2);
    }();
    if ((yaw != 0.0f || (pitch != 0.0f && mode == 1)) && !aside) {
        const float then[3] = {angles[0] + (mode == 1 ? 0.0f : pitch), angles[1], angles[2]};   // aiming, the gun tilts with the view
        reinterpret_cast<void(__thiscall*)(void*, const float*, const float*)>(0x54FDF0)(g_behind, eye, then);
        g_turned = soldier;
    }
    if (yaw != 0.0f) {                                                      // the eye goes round the soldier
        const float* at = reinterpret_cast<const float*>(soldier + 0x30);
        const float x = eye[0] - at[0], z = eye[2] - at[2], a = yaw / 57.29578f;
        if (x * x + z * z < 1000.0f * 1000.0f) eye[0] = at[0] + x * std::cos(a) + z * std::sin(a), eye[2] = at[2] - x * std::sin(a) + z * std::cos(a);
        angles[1] += yaw;
    }
    angles[0] += pitch;
    if (features::ProbeTest() && g_tick > 300 && g_tick < 1500) {
        const auto* at = reinterpret_cast<const float*>(soldier + 0x30);
        dslog::Write("W %u at %.2f %.2f %.2f eye %.2f %.2f %.2f walk %d:%.2f %d:%.2f of %u", g_tick, at[0], at[1], at[2], eye[0] - at[0], eye[1] - at[1], eye[2] - at[2],
                     now.axes > 0 ? now.axis[0] : -1, now.axes > 0 ? now.value[0] : 0.0f, now.axes > 1 ? now.axis[1] : -1, now.axes > 1 ? now.value[1] : 0.0f, g_have[g_me] - g_tick);
    }
    if (features::ProbeTest() && g_tick > 300 && g_tick < 900)
        dslog::Write("V %u %.4f %.4f shown %.4f %.4f total %.3f mode %d m %.3f %.3f turn %.4f", g_tick, real[0], real[1], real[0] + yaw, real[1] + pitch, ahead[0], mode, now.mouseX, now.mouseY, number(0x3B4));
}

// Where the host looks, degrees, 0 = +z: the game's own camera, not the picture's, which is turned ahead on their PC (NetView).
bool features::NetYaw(int player, float& yaw) {
    static const char* const diff = testenv("DS_DIFF");
    auto* cameras = *reinterpret_cast<uint8_t**>(0x63C9D8);
    if (!g_running || !cameras || player < 0 || player >= kMaxPlayers || (diff && strchr(diff, 'y'))) return false;
    yaw = reinterpret_cast<const float*(__thiscall*)(void*, int)>(0x4D8390)(cameras, *reinterpret_cast<const int*>(cameras + 0xEC0C + player * 4))[1];
    return true;
}

bool features::NetBlind() {
    if (g_catch) return true;
#ifndef DS_DIST
    static const bool blind = testenv("DS_BLIND") && features::ProbeTest();   // tests: from frame 300 on this copy draws nothing
    if (blind && g_running && g_tick > 300) return true;
#endif
    return false;
}
bool features::NetShared() { return g_running && !g_alone; }
int features::NetPlayers() { return g_players; }
int features::NetPlayer() { return g_me; }

bool features::NetAxis(const uint8_t* block, int action, int opposite, float& value) {
    const int player = PlayerOf(block);
    if (g_capturing || !g_running || g_menu || player < 0) return false;
    const Input& in = Given(player);
    value = Axis(in, action);
    if (opposite != 0x50) value = value != 0.0f ? -value : Axis(in, opposite);
    return true;
}
// The mouse wheel (next / previous weapon, 0x44EE60 / 0x44EE90, and scrolling through what a soldier carries, 0x478740 /
// 0x4787D0): the game reads it from the mouse itself, for every player. Only this PC would change the weapon.
constexpr uint32_t kWheel = 0x754C2C;
int WheelOf(const uint8_t* block) {
    const int player = PlayerOf(block);
    return g_running && !g_menu && player >= 0 ? Given(player).wheel : *reinterpret_cast<const int*>(kWheel);
}
bool InMission() { return *reinterpret_cast<const uint32_t*>(0x617C18) == 0xE; }
int __fastcall NextWeapon(const uint8_t* block) { return InMission() ? WheelOf(block) > 0 ? 1 : *reinterpret_cast<const int*>(block + 0xE0) & 2 : 0; }
int __fastcall PreviousWeapon(const uint8_t* block) { return InMission() ? WheelOf(block) < 0 ? 1 : *reinterpret_cast<const int*>(block + 0xE4) & 2 : 0; }
int Scroll(int player, uint32_t action, uint32_t flag, int way) {   // at once, again after 0.35 s, then every 0.125 s
    auto* block = reinterpret_cast<uint8_t*>(kBlocks + player * kBlockSize);
    if (!(block[action] & 4) && WheelOf(block) * way <= 0) return block[flag] = 0;
    const uint32_t now = *reinterpret_cast<const uint32_t*>(*reinterpret_cast<const uint32_t*>(0x63C958) + 0x10);
    auto& next = *reinterpret_cast<uint32_t*>(block + 0x45C);
    if (block[flag] && now <= next) return 0;
    next = now + (block[flag] ? 0x7D : 0x15D), block[flag] = 1;
    return 1;
}
int __cdecl ScrollNext(int player) { return Scroll(player, 0x134, 0x460, 1); }
int __cdecl ScrollPrevious(int player) { return Scroll(player, 0x138, 0x461, -1); }
bool InstallWheel() {
    static const uint8_t weapon[] = {0x83, 0x3D, 0x18, 0x7C, 0x61, 0x00, 0x0E}, scroll[] = {0x8B, 0x44, 0x24, 0x04, 0x8D, 0x0C, 0xC0};
    if (testenv("DS_OLDWHEEL")) return true;
    if (!patch::Matches(0x44EE60, weapon, sizeof weapon) || !patch::Matches(0x44EE90, weapon, sizeof weapon) ||
        !patch::Matches(0x478740, scroll, sizeof scroll) || !patch::Matches(0x4787D0, scroll, sizeof scroll)) return false;
    patch::WriteJump(0x44EE60, reinterpret_cast<const void*>(&NextWeapon)), patch::WriteJump(0x44EE90, reinterpret_cast<const void*>(&PreviousWeapon));
    patch::WriteJump(0x478740, reinterpret_cast<const void*>(&ScrollNext)), patch::WriteJump(0x4787D0, reinterpret_cast<const void*>(&ScrollPrevious));
    return true;
}
bool features::NetMouse(const uint8_t* block, float& dx, float& dy) {
    const int player = PlayerOf(block);
    if (!g_running || g_menu || player < 0) return false;
    dx = Given(player).mouseX, dy = Given(player).mouseY;
    return true;
}

// The last actions, several times: this PC says nothing more until its level is loaded.
void features::NetLoading() {
    if (g_running && g_menu && g_lastMenu == 9) net::GoAlone("YOU LOADED YOUR OWN SAVE - YOU PLAY ON ALONE", true);
    if (g_running && !g_alone)
        for (int i = 0; i < 6; ++i) Send(), Sleep(3);
    g_running = false, net::TapeStop();
    features::MendPlace(false);
}
int features::NetMe() { return g_me; }
uint32_t features::NetEpoch() { return g_epoch; }
uint32_t features::NetFirstRay() { return (static_cast<uint32_t>(g_token ^ g_token >> 32) * 2654435761u + g_epoch * 0x9E3779B1u) % 0xC0000000u + 0x10000000u; }
void features::NetEnd() { net::End(); }

uint8_t WhoSpeaks();
void HeardFrom(uint8_t talk);
void ForgetSpeakers();
void features::NetLevelStart(const char* level) {
    g_levelPlayers = g_me >= 0 && !g_alone ? g_players : 1;
    if (g_me < 0) return;
    ForgetSpeakers();
    if (!++g_epoch) ++g_epoch;   // zero means no running level in the tape protocol
    g_level = 2166136261u;
    g_admit = g_letIn = -1, g_catch = g_catchNext, g_catchNext = false, g_liveFrom = 0, g_fed = 1;
    memset(g_seatAt, 0, sizeof g_seatAt), memset(g_marks, 0, sizeof g_marks), memset(g_fedLast, 0, sizeof g_fedLast);
    for (const char* c = level; *c; ++c) g_level = (g_level ^ static_cast<uint8_t>(tolower(*c))) * 16777619u;
    g_mendAt = g_mendNext = 0, g_mends = g_mendsFailed = 0;
    g_pauseTick = g_pauseAfter = 0, g_pauseOpen = false;
    features::MendPlace(g_active && !g_alone);
    features::MendLevelStart();
    for (Link& l : g_links) l.heard = l.menu = l.pauseOpen = false, l.pauseTick = l.checked = 0, l.gapAt = 0, memset(l.needs, 0, sizeof l.needs);
    g_inGame = g_menu = g_over = false;
    g_noticers = 1;
    for (int r = 0; r < 4; ++r) g_deals[r] = -1, g_dealUntil[r] = 0;
    memset(g_empty, 0, sizeof g_empty);   // (the level gives everybody his own: the first frames with "gone" in them take them away again)
    memset(g_inputs, 0, sizeof g_inputs), memset(g_hashTicks, 0, sizeof g_hashTicks);
    for (uint32_t& have : g_have) have = g_delay + 1;   // the first frames: nobody does anything
    g_tick = g_hashTick = g_waits = 0;
    g_want = g_delay, g_report = g_adapted = 0, g_folded = false;
    for (int i = 0; i < kMaxPlayers; ++i) g_wants[i] = g_delay, g_streams[i] = Stream{};
    memset(g_reports, 0, sizeof g_reports);
    g_hold = 10000, g_holdUntil = g_raised = 0, g_cushion = 0;
    g_waited = g_longest = 0;
    g_running = true, g_drifted = false;
    dslog::Write("Net: level %d (%s) starts, player %d of %d", g_epoch, level, g_me + 1, g_players);
    if (g_open && Hub() && !g_alone) {
        static net::Head head;
        head = net::Head{};
        head.epoch = g_epoch, head.players = static_cast<uint8_t>(g_players), head.delay = static_cast<uint8_t>(g_delay), memcpy(head.owner, g_owner, sizeof head.owner);
        memcpy(head.looks, g_looks, sizeof head.looks);
        net::HeadNow(head, level), net::TapeStart(head);
    }
    if (g_catch) {
        for (uint32_t& have : g_have) have = 1;   // (all of it is on the tape)
        if (const net::Head* head = net::TapeHead()) net::HeadBack(*head);
    }
}

// Waits for the other players' actions for this frame. The first ones may take as long as their PCs load.
bool Missing(int player) { return player != g_me && player < g_players && g_have[player] <= g_tick; }
bool AnyMissing() {
    for (int i = 0; i < g_players; ++i)
        if (Missing(i)) return true;
    return false;
}
// ---- catching up ----
// What the tape has, as if it had just come in: up to half a ring ahead.
void Feed() {
    while (g_fed < g_tick + kKeep / 2) {
        int size = 0;
        const uint8_t* p = net::TapeNext(size);
        if (!p) return;
        const uint32_t frame = g_fed++;
        int at = 1;
        g_marks[frame % kKeep] = p[0] & 1;
        if (p[0] & 2 && size >= 6) {                         // somebody is let in: this PC?
            uint32_t from;
            memcpy(&from, p + 2, 4), at = 6;
            if (p[1] == g_me && !g_liveFrom) {
                g_liveFrom = frame, g_seatAt[g_me] = from;
                dslog::Write("Join: the others count on this PC from frame %u on, its own keys from %u", frame, from);
            }
        }
        for (int i = 0; i < g_players; ++i) {
            const int n = Unpack(p + at, size - at, g_fedLast[i]);
            if (!n || !Sane(g_fedLast[i])) { dslog::Write("[fail] Join: frame %u on the tape makes no sense", frame); net::GoAlone("THE GAME COULDN'T BE JOINED", true); return; }
            at += n;
            if (g_have[i] == frame) g_inputs[i][g_have[i]++ % kKeep] = g_fedLast[i];
        }
        for (uint32_t& own = g_have[g_me]; g_liveFrom && own < g_seatAt[g_me];) {   // (as the host fills in for him: FillSeats)
            Input& in = g_inputs[g_me][own++ % kKeep];
            memset(&in, 0, sizeof in), in.gone = 1;
        }
    }
}
void Quiet(bool on) {                                       // the game's own "no sounds now"
    auto* sound = *reinterpret_cast<uint8_t**>(0x63C9AC);
    if (sound && (*reinterpret_cast<const int*>(sound + 0x10) != 0) != on) reinterpret_cast<void(__thiscall*)(void*, int)>(0x55E000)(sound, on);
}
// At the beginning of each frame: is it here? Waits for the tape; once the others count on him, it goes on as always (Wait).
void CatchUp() {
    static double shown = 0;
    static bool escape = true;
    if (g_tick <= 1) shown = 0, escape = true;
    Quiet(true);
    for (;;) {
        Receive(), Feed(), net::TapePull(g_tick);
        const double now = Ms();
        if (now - shown > 100) {
            shown = now;
            net::Joining(g_tick, net::TapeFrames());
            net::Pump();
            const bool esc = features::GameFocused() && features::KeyHeld(VK_ESCAPE);
            if (esc && !escape) net::GoAlone("YOU LEFT THE GAME", true);
            escape = esc;
        }
        if (!g_alone && net::TapeOver()) net::ToMenu(nullptr, true), g_alone = true;
        if (!g_alone && net::TapeSilence() > 15000) net::GoAlone("THE HOST NO LONGER ANSWERS", false);
        bool missing = false;
        for (int i = 0; i < g_players; ++i) missing |= g_have[i] <= g_tick && i != g_me;
        if (!missing || g_alone || Live()) break;
        net::Idle(4);
    }
    static uint32_t told = 0;
    if (g_tick % 3600 == 0 && g_tick != told) told = g_tick, dslog::Write("Join: frame %u of %u, %u KB", g_tick, net::TapeFrames(), net::TapeHave());
    if (!g_alone && g_tick == g_liveFrom) {
        g_report = g_adapted = static_cast<uint8_t>(g_tick >= 90 ? g_tick / kReportFrames - 2 : 0);
        for (int i = 0; i < kMaxPlayers; ++i) ForgetReports(i), g_streams[i] = Stream{};
        for (Link& l : g_links) l.lastHeard = Ms();
        dslog::Write("Join: nearly there at frame %u, the host is at %u", g_tick, net::TapeFrames());
    }
}
void CaughtUp() {
    g_catch = false, net::TapeDone(), Quiet(false);
    memcpy(g_toldGone, g_empty, sizeof g_toldGone);
    reinterpret_cast<void(__thiscall*)(void*)>(0x538050)(reinterpret_cast<void*>(kSmoother));   // the mouse moved meanwhile
    dslog::Write("Join: frame %u, in the game", g_tick);
}
bool features::NetFast() { return g_catch && !(Live() && g_have[g_host] <= g_tick + 2); }
bool features::SeatEmpty(int player) { return g_running && player >= 0 && player < kMaxPlayers && g_empty[player]; }

void Wait() {
    LARGE_INTEGER a, b, f;
    QueryPerformanceFrequency(&f), QueryPerformanceCounter(&a);
    const double begun = Ms();
    double ms = 0, waited[kMaxPlayers] = {};   // ... for each of them
    bool missing[kMaxPlayers] = {}, escape = true;   // held already when it began: doesn't count
    int last = 0, links = Links();                   // who came last
    for (int i = 0; i < g_players; ++i) missing[i] = Missing(i);
    double sent = begun, told = begun + 3000;
    while (AnyMissing() && !g_alone) {
        net::Idle(5);
        if (g_catch) Feed(), net::TapePull(g_tick);
        const bool relay = Receive() || Links() != links;   // (or somebody is out)
        links = Links();
        if (relay || Ms() - sent > 15) sent = Ms(), Send();   // ours may have been lost
        QueryPerformanceCounter(&b);
        if (AnyLink([](const Link& l) { return l.pauseOpen && l.pauseTick; })) {   // they opened their menu again just as this side went on
            QueryPerformanceCounter(&a), escape = true;
            if (!pausemenu::Shown()) pausemenu::Begin(0);
            net::Pump(), reinterpret_cast<void(__cdecl*)()>(kPollInput)(), pausemenu::Watch(), reinterpret_cast<void(__cdecl*)()>(kInputRead)();
            continue;
        }
        ms = (b.QuadPart - a.QuadPart) * 1000.0 / f.QuadPart;
        for (int i = 0; i < g_players; ++i)
            if (missing[i]) waited[i] = ms, last = i, missing[i] = Missing(i);
        if (ms > 200) net::Pump();
        if (Ms() > told && AnyLink([](const Link& l) { return l.heard; })) {   // their packets come, but not the one needed: leave a trace of why
            told = Ms() + 5000;
            for (int i = 0; i < g_players; ++i)
                if (const Link& l = g_links[i]; l.on || Missing(i))
                    dslog::Write("Net: still waiting at frame %u: player %d: have theirs to %u%s, ours to %u, they need %u, last packet %.0f ms ago, pause %d at %u, their menu %d, loadout %d, screen %X", g_tick, i + 1,
                                 g_have[i], l.on ? "" : " (through the host)", g_have[g_me], l.needs[g_me], l.on ? Ms() - l.lastHeard : -1.0, l.pauseOpen ? 1 : 0, l.pauseTick, l.menu ? 1 : 0, features::CustomiseOpen() ? 1 : 0, *reinterpret_cast<const uint32_t*>(0x617C18));
        }
        net::Waiting(ms, g_tick < 60);
        const bool esc = ms > 1000 && features::GameFocused() && features::KeyHeld(VK_ESCAPE);
        if (esc && !escape) {
            if (Links() < 2) net::GoAlone("YOU PLAY ON ALONE", true);
            for (int i = 0; i < g_players; ++i)
                if (Missing(i)) Lost(i, "THE HOST DIDN'T WAIT");
        }
        if (ms > 1000) escape = esc;
        // Their mission is over and ours isn't: the games had drifted apart, and nothing more will come.
        for (int i = 0; i < g_players; ++i)
            if (ms > 1500 && g_links[i].menu && Missing(i)) Lost(i, "THE MISSION IS OVER FOR THE OTHER PLAYER - YOU PLAY ON ALONE");
        // Not in this level yet: their PC loads (silent), or they are still in a menu (their packets go on). A guest hears the host
        // alone, who sends on while he waits for somebody else.
        for (int i = 0; i < g_players; ++i)
            if (const Link& l = g_links[i]; l.on && Ms() - std::max(l.lastHeard, begun) > (l.heard ? 10000 : 120000)) Lost(i, "NO ANSWER FROM THE OTHER PLAYER - YOU PLAY ON ALONE");
    }
    if (g_tick > 60)
        for (int i = 0; i < g_players; ++i)
            if (waited[i] > 3) ++g_streams[i].waitedLong, g_streams[i].waitedOnce |= waited[i] > 15 && waited[i] < 150;
    if (g_tick > 60 && ms > 15) {   // whose fault? A break in their own clock too: their PC was busy. Only here: the line.
        const Link& l = g_links[Hub() ? last : g_host];
        const bool broke = l.gapAt && Ms() - l.gapAt < 100;
        dslog::Write("Net: frame %u, waited %.0f ms for player %d: %s (packets broke off for %d ms there, %.0f ms here), delay %d, theirs %d, ping %.0f", g_tick, ms, last + 1,
                     !broke ? "late, no break" : l.gapSent > 26 ? "it was busy" : "the line was late", broke ? l.gapSent : 0, broke ? l.gapHere : 0.0, g_want, g_wants[last], l.ping);
        if (framerec::Recording()) {
            char note[64];
            snprintf(note, sizeof note, "waited %.0f ms for the other PC", ms);
            framerec::Note(note);
        }
    }
    if (g_tick > 60) ++g_waits, g_waited += ms, g_longest = std::max(g_longest, ms);
}
// The host's PC waits for its next frame: what comes in meanwhile goes on to the others at once (framecap.cpp).
bool features::NetRelays() { return g_running && !g_alone && !g_menu && Hub() && g_players > 2; }
void features::NetRelay() {
    if (Receive()) Send();
}

// ---- the pause ----
// PAUSE, OBJECTIVES or Esc travels like any other key: when its frame comes, both games stop here, between two frames. Each PC
// has its own menu (pausemenu.cpp); the game goes on when neither is open any more. Nothing of it touches the game's world.
bool Film() {
    const auto* state = *reinterpret_cast<const uint8_t* const*>(0x63C948);
    return state && (state[0x1B8C] & 1);
}
bool g_votes[kMaxPlayers] = {};
void Vote() {
    static bool film = false;
    if (!Film()) {
        if (film) dslog::Write("Cutscene: over at frame %u", g_tick);
        film = false, memset(g_votes, 0, sizeof g_votes);
        return;
    }
    if (!film) dslog::Write("Cutscene: begins at frame %u", g_tick);
    film = true;
    for (int p = 0; p < g_players; ++p) {
        if (g_votes[p] || !(Bit(Current(p).button[0], kFilmAction) || (Current(p).cam & features::kSkipFilm))) continue;
        g_votes[p] = true;
        dslog::Write("Cutscene: player %d wants to skip it, frame %u", p + 1, g_tick);
    }
}
// The game reads nobody's keys during a cutscene, so they are read here: Esc, Space, Enter, or Cross / A, Circle / B, Start. A fresh
// press only; it is sent until the vote has come through (one frame's bit could get lost when the delay changes).
bool SkipPressed() {
    static bool was = true, want = false;
    if (!Film()) {
        was = true, want = false;
        return false;
    }
    bool now = false;
    if (features::GameFocused()) {
        now = features::KeyHeld(VK_ESCAPE) || features::KeyHeld(VK_SPACE) || features::KeyHeld(VK_RETURN);
        for (int j = 0; j < 8 && !now; ++j) now = (features::ReadJoystick(j) & (1u << 2 | 1u << 1 | 1u << 11)) != 0;
    }
    if (now && !was) want = true;
    was = now;
    return want && g_me >= 0 && !g_votes[g_me];
}
void PauseKeys(Input& in) {   // the game's own pause and objectives screens stay shut: either player's keys would move them
    static bool escape = true;
    const bool held = features::GameFocused() && features::KeyHeld(VK_ESCAPE), fresh = held && !escape;
    escape = held;
    if (g_alone || *reinterpret_cast<uint32_t*>(0x617C18) != 0xE || Film()) return;
    auto take = [&](int a) {
        const bool pressed = Bit(in.button[0], a);
        for (auto& b : in.button) b[a / 8] &= ~(1 << a % 8);
        return pressed;
    };
    const bool pause = take(6), objectives = take(7);
    in.pause = pause || fresh ? 1 : objectives ? 2 : 0;
}
void PauseTogether() {
    const int mine = Current(g_me).pause;
    bool theirs = false;
    for (int i = 0; i < g_players; ++i) theirs |= i != g_me && Current(i).pause;
    if ((!mine && !theirs) || g_tick < g_pauseAfter || *reinterpret_cast<uint32_t*>(0x617C18) != 0xE) return;
    void* sound = *reinterpret_cast<void**>(0x63C9AC);
    auto quiet = [sound](int on) { if (sound) reinterpret_cast<void(__thiscall*)(void*, int)>(0x55E000)(sound, on); };
    const double begun = Ms();
    double sent = 0;
    int rounds = 0;
    bool quietLine = false;
    dslog::Write("Pause: frame %u, asked for by %s", g_tick, mine && theirs ? "this player and another" : mine ? "this player" : "another player");
    g_pauseTick = g_tick, g_pauseOpen = mine != 0;
    stats::Save();
    quiet(1);
    SetThreadExecutionState(ES_CONTINUOUS | ES_SYSTEM_REQUIRED);   // a PC that goes to sleep leaves the other one waiting
    pausemenu::Begin(mine);
    static const bool bot = testenv("DS_BOT") && features::ProbeTest();   // nobody there to close the menu
    static const char* const hold = testenv("DS_HOLD");   // so many rounds instead of 25
    static const int rest = hold ? atoi(hold) : 25;
    for (double round = Ms();; round = Ms()) {
        net::Pump();
        if (g_open) steam::Frame();        // (an invited friend may come just now)
        reinterpret_cast<void(__cdecl*)()>(kPollInput)();
        click::NextFrame();
        if (!g_alone) {
            if (Receive() || Ms() - sent > 20) sent = Ms(), Send();
        }
        const bool here = !AnyLink([](const Link& l) { return l.pauseTick < g_pauseTick; });
        const bool busy = !g_alone && (!here || AnyLink([](const Link& l) { return l.pauseTick == g_pauseTick && l.pauseOpen; }));
        const bool open = pausemenu::Round(busy && here);
        reinterpret_cast<void(__cdecl*)()>(kInputRead)();
        g_pauseOpen = open && !(bot && ++rounds > rest);
        if (pausemenu::Left()) net::GoAlone("YOU LEFT - ESC OPENS THE MENU AGAIN", true);
        // A pause may last as long as it likes, whatever the line does meanwhile (until 0.25: 10 s of silence ended the game together). The
        // menu says so when nothing comes from the other PC, and its LEAVE ends the waiting. RESUME waits for the other PC too: the game
        // would go on for 10 s without it (asleep, say) and then end the game together.
        // With more of them the host's RESUME leaves out whoever hasn't been heard for 10 s.
        double silent = 0;
        for (int i = 0; i < g_players; ++i)
            if (!g_pauseOpen && Hub() && Links() > 1 && g_links[i].on && Ms() - std::max(g_links[i].lastHeard, begun) > 10000) Lost(i, "NO ANSWER FROM THE OTHER PLAYER - YOU PLAY ON ALONE");
        if (!g_alone) AnyLink([&](const Link& l) { silent = std::max(silent, Ms() - std::max(l.lastHeard, begun)); return false; });
        if (!g_pauseOpen && !busy && silent < 1000 && (bot || pausemenu::Released())) break;
        if (silent > 3000 != quietLine) quietLine = !quietLine, dslog::Write("Pause: %s", quietLine ? "nothing has come from the other PC for 3 s" : "the other PC is heard again");
        pausemenu::NoAnswer(silent > 5000);
        while (Ms() - round < 15) net::Idle(3);   // some 60 pictures a second
    }
    quiet(0);
    SetThreadExecutionState(ES_CONTINUOUS);
    reinterpret_cast<void(__thiscall*)(void*)>(0x538050)(reinterpret_cast<void*>(kSmoother));   // the mouse moved in the menu: not in the game
    g_pauseAfter = g_tick + kMostDelay + 1;   // what either player pressed before it began
    if (!g_alone) Send();
    dslog::Write("Pause: over after %.1f s", (Ms() - begun) / 1000);
}

// This frame's reading goes in for frame g_tick + delay. A shorter delay: that frame has one already, so what was pressed
// and moved goes with the next reading. A longer one: the frames in between go on as this one, without its presses.
// Tests: DS_UI="<frame>:<keys>[/spot],...": on the loadout screen (keys as in customise.cpp), 64 in DS_FLY votes in a cutscene.
void ScreenTest(Input& in) {
    static const char* const list = features::ProbeTest() ? testenv("DS_UI") : nullptr;
    for (const char* p = list; p && *p; p = strchr(p, ',') ? strchr(p, ',') + 1 : nullptr) {
        uint32_t at = 0;
        int keys = 0, spot = 0;
        if (sscanf(p, "%u:%d/%d", &at, &keys, &spot) >= 2 && at == g_tick) in.ui = static_cast<uint16_t>(keys), in.spot = static_cast<uint16_t>(spot);
    }
}
uint8_t DealNow();
void Take(int delay) {
    Input now;
    Capture(now);
    now.talk = g_me == 0 ? WhoSpeaks() : 0;
    PackLook(now);
    PauseKeys(now);
    if (SkipPressed() || (Film() && settings::Get().skipCutscenes)) now.cam |= features::kSkipFilm;
    features::ReadScreen(now.ui, now.spot);
    ScreenTest(now);
    now.deal = DealNow();
    if (features::CustomiseOpen()) now.mouseX = now.mouseY = now.turretX = now.turretY = 0;   // the pointer moves there, not the view
    if (g_folded) {
        now.ui |= g_fold.ui;
        if (!now.spot) now.spot = g_fold.spot;
        for (int i = 0; i < kActions / 8; ++i) now.button[0][i] |= g_fold.button[0][i], now.button[2][i] |= g_fold.button[2][i];
        now.mouseX += g_fold.mouseX, now.mouseY += g_fold.mouseY, now.turretX += g_fold.turretX, now.turretY += g_fold.turretY;
        if (!now.wheel) now.wheel = g_fold.wheel;
        if (!now.pause) now.pause = g_fold.pause;
    }
    Tidy(now);
    uint32_t& have = g_have[g_me];
    g_folded = have > g_tick + delay;
    if (g_folded) g_fold = now;
    while (have <= g_tick + delay) {
        g_inputs[g_me][have++ % kKeep] = now;
        memset(now.button[0], 0, sizeof now.button[0]), memset(now.button[2], 0, sizeof now.button[2]);
        now.mouseX = now.mouseY = now.turretX = now.turretY = 0, now.wheel = 0, now.pause = 0, now.ui = now.spot = 0;
    }
}

// Ahead of the other PC: its inputs come late and ours early. A little slower until both wait equally long.
double features::NetPaceMs() {
    int theirs = 0;   // the longest: whoever runs behind the others needs it, until they have waited a little (running later makes the own one longer: it stops by itself)
    for (int i = 0; i < g_players; ++i)
        if (i != g_me) theirs = std::max(theirs, g_wants[i]);
    return g_running && !g_alone && theirs > g_want + 1 && AnyLink([](const Link& l) { return l.heard; }) ? 0.4 : 0.0;
}

// A player who starts as a prisoner (mission 1: Foley, soldier +0x284 bit 0x200: no enemy looks at him) is free when his cell
// door opens. However he got out: 15 m from where he began he is free as well.
void FreePrisoners() {
    static float from[kMaxPlayers][3];
    static bool held[kMaxPlayers];
    if (g_tick < 2) memset(held, 0, sizeof held);
    if (g_tick < 60 || g_levelPlayers < 2) return;
    for (int i = 0; i < kMaxPlayers; ++i) {
        auto* s = *reinterpret_cast<uint8_t**>(kBlocks + i * kBlockSize + 0x310);
        if (!s || !(*reinterpret_cast<uint32_t*>(s + 0x284) & 0x200)) continue;
        const auto* at = reinterpret_cast<const float*>(s + 0x30);
        if (!held[i]) held[i] = true, memcpy(from[i], at, sizeof from[i]);
        const float x = at[0] - from[i][0], y = at[1] - from[i][1], z = at[2] - from[i][2];
        if (x * x + y * y + z * z < 1500.0f * 1500.0f) continue;
        *reinterpret_cast<uint32_t*>(s + 0x284) &= ~0x200u;
        held[i] = false;
        dslog::Write("Net: frame %u, player %d is out of his cell: the enemies see him now", g_tick, i + 1);
    }
}

// A seat without a player, in the frame his inputs begin to say so. His soldiers go to whoever has the fewest men (the first of them)
// and follow him. The one he was playing is let go as the game does when a player takes over another man (0x44F030).
// At a level's start the game gives the seats their men only after the opening: then again (Seats). Returns how many; mine: of them this PC's.
int HandOver(int gone, int& mine) {
    auto* block = reinterpret_cast<uint8_t*>(kBlocks + gone * kBlockSize);
    auto owner = [](uint8_t* s) -> int& { return *reinterpret_cast<int*>(s + 0x2B00); };
    auto lives = [](const uint8_t* s) { return *reinterpret_cast<const float*>(s + 0x54) > 0.0f; };
    int men[kMaxPlayers] = {}, heir = -1, given = 0;
    features::EachOfSquad([&](uint8_t* s) { if (lives(s) && owner(s) >= 0 && owner(s) < kMaxPlayers) ++men[owner(s)]; });
    for (int i = 0; i < g_players; ++i)
        if (!g_empty[i] && (heir < 0 || men[i] < men[heir])) heir = i;
    if (auto* man = *reinterpret_cast<uint8_t**>(block + 0x310)) {
        reinterpret_cast<void(__fastcall*)(uint8_t*)>(0x49E740)(man);
        if (*reinterpret_cast<int*>(block + 0x318) == 1) reinterpret_cast<void(__thiscall*)(uint8_t*, int)>(0x44DC70)(block, 0), *reinterpret_cast<int*>(block + 0x364) = 0;
        *reinterpret_cast<int*>(block + 0x314) = 0;
        reinterpret_cast<void(__thiscall*)(uint8_t*, uint8_t*)>(0x44F260)(block, nullptr);
    }
    features::ForgetFreeCam(gone), features::CloseLoadout(gone);
    if (heir < 0) return 0;
    features::EachOfSquad([&](uint8_t* s) {
        if (owner(s) != gone) return;
        const int role = RoleOf(s), wish = role >= 0 && role < 4 ? g_owner[role] : 0xFF;   // (the host's choice, if that one is here)
        const int to = wish < g_players && !g_empty[wish] ? wish : heir;
        auto* leader = *reinterpret_cast<uint8_t**>(kBlocks + to * kBlockSize + 0x310);
        owner(s) = to, ++given, mine += to == g_me;
        if (role >= 0 && role < 4) dslog::Write("Net: frame %u: soldier %d goes from the free seat %d to player %d", g_tick, role + 1, gone + 1, to + 1);
        if (leader && s != leader && lives(leader) && lives(s) && !*reinterpret_cast<uint32_t*>(s + 0x267C)) reinterpret_cast<int(__thiscall*)(uint8_t*, uint8_t*, int)>(0x425260)(leader, s, 0);
    });
    return given;
}
void LeaveSeat(int gone) {
    int mine = 0;
    const int given = HandOver(gone, mine);
    dslog::Write("Net: frame %u: player %d's seat is empty, his %d soldiers are the others' now", g_tick, gone + 1, given);
    if (!g_alone && !g_toldGone[gone])
        net::notice = mine ? "A PLAYER LEFT - THEIR SOLDIERS ARE YOURS NOW" : "A PLAYER LEFT - THE OTHERS PLAY ON", net::noticeAt = GetTickCount64();
    g_toldGone[gone] = true;
}
// One of the squad goes to another player, in the same frame on every PC; he follows his new player's man. The one a player is playing himself
// stays with him. g_owner is kept up to date, so a restart gives everybody the same men again.
uint8_t* ManOf(int role) {
    uint8_t* man = nullptr;
    features::EachOfSquad([&](uint8_t* s) { if (RoleOf(s) == role) man = s; });
    return man && *reinterpret_cast<const float*>(man + 0x54) > 0.0f ? man : nullptr;
}
int& OwnerOfMan(uint8_t* s) { return *reinterpret_cast<int*>(s + 0x2B00); }
bool Played(const uint8_t* s) {
    for (int i = 0; i < g_players; ++i)
        if (*reinterpret_cast<uint8_t* const*>(kBlocks + i * kBlockSize + 0x310) == s) return true;
    return false;
}
bool GiveMan(uint8_t* s, int to) {
    const int role = RoleOf(s), before = OwnerOfMan(s);
    if (role < 0 || role > 3 || to < 0 || to >= g_players || g_empty[to] || before == to || Played(s)) return false;
    OwnerOfMan(s) = to, g_owner[role] = static_cast<uint8_t>(to);
    auto* leader = *reinterpret_cast<uint8_t**>(kBlocks + to * kBlockSize + 0x310);
    if (leader && *reinterpret_cast<const float*>(leader + 0x54) > 0.0f && !*reinterpret_cast<uint32_t*>(s + 0x267C)) reinterpret_cast<int(__thiscall*)(uint8_t*, uint8_t*, int)>(0x425260)(leader, s, 0);
    dslog::Write("Net: frame %u: soldier %d goes from player %d to player %d", g_tick, role + 1, before + 1, to + 1);
    return true;
}
// Whoever has just sat down gets as many men as the others have: always from the one with the most, while that one has at least two more.
void Share(int who) {
    for (int round = 0; round < 3; ++round) {
        int men[kMaxPlayers] = {}, best = 0;
        uint8_t* man = nullptr;
        for (int r = 0; r < 4; ++r)
            if (auto* s = ManOf(r); s && OwnerOfMan(s) >= 0 && OwnerOfMan(s) < kMaxPlayers) ++men[OwnerOfMan(s)];
        for (int r = 0; r < 4; ++r) {
            auto* s = ManOf(r);
            if (!s || Played(s) || OwnerOfMan(s) < 0 || OwnerOfMan(s) >= kMaxPlayers || men[OwnerOfMan(s)] < men[who] + 2) continue;
            const int worth = 1 + men[OwnerOfMan(s)] * 2 + (g_home[r] == who ? 1 : 0);
            if (worth > best) best = worth, man = s;
        }
        if (!man || !GiveMan(man, who)) return;
    }
}
// The host's choice in the pause menu: sent with his keys until it has been done (or can't be: two seconds).
uint8_t DealNow() {
    if (g_me != 0 || g_alone) return 0;
    for (int r = 0; r < 4; ++r) {
        if (g_deals[r] < 0) continue;
        auto* s = ManOf(r);
        if (!g_dealUntil[r]) g_dealUntil[r] = g_tick + 120;
        if (!s || OwnerOfMan(s) == g_deals[r] || g_tick > g_dealUntil[r]) { g_deals[r] = -1, g_dealUntil[r] = 0; continue; }
        return static_cast<uint8_t>(0x80 | r << 4 | g_deals[r]);
    }
    return 0;
}
void Deal(uint8_t deal) {
    if (!(deal & 0x80) || g_alone) return;
    auto* s = ManOf(deal >> 4 & 3);
    const int to = deal & 0xF;
    if (s && GiveMan(s, to) && to == g_me) net::notice = "YOU HAVE ANOTHER SOLDIER NOW", net::noticeAt = GetTickCount64();
}
bool features::MayDeal() {
    if (!g_running || g_alone || g_me != 0) return false;
    return g_players - std::count(g_empty, g_empty + g_players, true) >= 2;
}
std::string features::DealRow(int role, int step) {
    static constexpr const char* kNames[4] = {"BRADLEY", "FOLEY", "CONNORS", "JONES"};
    auto* s = ManOf(role);
    if (!s || !MayDeal()) return std::string(kNames[role]) + ":   -";
    int now = g_deals[role] >= 0 ? g_deals[role] : OwnerOfMan(s);
    if (Played(s) || now < 0 || now >= g_players) return std::string(kNames[role]) + ":   " + net::NameOf(OwnerOfMan(s));
    if (step) {
        do now = (now + step + g_players) % g_players; while (g_empty[now]);
        g_deals[role] = now == OwnerOfMan(s) ? -1 : now, g_dealUntil[role] = 0;
    }
    return std::string(kNames[role]) + ":   < " + net::NameOf(now) + " >";
}
// Somebody new sits down, in the frame his own inputs begin. He takes over one of the squad as a player does who changes to another man
// (0x44F030): the one this seat had, else one of whoever has the most, never a man somebody is playing, in a vehicle or dead. If there is none he
// waits for one (Seats asks again twice a second).
bool TakeMan(int who) {
    auto* block = reinterpret_cast<uint8_t*>(kBlocks + who * kBlockSize);
    auto owner = [](uint8_t* s) -> int& { return *reinterpret_cast<int*>(s + 0x2B00); };
    int men[kMaxPlayers] = {}, best = 0, number = 0;
    uint8_t* man = nullptr;
    if (*reinterpret_cast<uint8_t* const*>(block + 0x310)) return true;
    features::EachOfSquad([&](uint8_t* s) { if (*reinterpret_cast<const float*>(s + 0x54) > 0.0f && owner(s) >= 0 && owner(s) < kMaxPlayers) ++men[owner(s)]; });
    for (int n = 1; n <= 4; ++n) {
        auto* s = reinterpret_cast<uint8_t*(__cdecl*)(int)>(0x480890)(n);
        if (!s || !(*reinterpret_cast<const float*>(s + 0x54) > 0.0f) || *reinterpret_cast<void* const*>(s + 0x267C)) continue;
        bool played = false;
        for (int i = 0; i < g_players; ++i) played |= *reinterpret_cast<uint8_t* const*>(kBlocks + i * kBlockSize + 0x310) == s;
        if (played) continue;
        const int role = RoleOf(s), from = owner(s), worth = 1 + (from >= 0 && from < kMaxPlayers ? men[from] : 0) + (role >= 0 && role < 4 && g_home[role] == who ? 10 : 0) + (from == who ? 100 : 0);
        if (worth > best) best = worth, man = s, number = n;
    }
    if (!man) return false;
    const int before = owner(man);
    owner(man) = who;
    reinterpret_cast<int(__thiscall*)(void*, int)>(0x44F030)(block, number);
    const bool ok = *reinterpret_cast<uint8_t* const*>(block + 0x310) == man;
    if (!ok) owner(man) = before;
    else if (const int role = RoleOf(man); role >= 0 && role < 4) g_owner[role] = static_cast<uint8_t>(who);
    dslog::Write("Net: frame %u: player %d %s soldier %d, player %d's until now", g_tick, who + 1, ok ? "takes over" : "can't take over", number, before + 1);
    if (ok) Share(who);
    return ok;
}
bool g_wantsMan[kMaxPlayers] = {};
void TakeSeat(int who) {
    g_empty[who] = g_toldGone[who] = false;
    if (who != g_me) ForgetReports(who);
    const bool man = TakeMan(who);
    g_wantsMan[who] = !man;
    if (g_alone) return;
    net::notice = who != g_me ? "A PLAYER JOINED THE GAME" : man ? "YOU ARE IN THE GAME NOW" : "YOU ARE IN - YOU GET A SOLDIER AS SOON AS ONE IS FREE", net::noticeAt = GetTickCount64();
}
void Seats() {
    bool now[kMaxPlayers] = {};
    if (g_tick <= 1) memset(g_wantsMan, 0, sizeof g_wantsMan);
    for (int i = 0; i < g_players && !g_alone; ++i) {
        if (g_empty[i] && !Current(i).gone) TakeSeat(i);
        else if (g_wantsMan[i] && !g_empty[i] && g_tick % 30 == 0) g_wantsMan[i] = !TakeMan(i);
    }
    for (int i = 0; i < g_players; ++i) now[i] = !g_empty[i] && (g_alone ? i != g_me : Current(i).gone != 0);   // (alone: all of them at once)
    for (int i = 0; i < g_players; ++i) g_empty[i] |= now[i];
    for (int i = 0; i < g_players; ++i)
        if (now[i]) g_wants[i] = 0, LeaveSeat(i);
        else if (g_empty[i] && (g_tick % 30 == 0 || *reinterpret_cast<uint8_t* const*>(kBlocks + i * kBlockSize + 0x310))) {
            int mine = 0;
            if (const int given = HandOver(i, mine)) dslog::Write("Net: frame %u: free seat %d's %d soldiers go to the others", g_tick, i + 1, given);
        }
}

// Before each frame: send ours, wait for theirs.
// The failsafe. The host sees the difference (its Receive) and names a frame the other PC can't have reached: one it still needs the
// host's keys for. There all note their state, and the guests' games get the host's, each asks for what it needs. Whatever still goes apart
// later: again.
bool Joining() {   // somebody is being let in: first that
    for (int i = 0; i < g_players; ++i)
        if (g_seatAt[i] && g_tick < g_seatAt[i] + 30) return true;
    return false;
}
constexpr const char* kSplit = "THE TWO GAMES NO LONGER MATCH - RESTART THE MISSION TOGETHER", *kMended = "THE TWO GAMES DIFFERED - BACK IN STEP";
void KeepTogether() {
    static const bool off = testenv("DS_NOMEND") != nullptr && features::ProbeTest();
    if (!Live()) {   // the host's game is the one being replayed: nothing to put right, but what everybody forgets then
        if (g_marks[g_tick % kKeep] & 1) features::ForgetTurretAim();
        return;
    }
    if (g_mendAt && g_tick == g_mendAt) {
        g_mended = true;
        const bool ok = features::Mend(g_tick);
        features::ForgetTurretAim();   // (on both PCs in this frame)
        for (Link& l : g_links) l.checked = std::max(l.checked, g_tick);
        g_drifted = false;   // the checksums up to here are about the old state
        memset(g_hashTicks, 0, sizeof g_hashTicks);
        g_mendAt = 0;
        ++g_mends, g_mendsFailed = ok ? 0 : g_mendsFailed + 1;
        g_mendNext = g_tick + (g_mends < 4 ? 30 : g_mends < 10 ? 180 : 600);
        if (g_me != 0 && !ok) net::notice = kSplit, net::noticeAt = GetTickCount64();
        static const bool again = testenv("DS_MENDAGAIN") && features::ProbeTest();   // tests: and once more after one frame
        if (again && ok && g_mends % 2) g_mendAt = g_tick + 1;
        if (g_me != 0 && ok && g_mends == 1) net::notice = kMended, net::noticeAt = GetTickCount64();
        return;
    }
    // The host has only noted its state: how it went, the other PC tells later.
    if (const int news = g_me == 0 ? features::MendNews() : 0) {
        dslog::Write("Mend: the other PCs %s", news == 1 ? "are put right" : "can't all be put right: the memory isn't laid out like this one's");
        if (news == 2 || g_mends == 1) net::notice = news == 1 ? kMended : kSplit, net::noticeAt = GetTickCount64();
    }
    if (g_mends && g_tick > g_mendNext + 1800 && !g_drifted) g_mends = 0;
    static const int force = testenv("DS_MENDAT") && features::ProbeTest() ? atoi(testenv("DS_MENDAT")) : 0;   // tests: also without need
    if (force && g_me == 0 && static_cast<int>(g_tick) == force) g_mendAt = g_have[0] + 1;
    if (g_me == 0 && g_drifted && !g_mendAt && !off && !features::MendHopeless() && g_tick >= g_mendNext && g_tick > 10 && !Joining()) g_mendAt = g_have[0] + 1;
}

// This frame goes on the tape: marks, who is let in, and what everybody did.
void Record() {
    static Input last[kMaxPlayers];
    if (g_tick == 1) memset(last, 0, sizeof last);
    uint8_t out[6 + kMaxPlayers * kMostPacked];
    int n = 1;
    out[0] = g_mended ? 1 : 0;
    if (g_letIn >= 0) out[0] |= 2, out[1] = static_cast<uint8_t>(g_letIn), memcpy(out + 2, &g_seatAt[g_letIn], 4), n = 6, g_letIn = -1;
    for (int i = 0; i < g_players; ++i) n += Pack(out + n, g_inputs[i][g_tick % kKeep], last[i]), last[i] = g_inputs[i][g_tick % kKeep];
    net::TapeAdd(out, n);
}
// The host, at the end of a frame: a line to him, and the frame from which his own keys count: later than anything filled in for him yet.
void LetIn() {
    if (g_open && g_tick % 300 == 0) net::Sweep();
    const int seat = g_admit;
    if (seat < 0 || g_mendAt || g_alone) return;
    g_admit = -1;
    sockaddr_in at{};
    if (!g_left[seat] || g_links[seat].on || !net::ComerAt(seat, at)) return;
    Link& l = g_links[seat];
    l = Link{}, l.on = l.heard = true, l.to = at, l.lastHeard = Ms(), l.pauseTick = g_pauseTick;
    g_left[seat] = false, g_seatAt[seat] = std::max(g_have[seat], g_have[g_me]) + 60, g_letIn = seat;
    ForgetReports(seat);
    dslog::Write("Net: frame %u: player %d has nearly caught up, his keys count from frame %u on", g_tick, seat + 1, g_seatAt[seat]);
}

int Votes() {
    int n = 0;
    for (int i = 0; i < g_players; ++i) n += g_votes[i] && !g_empty[i];
    return n;
}
int Seated() { return g_players - static_cast<int>(std::count(g_empty, g_empty + g_players, true)); }
bool features::FilmSkipped() { return !g_running ? false : g_alone ? g_me >= 0 && g_votes[g_me] : g_players && Votes() == Seated(); }
const char* features::FilmVote() {
    if (!g_running || g_menu || !Film() || g_me < 0 || features::FilmSkipped()) return nullptr;
    static char text[96];
    const int votes = Votes();
    if (g_votes[g_me]) snprintf(text, sizeof text, "%d OF %d   WAITING FOR THE OTHER PLAYER%s", votes, Seated(), Seated() > 2 ? "S" : "");
    else if (!g_alone && votes) snprintf(text, sizeof text, "%d OF %d   PRESS %s TO SKIP TOO", votes, Seated(), features::KeyText("skip"));
    else snprintf(text, sizeof text, "PRESS %s TO SKIP", features::KeyText("skip"));
    return text;
}
void features::NetFrame(uint32_t hash, bool hashed) {
    if (!g_running) {   // the medals between two missions: the other player may be waiting at the next one already
        static double sent = 0;
        if (net::Started() && !g_alone && Ms() - sent > 200) sent = Ms(), Send(), Receive();
        return;
    }
    if (*reinterpret_cast<uint8_t*>(0x60EC8C) == 1) return NetLoading();
    // The menus after a mission (0x11 failed, 0x12 complete) are each player's own: no waiting, the frames don't count.
    // Not the briefing (0x14) and other states during a mission: the mission goes on behind them (mission 9: 5 s).
    const uint32_t state = *reinterpret_cast<uint32_t*>(0x617C18);
    const bool inGame = state == 0xE;
    g_inGame |= inGame;
    g_over |= g_inGame && (state == 0x11 || state == 0x12);
    g_menu = g_inGame && !inGame && (g_over || g_alone);
    if (g_menu) {
        g_lastMenu = *reinterpret_cast<uint32_t*>(0x617C18);
        if (g_catch && !g_alone) {   // the mission is over, and he had not arrived: again with the next one
            if (Live()) CaughtUp();
            else return g_alone = true, net::ToMenu(nullptr, true);
        }
        if (!g_alone) Send(), Receive();
        return;
    }
    if (g_haveLooks) PutLooks(g_looks);
    if (!g_alone) *reinterpret_cast<uint32_t*>(0x61079C) = 0;   // no pause menu: it would stop one PC only
    if (hashed) g_hashTick = g_tick, g_hashes[g_tick % kKeep] = hash, g_hashTicks[g_tick % kKeep] = g_tick;
    ++g_tick;
    g_mended = false, CountNoticers();
    if (g_catch && !g_alone) CatchUp();
    if (g_tick == 3 && !g_alone) features::MendBegin();
#ifndef DS_DIST
    static const bool survey = testenv("DS_SURVEY") && features::ProbeTest();
    if (survey && (g_tick == 3 || g_tick % 900 == 0)) features::MendSurvey(g_tick);
#endif
    if (!g_alone) KeepTogether();
    FreePrisoners();
    // Tests: DS_BANG=<frames>: again and again both players hold a new rocket launcher or grenades (in turn), and people to hit stand near.
    static const int bang = testenv("DS_BANG") && features::ProbeTest() ? atoi(testenv("DS_BANG")) : 0;
    if (bang && g_tick > 120 && g_tick % bang == 0)
        for (int i = 0; i < g_levelPlayers; ++i)
            if (auto* s = *reinterpret_cast<uint8_t**>(kBlocks + i * kBlockSize + 0x310)) {
                *reinterpret_cast<float*>(s + 0x54) = 120.0f;
                static const char* const kinds[] = {"IR_WPN_RPG7V", "US_WPN_GrenadeFrag", "US_WPN_LAW66"};
                const bool ok = features::GiveSpawnedWeapon(s, kinds[g_tick / bang % 3], 3) != nullptr;
                if (g_tick < 2000u) dslog::Write("Test: frame %u, player %d gets %s: %d", g_tick, i + 1, kinds[g_tick / bang % 3], ok);
            }
    // Tests: DS_PICK: player 1 picks something up in frame 300, player 2 in 420. DS_SLOWLOAD=<ms>: player 2 loads that much longer.
    static const bool pick = testenv("DS_PICK") && features::ProbeTest();
    if (pick && (g_tick == 300 || g_tick == 420))
        dslog::Write("Test: player %d picks up: %d", g_tick == 300 ? 1 : 2, features::PickUpTest(*reinterpret_cast<uint8_t**>(kBlocks + (g_tick == 300 ? 0 : kBlockSize) + 0x310)));
    static const int slow = testenv("DS_SLOWLOAD") && features::ProbeTest() ? atoi(testenv("DS_SLOWLOAD")) : 0;
    if (slow && g_me == 1 && g_tick == 5) Sleep(slow);
    // Tests: DS_ITEM=<weapon id>: in frame 600 each player's soldier takes it (from what he carries) into his hands; what
    // he holds and how much is logged every 100 frames.
    static const char* const item = features::ProbeTest() ? testenv("DS_ITEM") : nullptr;
    if (item && g_tick >= 600 && (g_tick == 600 || g_tick % 25 == 0))
        for (int i = 0; i < g_levelPlayers; ++i) {
            auto* s = *reinterpret_cast<uint8_t**>(kBlocks + i * kBlockSize + 0x310);
            if (!s) continue;
            auto* inv = *reinterpret_cast<uint8_t**>(s + 0x26B8);
            char all[600] = {};
            for (int k = 0, n = 0; inv && k < 25; ++k) {
                auto* it = *reinterpret_cast<uint8_t**>(inv + 4 * k);
                auto* def = it && *reinterpret_cast<int*>(it + 4) == 6 ? *reinterpret_cast<uint8_t**>(it + 0x24) : nullptr; if (it && !def && i == 0) n += snprintf(all + n, sizeof all - n, " %s[type %d]", it == *reinterpret_cast<uint8_t**>(s + 0x26B0) ? "*" : "", *reinterpret_cast<int*>(it + 4));
                if (!def) continue;
                const char* id = *reinterpret_cast<const char**>(def + 4);
                if (g_tick == 600 && !_stricmp(id, item) && features::KitRounds(it) > 0) reinterpret_cast<void(__thiscall*)(void*, void*, int)>(0x42EC10)(s, it, 1);
                n += snprintf(all + n, sizeof all - n, " %s%s:%d", it == *reinterpret_cast<uint8_t**>(s + 0x26B0) ? "*" : "", id + 7, features::KitRounds(it));
            }
            dslog::Write("Test: frame %u, player %d carries%s", g_tick, i + 1, all);
            for (int k = 0; g_tick == 1500 && inv && k < 25; ++k) {   // then the C4 detonator, if he has one
                auto* it = *reinterpret_cast<uint8_t**>(inv + 4 * k);
                auto* def = it ? *reinterpret_cast<uint8_t**>(it + 0x24) : nullptr;
                const char* id = def ? *reinterpret_cast<const char**>(def + 4) : nullptr;
                if (!id || _stricmp(id, "C4Detonator")) continue;
                reinterpret_cast<void(__thiscall*)(void*, void*, int)>(0x42EC10)(s, it, 1);
                dslog::Write("Test: player %d takes the detonator", i + 1);
            }
        }
    // Tests: DS_SNIPE=<weapon>: both players hold it and look through it, player 1 in frames 300-1100, player 2 in 700-1500.
    static const bool snipe = testenv("DS_SNIPE") && features::ProbeTest();
    if (snipe && (g_tick == 250 || g_tick == 280 || (g_tick >= 300 && g_tick <= 1500)))
        for (int i = 0; i < g_levelPlayers; ++i) {
            auto* block = reinterpret_cast<uint8_t*>(kBlocks + i * kBlockSize);
            auto* s = *reinterpret_cast<uint8_t**>(block + 0x310);
            if (s && g_tick == 250) dslog::Write("Test: player %d gets a rifle: %d", i + 1, features::GiveSpawnedWeapon(s, testenv("DS_SNIPE"), 3) != nullptr);
            if (s && g_tick == 280) {
                const auto* held = *reinterpret_cast<const uint8_t* const*>(s + 0x26B0);
                dslog::Write("Test: player %d holds sight type %X", i + 1, held && *reinterpret_cast<const int* const*>(held + 0x24) ? **reinterpret_cast<const int* const*>(held + 0x24) : -1);
            }
            if (s && g_tick > 300 && g_tick % 40 == 0) {   // the game's own "next man to aim at", which beats like a heart
                *reinterpret_cast<int*>(block + 0x378) = 1;
                if (auto* mate = *reinterpret_cast<uint8_t**>(kBlocks + (i + 1) % std::max(g_levelPlayers, 1) * kBlockSize + 0x310)) {   // (the other player stands in for two enemies)
                    uint8_t aim[0x48], now[0x70];
                    memcpy(aim, s + 0x290, sizeof aim), memcpy(now, s + 0x255C, sizeof now);
                    memset(s + 0x290, 0, sizeof aim), *reinterpret_cast<uint8_t**>(s + 0x290) = mate, *reinterpret_cast<uint8_t**>(s + 0x255C) = s;
                    reinterpret_cast<int(__thiscall*)(void*)>(0x409030)(s), *reinterpret_cast<uint8_t**>(s + 0x255C) = s, reinterpret_cast<int(__thiscall*)(void*)>(0x409150)(s);
                    memcpy(s + 0x290, aim, sizeof aim), memcpy(s + 0x255C, now, sizeof now);
                }
            }
            if (s && g_tick >= 300) *reinterpret_cast<int*>(block + 0x364) = g_tick >= 300u + 400 * i && g_tick <= 1100u + 400 * i;
        }
    static const bool aimTest = testenv("DS_STILL") != nullptr;
    if (aimTest && features::ProbeTest() && g_tick >= 480) *reinterpret_cast<int*>(kBlocks + kBlockSize + 0x364) = 1;   // player 2 aims
    if (g_alone || Links() == 0) Take(0);
    else if (Live() && (!g_catch || g_tick + g_want >= g_seatAt[g_me])) Take(g_want);
    FillSeats();
    if (!g_alone && Live()) {
        if (g_players > 2) Receive(), Send();   // (the host passes on what has just come)
        else Send(), Receive();
        int least = kKeep;
        for (int i = 0; i < g_players; ++i) {
            if (i == g_me) continue;
            const int hand = static_cast<int>(g_have[i]) - 1 - static_cast<int>(g_tick);
            least = std::min(least, hand);
            ++g_streams[i].inHandNow[std::clamp(hand, 0, kReportFrames - 1)];
            if (g_tick > 60) g_streams[i].spare = std::min(g_streams[i].spare, hand);
        }
        g_inHand += least;
        if (least < 0 && !g_alone) Wait();
        if (g_tick > 60 && g_tick % kReportFrames == 0) {
            g_report = static_cast<uint8_t>(g_tick / kReportFrames - 2);
            for (int i = 0; i < g_players; ++i) {
                if (i == g_me) continue;
                Stream& s = g_streams[i];
                int calm = 0;
                for (int n = s.inHandNow[0]; n <= 5 && calm < kReportFrames - 1; n += s.inHandNow[++calm]) {}
                g_reports[g_me][i] = {g_report, s.waitedLong == 1 && s.waitedOnce ? kSingle : static_cast<uint8_t>(std::min(s.waitedLong, kSingle - 1)),
                                      static_cast<int8_t>(std::clamp(s.spare, -100, 100)), static_cast<int8_t>(calm)};
                s = Stream{};
            }
        }
    }
    if (g_alone)
        for (int i = 0; i < g_players; ++i)
            while (i != g_me && g_have[i] <= g_tick) memset(&g_inputs[i][g_have[i] % kKeep], 0, sizeof(Input)), g_inputs[i][g_have[i]++ % kKeep].gone = 1;
    if (net::TapeRuns() && !g_alone) Record();
    Fault();
    Seats();
    Deal(Current(0).deal);
    if (g_haveLooks) TakeLooks();
    if (!g_alone && Live()) PauseTogether();
    else if (!g_alone && g_tick >= g_pauseAfter && *reinterpret_cast<uint32_t*>(0x617C18) == 0xE)
        for (int i = 0; i < g_players; ++i)
            if (Current(i).pause) g_pauseTick = g_tick, g_pauseAfter = g_tick + kMostDelay + 1;   // (they stood still here, as PauseTogether has it)
    LetIn();
    if (g_catch && !g_alone && g_seatAt[g_me] && g_tick >= g_seatAt[g_me]) CaughtUp();
    Vote();
    HeardFrom(Current(0).talk);
    if (g_tick % 600 == 0) {
        char theirs[32] = "";
        for (int i = 0; i < g_players; ++i)
            if (i != g_me) snprintf(theirs + strlen(theirs), sizeof theirs - strlen(theirs), " %d", g_wants[i]);
        uint32_t checked = ~0u;
        AnyLink([&](const Link& l) { checked = std::min(checked, l.checked); return false; });
        dslog::Write("Net: frame %u, delay %d (theirs%s), checked to %u%s, waited %u times, %.1f ms on average, %.1f at most, dropped %u, %.1f frames in hand, cushion %d, sent %.0f KB a second", g_tick, g_want, theirs, checked, g_drifted ? " DIFFERENT" : ", same", g_waits,
                     g_waits ? g_waited / g_waits : 0.0, g_longest, g_dropped, g_inHand / 600.0, g_cushion, g_sentBytes / 1024.0 / 10);
        g_waits = g_inHand = 0, g_waited = g_longest = 0, g_sentBytes = 0;
    }
}

// The missions' own "is this key down?" (script API +0x318, DirectInput code): the host's keys on both PCs.
// Each player has two soldiers (soldier +0x2B00 = the player's number, block +0x3C0): "next / previous soldier" keeps to them
// (0x48EB59), the keys for soldier 1 to 4 don't. With two playing, 1 and 2 are each player's own first and second man, for taking
// him over (0x44D0C6 -> 0x44F030) and for ordering him (0x44CFAD, esi = block); 3 and 4 are nobody. Alone, all four are his.
constexpr uint32_t kPickSite = 0x44D0C6, kPick = 0x44F030, kSoldier = 0x480890, kOrderKeySite = 0x44CFAD;
int OwnNumber(const uint8_t* block, int number) {   // the squad's number for this player's man `number`; 0 = none
    if (!features::NetShared()) return number;
    for (int i = 1; i <= 4; ++i) {
        const auto* soldier = reinterpret_cast<const uint8_t*(__cdecl*)(int)>(kSoldier)(i);
        if (soldier && *reinterpret_cast<const int*>(soldier + 0x2B00) == *reinterpret_cast<const int*>(block + 0x3C0) && --number == 0) return i;
    }
    return 0;
}
int __fastcall Pick(uint8_t* block, void*, int number) {
    const int own = OwnNumber(block, number);
    if (features::ProbeTest()) dslog::Write("Net: player %d's key %d: soldier %d", *reinterpret_cast<const int*>(block + 0x3C0) + 1, number, own);
    return own ? reinterpret_cast<int(__thiscall*)(void*, int)>(kPick)(block, own) : 0;
}
const uint8_t* __fastcall OrderedMan(const uint8_t* block, int number) {
    const int own = OwnNumber(block, number);
    if (features::ProbeTest()) dslog::Write("Net: player %d's order key %d: soldier %d", *reinterpret_cast<const int*>(block + 0x3C0) + 1, number, own);
    return own ? reinterpret_cast<const uint8_t*(__cdecl*)(int)>(kSoldier)(own) : nullptr;
}
__declspec(naked) void OrderKeyStub() {
    __asm {
        mov edx, [esp + 4]
        mov ecx, esi
        jmp OrderedMan   // its ret leaves the number on the stack, as the original does
    }
}

// The missions' own "how many players?" (script API +0x8A8): this version of the game always says 1 (0x48A4C0), and mission 1
// then holds Foley on the prisoners' side (team 2) until Bradley has fetched him - the enemies never shoot at player 2, who
// plays him from the start. Told the truth, mission 1 uses its own rules for two players. Mission 2 (the only other one that acts
// on 2) asks once, when the Emir joins (0x100040DA): with 2 he follows only if Foley fetched him, with 1 whoever did.
constexpr uint32_t kApiPlayers = 0x5ED238 + 0x8A8;
int __cdecl ApiPlayers() {
    HMODULE from = nullptr;
    char path[MAX_PATH] = "";
    GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, static_cast<LPCSTR>(_ReturnAddress()), &from);
    if (from) GetModuleFileNameA(from, path, sizeof path);
    const char* name = strrchr(path, '\\');
    return name && !_stricmp(name + 1, "mission2.dll") ? 1 : g_levelPlayers;
}

// "Is he still speaking?" The missions wait for the end of a line (API +0x7E4: 2, 5A, 7, 8, 9, 12B, training), soldiers for their
// own before they shout again or answer an order (FUN_0055e130: does a sound of this owner play), and every PC's sound card ends a
// little earlier or later: the Emir joined a frame apart and the games differed. The missions now get player 1's answer, sent with
// his actions, once it has been "no" for half a second (what is asked right after a line began is answered by older news). The
// soldiers: two seconds from the last thing said.
constexpr uint32_t kApiSpeaking = 0x5ED238 + 0x7E4, kSpeaking = 0x4844F0, kPlaying = 0x55E130, kPlay = 0x55DE20;
constexpr int kQuietFrames = 30, kShoutFrames = 120;
struct Asked { int id, quiet; };
std::vector<Asked> g_speakers;               // whom the mission asked about, in the order it did
std::unordered_map<uint32_t, uint32_t> g_said;   // owner (soldier +0x4C): the frame of his last words
bool g_really = false;
bool Together() { return g_running && !g_menu && !g_alone; }
__declspec(naked) int __fastcall PlayingOriginal(void*, void*, uint32_t) {
    __asm { push ebx __asm mov ebx, [esp + 8] __asm push 0x55E135 __asm ret }
}
int __fastcall Playing(void* sound, void* edx, uint32_t owner) {
    if (g_really || !Together()) return PlayingOriginal(sound, edx, owner);
    const auto it = g_said.find(owner);
    return owner && it != g_said.end() && g_tick < it->second + kShoutFrames;
}
bool Words(uint32_t from) {   // the calls that let somebody speak (not steps, shots)
    return (from > 0x4364B0 && from < 0x436AC0) || (from > 0x4211E0 && from < 0x421220) || (from > 0x4502B0 && from < 0x450450) ||
           (from > 0x434650 && from < 0x4346F0) || (from > 0x4843D0 && from < 0x4844F0);
}
// Whose sound? Nearly every place that makes one has the player's block or the soldier in a register. (Whose keys were read last says
// it only while the keys are being handled: afterwards, when the soldiers move, that is always player 2.)
uint32_t g_regs[4];   // ebx, esi, edi, ebp of the caller
int g_scope = -1;     // whose sight is being drawn
int Whose() {
    if (g_scope >= 0) return g_scope;
    for (const uint32_t r : g_regs) {
        if (r < 0x10000) continue;
        for (int i = 0; i < g_players; ++i)
            if (r == kBlocks + i * kBlockSize || r == *reinterpret_cast<const uint32_t*>(kBlocks + i * kBlockSize + 0x310)) return i;
        for (int i = 0; i < g_players; ++i)   // his menus: what he carries, orders (block +0x3F0 on)
            for (uint32_t k = 0x3F0; k < 0x410; k += 4)
                if (r == *reinterpret_cast<const uint32_t*>(kBlocks + i * kBlockSize + k)) return i;
        for (int n = 1; n <= 4; ++n)
            if (const auto* man = reinterpret_cast<const uint8_t*(__cdecl*)(int)>(kSoldier)(n); man && reinterpret_cast<uint32_t>(man) == r)
                for (int i = 0; i < g_players; ++i)
                    if (*reinterpret_cast<const int*>(man + 0x2B00) == *reinterpret_cast<const int*>(kBlocks + i * kBlockSize + 0x3C0)) return i;
    }
    return -1;
}
bool Others(int player) { return player >= 0 && player != g_me; }
bool TellSounds() { static const bool on = testenv("DS_FLAT") != nullptr; return on; }
// The second way to play a sound at the ear (0x55DE60: sound, number): clicks, changing weapons and men, the thump of taking aim at
// somebody (0x710), the tones of a missile's sight.
// Only for the player it belongs to; what tells both something (a man down, an objective) for both, and so what a view switches by
// itself (night sight: 0x4D1EB0, unless a player did it).
constexpr uint32_t kPlayFlat = 0x55DE60, kScopeSite = 0x48C1FC, kScope = 0x48B990, kBeat = 0x61842C;
int __fastcall PlayFlat(uint8_t* sound, void*, void* bank, int id) {
    const uint32_t from = reinterpret_cast<uint32_t>(_ReturnAddress());
    if (Together() && g_me >= 0) {
        const bool both = from == 0x424632 || from == 0x481A0E;
        const int known = both ? -1 : Whose(), whose = known >= 0 || both || from == 0x4D1EDB || from == 0x4D1EFA ? known : g_turn;
        if (TellSounds()) dslog::Write("Flat2 sound: frame %u, from %X, id %d, player %d (%s), %s", g_tick, from, id, whose + 1, known >= 0 ? "known" : whose < 0 ? "both" : "keys", Others(whose) ? "not played" : "played");
        if (Others(whose)) return 0;
    }
    if (!bank || !*reinterpret_cast<const uint32_t*>(sound + 0x12E0)) return 0;
    const int what = reinterpret_cast<int(__thiscall*)(void*, int)>(0x560A00)(bank, id);
    return reinterpret_cast<int(__thiscall*)(void*, int)>(0x55E380)(sound, what);
}
// The heart that beats while a player looks through a rifle's sight (sound 0x44, a loop; its handle in his block, +0x420): only for
// him. The other PC keeps no handle and asks again each frame.
constexpr uint32_t kLoop = 0x560060, kHeartSites[] = {0x44D783, 0x44F822};
int __fastcall Heart(void* sound, void*, void* bank, int id, const float* at, uint32_t range) {
    if (Together() && g_me >= 0) {
        const int whose = PlayerOf(reinterpret_cast<uint8_t*>(g_regs[1]));
        static int told[kMaxPlayers] = {-1000, -1000, -1000, -1000};
        if (TellSounds() && whose >= 0 && static_cast<int>(g_tick) > told[whose] + 60) dslog::Write("Heart: frame %u, player %d, %s", g_tick, whose + 1, Others(whose) ? "not played" : "played");
        if (whose >= 0) told[whose] = g_tick;
        if (Others(whose)) return 0;
    }
    return reinterpret_cast<int(__thiscall*)(void*, void*, int, const float*, uint32_t)>(kLoop)(sound, bank, id, at, range);
}
// "Picked up: ...": for the player whose soldier did it.
constexpr uint32_t kShow = 0x4D33A0, kPickedSite = 0x432160;
void __fastcall Picked(void* view, void*, const char* text, int ms) {
    if (Together() && g_me >= 0) {
        const int whose = Whose();
        if (TellSounds()) dslog::Write("Picked up: frame %u, player %d, %s: %s", g_tick, whose + 1, Others(whose) ? "not shown" : "shown", text);
        if (Others(whose)) return;
    }
    reinterpret_cast<void(__thiscall*)(void*, const char*, int)>(kShow)(view, text, ms);
}
// The sights of one player (0x48B990: player's block). The game has one clock for its tones (0x61842C which, 0x618430 when): players 2
// to 4 get their own, or whoever is drawn first would take the other one's.
int __cdecl Scope(uint8_t* block) {
    auto draw = reinterpret_cast<int(__cdecl*)(uint8_t*)>(kScope);
    const int player = PlayerOf(block);
    if (!Together() || player < 0) return draw(block);
    static uint32_t own[kMaxPlayers][2] = {};
    auto* beat = reinterpret_cast<uint32_t*>(kBeat);
    g_scope = player;
    if (player) std::swap(beat[0], own[player][0]), std::swap(beat[1], own[player][1]);
    const int r = draw(block);
    if (player) std::swap(beat[0], own[player][0]), std::swap(beat[1], own[player][1]);
    g_scope = -1;
    return r;
}
int __fastcall Play(uint8_t* sound, void*, void* bank, int id, const float* at, uint32_t range, uint32_t owner) {
    const uint32_t from = reinterpret_cast<uint32_t>(_ReturnAddress());
    if (owner && Together() && Words(from)) {
        g_said[owner] = g_tick;
        if (from > 0x4843D0)
            for (Asked& a : g_speakers)
                if (const auto* o = reinterpret_cast<const uint8_t*(__thiscall*)(void*, int)>(0x4CA660)(*reinterpret_cast<void**>(0x63C9A0), a.id);
                    o && *reinterpret_cast<const uint32_t*>(o + 0x4C) == owner) a.quiet = 0;
    }
    // Without a place in the world = right at the ear, meant for the player who caused it. The other one's soldier is heard from
    // where he stands, his clicks not at all. (The mission's own sounds, from 0x4843D0, are for both.)
    float place[3];
    if (at && TellSounds() && Together())
        if (const int whose = Whose(); whose >= 0) dslog::Write("Placed sound: frame %u, from %X, id %d, range %.0f, player %d", g_tick, from, id, *reinterpret_cast<const float*>(&range), whose + 1);
    if (!at && Together() && g_me >= 0 && !(from > 0x4843D0 && from < 0x485600)) {
        uint8_t* man = nullptr;                 // another player's soldier who makes it
        for (int p = 0; owner && p < g_players; ++p) {
            if (p == g_me) continue;
            auto* block = reinterpret_cast<uint8_t*>(kBlocks + p * kBlockSize);
            if (auto* now = *reinterpret_cast<uint8_t**>(block + 0x310); now && *reinterpret_cast<const uint32_t*>(now + 0x4C) == owner) man = now;
            for (int n = 1; n <= 4; ++n)        // the second man of another player speaks from where he stands as well
                if (auto* mate = reinterpret_cast<uint8_t*(__cdecl*)(int)>(kSoldier)(n); mate && *reinterpret_cast<const uint32_t*>(mate + 0x4C) == owner &&
                    *reinterpret_cast<const int*>(mate + 0x2B00) == *reinterpret_cast<const int*>(block + 0x3C0)) man = mate;
        }
        const bool his = owner ? man != nullptr : Others(Whose() >= 0 ? Whose() : g_turn);
        static const bool tell = testenv("DS_FLAT") != nullptr;
        if (tell) dslog::Write("Flat sound: frame %u, from %X, id %d, owner %X, player %d's keys last, %s", g_tick, from, id, owner, g_turn + 1, !his ? "own" : owner ? "his, placed" : "his, not played");
        if (his && !owner) return 0;
        if (his)
            if (auto* inst = *reinterpret_cast<uint8_t**>(man + 0x2C)) {
                memcpy(place, inst + 0xF4, sizeof place);
                if (*reinterpret_cast<const int*>(inst + 0x1C8)) reinterpret_cast<void(__thiscall*)(void*, float*)>(0x4CD890)(inst, place);   // in a vehicle
                at = place, range = 0x447A0000;
            }
    }
    if (!bank || !*reinterpret_cast<const uint32_t*>(sound + 0x12E0)) return 0;
    // The game keeps one channel (9) for "the player's" shots, so they are heard when all others are busy. Online both players'
    // guns took it: whoever fired first kept it, and the other's shots went missing in a big fight. Here it is this PC's player's.
    static const bool shared = testenv("DS_OLDCHANNEL") != nullptr;
    if (from == 0x4A1D93 && !shared && Together() && g_me >= 0 && Others(Whose())) sound[0x12E8] = 0;
    const int what = reinterpret_cast<int(__thiscall*)(void*, int)>(0x560A00)(bank, id);
    if (TellSounds() && from == 0x4A1D93 && Together()) {   // tests: how full is it, and does the shot get a channel?
        const auto* channel = *reinterpret_cast<const uint8_t* const*>(sound + 0x34);
        const int pool = sound[0x38];
        int busy = 0;
        for (int i = 0; i < pool; ++i) busy += (*reinterpret_cast<const uint32_t*>(channel + (10 + i) * 0x68) & 3) != 0;
        const bool own = !(*reinterpret_cast<const uint32_t*>(channel + 9 * 0x68) & 3);
        dslog::Write("Shot: frame %u, player %d, bank sound %s, %d of %d channels busy, kept one %s -> %s", g_tick, Whose() + 1, what ? "there" : "MISSING", busy, pool, own ? "free" : "busy",
                     busy < pool || (own && sound[0x12E8]) ? "heard" : "DROPPED");
    }
    return reinterpret_cast<int(__thiscall*)(void*, int, const float*, uint32_t, uint32_t)>(0x55E300)(sound, what, at, range, owner);
}
__declspec(naked) void PlayStub() {
    __asm {
        mov dword ptr [g_regs], ebx
        mov dword ptr [g_regs + 4], esi
        mov dword ptr [g_regs + 8], edi
        mov dword ptr [g_regs + 12], ebp
        jmp Play
    }
}
__declspec(naked) void PlayFlatStub() {
    __asm {
        mov dword ptr [g_regs], ebx
        mov dword ptr [g_regs + 4], esi
        mov dword ptr [g_regs + 8], edi
        mov dword ptr [g_regs + 12], ebp
        jmp PlayFlat
    }
}
__declspec(naked) void HeartStub() {
    __asm {
        mov dword ptr [g_regs + 4], esi
        jmp Heart
    }
}
__declspec(naked) void PickedStub() {
    __asm {
        mov dword ptr [g_regs], ebx
        mov dword ptr [g_regs + 4], esi
        mov dword ptr [g_regs + 8], edi
        mov dword ptr [g_regs + 12], ebp
        jmp Picked
    }
}
int __cdecl ApiSpeaking(int id) {
    auto real = reinterpret_cast<int(__cdecl*)(int)>(kSpeaking);
    if (!Together()) return real(id);
    for (const Asked& a : g_speakers)
        if (a.id == id) return a.quiet < kQuietFrames;
    if (g_speakers.size() == 8) g_speakers.erase(g_speakers.begin());
    g_speakers.push_back({id, 0});
    return 1;
}
uint8_t WhoSpeaks() {
    uint8_t bits = 0;
    g_really = true;
    for (size_t i = 0; i < g_speakers.size(); ++i)
        if (reinterpret_cast<int(__cdecl*)(int)>(kSpeaking)(g_speakers[i].id)) bits |= 1 << i;
    g_really = false;
    return bits;
}
void HeardFrom(uint8_t talk) {
    for (size_t i = 0; i < g_speakers.size(); ++i) g_speakers[i].quiet = talk >> i & 1 ? 0 : g_speakers[i].quiet + 1;
}
void ForgetSpeakers() { g_speakers.clear(), g_said.clear(); }
// Tests: DS_POSE=<object>: who changes this soldier's pose (0x42D240: soldier, pose), with the calls that led there.
constexpr uint32_t kSetPose = 0x42D240;
void __fastcall PoseTold(uint8_t* soldier, void*, int pose) {
    static const int whose = atoi(testenv("DS_POSE"));
    if (*reinterpret_cast<const int*>(soldier + 8) - whose + 0u < 2u) {
        char line[200] = "";
        const auto* sp = static_cast<const uint32_t*>(_AddressOfReturnAddress());
        for (int i = 0, n = 0, at = 0; i < 400 && n < 9; ++i)
            if (sp[i] > 0x401000 && sp[i] < 0x5D7000 && *reinterpret_cast<const uint8_t*>(sp[i] - 5) == 0xE8) at += snprintf(line + at, sizeof line - at, " %X", sp[i]), ++n;
        dslog::Write("Pose: %d from %X to %X by%s", *reinterpret_cast<const int*>(soldier + 8), *reinterpret_cast<const int*>(soldier + 0x2674), pose, line);
    }
    reinterpret_cast<void(__thiscall*)(void*, int)>(kSetPose)(soldier, pose);
}
void InstallPoseTest() {
    if (!testenv("DS_POSE")) return;
    for (uint32_t site : {0x4137EE, 0x41722C, 0x4172F7, 0x417C08, 0x41D8E5, 0x41EDA5, 0x4234E5, 0x426323, 0x4268B6, 0x42712C, 0x42808B, 0x428094, 0x42E905, 0x4665DD, 0x485FF9, 0x48602C, 0x486077, 0x48609D})
        patch::HookCall(site, reinterpret_cast<const void*>(&PoseTold), kSetPose);
}
bool InstallSpeaking() {
    InstallPoseTest();
    static const uint8_t playing[] = {0x53, 0x8B, 0x5C, 0x24, 0x08, 0x56}, play[] = {0x56, 0x8B, 0xF1, 0x8B, 0x4C, 0x24, 0x08};
    const uint32_t old = kSpeaking;
    if (!patch::Matches(kPlaying, playing, sizeof playing) ||
        (!patch::Matches(kPlay, play, sizeof play) && *reinterpret_cast<const uint8_t*>(kPlay) != 0xE9) ||   // (0xE9: voices.cpp's counter in test builds)
        !patch::Matches(kApiSpeaking, &old, 4)) return false;
    patch::WriteJump(kPlaying, reinterpret_cast<const void*>(&Playing)), patch::WriteJump(kPlay, reinterpret_cast<const void*>(&PlayStub));
    if (!patch::Matches(kPlayFlat, play, sizeof play) || !patch::WriteJump(kPlayFlat, reinterpret_cast<const void*>(&PlayFlatStub)) ||
        !patch::HookCall(kMouseSampleSite, reinterpret_cast<const void*>(&MouseSample), kMouseSample) ||
        !patch::HookCall(kScopeSite, reinterpret_cast<const void*>(&Scope), kScope)) return false;
    for (const uint32_t site : kHeartSites)
        if (!patch::HookCall(site, reinterpret_cast<const void*>(&HeartStub), kLoop)) return false;
    if (!patch::HookCall(kPickedSite, reinterpret_cast<const void*>(&PickedStub), kShow)) return false;
    return patch::WriteValue(kApiSpeaking, reinterpret_cast<uint32_t>(&ApiSpeaking));
}

constexpr uint32_t kApiKeyDown = 0x5ED238 + 0x318;
int(__cdecl* g_apiKeyDown)(uint32_t) = nullptr;
int __cdecl ApiKeyDown(uint32_t code) {
    if (!g_running) return g_apiKeyDown(code);
    const UINT vk = MapVirtualKeyA(code & 0x80 ? 0xE000 | (code & 0x7F) : code, MAPVK_VSC_TO_VK_EX);
    return vk && features::NetKey(static_cast<int>(vk), nullptr) ? 1 : 0;
}

bool InstallButtonHook() {
    if (g_button) return true;
    static const uint8_t entry[] = {0x53, 0x55, 0x56, 0x8B, 0xF1};   // push ebx / ebp / esi; mov esi, ecx
    if (!patch::Matches(kButton, entry, sizeof entry)) {
        dslog::Write("[fail] Net: button function not recognised");
        return false;
    }
    auto* t = static_cast<uint8_t*>(VirtualAlloc(nullptr, 32, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
    memcpy(t, entry, sizeof entry);
    t[5] = 0xE9;
    const uint32_t rel = kButton + 5 - (reinterpret_cast<uint32_t>(t) + 10);
    memcpy(t + 6, &rel, 4);
    g_button = reinterpret_cast<decltype(g_button)>(t);
    patch::WriteJump(kButton, reinterpret_cast<const void*>(&Button));
    return true;
}
bool InstallButton() {
    static bool done = false;
    if (done) return true;
    if (!InstallButtonHook()) return false;
    if (!InstallSoldiers()) dslog::Write("[fail] Net: the soldiers' set-up not recognised");
    done = true;
    for (uint32_t site : kDrawSites)
        if (!patch::HookCall(site, reinterpret_cast<const void*>(&DrawOne), kDrawOne)) dslog::Write("[fail] Net: drawing call at %X not recognised", site);
    if (!InstallSpeaking()) dslog::Write("[fail] Net: speech not recognised");
    if (!InstallWheel()) dslog::Write("[fail] Net: mouse wheel not recognised");
    if (!patch::HookCall(kPickSite, reinterpret_cast<const void*>(&Pick), kPick) || !patch::HookCall(kOrderKeySite, reinterpret_cast<const void*>(&OrderKeyStub), kSoldier))
        dslog::Write("[fail] Net: soldier keys not recognised");
    if (const uint32_t one = 0x48A4C0; !patch::Matches(kApiPlayers, &one, 4) || !patch::WriteValue(kApiPlayers, reinterpret_cast<uint32_t>(&ApiPlayers)))
        dslog::Write("[fail] Net: the missions don't know that there are two players");
    g_apiKeyDown = *reinterpret_cast<decltype(g_apiKeyDown)*>(kApiKeyDown);
    patch::WriteValue(kApiKeyDown, reinterpret_cast<uint32_t>(&ApiKeyDown));
    return true;
}

bool features::InstallPadAim() { return InstallButtonHook(); }
uint32_t features::PadAim(const uint8_t* block) {
    const int player = PlayerOf(block);
    if (g_running && !g_menu) return player < 0 ? 0 : PadBits(Given(player));
    const uint32_t slot = (reinterpret_cast<uint32_t>(block) - kBlocks) / kBlockSize;
    return slot < 4 ? g_padAim[slot] : 0;
}

void features::ApplyNet() {
    if (!testenv("DS_NET") || !Open()) return;
    if (!InstallButton()) {
        g_me = -1, g_players = 0;
        return;
    }
    g_active = true;
    dslog::Write("[ok]   Net: player %d of %d", g_me + 1, g_players);
}
