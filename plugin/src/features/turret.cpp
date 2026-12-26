// One-seat turret: the driver aims and fires a vehicle's guns himself (mission scripts: game.drive_turret(id, seat, up,
// down, name, reload seconds), once per gun; Q changes between them).
//
// The game gives every weapon of a vehicle to a seat: weapon slot = seat - 1 (FUN_00442230), so the driver (seat 0) has
// none. For the vehicles a script names, while the player drives, with or without a teammate in the gun's seat
// (his own aim, trigger and shots are held back: Install) (OnFrameTurret, every frame - the game itself doesn't read the mouse while a steering key is held, 0x44B35E):
//  - the mouse no longer steers but turns the view, at once and without the game's smoothing;
//  - the mouse moves the aim (a circle on the screen, D->view), which the camera follows with a little delay (kCamera);
//  - the turret swings after the aim with weight (Swing): each vehicle's own top speed (last argument, deg/s), reached
//    and lost gradually, so it can run past a little: FUN_004414e0 (slot, {yaw, 0, pitch}, by player) sets the
//    target, clamped to the gun's limits, and the vehicle's tick FUN_00441630 places the model. It is stabilised: the
//    hull turns under it (W / S drive where the hull faces, A / D turn the hull - splitscreen.cpp). It aims at what the
//    middle of the screen shows (Trace);
//  - guns on one turret (same mount at +0x2C80: the Bradley's) add up their yaw angles in the model, so the other gun's
//    is kept at 0;
//  - FIRE pulls the gun's trigger the way the vehicle AI does (FUN_00440f60 + FUN_00441000);
//  - the camera orbits the vehicle at a fixed distance, looking along the view, closer where
//    something is in the way (KeepClear). The sight is drawn where a round fired
//    now would hit (yellow = ready to fire), so it runs to the middle of the screen as the gun catches up.
// Right click switches to the gun sight and back (D->zoom): same view, controls and gun, but seen from the turret roof with
// a narrow field of view (Projection in splitscreen.cpp asks TurretZoomFov) behind the game's own scope (DrawTurretScope).
// There the mouse turns the view itself, no faster than the turret and no further than the gun's limits, and the gun keeps
// up with it (Aim), so a round hits what the middle of the scope shows. Not the other way round: the gun has to jump up to
// 2 degrees whenever the mark passes from something near to something far, and the picture jumped with it.
// game.ignore_when_empty(id): the computer's soldiers leave that vehicle alone while nobody sits in it (Notice, Forget).
// game.tank_setting(name [, percent]): the player's own adjustments (kSettings), kept in the registry with our others.
// Angles in degrees: yaw + = right, pitch + = down (also the camera's). For player 1, and online for player 2 alike (Driver).
#include "features.h"

#include "../core/log.h"
#include "../core/patch.h"
#include "framerec.h"
#include "overlay.h"
#include "padlayout.h"

#include <windows.h>

#include <cmath>
#include <cstdint>
#include <cstring>
#include <utility>
#include <vector>

extern "C" {
#include "../../third_party/lua/lauxlib.h"
#include "../../third_party/lua/lua.h"
}

namespace {
constexpr uint32_t kBlock = 0x60F5B8, kFrontEndState = 0x617C18, kClock = 0x63C954, kPlayer = 0x40A280;
constexpr int kInGame = 0xE;
constexpr int kMax = 32;

struct Entry {
    int id, seat;
    float up, down;     // elevation limits in degrees above / below level, 0 0 = the game's
    char name[24];
    int reload;         // ms between two shots, whoever fires; 0 = the game's
    float traverse;     // turret's top speed, deg/s
    int coax;           // the seat whose gun is fired through this one's barrel, 0 = none
    float tip[3];       // where that gun's barrel ends, in this gun's model; 0 0 0 = at this one's muzzle
    int lender[2];      // vehicles that seat's gun is copied from, for one that has none like it; 0 = its own
};
Entry g_entries[kMax] = {};
int g_count = 0;
struct Named {                                                             // the vehicles that get a bar on the screen (game.vehicle_hud)
    int id;
    char name[24];
} g_named[kMax] = {};
int g_namedCount = 0;
struct Vec {
    float x, y, z;
};
struct View {
    uint8_t* vehicle = nullptr;
    float yaw = 0.0f, pitch = 0.0f;                                         // world, degrees
    uint32_t time = 0;                                                      // g_frame of the last aim
    float back = 1.0f;                                                      // camera's distance, 1 = all the way
    float camYaw = 0.0f, camPitch = 0.0f;                                   // where the camera looks (outside view)
};
struct Axis {                                                               // one axis of the gun
    float angle = 0.0f, speed = 0.0f;                                       // degrees in the hull's axes, deg/s
};
constexpr float kFar = 25000.0f;

// Everything about one player at the wheel. Online there are up to four, and every PC works out all of them alike: from what was sent of
// the mouse and keys, and counting frames (g_frame), never this PC's clock. The part for the screen is each PC's own.
constexpr int kPlayers = 4;
constexpr uint32_t kBlockSize = 0x478;
struct Driver {
    int pick = 0;               // which of the vehicle's guns (Q)
    View view;
    Axis yaw, pitch;
    bool zoom = false;          // looking through the gun sight
    Vec aimed{}, point{};       // from the gun to the point it is to hit; that point
    float leadYaw = 0.0f, leadPitch = 0.0f;   // sight: what the mouse has asked for and the view has yet to turn
    float range = kFar;         // cm to what the middle of the screen shows
    bool swapKey = false, swapPad = false, zoomKey = false, zoomPad = false;   // held a frame ago
    uint8_t* hull = nullptr;    // HullTurn: as it was a frame ago
    float hullYaw = 0.0f;
    uint32_t hullTime = 0;
    // The guns he works from the driver's seat, while he does (refreshed every frame): a teammate in the gunner's seat keeps
    // running his own AI, so SetTarget, Shoot and Pull let only our own calls through for them.
    uint8_t* held = nullptr;
    uint32_t heldTime = 0;
    // the screen
    DWORD seen = 0;             // last time the camera sat behind a gun
    bool ready = false, gunShown = false;
    float aimX = 0.0f, aimY = 0.0f;   // the aim, likewise
    float gunX = 0.0f, gunY = 0.0f;   // where a round would hit on the screen, from the middle, in half screen heights
    float fov = 70.0f;                // vertical, degrees
    char label[48] = {};              // the gun's name, when there are several
    uint8_t* told = nullptr;          // log
    float loaded = -1.0f;             // how far the gun is reloaded, 0-1; -1 = one that needs no bar
} g_drivers[kPlayers];
Driver* D = g_drivers;          // the one being worked on (For)
uint32_t g_frame = 1;           // frames the game has run

int Players() { return features::NetPlayers() >= 2 ? features::NetPlayers() : 1; }
int Mine() { return Players() >= 2 ? features::NetPlayer() : 0; }   // this PC's player
int Whose(const uint8_t* block) {                                             // -1 = nobody's we know
    const uint32_t at = reinterpret_cast<uint32_t>(block) - 0x60F5B8;
    return at % kBlockSize == 0 && at / kBlockSize < static_cast<uint32_t>(Players()) ? static_cast<int>(at / kBlockSize) : -1;
}
uint8_t* BlockOf(int player) { return reinterpret_cast<uint8_t*>(0x60F5B8 + player * kBlockSize); }
struct For {
    Driver* before = D;
    explicit For(int player) { D = &g_drivers[player]; }
    ~For() { D = before; }
    For(const For&) = delete;
};

template <class T>
T& At(void* base, uint32_t offset) {
    return *reinterpret_cast<T*>(static_cast<uint8_t*>(base) + offset);
}

struct Gun {
    uint8_t* vehicle = nullptr;
    uint8_t* weapon = nullptr;   // the one that is aimed
    uint8_t* fire = nullptr;     // and the one that shoots: a copy with a coaxial gun
    int slot = 0;
    int entry = 0, choices = 0;
};

// A coaxial gun is a copy of a machine gun (the vehicle's own on the roof, or that of a lender for a vehicle without one):
// a weapon object is 0xA4 bytes of its own state (rounds +0x54, last shot +0x58, trigger +0x64 / +0x68), and a shot asks it
// only for its type, load, time and sound; place and direction come from the vehicle it is fired for. The game knows
// nothing of the copy, so the gun it was made from stays with whoever sits behind it, and the two fire side by side.
struct Copy {
    alignas(8) uint8_t gun[0xA4];
    uint8_t* from;              // null = to be made anew (a level's start)
} g_copies[kMax] = {};
constexpr int kRounds = 200;    // always at least this many in it: it never runs dry

// The gun an entry shoots with, null = none.
uint8_t* FiredGun(int entry, uint8_t* vehicle) {
    const Entry& e = g_entries[entry];
    auto gunOf = [](uint8_t* v, int seat) -> uint8_t* {
        auto** weapons = At<uint8_t**>(v, 0x260C);
        return weapons && seat - 1 < At<uint8_t>(At<uint8_t*>(v, 0x24), 0x86) ? weapons[seat - 1] : nullptr;
    };
    if (!e.coax) return gunOf(vehicle, e.seat);
    uint8_t* from = e.lender[0] ? nullptr : gunOf(vehicle, e.coax);
    auto* objects = *reinterpret_cast<uint8_t**>(0x63C9A0);
    for (int id : e.lender) {   // (parked, in use or wrecked: only its type is needed)
        auto* v = objects && id && !from ? At<uint8_t**>(objects, 0x30)[id] : nullptr;
        if (v && v != vehicle && At<uint32_t>(v, 0) == 0x5D8A58 && At<int>(v, 8) == id) from = gunOf(v, e.coax);
    }
    if (!from) return nullptr;
    Copy& c = g_copies[entry];
    if (c.from != from) {
        memcpy(c.gun, from, sizeof c.gun);
        At<uint32_t>(c.gun, 0x58) = 1;                                      // not fired yet
        At<int>(c.gun, 0x64) = At<int>(c.gun, 0x68) = 0;
        c.from = from;
        dslog::Write("Turret: vehicle %d has a coaxial gun of its own", e.id);
    }
    At<void*>(c.gun, 0x2C) = At<void*>(from, 0x2C);
    if (At<int>(c.gun, 0x54) < kRounds) At<int>(c.gun, 0x54) = kRounds;
    return c.gun;
}

// The gun the block's player may work from the driver's seat.
bool MouseAim(int player);
bool Find(uint8_t* block, Gun& gun) {
    const int whose = Whose(block);
    if (whose >= 0 && !MouseAim(whose)) return false;                       // he wants the game's own controls
    if (!g_count || whose < 0 || features::CoopPlayers() >= 2) return false;
    __try {
        auto* soldier = At<uint8_t*>(block, 0x310);
        if (!soldier) return false;
        auto* vehicle = At<uint8_t*>(soldier, 0x267C);
        if (!vehicle) return false;
        const int id = At<int>(vehicle, 8);
        if (At<float>(vehicle, 0x54) <= 0.0f) return false;                 // destroyed
        auto** seats = At<uint8_t**>(vehicle, 0x2608);
        auto** weapons = At<uint8_t**>(vehicle, 0x260C);
        if (!seats || !weapons || seats[0] != soldier) return false;        // not driving
        const int guns = At<uint8_t>(At<uint8_t*>(vehicle, 0x24), 0x86);
        int usable[kMax], n = 0;
        for (int i = 0; i < g_count; ++i) {
            const int seat = g_entries[i].seat;
            if (g_entries[i].id == id && seat - 1 < guns && weapons[seat - 1] && FiredGun(i, vehicle))
                usable[n++] = i;
        }
        if (!n) return false;                                               // not named
        gun.entry = usable[g_drivers[whose].pick % n];
        gun.choices = n;
        gun.slot = g_entries[gun.entry].seat - 1;
        gun.vehicle = vehicle;
        gun.weapon = weapons[gun.slot];
        gun.fire = FiredGun(gun.entry, vehicle);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

float Wrap(float a) {   // -180 .. 180
    a = std::fmod(a + 180.0f, 360.0f);
    return a < 0 ? a + 180.0f : a - 180.0f;
}
float Clamp(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }

float FrameSeconds() {
    const float dt = reinterpret_cast<float(__thiscall*)(void*)>(0x4BA480)(*reinterpret_cast<void**>(kClock));
    return Clamp(dt, 0.0f, 0.1f);
}

constexpr float kDeg = 57.2957795f;
constexpr float kTraverse = 30.0f;                                          // turret's top speed if none is given, deg/s
constexpr float kGather = 1.5f;                                             // of its top speed gained per second
constexpr float kCamera = 10.0f, kLeadYaw = 16.0f, kLeadPitch = 9.0f;       // camera after the aim: 1/s; most degrees behind
constexpr float kScopeEase = 22.0f, kScopeLead = 1.5f;                      // sight after the mouse: 1/s; most degrees behind
constexpr float kBack = 850.0f, kPivot = 300.0f, kLift = 120.0f;            // camera: cm behind / above the vehicle
constexpr float kGunHeight = 190.0f;
constexpr float kDownLimit = 25.0f;
constexpr float kRoom = 60.0f, kNearest = 0.12f, kReturn = 1.2f;             // camera: cm kept free around it, closest (of
                                                                            // the full way back), way back out per second
constexpr uint32_t kShots = 0x1C00, kSolid = 0x1C88;                        // collision: shots; the game's camera (0x4292E1)
constexpr uint32_t kSmoother = 0x754BEC;
constexpr float kZoomFov = 24.0f, kSightHeight = 320.0f, kSightAhead = 150.0f;   // gun sight: vertical field of view, place

// Percent of what the constants above say; changed while playing from the trainer menu.
enum Setting { kTurretSpeed, kTurretWeight, kAimSpeed, kCameraFollow, kCameraDistance, kScopeZoom, kStickSpeed, kMouseAim, kSettingCount };
static_assert(kSettingCount == features::kTankSettings);
struct {
    const char *name, *value;   // for scripts, in the registry
    int lo, hi, start;
} g_settings[kSettingCount] = {{"turret_speed", "TankTurretSpeed", 25, 400, 165},     {"turret_weight", "TankTurretWeight", 25, 400, 100},
                               {"aim_speed", "TankAimSpeed", 10, 400, 40},           {"camera_follow", "TankCameraFollow", 25, 400, 100},
                               {"camera_distance", "TankCameraDistance", 60, 200, 100}, {"scope_zoom", "TankScopeZoom", 50, 400, 100},
                               {"stick_speed", "TankStickSpeed", 10, 400, 100},      {"mouse_aim", "TankMouseAim", 0, 1, 1}};   // the last: 0 = the game's own tank controls
constexpr char kSettingsKey[] = "SOFTWARE\\Pivotal Games\\Conflict Desert Storm\\Enhancements";

int g_percent[kPlayers][kSettingCount];   // online each player's own (netsame.cpp), else the first
float Part(Setting s) { return g_percent[D - g_drivers][s] / 100.0f; }
bool MouseAim(int player) { return g_percent[player][kMouseAim] != 0; }
float Back() { return kBack * Part(kCameraDistance); }
float ZoomFov() { return 2.0f * kDeg * std::atan(std::tan(kZoomFov * 0.5f / kDeg) / Part(kScopeZoom)); }

void LoadSettings() {
    static bool done = false;
    if (done) return;
    done = true;
    for (int i = 0; i < kSettingCount; ++i) {
        const auto& s = g_settings[i];
        for (auto& percent : g_percent) percent[i] = s.start;
        DWORD v = 0, size = sizeof v;
        if (RegGetValueA(HKEY_LOCAL_MACHINE, kSettingsKey, s.value, RRF_RT_REG_DWORD, nullptr, &v, &size) == ERROR_SUCCESS &&
            v >= static_cast<DWORD>(s.lo) && v <= static_cast<DWORD>(s.hi))
            g_percent[0][i] = static_cast<int>(v);
    }
    if (const char* t = testenv("DS_TANK"); t && *t) (atoi(t) < 0 ? g_percent[0][kMouseAim] : g_percent[0][kTurretSpeed]) = std::max(0, atoi(t));   // tests; -1: mouse aim off
}

float Dot(const Vec& a, const Vec& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }


Vec Direction(float yaw, float pitch) {
    const float y = yaw / kDeg, p = pitch / kDeg;
    return {std::sin(y) * std::cos(p), -std::sin(p), std::cos(y) * std::cos(p)};
}

Vec Position(uint8_t* vehicle) {
    auto* inst = At<uint8_t*>(vehicle, 0x2C);
    Vec at = At<Vec>(inst, 0xF4);
    if (At<int>(inst, 0x1C8)) reinterpret_cast<void(__thiscall*)(void*, Vec*)>(0x4CD890)(inst, &at);
    return at;
}

// A direction of the vehicle's own in the world (the model's matrix, as at 0x439C45).
Vec HullAxis(uint8_t* vehicle, const Vec& axis) {
    Vec out = axis;
    reinterpret_cast<void(__thiscall*)(void*, const Vec*, Vec*)>(0x5405A0)(At<uint8_t*>(vehicle, 0x2C) + 0x10C, &axis, &out);
    const float size = std::sqrt(Dot(out, out));
    return size > 0.001f ? Vec{out.x / size, out.y / size, out.z / size} : axis;
}

Vec GunRotation(const Gun& gun) {
    Vec rot{};
    reinterpret_cast<void(__thiscall*)(void*, Vec*, int)>(0x442760)(gun.vehicle, &rot, gun.slot);
    return rot;
}

float YawOf(const Vec& v) { return std::atan2(v.x, v.z) * kDeg; }
float PitchOf(const Vec& v) { return -std::atan2(v.y, std::sqrt(v.x * v.x + v.z * v.z)) * kDeg; }

// A point of a vehicle gun's model in the world, found as the game finds its muzzle (FUN_004410d0).
bool OnGun(uint8_t* vehicle, uint8_t* weapon, const float* local, Vec* out) {
    void* model = At<void*>(vehicle, 0x2C);
    const int part = reinterpret_cast<int(__thiscall*)(void*, uint32_t)>(0x502C30)(model, At<uint32_t>(At<uint8_t*>(weapon, 0x24), 0x94));
    void* matrix = part < 0 ? nullptr : reinterpret_cast<void*(__thiscall*)(void*, int)>(0x502CA0)(model, part);
    if (!matrix) return false;
    reinterpret_cast<void(__thiscall*)(void*, const float*, Vec*)>(0x540470)(matrix, local, out);
    return true;
}
bool HasTip(const Entry& e) { return e.coax && (e.tip[0] || e.tip[1] || e.tip[2]); }

Vec Muzzle(const Gun& gun, const Vec& at) {
    Vec muzzle{at.x, at.y + kGunHeight, at.z};
    const Entry& e = g_entries[gun.entry];
    if (HasTip(e) && OnGun(gun.vehicle, gun.weapon, e.tip, &muzzle)) return muzzle;
    reinterpret_cast<int(__thiscall*)(void*, void*, Vec*)>(0x4A2830)(gun.weapon, gun.vehicle, &muzzle);
    return muzzle;
}

Vec Pivot(const Vec& at) { return {at.x, at.y + kPivot + kLift, at.z}; }

// The camera's place, `back` (0-1) of the way from above the vehicle to its full distance.
Vec Eye(const Vec& at, const Vec& look, float back) {
    const Vec from = Pivot(at);
    Vec eye{from.x - look.x * Back(), from.y - look.y * Back(), from.z - look.z * Back()};
    if (eye.y < at.y + 150.0f) eye.y = at.y + 150.0f;
    return {from.x + (eye.x - from.x) * back, from.y + (eye.y - from.y) * back, from.z + (eye.z - from.z) * back};
}

// Is this model the vehicle's own, or hung on it (parents at +0xBC, 0x4CCF80)?
bool Own(uint8_t* vehicle, uint8_t* model) {
    const auto* own = At<uint8_t*>(vehicle, 0x2C);
    __try {
        for (int i = 0; model && i < 16; ++i, model = At<uint8_t*>(model, 0xBC))
            if (model == own) return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
    return false;
}

// Where a line from `from` along `dir` first hits something, at most `length` away. The collision query shots in flight
// use (0x4F3EB3): FUN_004dbe10 thiscall [0x63C948] (zone, from, to, flags, hit point, hit, zone out), 0 = hit; the zone
// `from` is in comes from FUN_004a27c0 (vehicle, point), as for a shot (0x4A2AC5).
// The vehicle itself doesn't count (the hit's model is at +0x88 of the result, 0x4DBEAA).
float Reach(uint8_t* vehicle, const Vec& from, const Vec& dir, float length, uint32_t flags) {
    void* world = *reinterpret_cast<void**>(0x63C948);
    if (!world) return length;
    float skip = 0.0f;
    for (int tries = 0; tries < 4 && skip < length; ++tries) {
        Vec start{from.x + dir.x * skip, from.y + dir.y * skip, from.z + dir.z * skip};
        Vec end{from.x + dir.x * length, from.y + dir.y * length, from.z + dir.z * length}, hit = end;
        uint8_t* what = nullptr;
        void* zone = reinterpret_cast<void*(__cdecl*)(void*, Vec*)>(0x4A27C0)(vehicle, &start);
        if (reinterpret_cast<int(__thiscall*)(void*, void*, Vec*, Vec*, uint32_t, Vec*, void*, void*)>(0x4DBE10)(
                world, zone, &start, &end, flags, &hit, &what, nullptr))
            return length;
        const float along = Dot({hit.x - from.x, hit.y - from.y, hit.z - from.z}, dir);   // on the line, whatever came back
        if (!(along >= skip - 1.0f && along <= length)) return length;
        if (!what || !Own(vehicle, At<uint8_t*>(what, 0x88))) return along;
        skip = (along > skip ? along : skip) + 20.0f;
    }
    return length;
}

Vec Trace(uint8_t* vehicle, const Vec& from, const Vec& dir, float length) {
    const float along = Reach(vehicle, from, dir, length, kShots);
    return {from.x + dir.x * along, from.y + dir.y * along, from.z + dir.z * along};
}

// Keeps the camera out of hills, walls and buildings (inside the ground the level's one-sided surfaces vanish): the
// line from above the vehicle to the camera and four around it, kRoom apart, must be free. In at once, out slowly.
void KeepClear(uint8_t* vehicle, const Vec& at, const Vec& look, float yaw, float dt) {
    const Vec from = Pivot(at), full = Eye(at, look, 1.0f);
    const float y = yaw / kDeg;
    const Vec right{std::cos(y) * kRoom, 0.0f, -std::sin(y) * kRoom};
    const Vec around[5] = {{0, 0, 0}, right, {-right.x, 0, -right.z}, {0, kRoom, 0}, {0, -kRoom, 0}};
    float free = 1.0f;
    for (const Vec& a : around) {
        Vec dir{full.x + a.x - from.x, full.y + a.y - from.y, full.z + a.z - from.z};
        const float length = std::sqrt(Dot(dir, dir));
        if (!(length > 1.0f)) continue;
        dir = {dir.x / length, dir.y / length, dir.z / length};
        const float reach = Reach(vehicle, from, dir, length + kRoom, kSolid);
        if (reach < length + kRoom) free = std::fmin(free, (reach - kRoom) / length);
    }
    free = Clamp(free, kNearest, 1.0f);
    D->view.back = free < D->view.back ? free : std::fmin(free, D->view.back + kReturn * dt);
}

// The gun sight's place: above the turret, a little ahead so that nothing on the roof is in the way.
Vec Sight(uint8_t* vehicle, const Vec& at, const Vec& look) {
    const Vec up = HullAxis(vehicle, {0, 1, 0});
    const Vec from{at.x + up.x * kSightHeight, at.y + up.y * kSightHeight, at.z + up.z * kSightHeight};
    const float ahead = Clamp(Reach(vehicle, from, look, kSightAhead + kRoom, kSolid) - kRoom, 0.0f, kSightAhead);
    return {from.x + look.x * ahead, from.y + look.y * ahead, from.z + look.z * ahead};
}

// How far the hull has turned (degrees, + = right) since the last frame.
float HullTurn(uint8_t* vehicle, const Vec& ahead) {
    const float yaw = std::atan2(ahead.x, ahead.z) * kDeg;
    const float turn = D->hull == vehicle && g_frame - D->hullTime < 30 ? Wrap(yaw - D->hullYaw) : 0.0f;
    D->hull = vehicle, D->hullYaw = yaw, D->hullTime = g_frame;
    return std::isfinite(turn) && std::fabs(turn) < 20.0f ? turn : 0.0f;
}

// The level is drawn outwards from one zone (map section, [0x63C948]+0x1A54, set by FUN_004dde30) through the portals
// between them. The game takes its own camera's, which wanders off from ours: whole sections and the tank vanished. Ours
// is the zone the camera is in, followed from the vehicle's (+0x1C) through the portals on the way (FUN_004dd540: the
// zone behind the first portal the line crosses, 0 = none; portals count in one direction only).
void DrawFrom(uint8_t* vehicle, const Vec& at, const Vec& eye) {
    void* world = *reinterpret_cast<void**>(0x63C948);
    void* zone = At<void*>(vehicle, 0x1C);
    if (!world || !zone) return;
    Vec start{at.x, at.y + kGunHeight, at.z}, end = eye;
    for (int i = 0; i < 4; ++i) {
        void* next = reinterpret_cast<void*(__thiscall*)(void*, void*, Vec*, Vec*)>(0x4DD540)(world, zone, &start, &end);
        if (!next || next == zone) break;
        zone = next;
    }
    reinterpret_cast<void(__thiscall*)(void*, void*)>(0x4DDE30)(world, zone);
}

// Degrees of view for this frame's mouse movement, at the game's own sensitivity (gunner, 0x44F8DC: 3 x rate /
// sensitivity x 130 deg/s) but from the newest sample of the smoother alone: it averages over several frames
// (FUN_00538080: samples +0 {dx, dy, time}, factor +4, count +0x10, newest +0x18).
void MouseDegrees(uint8_t* block, uint8_t* smoother, float dt, float& turn, float& tilt) {
    static int lastSample = -1;
    static float perTime = 0.0f;                                            // seconds per unit of the sample's time
    turn = tilt = 0.0f;
    const auto* samples = At<const Vec*>(smoother, 0);
    const int newest = At<int>(smoother, 0x18), count = At<int>(smoother, 0x10);
    if (!samples || newest < 0 || newest >= count) return;
    const bool fresh = count == 1 || newest != lastSample;
    lastSample = newest;
    const Vec m = samples[newest];
    if (!fresh || !(m.z > 0.0f) || dt <= 0.0f) return;
    perTime = perTime > 0.0f ? perTime + (dt / m.z - perTime) * 0.05f : dt / m.z;
    const float gain = Part(kAimSpeed) * 3.0f * 130.0f * At<float>(smoother, 4) * perTime;
    const float sx = At<float>(block, 0x43C), sy = At<float>(block, 0x440);
    if (sx != 0.0f) turn = Clamp(m.x / sx * gain, -60.0f, 60.0f);
    if (sy != 0.0f) tilt = Clamp(m.y / sy * gain * 0.7f, -30.0f, 30.0f);
    if (At<int>(block, 0x444)) tilt = -tilt;                                // inverted mouse
}

// The same for the pad's looking stick: finer near the middle, slower through the sight.
void AddStick(uint8_t* block, float dt, float& turn, float& tilt) {
    auto axis = [&](int action) {
        const float v = Clamp(reinterpret_cast<float(__thiscall*)(void*, int, int)>(0x450920)(block, action, 0x50), -2.0f, 2.0f);
        return v * std::fabs(v);
    };
    const float most = (D->zoom ? 30.0f : 130.0f) * Part(kStickSpeed) * dt;
    turn += axis(0x15) * most;                                              // HEAD_YAW / HEAD_PITCH: the whole axes
    tilt += axis(0x16) * most * (At<int>(block, 0x3B8) ? -0.6f : 0.6f);
}

bool Ready(uint8_t* weapon) {
    return reinterpret_cast<int(__thiscall*)(void*, int)>(At<uint32_t*>(weapon, 0)[0x34 / 4])(weapon, 0) != 0;
}

// Turns an axis towards `target`: speeds up by at most `gather` deg/s each second and brakes in time to stop there.
void Swing(Axis& axis, float target, float top, float gather, float dt) {
    if (dt <= 0.0f) return;
    const float left = Wrap(target - axis.angle), size = std::fabs(left);
    float want = std::fmin(std::fmin(top, std::sqrt(1.6f * gather * size)), size / dt);
    if (left < 0) want = -want;
    axis.speed += Clamp(want - axis.speed, -gather * dt, gather * dt);
    if (size < 0.03f && std::fabs(axis.speed) <= gather * dt * 2.0f) {      // there
        axis = {target, 0.0f};
        return;
    }
    axis.angle = Wrap(axis.angle + axis.speed * dt);
}

void Aim(uint8_t* block, uint8_t* smoother, const Gun& gun) {
    const float dt = FrameSeconds();
    const uint32_t now = g_frame;
    const Entry& entry = g_entries[gun.entry];
    if (entry.up > 0.0f) {                                                  // limits: up / down of slot 0, then 1
        auto* stats = At<uint8_t*>(At<uint8_t*>(gun.vehicle, 0x24), 0x80);
        if (gun.slot < 2) {
            At<int16_t>(stats, 0x54 + gun.slot * 4) = static_cast<int16_t>(entry.up);
            At<int16_t>(stats, 0x56 + gun.slot * 4) = static_cast<int16_t>(-entry.down);
        }
    }
    const float upLimit = -Clamp(entry.up + 5.0f, 30.0f, 80.0f);
    if (D->view.vehicle != gun.vehicle || now - D->view.time > 60) {        // just got in: look where the gun points
        const Vec rot = GunRotation(gun);
        D->view.vehicle = gun.vehicle, D->view.yaw = Wrap(rot.y), D->view.pitch = Clamp(Wrap(rot.x), upLimit, kDownLimit);
        D->view.camYaw = D->view.yaw, D->view.camPitch = D->view.pitch;
        D->view.back = 1.0f;
        D->yaw = D->pitch = {};
        D->zoom = false;
        D->leadYaw = D->leadPitch = 0.0f;
    }
    D->view.time = now;
    float turn, tilt;
    if (!features::NetTurret(block, turn, tilt)) MouseDegrees(block, smoother, dt, turn, tilt), AddStick(block, dt, turn, tilt);
    const float speed = Part(kTurretSpeed), top = entry.traverse * speed;
    if (D->zoom) {
        // The sight turns with the mouse itself, not with the gun: no weight, both axes eased together and held to the
        // turret's speed along the way they go, so that a circle stays a circle. The gun keeps up with it (below).
        const float slower = std::tan(ZoomFov() * 0.5f / kDeg) / std::tan(35.0f / kDeg);   // as fast on the screen as without
        const float before = std::sqrt(D->leadYaw * D->leadYaw + D->leadPitch * D->leadPitch);
        D->leadYaw += turn * slower, D->leadPitch += tilt * slower;
        const float lead = std::sqrt(D->leadYaw * D->leadYaw + D->leadPitch * D->leadPitch), most = std::fmax(kScopeLead, before);
        if (lead > most) D->leadYaw *= most / lead, D->leadPitch *= most / lead;
        float part = 1.0f - std::exp(-kScopeEase * dt);
        const float step = std::fmin(lead, most) * part;
        if (step > top * dt) part *= top * dt / step;
        turn = D->leadYaw * part, tilt = D->leadPitch * part;
        D->leadYaw -= turn, D->leadPitch -= tilt;
    }
    D->view.yaw = Wrap(D->view.yaw + turn);
#ifndef DS_DIST
    static const bool aimed = features::ProbeTest() && testenv("DS_AIMAT");    // tests: at the nearest other vehicle that is whole
    if (aimed) {
        auto* objects = *reinterpret_cast<uint8_t**>(0x63C9A0);
        const Vec me = Position(gun.vehicle);
        float best = 5000.0f * 5000.0f;
        for (int i = 0; objects && i < g_namedCount; ++i) {
            auto* v = At<uint8_t**>(objects, 0x30)[g_named[i].id];
            if (!v || v == gun.vehicle || At<float>(v, 0x54) <= 0.0f) continue;
            const Vec to = Position(v), d{to.x - me.x, to.y + 100.0f - me.y - kGunHeight, to.z - me.z};
            if (Dot(d, d) < best) best = Dot(d, d), D->view.yaw = YawOf(d), D->view.pitch = PitchOf(d);
        }
    }
#endif
    // (the sight may be further down than the outside view goes, on a slope: the gun's own limits hold it)
    D->view.pitch = Clamp(D->view.pitch + tilt, D->zoom ? -85.0f : upLimit, D->zoom ? 85.0f : kDownLimit);
    const float ease = 1.0f - std::exp(-kCamera * Part(kCameraFollow) * dt);
    D->view.camYaw = Wrap(D->view.yaw - Clamp(Wrap(D->view.yaw - D->view.camYaw) * (1.0f - ease), -kLeadYaw, kLeadYaw));
    D->view.camPitch = D->view.pitch - Clamp((D->view.pitch - D->view.camPitch) * (1.0f - ease), -kLeadPitch, kLeadPitch);

    // current angles at +0x2A70 / +0x2A84, targets at +0x29F8 / +0x2A0C, 0x18 per slot
    const uint32_t o = gun.slot * 0x18u;
    float &yaw = At<float>(gun.vehicle, 0x2A70 + o), &pitch = At<float>(gun.vehicle, 0x2A84 + o);
    if (gun.slot < 2) {                                                     // the other gun on the same turret: at 0
        const int other = 1 - gun.slot;
        const uint32_t mount = At<uint32_t>(gun.vehicle, 0x2C80 + gun.slot * 4);
        if (mount && mount == At<uint32_t>(gun.vehicle, 0x2C80 + other * 4)) {
            float& otherYaw = At<float>(gun.vehicle, 0x2A70 + other * 0x18u);
            if (std::fabs(otherYaw) > 0.06f) {
                yaw = Wrap(yaw + otherYaw);
                D->yaw.angle = yaw;
                otherYaw = 0.05f;                                           // not 0: the tick skips a gun on its target
            }
            At<float>(gun.vehicle, 0x29F8 + other * 0x18u) = 0.0f;
        }
    }

    // the point under the aim, seen from the gun, in the hull's own axes
    const Vec at = Position(gun.vehicle);
    const Vec ahead = HullAxis(gun.vehicle, {0, 0, 1}), up = HullAxis(gun.vehicle, {0, 1, 0}),
              right = HullAxis(gun.vehicle, {1, 0, 0});
    float &toYaw = At<float>(gun.vehicle, 0x29F8 + o), &toPitch = At<float>(gun.vehicle, 0x2A0C + o);
    const auto target = [&](const Vec& d, float (&want)[3]) {               // that way, as far as the gun's limits let it
        const float f = Dot(d, ahead), r = Dot(d, right), u = Dot(d, up);
        want[0] = std::atan2(r, f) * kDeg, want[1] = 0.0f, want[2] = -std::atan2(u, std::sqrt(f * f + r * r)) * kDeg;
        if (!std::isfinite(want[0]) || !std::isfinite(want[2])) return false;
        reinterpret_cast<void(__thiscall*)(void*, int, float*, int)>(0x4414E0)(gun.vehicle, gun.slot, want, 0);
        return true;
    };
    float want[3];
    if (D->zoom && target(Direction(D->view.yaw, D->view.pitch), want) &&      // past the gun's limits: the sight stops there too
        (std::fabs(Wrap(toYaw - want[0])) > 0.05f || std::fabs(Wrap(toPitch - want[2])) > 0.05f)) {
        const Vec d = Direction(toYaw, Wrap(toPitch));                      // in the hull's axes: right, up, ahead
        const Vec world{right.x * d.x + up.x * d.y + ahead.x * d.z, right.y * d.x + up.y * d.y + ahead.y * d.z,
                        right.z * d.x + up.z * d.y + ahead.z * d.z};
        D->view.yaw = Wrap(YawOf(world)), D->view.pitch = PitchOf(world);
        D->leadPitch = 0.0f;
    }
    const Vec look = Direction(D->view.yaw, D->view.pitch);
    const Vec ahead3 = Direction(D->view.camYaw, D->view.camPitch);
    KeepClear(gun.vehicle, at, ahead3, D->view.camYaw, dt);
    const Vec eye = D->zoom ? Sight(gun.vehicle, at, look) : Eye(at, ahead3, D->view.back);
    const float skip = D->zoom ? 0.0f : Back() * D->view.back + 300.0f;        // from just past the vehicle on
    const Vec point = Trace(gun.vehicle, {eye.x + look.x * skip, eye.y + look.y * skip, eye.z + look.z * skip}, look, kFar);
    Vec to{point.x - at.x, point.y - at.y - kGunHeight, point.z - at.z};
    D->range = std::sqrt(Dot(to, to));
    if (D->zoom && D->range > 1500.0f) {                                      // exactly: from the muzzle, wherever it sits
        const Vec muzzle = Muzzle(gun, at);
        to = {point.x - muzzle.x, point.y - muzzle.y, point.z - muzzle.z};
    }
    D->aimed = to, D->point = point;
    if (std::fabs(Wrap(yaw - D->yaw.angle)) > 1.0f) D->yaw = {yaw, 0.0f};     // moved by someone else, or just got in
    if (std::fabs(Wrap(pitch - D->pitch.angle)) > 1.0f) D->pitch = {pitch, 0.0f};
    D->yaw.angle = Wrap(D->yaw.angle - HullTurn(gun.vehicle, ahead));         // stabilised
    if (!target(to, want)) return;
    // The game's tick moves a manned gun at once and lets an unmanned one creep: it only ever gets the last bit to do, which
    // also makes it place the model (it skips a gun that is on its target).
    if (D->zoom) {                                                           // on the sight's mark: only near and far things
        const float most = (top * 3.0f + 30.0f) * dt;                       // change what is left to do
        D->yaw = {Wrap(D->yaw.angle + Clamp(Wrap(toYaw - D->yaw.angle), -most, most)), 0.0f};
        D->pitch = {Wrap(D->pitch.angle + Clamp(Wrap(toPitch - D->pitch.angle), -most, most)), 0.0f};
    } else {
        const float lift = Clamp(entry.traverse * 0.5f, 10.0f, 25.0f) * speed, light = 1.0f / Part(kTurretWeight);
        Swing(D->yaw, toYaw, top, top * kGather * light, dt);
        Swing(D->pitch, toPitch, lift, lift * 2.0f * light, dt);
    }
    toYaw = D->yaw.angle, yaw = Wrap(D->yaw.angle - 0.02f);
    toPitch = D->pitch.angle, pitch = Wrap(D->pitch.angle - 0.02f);
}

void Release(uint8_t* weapon) { reinterpret_cast<void(__thiscall*)(void*, int)>(0x4A4A30)(weapon, 0); }

// Q or the pad's switch-target button: the vehicle's next gun (not with Alt, where Q turns the order arrow).
void Swap(Gun& gun, uint8_t* block) {
    const HWND wnd = *reinterpret_cast<HWND*>(0x606A60);
    const bool down = features::NetPlayers() ? features::NetKey('Q', block) && !features::NetKey(VK_MENU, block)
                                             : wnd && GetForegroundWindow() == wnd && (GetAsyncKeyState('Q') & 0x8000) && !(GetAsyncKeyState(VK_MENU) & 0x8000);
    const bool pad = features::PadAim(block) & features::kPadSwitch;
    const bool pressed = (down && !D->swapKey) || (pad && !D->swapPad);
    D->swapKey = down, D->swapPad = pad;
    if (!pressed || gun.choices < 2) return;
    Release(gun.fire);
    D->pick = (D->pick + 1) % gun.choices;
    Find(block, gun);
}

// Right click: gun sight on / off. The pad's aim button: the same, or while it is held (padaim.cpp).
void Zoom(const Gun& gun, uint8_t* block) {
    const HWND wnd = *reinterpret_cast<HWND*>(0x606A60);
    const bool down = features::NetPlayers() ? features::NetKey(VK_RBUTTON, block)
                                             : wnd && GetForegroundWindow() == wnd && (GetAsyncKeyState(VK_RBUTTON) & 0x8000);
    const uint32_t bits = features::PadAim(block);
    const bool pad = bits & features::kPadAim;
    const bool flip = pad != D->zoomPad && (bits & features::kPadAimHold ? D->zoom != pad : pad);
    D->zoomPad = pad;
    if ((down && !D->zoomKey) || flip) {
        D->zoom = !D->zoom;
        D->leadYaw = D->leadPitch = 0.0f;
        if (D->zoom && Dot(D->aimed, D->aimed) > 1.0f) {                       // starts where the gun points, goes on to the circle
            const Vec at = Position(gun.vehicle), rot = GunRotation(gun), up = HullAxis(gun.vehicle, {0, 1, 0});
            const Vec to{D->point.x - at.x - up.x * kSightHeight, D->point.y - at.y - up.y * kSightHeight,
                         D->point.z - at.z - up.z * kSightHeight};
            D->leadYaw = Wrap(YawOf(D->aimed) - rot.y), D->leadPitch = Wrap(PitchOf(D->aimed) - rot.x);
            D->view.yaw = Wrap(YawOf(to) - D->leadYaw), D->view.pitch = PitchOf(to) - D->leadPitch;
        }
        if (!D->zoom) D->view.camYaw = D->view.yaw, D->view.camPitch = D->view.pitch;
    }
    D->zoomKey = down;
}

// A vehicle's shot (FUN_004a28c0) asks which of the vehicle's guns it comes from, for the direction (0x4A294C), and where
// that one's muzzle is (0x4A29EB). A coaxial gun's shot gets the answers of the gun it sits beside, or its own barrel's end.
uint8_t* g_barrel = nullptr;
const float* g_tip = nullptr;
int __fastcall ShotSlot(uint8_t* vehicle, void*, uint8_t* weapon) {
    return reinterpret_cast<int(__thiscall*)(void*, void*)>(0x442250)(vehicle, g_barrel ? g_barrel : weapon);
}
int __fastcall ShotMuzzle(uint8_t* weapon, void*, void* shooter, Vec* out) {
    if (g_barrel && g_tip && OnGun(static_cast<uint8_t*>(shooter), g_barrel, g_tip, out)) return 1;
    return reinterpret_cast<int(__thiscall*)(void*, void*, Vec*)>(0x4A2830)(g_barrel ? g_barrel : weapon, shooter, out);
}

// The BMP-1's shell does 490 (the other tanks' 750) and every tank and BMP takes 500 to 700 off a hit (its armour, by side: 0x4424A0), so it
// did nothing at all to them. A blast (0x4EA58B) = damage * (1 - way to the target's middle / (its radius + the blast's, 7.5 m, others 10)).
// Fired from one of ours it is worth as much as the T-62's: kHit for the hit itself, kNear for the blast at a tank's side.
constexpr float kHit = 750.0f / 490.0f, kNear = 1.65f;
float Punch(uint8_t* by, float more) {
    __try {
        if (by && At<int>(by, 4) == 1) by = At<uint8_t*>(by, 0x267C);       // the soldier: what he sits in
        if (!by || At<uint32_t>(by, 0) != 0x5D8A58) return 1.0f;
        for (int i = 0; i < g_count; ++i)
            if (g_entries[i].id == At<int>(by, 8) && strcmp(g_entries[i].name, "73MM CANNON") == 0) return more;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
    return 1.0f;
}
void Punched(uint8_t* vehicle, const char* how, float damage, float before) {   // (a few a minute at most: how the shells do)
    dslog::Write("BMP-1 shell: %s, %.0f at vehicle %d, its health %.0f -> %.0f", how, damage, At<int>(vehicle, 8), before, At<float>(vehicle, 0x54));
}
void Lost(uint8_t* vehicle, const char* how, float damage, float before, uint8_t* by) {   // what destroys vehicles
    if (before <= 0.0f || At<float>(vehicle, 0x54) > 0.0f) return;
    dslog::Write("Vehicle %d destroyed by a %s of %.0f from %d (its health was %.0f)", At<int>(vehicle, 8), how, damage, by ? At<int>(by, 8) : -1, before);
}
void __fastcall ShellHit(uint8_t* vehicle, void*, int damage, uint8_t* by, int side) {
    const float k = Punch(by, kHit), before = At<float>(vehicle, 0x54);
    reinterpret_cast<void(__thiscall*)(void*, int, void*, int)>(0x43E880)(vehicle, static_cast<int>(damage * k), by, side);
    if (k > 1.0f) Punched(vehicle, "hit", damage * k, before);
    Lost(vehicle, "hit", static_cast<float>(damage), before, by);
}
void __fastcall Blast(uint8_t* vehicle, void*, const float* from, float damage, uint8_t* by) {
    const float k = Punch(by, kNear), before = At<float>(vehicle, 0x54);
    reinterpret_cast<void(__thiscall*)(void*, const float*, float, void*)>(0x43F3B0)(vehicle, from, damage * k, by);
    if (k > 1.0f) Punched(vehicle, "blast", damage * k, before);
    Lost(vehicle, "blast", damage, before, by);
}
constexpr uint32_t kBlastSlot = 0x5D8A64;

void Fire(uint8_t* block, const Gun& gun) {
    uint8_t* w = gun.fire;
    auto release = [&] { Release(w); };
    if (!(At<uint32_t>(block, 0x84) & 4)) return release();                 // FIRE (action 0) not held
    if (At<int>(w, 0x54) == 0) {                                            // empty: the next load
        const int load = At<uint16_t>(At<uint8_t*>(w, 0x24), 0x92);
        if (load) reinterpret_cast<void(__thiscall*)(void*, int)>(0x4A4B00)(w, load);
    }
    const int mode = At<int>(w, 0x5C);
    if ((mode == 1 || mode == 0x100) && At<int>(w, 0x68)) return release();  // single shot: let go between two
    if (!Ready(w)) return release();
    reinterpret_cast<void(__thiscall*)(void*, int)>(At<uint32_t*>(w, 0)[0x3C / 4])(w, 0);
    g_barrel = gun.fire != gun.weapon ? gun.weapon : nullptr;
    g_tip = HasTip(g_entries[gun.entry]) ? g_entries[gun.entry].tip : nullptr;
    static const bool tell = testenv("DS_GUNS") != nullptr;
    static uint32_t last = 0;
    static int shots = 0;
    reinterpret_cast<void(__thiscall*)(void*, void*, void*)>(0x441000)(gun.vehicle, w, nullptr);
    if (tell && At<uint32_t>(w, 0x58) != last && (last = At<uint32_t>(w, 0x58), ++shots % 25 == 1))
        dslog::Write("Test guns: shot %d of %s, rounds %d", shots, g_entries[gun.entry].name, At<int>(w, 0x54));
    g_barrel = nullptr;
}

// The vehicle the player sits in, whichever seat: game.vehicle_hud names those that get a bar.
float g_hull = 0.0f;                  // its health, 0-1
const char* g_hullName = "";
DWORD g_hullSeen = 0;

bool Vehicle(uint8_t* object) { return object && At<uint32_t>(object, 0) == 0x5D8A58; }

// Health +0x54; full = the vehicle type's (+0x24 of its stats, as the vehicle's own set-up reads it at 0x4389DE).
void NoteVehicle() {
    if (!g_namedCount || features::CoopPlayers() >= 2) return;
    __try {
        auto* soldier = At<uint8_t*>(BlockOf(Mine()), 0x310);
        auto* vehicle = soldier ? At<uint8_t*>(soldier, 0x267C) : nullptr;
        if (!Vehicle(vehicle)) return;
        const int id = At<int>(vehicle, 8);
        const int full = At<uint16_t>(At<uint8_t*>(At<uint8_t*>(vehicle, 0x24), 0x80), 0x24);
        for (int i = 0; i < g_namedCount && full > 0; ++i)
            if (g_named[i].id == id) {
                g_hull = Clamp(At<float>(vehicle, 0x54) / full, 0.0f, 1.0f);
                g_hullName = g_named[i].name, g_hullSeen = GetTickCount();
            }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_namedCount = 0;
        dslog::Write("[fail] Vehicle health bar: exception - switched off");
    }
}

// A bar with a dark frame, filled from the left.
void Bar(float x, float y, float w, float h, float part, uint32_t colour) {
    const float back[1][4] = {{std::floor(x) - 1, std::floor(y) - 1, std::floor(w) + 2, std::floor(h) + 2}};
    overlay::FillRects(back, 1, 0xA0000000);
    const float fill[1][4] = {{std::floor(x), std::floor(y), std::floor(w * part), std::floor(h)}};
    if (fill[0][2] >= 1.0f) overlay::FillRects(fill, 1, colour);
}

// Text centred at the bottom in the game's small font; y = its baseline.
void Caption(const char* text, float y, uint32_t colour) {
    void* font = overlay::MenuFont();
    const uint8_t* renderer = *reinterpret_cast<uint8_t**>(0x63C924);
    if (!font || !renderer) return;
    const int w = *reinterpret_cast<const int*>(renderer + 0x40688);
    overlay::DrawLabel(font, text, (w - overlay::TextWidth(font, text)) / 2, static_cast<int>(y), colour);
}

void DrawHull(float W, float H) {
    if (GetTickCount() - g_hullSeen > 100) return;
    const float w = H * 0.15f;
    Bar((W - w) / 2, H * 0.942f, w, std::fmax(3.0f, H * 0.005f), g_hull,
        g_hull > 0.5f ? 0xE060C060 : g_hull > 0.25f ? 0xE0FFB030 : 0xE0E04030);
    char text[48];
    sprintf_s(text, "%s   %d%%", g_hullName, static_cast<int>(std::ceil(g_hull * 100.0f)));
    Caption(text, H * 0.934f, 0xE0FFFFFF);
}

// The two marks of the outside view, drawn once at the size of the screen into textures: smooth white shapes with a soft
// dark edge, so they show on sand and sky alike. kAimMark: a ring in four arcs, where the mouse aims. kGunMark: four short
// ticks and a dot, where the gun points.
enum Mark { kAimMark, kGunMark, kMarkCount };
struct Sprite {
    void *texture, *device;
    int size, tex;
    float height;
} g_marks[kMarkCount] = {};

// Distance from (x, y) to the shape's outline, below 0 inside; in 1/1080 of the screen height.
float MarkDistance(Mark mark, float x, float y) {
    x = std::fabs(x), y = std::fabs(y);
    if (x < y) std::swap(x, y);                                             // both look the same in all eight directions
    if (mark == kGunMark) {
        const float dx = x - Clamp(x, 6.0f, 13.0f);
        return std::fmin(std::sqrt(dx * dx + y * y) - 0.9f, std::sqrt(x * x + y * y) - 1.5f);
    }
    constexpr float kRadius = 21.0f, kEnd = 34.0f / kDeg;                   // each arc reaches 34 degrees to both sides
    if (std::atan2(y, x) <= kEnd) return std::fabs(std::sqrt(x * x + y * y) - kRadius) - 0.95f;
    const float ex = x - kRadius * std::cos(kEnd), ey = y - kRadius * std::sin(kEnd);
    return std::sqrt(ex * ex + ey * ey) - 0.95f;
}

void DrawMark(Mark mark, float x, float y, float H, uint32_t colour) {
    Sprite& s = g_marks[mark];
    if (s.device != overlay::CurrentDevice() || s.height != H) {
        if (s.device == overlay::CurrentDevice()) overlay::ReleaseTexture(s.texture);
        const float unit = H / 1080.0f;
        s = {nullptr, overlay::CurrentDevice(), static_cast<int>(std::ceil((mark == kAimMark ? 26.0f : 18.0f) * unit)) * 2, 16, H};
        while (s.tex < s.size) s.tex *= 2;
        std::vector<uint32_t> pixels(static_cast<size_t>(s.tex) * s.tex);
        for (int py = 0; py < s.size; ++py)
            for (int px = 0; px < s.size; ++px) {
                const float d = MarkDistance(mark, (px + 0.5f - s.size / 2) / unit, (py + 0.5f - s.size / 2) / unit) * unit;
                const float white = Clamp(0.5f - d, 0.0f, 1.0f), dark = 0.55f * Clamp(1.0f - d / (2.2f * unit), 0.0f, 1.0f);
                const float alpha = white + dark * (1.0f - white);
                const uint32_t level = alpha > 0.0f ? static_cast<uint32_t>(255.0f * white / alpha + 0.5f) : 0;
                pixels[static_cast<size_t>(py) * s.tex + px] = static_cast<uint32_t>(255.0f * alpha + 0.5f) << 24 | level * 0x10101;
            }
        s.texture = overlay::CreateTexture(s.tex, s.tex);
        overlay::UploadTexture(s.texture, pixels.data(), s.tex, s.tex);
    }
    const float size = static_cast<float>(s.size), part = size / s.tex;
    overlay::DrawImage(s.texture, x - size / 2, y - size / 2, size, size, part, part, colour);
}

// Under the aim: fills up while the gun is reloaded, gold when it is ready.
void DrawReload(float x, float y, float H) {
    if (D->loaded < 0.0f) return;
    const float w = H * 0.045f;
    Bar(x - w / 2, y, w, std::fmax(2.0f, H * 0.0035f), D->loaded, D->loaded >= 1.0f ? 0xF0FFC840 : 0xE0FFFFFF);
}

void DrawSight() {
    const For mine(Mine());
    if (*reinterpret_cast<int*>(kFrontEndState) != kInGame || features::HudHidden() || features::HudUnseen()) return;
    // The size of the picture, not of the window it is shown in: the two differ side by side in a test on one PC, and whenever
    // the resolution set is not the window's.
    auto* renderer = *reinterpret_cast<uint8_t**>(0x63C924);
    if (!renderer) return;
    const float W = static_cast<float>(At<int>(renderer, 0x40688)), H = static_cast<float>(At<int>(renderer, 0x4068C));
    if (W <= 0.0f || H <= 0.0f) return;
    DrawHull(W, H);
    if (GetTickCount() - D->seen > 100) return;
    if (D->label[0]) Caption(D->label, H * 0.970f, 0xC0FFFFFF);
    if (D->zoom) return DrawReload(W / 2, H * 0.56f, H);                     // the scope has its own mark
    const float ax = W / 2 + D->aimX * H / 2, ay = H / 2 + D->aimY * H / 2;
    DrawReload(ax, ay + H * 0.030f, H);
    DrawMark(kAimMark, ax, ay, H, 0xF0FFFFFF);
    if (D->gunShown) DrawMark(kGunMark, W / 2 + D->gunX * H / 2, H / 2 + D->gunY * H / 2, H, D->ready ? 0xFFFFC840 : 0xD0C0C0C0);
}

bool g_ours = false;
void* g_setTarget = nullptr;    // the originals
void* g_shoot = nullptr;
void* g_reloadLeft = nullptr;

bool Works(const Driver& d) { return d.held && g_frame - d.heldTime <= 12; }

bool Held(uint8_t* vehicle, int slot) {
    if (g_ours) return false;
    for (const Driver& d : g_drivers) {
        if (!Works(d) || vehicle != d.held) continue;
        const int id = At<int>(vehicle, 8);
        for (int i = 0; i < g_count; ++i)
            if (g_entries[i].id == id && g_entries[i].seat - 1 == slot) return true;
    }
    return false;
}

bool HeldWeapon(uint8_t* weapon) {
    if (g_ours) return false;
    for (const Driver& d : g_drivers) {
        if (!Works(d)) continue;
        auto** weapons = At<uint8_t**>(d.held, 0x260C);
        if (!weapons) continue;
        const int id = At<int>(d.held, 8);
        for (int i = 0; i < g_count; ++i)
            if (g_entries[i].id == id && weapons[g_entries[i].seat - 1] == weapon)
                return true;
    }
    return false;
}

void __fastcall SetTarget(uint8_t* vehicle, void*, int slot, float* angles, int byPlayer) {
    if (!Held(vehicle, slot)) reinterpret_cast<void(__thiscall*)(void*, int, float*, int)>(g_setTarget)(vehicle, slot, angles, byPlayer);
}

int __fastcall Shoot(uint8_t* weapon, void*, void* shooter, int a, int b, int c) {
    if (HeldWeapon(weapon)) return 0;
    return reinterpret_cast<int(__thiscall*)(void*, void*, int, int, int)>(g_shoot)(weapon, shooter, a, b, c);
}

void __fastcall Pull(uint8_t* weapon, void*, int arg) {
    if (!HeldWeapon(weapon)) reinterpret_cast<void(__thiscall*)(void*, int)>(0x4A4A40)(weapon, arg);
}

// Vehicle weapon: ms until it can fire again (last shot +0x58, time between two in ms +0x88 of its definition - shared
// with every other vehicle that has this gun, so the script's own time is kept here).
int __fastcall ReloadLeft(uint8_t* weapon, void*, void* shooter) {
    auto* objects = *reinterpret_cast<uint8_t**>(0x63C9A0);
    for (int i = 0; objects && i < g_count; ++i) {
        const Entry& e = g_entries[i];
        if (!e.reload) continue;
        auto* vehicle = At<uint8_t**>(objects, 0x30)[e.id];
        if (!vehicle || At<int>(vehicle, 8) != e.id) continue;
        auto** weapons = At<uint8_t**>(vehicle, 0x260C);
        if (!weapons || e.seat - 1 >= At<uint8_t>(At<uint8_t*>(vehicle, 0x24), 0x86) || weapons[e.seat - 1] != weapon) continue;
        const uint32_t last = At<uint32_t>(weapon, 0x58), now = At<uint32_t>(*reinterpret_cast<void**>(kClock), 0x10);
        return last == 1 || now - last > static_cast<uint32_t>(e.reload) ? 0 : e.reload - static_cast<int>(now - last);
    }
    return reinterpret_cast<int(__thiscall*)(void*, void*)>(g_reloadLeft)(weapon, shooter);
}

// --- vehicles nobody sits in ---
// A soldier keeps up to three known targets (+0x290, 0x18 each) and shoots at one of them (+0x255C); FUN_00407040 (object,
// even if full) adds one, FUN_00406300 (object) drops it everywhere and picks the next. +0x25C4 = target a script forced.
constexpr int kMaxIgnored = 32;
int g_ignored[kMaxIgnored], g_ignoredCount = 0;
void* g_notice = nullptr;

bool LeaveAlone(uint8_t* object) {
    if (!Vehicle(object)) return false;
    const int id = At<int>(object, 8);
    bool listed = false;
    for (int i = 0; i < g_ignoredCount; ++i) listed = listed || g_ignored[i] == id;
    if (!listed) return false;
    auto** seats = At<uint8_t**>(object, 0x2608);
    const int count = At<uint8_t>(At<uint8_t*>(At<uint8_t*>(object, 0x24), 0x80), 0x40);
    for (int i = 0; seats && i < count; ++i)
        if (seats[i] && At<float>(seats[i], 0x54) > 0.0f) return false;
    return true;
}

int __fastcall Notice(uint8_t* self, void*, uint8_t* object, int force) {
    if (g_ignoredCount && LeaveAlone(object) && At<uint8_t*>(self, 0x25C4) != object) return 0;
    return reinterpret_cast<int(__thiscall*)(void*, void*, int)>(g_notice)(self, object, force);
}

// Everyone who already has such a vehicle in mind when the last man gets out. Lists of [0x63C9A0]: first object of a team
// and class at +4, next at +0x14 (FUN_004c9720); classes 0 vehicles, 1 soldiers.
void Forget() {
    if (!g_ignoredCount || g_frame % 6) return;                             // (by frames: online both PCs in the same one)
    auto* objects = *reinterpret_cast<uint8_t**>(0x63C9A0);
    if (!objects) return;
    const int teams = At<uint8_t>(objects, 0x10), classes = At<uint8_t>(objects, 0x11);
    auto** lists = At<uint8_t**>(objects, 4);
    for (int team = 0; lists && team < teams; ++team)
        for (int type = 0; type < 2 && type < classes; ++type)
            for (uint8_t* o = lists[team * classes + type]; o; o = At<uint8_t*>(o, 0x14)) {
                if (type == 0 && !Vehicle(o)) continue;
                uint8_t* const known[4] = {At<uint8_t*>(o, 0x255C), At<uint8_t*>(o, 0x290), At<uint8_t*>(o, 0x2A8), At<uint8_t*>(o, 0x2C0)};
                for (uint8_t* k : known)
                    if (LeaveAlone(k) && At<uint8_t*>(o, 0x25C4) != k) reinterpret_cast<void(__thiscall*)(void*, void*)>(0x406300)(o, k);
            }
}

// Once, when the first script asks for it. Each function's first instructions (whole ones, none relative) move to a
// trampoline that jumps back behind them.
void Install() {
    static bool done = false;
    if (done) return;
    done = true;
    struct Site {
        uint32_t at, size;
        uint8_t code[8];
        const void* fn;
        void** original;
    } const sites[] = {
        {0x4414E0, 8, {0x83, 0xEC, 0x10, 0x56, 0x8B, 0x74, 0x24, 0x20}, reinterpret_cast<const void*>(&SetTarget), &g_setTarget},
        {0x4A1AD0, 8, {0x56, 0x57, 0x8B, 0x7C, 0x24, 0x0C, 0x8B, 0xF1}, reinterpret_cast<const void*>(&Shoot), &g_shoot},
        {0x4A12C0, 5, {0x53, 0x56, 0x8B, 0xF1, 0x57}, reinterpret_cast<const void*>(&ReloadLeft), &g_reloadLeft},
        {0x407040, 6, {0x83, 0xEC, 0x08, 0x53, 0x55, 0x56}, reinterpret_cast<const void*>(&Notice), &g_notice},
    };
    const uint32_t pullSlot = 0x5D9760 + 0x3C, pull = 0x4A4A40;
    auto* code = static_cast<uint8_t*>(VirtualAlloc(nullptr, 128, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
    bool ok = code && patch::Matches(pullSlot, &pull, 4);
    for (const Site& s : sites) ok = ok && patch::Matches(s.at, s.code, s.size);
    if (ok) {
        for (const Site& s : sites) {
            memcpy(code, s.code, s.size);
            code[s.size] = 0xE9;
            const int32_t rel = static_cast<int32_t>(s.at + s.size - reinterpret_cast<uint32_t>(code + s.size + 5));
            memcpy(code + s.size + 1, &rel, 4);
            *s.original = code;
            ok = patch::WriteJump(s.at, s.fn) && ok;
            code += 16;
        }
        ok = patch::HookCall(0x4A294C, reinterpret_cast<const void*>(&ShotSlot), 0x442250) &&
             patch::HookCall(0x4A29EB, reinterpret_cast<const void*>(&ShotMuzzle), 0x4A2830) && ok;
        ok = patch::WriteValue(pullSlot, reinterpret_cast<uint32_t>(&Pull)) && ok;
        const uint32_t blast = 0x43F3B0;
        const bool shell = patch::Matches(kBlastSlot, &blast, 4) && patch::HookCall(0x4A4420, reinterpret_cast<const void*>(&ShellHit), 0x43E880) &&
                           patch::WriteValue(kBlastSlot, reinterpret_cast<uint32_t>(&Blast));
        dslog::Write(shell ? "[ok]   BMP-1 shell against armour" : "[fail] BMP-1 shell against armour");
    }
    dslog::Write(ok ? "[ok]   One-seat turret: teammate gunner, reload and empty vehicle hooks"
                    : "[fail] One-seat turret: teammate gunner, reload and empty vehicle hooks");
}

// game.drive_turret(vehicle script id, gunner's seat [, degrees up, degrees down [, name [, reload seconds [, degrees per
// second [, coaxial gun's seat [, x, y, z [, vehicle id [, vehicle id]]]]]]]]): with a coaxial gun, a copy of that seat's gun is fired along the first one's barrel,
// from the point x, y, z of the first one's model if given. The vehicle ids: the copy is of that seat's gun of the first of
// these that is there (FiredGun) instead of the vehicle's own.
int LuaDriveTurret(lua_State* L) {
    Entry e{static_cast<int>(luaL_checkinteger(L, 1)), static_cast<int>(luaL_checkinteger(L, 2)),
            static_cast<float>(luaL_optnumber(L, 3, 0.0)), static_cast<float>(luaL_optnumber(L, 4, 0.0)), {},
            static_cast<int>(luaL_optnumber(L, 6, 0.0) * 1000.0), static_cast<float>(luaL_optnumber(L, 7, kTraverse)),
            static_cast<int>(luaL_optinteger(L, 8, 0)),
            {static_cast<float>(luaL_optnumber(L, 9, 0.0)), static_cast<float>(luaL_optnumber(L, 10, 0.0)),
             static_cast<float>(luaL_optnumber(L, 11, 0.0))},
            {static_cast<int>(luaL_optinteger(L, 12, 0)), static_cast<int>(luaL_optinteger(L, 13, 0))}};
    luaL_argcheck(L, e.lender[0] >= 0 && e.lender[0] < 1024 && (!e.lender[0] || e.coax), 12, "script id expected, with a coaxial gun");
    luaL_argcheck(L, e.lender[1] >= 0 && e.lender[1] < 1024, 13, "script id expected");
    luaL_argcheck(L, e.seat >= 1 && e.seat < 8, 2, "gunner's seat 1-7 expected");
    luaL_argcheck(L, e.coax >= 0 && e.coax < 8 && e.coax != e.seat, 8, "another gunner's seat expected");
    luaL_argcheck(L, e.up >= 0.0f && e.up <= 85.0f, 3, "0-85 degrees expected");
    luaL_argcheck(L, e.down >= 0.0f && e.down <= 45.0f, 4, "0-45 degrees expected");
    luaL_argcheck(L, e.id >= 0 && e.id < 1024, 1, "script id expected");
    luaL_argcheck(L, e.reload >= 0 && e.reload <= 60000, 6, "0-60 seconds expected");
    luaL_argcheck(L, e.traverse >= 1.0f && e.traverse <= 360.0f, 7, "1-360 degrees per second expected");
    strncpy_s(e.name, luaL_optstring(L, 5, ""), _TRUNCATE);
    int at = 0;
    while (at < g_count && !(g_entries[at].id == e.id && g_entries[at].seat == e.seat && g_entries[at].coax == e.coax)) ++at;
    if (at == kMax) return luaL_error(L, "game.drive_turret: more than %d guns", kMax);
    g_entries[at] = e;
    g_copies[at].from = nullptr;
    if (at == g_count) ++g_count;
    overlay::AddLateDraw(&DrawSight);
    Install();
    return 0;
}

// game.vehicle_hud(vehicle script id, name): a health bar with that name while the player sits in it
int LuaVehicleHud(lua_State* L) {
    const int id = static_cast<int>(luaL_checkinteger(L, 1));
    const char* name = luaL_checkstring(L, 2);
    int at = 0;
    while (at < g_namedCount && g_named[at].id != id) ++at;
    if (at == kMax) return luaL_error(L, "game.vehicle_hud: more than %d vehicles", kMax);
    g_named[at].id = id;
    strncpy_s(g_named[at].name, name, _TRUNCATE);
    if (at == g_namedCount) ++g_namedCount;
    overlay::AddLateDraw(&DrawSight);
    return 0;
}

// game.tank_setting(name [, percent [, player]]) -> percent; name "" = all back to the starting values. Online each player
// has his own (0 or 1); this PC keeps only its own player's.
int LuaTankSetting(lua_State* L) {
    LoadSettings();
    const char* name = luaL_checkstring(L, 1);
    const int player = static_cast<int>(luaL_optinteger(L, 3, 0));
    luaL_argcheck(L, player >= 0 && player < kPlayers, 3, "player 0 to 3 expected");
    const bool all = !name[0], change = all || !lua_isnoneornil(L, 2);
    HKEY key = nullptr;
    if (change && player == Mine() &&
        RegCreateKeyExA(HKEY_LOCAL_MACHINE, kSettingsKey, 0, nullptr, 0, KEY_SET_VALUE, nullptr, &key, nullptr) != ERROR_SUCCESS)
        key = nullptr;
    int percent = all ? 100 : -1;
    for (int i = 0; i < kSettingCount; ++i) {
        const auto& s = g_settings[i];
        int& now = g_percent[player][i];
        if (!all && std::strcmp(s.name, name) != 0) continue;
        if (change) {
            const int wanted = all ? s.start : static_cast<int>(luaL_optnumber(L, 2, 100.0));
            now = wanted < s.lo ? s.lo : wanted > s.hi ? s.hi : wanted;
            const DWORD v = static_cast<DWORD>(now);
            if (key) RegSetValueExA(key, s.value, 0, REG_DWORD, reinterpret_cast<const BYTE*>(&v), sizeof v);
        }
        percent = now;
    }
    if (key) RegCloseKey(key);
    if (change && !g_percent[player][kMouseAim]) g_drivers[player] = {};    // (what was held or zoomed)
    if (percent < 0) return luaL_error(L, "game.tank_setting: no setting called '%s'", name);
    lua_pushinteger(L, percent);
    return 1;
}

// game.ignore_when_empty(vehicle script id)
int LuaIgnoreWhenEmpty(lua_State* L) {
    const int id = static_cast<int>(luaL_checkinteger(L, 1));
    for (int i = 0; i < g_ignoredCount; ++i)
        if (g_ignored[i] == id) return 0;
    if (g_ignoredCount == kMaxIgnored) return luaL_error(L, "game.ignore_when_empty: more than %d vehicles", kMaxIgnored);
    g_ignored[g_ignoredCount++] = id;
    Install();
    return 0;
}
}  // namespace

void features::RegisterTurretFunctions(lua_State* L) {
    lua_pushcfunction(L, LuaDriveTurret);
    lua_setfield(L, -2, "drive_turret");
    lua_pushcfunction(L, LuaVehicleHud);
    lua_setfield(L, -2, "vehicle_hud");
    lua_pushcfunction(L, LuaIgnoreWhenEmpty);
    lua_setfield(L, -2, "ignore_when_empty");
    LoadSettings();
    lua_pushcfunction(L, LuaTankSetting);
    lua_setfield(L, -2, "tank_setting");
}

void features::TankPercents(int player, int* percent) {
    LoadSettings();
    for (int i = 0; i < kSettingCount; ++i) percent[i] = g_percent[player][i];
}
void features::SetTankPercents(int player, const int* percent) {
    LoadSettings();
    for (int i = 0; i < kSettingCount; ++i) {
        const auto& s = g_settings[i];
        g_percent[player][i] = percent[i] < s.lo ? s.lo : percent[i] > s.hi ? s.hi : percent[i];
    }
}

// As if both had just got in: from where the guns point now. Also after a resync, which puts right the game's memory, not ours.
void features::ForgetTurretAim() {
    for (Driver& d : g_drivers) d = {};
}
void features::ResetTurretDrive() { g_count = 0, g_ignoredCount = 0, g_namedCount = 0, g_frame = 1, ForgetTurretAim(); }

// Online each PC draws every player's view, one after the other: whose is it now? FUN_004d66c0 notes the camera it is about to
// show at [0x63C9D8]+0xEEE8; each view's camera is at +0xEC0C. -1 = nobody's.
int features::Viewer() {
    if (Players() < 2) return 0;
    const auto* cameras = *reinterpret_cast<const uint8_t* const*>(0x63C9D8);
    for (int i = 0; cameras && i < Players(); ++i)
        if (*reinterpret_cast<const int*>(cameras + 0xEEE8) == *reinterpret_cast<const int*>(cameras + 0xEC0C + i * 4)) return i;
    return -1;
}

float features::TurretZoomFov() {
    const int viewer = features::Viewer();
    if (viewer < 0) return 0.0f;
    const For him(viewer);
    return D->zoom && GetTickCount() - D->seen <= 100 ? ZoomFov() : 0.0f;
}

// The scope a mounted machine gun has (FUN_0048b330: tint, lines, ring, chevron, distance from the block's +0x3A8), set up
// and put back as the crosshair function does around it (0x48C032-0x48C0B0, 0x48C272-0x48C2C2).
void features::DrawTurretScope(uint8_t* block) {
    const int whose = Whose(block);
    if (whose < 0) return;
    const For him(whose);
    if (!D->zoom || GetTickCount() - D->seen > 100) return;
    void* renderer = *reinterpret_cast<void**>(0x63C924);
    auto* world = *reinterpret_cast<uint8_t**>(0x63C948);
    if (!renderer || !world) return;
    auto* sheet = At<void*>(world, 0x1A70);
    auto* scene = reinterpret_cast<uint8_t**>(0x63C990)[*reinterpret_cast<int*>(0x63C9E8)];
    if (!sheet || !scene) return;
    auto state = [&](uint32_t fn, int value) { return reinterpret_cast<int(__thiscall*)(void*, int)>(fn)(renderer, value); };
    const int a = state(0x544460, 0), b = state(0x544600, 0), c = state(0x544D50, 1), d = state(0x544540, 1);
    reinterpret_cast<void(__thiscall*)(void*, int, int)>(0x53BD40)(sheet, -1, 0);
    *reinterpret_cast<int*>(0x618424) = At<int>(scene, 0x6C);               // night vision colours
    const int view = At<int>(block, 0x474);
    const int* area = reinterpret_cast<const int*(__cdecl*)(int)>(0x48A6E0)(view);
    int rect[4] = {area[0], area[1], area[0] + area[2], area[1] + area[3]};
    reinterpret_cast<void(__cdecl*)(int*, int)>(0x48A710)(rect, view);
    float& range = At<float>(block, 0x3A8);
    const float before = range;
    range = D->range < kFar * 0.98f ? D->range : 99900.0f;                    // 99900 = "no distance"
    reinterpret_cast<void(__cdecl*)(int, int*, void*, int)>(0x48B330)(1, rect, block, view);
    range = before;
    state(0x544600, b), state(0x544460, a), state(0x544D50, c), state(0x544540, d);
    reinterpret_cast<void(__thiscall*)(void*, float)>(0x53C850)(sheet, 100.0f);
}

void features::NoteViewFov(float fov) {
    if (const int viewer = features::Viewer(); viewer >= 0) g_drivers[viewer].fov = fov;
}

void features::TurretMouseDegrees(uint8_t* block, float dt, float& turn, float& tilt) {
    const For him(Whose(block) < 0 ? 0 : Whose(block));
    MouseDegrees(block, reinterpret_cast<uint8_t*>(kSmoother), dt, turn, tilt);
    AddStick(block, dt, turn, tilt);
}

bool features::TurretMouse(uint8_t* block) {
    Gun gun;
    return Find(block, gun);
}

void TellTest(uint8_t* block, const Gun& gun) {   // test runs with a pretend pad (padaim.cpp)
    static const bool test = testenv("DS_PAD") && features::ProbeTest();
    static int frames[kPlayers] = {};
    int& frame = frames[D - g_drivers];
    if (!test || ++frame % 30) return;
    dslog::Write("Test pad: tank of player %d frame %d, view %.1f %.1f, turret %.1f, hull %.1f, sight %d, gun %d of %d, fire %u, slot %d now %.1f wants %.1f, entry %.0f / %.0f / %.0f, range %.0f, dt %.4f", static_cast<int>(D - g_drivers) + 1, frame, D->view.yaw, D->view.pitch,
                 D->yaw.angle, YawOf(HullAxis(gun.vehicle, {0, 0, 1})), D->zoom, D->pick, gun.choices, At<uint32_t>(block, 0x84) & 4, gun.slot,
                 At<float>(gun.vehicle, 0x2A70 + gun.slot * 0x18u), At<float>(gun.vehicle, 0x29F8 + gun.slot * 0x18u), g_entries[gun.entry].traverse,
                 g_entries[gun.entry].up, g_entries[gun.entry].down, D->range, FrameSeconds());
}

void DriveGun(int whose, uint8_t* block, Gun& gun) {
    auto* player = reinterpret_cast<uint8_t*(__cdecl*)(int)>(kPlayer)(whose);
    if (!player || At<int>(player, 8) == 3 || features::Flying(whose)) return;                     // (0x44B341 too)
    D->held = gun.vehicle, D->heldTime = g_frame;
    if (features::NetPlayers() && gun.vehicle != D->told) {
        D->told = gun.vehicle;
        dslog::Write("One-seat turret: player %d drives vehicle %d, frame %u", whose + 1, At<int>(gun.vehicle, 8), g_frame);
    }
    g_ours = true;
    if (At<int>(block, 0x318) == 1)                                     // the game's own aim mode: ours takes its place
        reinterpret_cast<void(__thiscall*)(void*, int)>(0x44DC70)(block, 0);
    Swap(gun, block);
    Zoom(gun, block);
    Aim(block, reinterpret_cast<uint8_t*>(kSmoother), gun);
    Fire(block, gun);
    TellTest(block, gun);
    g_ours = false;
    D->ready = Ready(gun.fire);
    const Entry& entry = g_entries[gun.entry];
    const int full = entry.reload ? entry.reload : static_cast<int>(At<float>(At<uint8_t*>(gun.fire, 0x24), 0x88));
    D->loaded = full < 1000 || !g_reloadLeft ? -1.0f : 1.0f - Clamp(static_cast<float>(ReloadLeft(gun.fire, nullptr, nullptr)) / full, 0.0f, 1.0f);
    D->label[0] = 0;
    if (gun.choices > 1 && g_entries[gun.entry].name[0]) {
        const char* key = features::KeyboardInUse() ? "Q" : features::PadButtonName(padlayout::ButtonOf(padlayout::Get(0), 18));
        sprintf_s(D->label, "%s   (%s: CHANGE)", g_entries[gun.entry].name, key);
    }
}

// A frame of one player's gun, if he is at the wheel of such a vehicle.
void TryDrive(int whose) {
    auto* block = BlockOf(whose);
    Gun gun;
    if (!Find(block, gun)) return;
    __try {
        DriveGun(whose, block, gun);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_ours = false;
        g_barrel = nullptr;
        g_count = 0;   // off for this level
        dslog::Write("[fail] One-seat turret: exception at slot %d - switched off", gun.slot);
    }
}

void Drive(int whose) {
    const For him(whose);
    TryDrive(whose);
}

void features::OnFrameTurret() {
    if (*reinterpret_cast<int*>(kFrontEndState) != kInGame) return;
    NoteVehicle();
    const int* clock = *reinterpret_cast<int**>(kClock);
    if (!clock || !*clock) return;                                          // stopped, as the game asks at 0x44B341
    ++g_frame;
    __try {
        Forget();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_ignoredCount = 0;   // off for this level
        dslog::Write("[fail] Empty vehicles: exception - switched off");
    }
    for (int i = 0; i < Players() && g_count; ++i) Drive(i);
}

bool ViewOf(int viewer, float (&eyeOut)[3], float (&angles)[3]) {
    Gun gun;
    if (!Find(BlockOf(viewer), gun)) return false;
    __try {
        auto* player = reinterpret_cast<uint8_t*(__cdecl*)(int)>(kPlayer)(viewer);
        if (!player || At<int>(player, 8) != 1) return false;               // cutscene or free camera
        if (D->view.vehicle != gun.vehicle) return false;                    // not aimed yet
        const Vec at = Position(gun.vehicle), rot = GunRotation(gun);
        const float viewYaw = D->zoom ? D->view.yaw : D->view.camYaw, viewPitch = D->zoom ? D->view.pitch : D->view.camPitch;
        const Vec look = Direction(viewYaw, viewPitch);
        const Vec eye = D->zoom ? Sight(gun.vehicle, at, look) : Eye(at, look, D->view.back);
        if (!std::isfinite(eye.x) || !std::isfinite(eye.y) || !std::isfinite(eye.z)) return false;
        eyeOut[0] = eye.x, eyeOut[1] = eye.y, eyeOut[2] = eye.z;
        DrawFrom(gun.vehicle, at, eye);
        angles[0] = viewPitch, angles[1] = viewYaw, angles[2] = 0.0f;

        // where a round fired now would hit, on the screen
        const Vec barrel = Direction(rot.y, Wrap(rot.x)), muzzle = Muzzle(gun, at);
        const Vec hit = Trace(gun.vehicle, muzzle, barrel, kFar);
        const Vec to{hit.x - eye.x, hit.y - eye.y, hit.z - eye.z};
        const float y = viewYaw / kDeg;
        const Vec right{std::cos(y), 0.0f, -std::sin(y)};
        const Vec up{look.y * right.z - look.z * right.y, look.z * right.x - look.x * right.z, look.x * right.y - look.y * right.x};
        const float fov = D->fov > 1.0f && D->fov < 170.0f ? D->fov : 70.0f;
        const float depth = Dot(to, look), scale = 1.0f / std::tan(fov * 0.5f / kDeg);
        [[maybe_unused]] const float reach = std::sqrt((hit.x - muzzle.x) * (hit.x - muzzle.x) + (hit.y - muzzle.y) * (hit.y - muzzle.y) +
                                      (hit.z - muzzle.z) * (hit.z - muzzle.z));
        const Vec aim = Direction(D->view.yaw, D->view.pitch);                // the circle
        const float before = std::fmax(Dot(aim, look), 0.1f);
        D->aimX = Dot(aim, right) / before * scale, D->aimY = -Dot(aim, up) / before * scale;
        D->gunShown = depth > 100.0f;
        if (D->gunShown) D->gunX = Dot(to, right) / depth * scale, D->gunY = -Dot(to, up) / depth * scale;
#ifndef DS_DIST
        static DWORD logged = 0;
        if (framerec::Recording() && GetTickCount() - logged > 2000) {
            logged = GetTickCount();
            const uint32_t o = gun.slot * 0x18u;
            dslog::Write("[dev] One-seat turret: vehicle %d slot %d, view %.1f %.1f, gun %.1f %.1f, turret %.1f / %.1f wants %.1f / %.1f, "
                         "mark %.2f %.2f, fov %.0f, reach %.0f, camera %.2f, engine %.1f", At<int>(gun.vehicle, 8), gun.slot, D->view.yaw,
                         D->view.pitch, Wrap(rot.y), Wrap(rot.x), At<float>(gun.vehicle, 0x2A70 + o), At<float>(gun.vehicle, 0x2A84 + o),
                         At<float>(gun.vehicle, 0x29F8 + o), At<float>(gun.vehicle, 0x2A0C + o), D->gunX, D->gunY, fov, reach,
                         D->view.back, At<float>(gun.vehicle, 0x2C34));
        }
#endif
        D->seen = GetTickCount();
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool features::TurretView(float (&eyeOut)[3], float (&angles)[3]) {
    const int viewer = features::Viewer();
    if (viewer < 0) return false;
    const For him(viewer);
    return ViewOf(viewer, eyeOut, angles);
}
