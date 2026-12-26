// Free camera (needs the cheats unlocked, cheats.cpp): F6 or L3 + R3 in a mission.
//
// The game's own debug camera: the debug key "Toggle Camera State" (0x444870, start flag M only) puts player 1 in
// camera mode 3 (FUN_00472b30; player [FUN_0040a280(0)] +8 = mode, 1 = normal) and back. In mode 3 the per-frame camera
// code (0x40F4ED..0x40F631) turns the camera by the mouse (DIMOUSESTATE 0x754C24 lX / lY) and moves it by the velocity
// 0x6069C4/C8/CC (x dt(ms) x 1000... per ms; zeroed after every use), which the debug scroll keys fill from the camera
// object [0x63C940]'s direction vectors (+0x128 forward, +0x134 / +0x140 sideways / up - 0x4447D0 / 0x4446D0 / 0x444650).
// We toggle through the same handler and fill the velocity ourselves: keyboard W A S D, Q / E down / up, Shift faster;
// pad: left stick, L2 / R2 down / up, L1 faster, right stick looks (added to the mouse state the camera reads).
// Esc / Start leave it (then pause as usual). Mouse up looks up (the debug camera had it the other way round), unless
// the player set the mouse to inverted.
// Space puts player 1's soldier where the middle of the screen points - with the vehicle he sits in and everyone in it -
// and gives him back the view (Teleport).
// Scripts can use the camera to place things (the spawner's sandbox menu): game.free_camera, camera_aim, place_at, seat.
// While flying the HUD is hidden (HudHidden: splitscreen.cpp's HUD wrappers, action prompts) and player 1's input
// block is switched off (joystick +0x3C8 = -1 disables the whole block, keyboard too - like the customise screen's
// freeze), so W doesn't walk the soldier and Shift doesn't open the inventory; we read the pad / keys ourselves.
//
// World drawing (research/freecam_zones.md): a portal renderer - 0x4DDEB0 calls FUN_004cda70 (thiscall start zone
// [world+0x1A54]; frustum, flag; ret 8), which draws the start zone and recurses through portals the camera faces
// (FUN_0051b550). From a free camera above the canyon walls the portals (vertical openings between sections) are
// behind / edge-on and only the start zone was drawn. While flying, that call draws every zone instead, each once with
// the whole view frustum (FUN_004d0440 thiscall (zone; 1, frustum, 1, 1) ret 0x10 - its octree still culls): the zones
// reachable through the portal graph (zone data +0x20C: portal list +0x1C, next +4, zone behind +0x21C) plus the
// world list's top-level zones ([world+0x1A48], next +0xB0, parent +0xBC = 0, zone data set) - collected per flight.
#include "features.h"

#include "../core/log.h"
#include "../core/patch.h"
#include "overlay.h"
#include "padio.h"

#include <windows.h>

#include <cmath>
#include <cstdint>
#include <cstring>
#include <unordered_set>
#include <vector>

extern "C" {
#include "../../third_party/lua/lauxlib.h"
#include "../../third_party/lua/lua.h"
}

namespace {

constexpr uint32_t kToggle = 0x444870, kPlayer = 0x40A280, kCameraObject = 0x63C940;
constexpr uint32_t kVelocity = 0x6069C4, kMouse = 0x754C24;
constexpr uint32_t kDispatchMode = 0x60EC8C, kLevelName = 0x606880, kFrontEndState = 0x617C18, kGameWindow = 0x606A60;
constexpr uint32_t kBlock0Joystick = 0x60F5B8 + 0x3C8;
constexpr int kInGame = 0xE;
constexpr uint32_t kBlock0 = 0x60F5B8, kMouseUp = 0x40F50D;   // fchs on the mouse's up / down
constexpr uint32_t kZoneDrawCall = 0x4DDEB0, kZoneDraw = 0x4CDA70, kZoneDrawOne = 0x4D0440, kWorld = 0x63C948;

template <class T>
T& Global(uint32_t va) {
    return *reinterpret_cast<T*>(va);
}

uint8_t* Player0() { return reinterpret_cast<uint8_t*(__cdecl*)(int)>(kPlayer)(0); }
int Mode() {
    uint8_t* p = Player0();
    return p ? *reinterpret_cast<int*>(p + 8) : 0;
}

bool InMission() {
    const char* level = reinterpret_cast<const char*>(kLevelName);
    return Global<int>(kDispatchMode) == 0 && level[0] && _strnicmp(level, "frontend", 8) != 0;
}

// Online each player has a camera of his own, flown by what he sends, alike on both PCs. The game's debug camera isn't used
// (there is one, and it stops player 1): the soldier stays in his normal mode and hears nothing meanwhile (NetHandsOff).
struct Cam {
    bool flying, down, space, arrived;
    float eye[3], angles[3];
    DWORD failed;          // when a teleport last found no place (only drawn)
} g_cams[4] = {};
bool Linked() { return features::NetPlayers() >= 2; }
bool AnyFlying() { return g_cams[0].flying || g_cams[1].flying || g_cams[2].flying || g_cams[3].flying; }

bool Focused() { return GetForegroundWindow() == Global<HWND>(kGameWindow); }
bool Key(int vk) { return (GetAsyncKeyState(vk) & 0x8000) != 0; }

const float* Vector(uint32_t offset) {
    auto cam = Global<uint8_t*>(kCameraObject);
    return cam ? reinterpret_cast<const float*>(cam + offset) : nullptr;
}

bool g_wasDown = false;
bool g_flying = false;     // we switched player 1's input block off
bool g_zonesDirty = true;  // collect the zones again (each flight: the world object outlives a level)
int g_savedJoystick = 0;   // its joystick index, restored when the camera ends

void Detach(bool on) {
    if (on && !g_flying) {
        const bool inverted = Global<int>(kBlock0 + 0x444) != 0;
        patch::Write(kMouseUp, inverted ? "\xD9\xE0" : "\x90\x90", 2);
    }
    int& joystick = Global<int>(kBlock0Joystick);
    if (on && !g_flying) g_savedJoystick = joystick, joystick = -1, g_flying = true;
    if (!on && g_flying) joystick = g_savedJoystick, g_flying = false, g_zonesDirty = true;
}

void Toggle() {
    const int before = Mode();
    reinterpret_cast<void(__cdecl*)()>(kToggle)();
    dslog::Write("Free camera: mode %d -> %d", before, Mode());
#ifndef DS_DIST
    for (uint32_t off : {0x128u, 0x134u, 0x140u})
        if (const float* v = Vector(off)) dslog::Write("[dev] free camera vector +0x%X = (%.3f, %.3f, %.3f)", off, v[0], v[1], v[2]);
#endif
}

std::vector<uint8_t*> g_zones;
const void* g_zonesFor = nullptr;   // the world + start zone they were collected for

// Zone data's first field is its geometry tree. FUN_004d0850 doesn't check it: a zone without one (Mission 1 has some)
// crashed the game at 0x50C359. Asked at every draw, not once per flight. Such a zone still leads on to others.
bool Drawable(uint8_t* zone);

uint8_t* ZoneData(uint8_t* zone) { return zone ? *reinterpret_cast<uint8_t**>(zone + 0x20C) : nullptr; }

bool Drawable(uint8_t* zone) {
    uint8_t* data = ZoneData(zone);
    return data && *reinterpret_cast<void**>(data);
}

void CollectZones(uint8_t* start) {
    g_zones.clear();
    std::unordered_set<uint8_t*> seen;
    auto add = [&](uint8_t* z) {
        if (z && ZoneData(z) && seen.insert(z).second) g_zones.push_back(z);
    };
    add(start);
    for (size_t i = 0; i < g_zones.size(); ++i) {   // breadth-first over the portals (closed ones too: doors)
        for (uint8_t* portal = *reinterpret_cast<uint8_t**>(ZoneData(g_zones[i]) + 0x1C); portal;
             portal = *reinterpret_cast<uint8_t**>(portal + 4))
            add(*reinterpret_cast<uint8_t**>(portal + 0x21C));
        if (g_zones.size() > 4096) break;
    }
    if (auto world = Global<uint8_t*>(kWorld))   // zones no portal leads to
        for (uint8_t* o = *reinterpret_cast<uint8_t**>(world + 0x1A48); o; o = *reinterpret_cast<uint8_t**>(o + 0xB0))
            if (!*reinterpret_cast<void**>(o + 0xBC)) add(o);
    unsigned empty = 0;
    for (uint8_t* z : g_zones) empty += !Drawable(z);
    dslog::Write("Free camera: %u zones, %u of them without geometry (skipped)", static_cast<unsigned>(g_zones.size()), empty);
}

void __fastcall DrawZones(uint8_t* zone, void*, void* frustum, int flag) {
    using Original = void(__thiscall*)(uint8_t*, void*, int);
    if (Linked()) {
        const int viewer = features::Viewer();
        if (viewer < 0 || !g_cams[viewer].flying || g_zones.empty() || !zone || !ZoneData(zone)) return reinterpret_cast<Original>(kZoneDraw)(zone, frustum, flag);
        for (uint8_t* z : g_zones)
            if (Drawable(z)) reinterpret_cast<void(__thiscall*)(uint8_t*, int, void*, int, int)>(kZoneDrawOne)(z, 1, frustum, 1, 1);
        return;
    }
    if (!g_flying || !zone || !ZoneData(zone)) return reinterpret_cast<Original>(kZoneDraw)(zone, frustum, flag);
    const void* key = Global<void*>(kWorld);
    if (g_zonesDirty || key != g_zonesFor || g_zones.empty()) CollectZones(zone), g_zonesFor = key, g_zonesDirty = false;
    using DrawOne = void(__thiscall*)(uint8_t*, int, void*, int, int);
    for (uint8_t* z : g_zones)
        if (Drawable(z)) reinterpret_cast<DrawOne>(kZoneDrawOne)(z, 1, frustum, 1, 1);
}

// --- teleport ---
struct Vec {
    float x, y, z;
};
float g_eye[3] = {}, g_angles[3] = {};   // the view as last drawn; degrees, pitch + = down
DWORD g_failed = 0;                      // when a teleport last found no place

template <class T>
T& At(void* base, uint32_t offset) {
    return *reinterpret_cast<T*>(static_cast<uint8_t*>(base) + offset);
}

void* g_what = nullptr;   // what the last ray hit

// Nearest thing on the line, in any zone (the camera may hang outside all of them): FUN_004dbe10 as in turret.cpp.
bool Hit(const Vec& from, const Vec& to, Vec& point, uint8_t** where = nullptr) {
    void* world = Global<void*>(kWorld);
    float nearest = 1e30f;
    for (uint8_t* zone : g_zones) {
        if (!Drawable(zone)) continue;
        Vec a = from, b = to, hit = to;
        void* what = nullptr;
        if (reinterpret_cast<int(__thiscall*)(void*, void*, Vec*, Vec*, uint32_t, Vec*, void*, void*)>(0x4DBE10)(
                world, zone, &a, &b, 0x1C88, &hit, &what, nullptr))
            continue;
        const float dx = hit.x - from.x, dy = hit.y - from.y, dz = hit.z - from.z, d = dx * dx + dy * dy + dz * dz;
        if (d < nearest) {
            nearest = d, point = hit, g_what = what;
            if (where) *where = zone;
        }
    }
    return nearest < 1e30f;
}

bool Ground(float x, float y, float z, float above, float& height) {
    Vec hit;
    if (!Hit({x, y + above, z}, {x, y - 10000.0f, z}, hit)) return false;
    height = hit.y;
    return true;
}

// Awake only if the vehicle's physics run (its flag at +8): a sleeping body isn't in the collision world, waking it crashes.
void Stop(void* body, bool wake) {   // no speed, no spin
    using Set = void(__stdcall*)(void*, float, float, float);
    reinterpret_cast<Set>(0x58E3E0)(body, 0, 0, 0);
    reinterpret_cast<Set>(0x58E410)(body, 0, 0, 0);
    if (wake) reinterpret_cast<void(__stdcall*)(void*)>(0x58E780)(body);
}

const Vec& Place(uint8_t* object) { return At<Vec>(At<uint8_t*>(object, 0x2C), 0xF4); }
bool Near(const Vec& a, const Vec& b) { return std::fabs(a.x - b.x) < 100 && std::fabs(a.y - b.y) < 100 && std::fabs(a.z - b.z) < 100; }

// FUN_00442650 (position, angles) is the game's own way to put a vehicle somewhere, physics bodies and wheels included;
// before it FUN_004c9f20 files the vehicle in the zone of the new place, without which it falls through the ground.
bool MoveVehicle(uint8_t* vehicle, const Vec& aim, const Vec& back, const float* heading = nullptr) {
    const int kind = At<int>(At<uint8_t*>(At<uint8_t*>(At<uint8_t*>(vehicle, 0x24), 0x80), 0x44), 0x24);   // 0 wheels, 1 tracks
    if (kind != 0 && kind != 1) return false;
    auto* physics = At<uint8_t*>(vehicle, kind ? 0x2C1C : 0x2C18);
    if (!physics) return false;
    Vec angles{};
    reinterpret_cast<void(__thiscall*)(void*, Vec*)>(0x4C9A40)(vehicle, &angles);
    angles.x = angles.z = 0.0f;   // level, heading kept
    if (heading) angles.y = *heading;
    const float yaw = angles.y / 57.2957795f, s = std::sin(yaw), c = std::cos(yaw);
    Vec to{aim.x + back.x * 350.0f, aim.y, aim.z + back.z * 350.0f};
    // the highest ground under it, so that no corner starts inside a slope
    float top = 0.0f;
    if (!Ground(to.x, to.y, to.z, 250.0f, top)) return false;
    const float middle = top;
    dslog::Write("[dev]  ground %.2f, hit %p kind %d", top, g_what, g_what ? *reinterpret_cast<int*>(static_cast<uint8_t*>(g_what) + 4) : -1);
    for (int i = 0; i < 4; ++i) {
        const float along = i & 1 ? 350.0f : -350.0f, across = i & 2 ? 170.0f : -170.0f;
        float h;
        if (Ground(to.x + s * along + c * across, middle, to.z + c * along - s * across, 250.0f, h) && h > top) top = h, dslog::Write("[dev]  corner %d: %.2f, hit %p", i, h, g_what);
    }
    to.y = top + 60.0f;

    const Vec old = Place(vehicle);
    reinterpret_cast<void(__thiscall*)(void*, Vec*, int, int, float, int)>(0x4C9F20)(vehicle, &to, 1, 1, 800.0f, 0);
    if (!Near(Place(vehicle), to)) return false;
    reinterpret_cast<void(__thiscall*)(void*, Vec*, Vec*)>(0x442650)(vehicle, &to, &angles);
    const bool awake = At<int>(physics, 8) != 0;
    if (kind) {
        Stop(At<void*>(physics, 0xEB8), awake);
    } else {
        Stop(At<void*>(physics, 0xDE8), awake);
        for (int i = 0; i < At<int>(physics, 0x64) && i < 16; ++i)
            if (void* wheel = At<void*>(physics, 0x84 + i * 0xC0)) Stop(wheel, awake);
    }
    // places it remembers itself (+0x240, +0x384, +0x390: its sound, what decides when its parts are drawn)
    for (uint32_t o = 0; o + 12 <= 0x2CD8; o += 4) {
        Vec& v = At<Vec>(vehicle, o);
        if (std::fabs(v.x - old.x) < 1500 && std::fabs(v.y - old.y) < 1500 && std::fabs(v.z - old.z) < 1500) {
            v = {v.x + to.x - old.x, v.y + to.y - old.y, v.z + to.z - old.z};
            o += 8;
        }
    }
    dslog::Write("Teleport: vehicle %d from %.0f %.0f %.0f to %.0f %.0f %.0f", At<int>(vehicle, 8), old.x, old.y, old.z, to.x, to.y, to.z);
    return true;
}

bool Teleport(int player, const float* camera, const float* turned) {
    __try {
        auto* soldier = Global<uint8_t*>(kBlock0 + player * 0x478 + 0x310);
        if (!soldier || At<float>(soldier, 0x54) <= 0.0f || g_zones.empty()) return false;
        const float pitch = turned[0] / 57.2957795f, yaw = turned[1] / 57.2957795f;
        const Vec look{std::sin(yaw) * std::cos(pitch), -std::sin(pitch), std::cos(yaw) * std::cos(pitch)};
        const Vec eye{camera[0], camera[1], camera[2]};
        Vec aim;
        if (!Hit(eye, {eye.x + look.x * 100000.0f, eye.y + look.y * 100000.0f, eye.z + look.z * 100000.0f}, aim)) return false;
        const Vec back{-look.x, -look.y, -look.z};   // a little towards the camera, out of a wall
        if (auto* vehicle = At<uint8_t*>(soldier, 0x267C)) return MoveVehicle(vehicle, aim, back);
        Vec to{aim.x + back.x * 60.0f, aim.y, aim.z + back.z * 60.0f};
        if (!Ground(to.x, to.y, to.z, 150.0f, to.y)) return false;
        to.y += 5.0f;
        const Vec old = Place(soldier);
        reinterpret_cast<void(__thiscall*)(void*, Vec*, int, int, float, int)>(0x49CE70)(soldier, &to, 1, 1, 800.0f, 0);
        dslog::Write("Teleport: soldier from %.0f %.0f %.0f to %.0f %.0f %.0f", old.x, old.y, old.z, to.x, to.y, to.z);
        return Near(Place(soldier), to);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        dslog::Write("[fail] Teleport: exception");
        return false;
    }
}

// --- for scripts ---
// A soldier's or vehicle's object by its script id, nullptr if there is none.
uint8_t* Object(int id) {
    void* manager = Global<void*>(0x63C9A0);
    return manager ? reinterpret_cast<uint8_t*(__thiscall*)(void*, int)>(0x4CA660)(manager, id) : nullptr;
}

struct Aim {
    Vec at;
    float yaw;
    uint8_t* zone;
};

bool AimPoint(int player, Aim& out) {
    __try {
        const float *camera = ::g_eye, *turned = ::g_angles;
        if (Linked()) camera = g_cams[player].eye, turned = g_cams[player].angles;
        if (!(Linked() ? g_cams[player].flying : g_flying) || g_zones.empty()) return false;
        const float pitch = turned[0] / 57.2957795f, yaw = turned[1] / 57.2957795f;
        const Vec look{std::sin(yaw) * std::cos(pitch), -std::sin(pitch), std::cos(yaw) * std::cos(pitch)};
        const Vec eye{camera[0], camera[1], camera[2]};
        Vec aim;
        if (!Hit(eye, {eye.x + look.x * 100000.0f, eye.y + look.y * 100000.0f, eye.z + look.z * 100000.0f}, aim, &out.zone)) return false;
        // off a wall, then down to the ground there
        Vec ground, from{aim.x - look.x * 60.0f, aim.y + 150.0f, aim.z - look.z * 60.0f};
        if (!Hit(from, {from.x, from.y - 10000.0f, from.z}, ground, &out.zone)) return false;
        out.at = ground, out.yaw = turned[1];
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

int Fault(EXCEPTION_POINTERS* e) {
    const auto& c = *e->ContextRecord;
    dslog::Write("[dev]  fault %08X at %08X, address %08X, eax %08X ecx %08X edx %08X esi %08X edi %08X", e->ExceptionRecord->ExceptionCode, c.Eip,
                 e->ExceptionRecord->NumberParameters > 1 ? static_cast<uint32_t>(e->ExceptionRecord->ExceptionInformation[1]) : 0, c.Eax, c.Ecx, c.Edx, c.Esi, c.Edi);
    char line[200] = "";
    int n = 0;
    for (auto* p = reinterpret_cast<uint32_t*>(c.Esp), *end = p + 200; p < end && n < 150; ++p)
        if (*p > 0x401000 && *p < 0x5D7000 && *reinterpret_cast<uint8_t*>(*p - 5) == 0xE8) n += snprintf(line + n, sizeof line - n, " %X", *p);
    dslog::Write("[dev]  called from%s", line);
    return 0;
}

// The level's zones, from where a player stands. (Until 0.2 from object 0, which not every mission has: in Mission 4 the units begin
// at 2, no zone was ever found and nowhere was there room for a vehicle.) Both PCs start from the same soldier.
void CollectFrom(uint8_t* other) {
    g_zones.clear(), g_zonesDirty = true;
    for (int p = 0; p < 4 && g_zones.empty(); ++p)
        if (uint8_t* soldier = Global<uint8_t*>(kBlock0 + p * 0x478 + 0x310)) CollectZones(At<uint8_t*>(soldier, 0x1C));
    if (g_zones.empty() && other) CollectZones(At<uint8_t*>(other, 0x1C));
}

bool PlaceAt(int id, const Vec& at, float yaw) {
    __try {
        uint8_t* object = Object(id);
        if (!object) return false;
        if (!g_flying && !AnyFlying()) {   // the camera collects them only while it flies
            CollectFrom(object);
        }
        if (g_zones.empty()) return false;
        if (At<int>(object, 4) == 0) return MoveVehicle(object, at, {0, 0, 0}, &yaw);
        if (At<int>(object, 4) != 1) return false;
        Vec to{at.x, at.y + 5.0f, at.z};
        reinterpret_cast<void(__thiscall*)(void*, Vec*, int, int, float, int)>(0x49CE70)(object, &to, 1, 1, 800.0f, 0);
        return Near(Place(object), to);
    } __except (Fault(GetExceptionInformation()), EXCEPTION_EXECUTE_HANDLER) {
        dslog::Write("[fail] place_at %d: exception", id);
        return false;
    }
}

// The way a mission seats the crew named in its scene (0x438483..0x43849B): FUN_00442300 (vehicle; seat, kind*, index*) turns
// the seat number (0 driver, then the guns, then passengers) into the game's pair if it is free, FUN_00433f00 mounts.
bool Seat(int soldier, int vehicle, int seat) {
    __try {
        uint8_t *man = Object(soldier), *into = Object(vehicle);
        if (!man || !into || At<int>(man, 4) != 1 || At<int>(into, 4) != 0 || At<uint8_t*>(man, 0x267C) || !At<void*>(into, 0x2608))
            return false;
        int kind = 0, index = 0;
        if (!reinterpret_cast<int(__thiscall*)(void*, int, int*, int*)>(0x442300)(into, seat, &kind, &index)) {
            dslog::Write("Seat: %d in %d, seat %d (kind %d, %d) is taken or missing", soldier, vehicle, seat, kind, index);
            return false;
        }
        reinterpret_cast<int(__thiscall*)(void*, void*, int, int, int)>(0x433F00)(man, into, kind, index, 0);
        if (At<uint8_t*>(man, 0x267C) != into)
            dslog::Write("Seat: %d in %d, seat %d (kind %d, %d) refused, vehicle's health %.0f, team %d, his %d", soldier, vehicle, seat, kind, index,
                         At<float>(into, 0x54), At<int>(into, 0x3C), At<int>(man, 0x3C));
        return At<uint8_t*>(man, 0x267C) == into;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        dslog::Write("[fail] seat %d in %d: exception", soldier, vehicle);
        return false;
    }
}

// He died in it: the game's own way out (0x42E890 -> 0x43CA60) finds no seat or no room beside a wreck, and he'd stay its passenger for good.
// Its seat is freed by hand, then the second half of that way out is run: model, gun and flags as on foot.
bool Unseat(int soldier) {
    __try {
        uint8_t* man = Object(soldier);
        if (!man || At<int>(man, 4) != 1) return false;
        uint8_t* from = At<uint8_t*>(man, 0x267C);
        if (!from) return true;
        uint8_t** seats = At<uint8_t**>(from, 0x2608);
        const int count = *(At<uint8_t*>(At<uint8_t*>(from, 0x24), 0x80) + 0x40);
        for (int i = 0; seats && i < count; ++i)
            if (seats[i] == man) seats[i] = nullptr;
        reinterpret_cast<void(__thiscall*)(void*)>(0x42E8F0)(man);
        return !At<uint8_t*>(man, 0x267C);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        dslog::Write("[fail] unseat %d: exception", soldier);
        return false;
    }
}

// Another vehicle in play, ours or the mission's, within `reach` cm (level) of the spot?
bool VehicleNear(int self, float x, float z, float reach) {
    for (int id = 0; id < 1000; ++id) {
        uint8_t* o = id == self ? nullptr : Object(id);
        if (!o || At<int>(o, 4) != 0 || !(At<uint32_t>(o, 0xC) & 1) || !At<uint8_t*>(o, 0x2C)) continue;
        const Vec& at = Place(o);
        if ((at.x - x) * (at.x - x) + (at.z - z) * (at.z - z) < reach * reach) return true;
    }
    return false;
}

// Is there room for a vehicle (8 x 4 m, turned by `heading` degrees) at x, z, seen from someone at `from`? The ground's height and zone;
// else why not. `skip`: how far from him the line of sight starts (his own body, the vehicle he sits in).
const char* Room(int self, const Vec& from, float x, float z, float heading, float skip, bool strict, float& height, uint8_t*& zone) {
    __try {
        Vec ground;
        if (!Hit({x, from.y + 300.0f, z}, {x, from.y - 1500.0f, z}, ground, &zone)) return "no ground";
        if (strict && std::fabs(ground.y - from.y) > 500.0f) return "far above or below";
        if (VehicleNear(self, x, z, 750.0f)) return "a vehicle";
        const float dx = x - from.x, dz = z - from.z, way = std::sqrt(dx * dx + dz * dz);
        if (way > skip) {   // both ways: a surface is only met from its front
            const Vec eye{from.x + dx / way * skip, from.y + 160.0f, from.z + dz / way * skip}, there{x, ground.y + 160.0f, z};
            Vec hit;
            if (Hit(eye, there, hit) || Hit(there, eye, hit)) return "something between";
        }
        const float yaw = heading / 57.2957795f, s = std::sin(yaw), c = std::cos(yaw);
        float low = ground.y, high = ground.y;
        Vec corner[8];
        static const float spots[8][2] = {{400, 200}, {400, 0}, {400, -200}, {0, -200}, {-400, -200}, {-400, 0}, {-400, 200}, {0, 200}};
        for (int i = 0; i < 8; ++i) {
            const float cx = x + s * spots[i][0] + c * spots[i][1], cz = z + c * spots[i][0] - s * spots[i][1];
            Vec g;
            if (!Hit({cx, ground.y + 300.0f, cz}, {cx, ground.y - 600.0f, cz}, g)) return "no ground under a corner";
            corner[i] = g, low = std::fmin(low, g.y), high = std::fmax(high, g.y);
        }
        if (high - low > (strict ? 170.0f : 300.0f)) return "too steep";
        for (int i = 0; i < 8; ++i) {   // round the edge and across, a metre and a half up: posts, walls, rocks
            Vec a = corner[i], b = corner[(i + 1) % 8], o = corner[(i + 4) % 8], hit;
            a.y = b.y = o.y = high + 120.0f;
            if (Hit(a, b, hit) || Hit(b, a, hit) || Hit(a, o, hit)) return "something stands there";
        }
        Vec roof;
        if (Hit({x, high + 60.0f, z}, {x, high + 450.0f, z}, roof)) return "a roof";
        height = ground.y;
        return nullptr;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        dslog::Write("[fail] room: exception");
        return "exception";
    }
}

int PlayerArgument(lua_State* L) {
    const int player = static_cast<int>(luaL_optinteger(L, 1, 0));
    luaL_argcheck(L, player >= 0 && player < 4, 1, "player 0 to 3 expected");
    return player;
}
// game.free_camera([player]): is player 1 (0) or online player 2 (1) flying it?
int LuaFreeCamera(lua_State* L) {
    const int player = PlayerArgument(L);
    lua_pushboolean(L, Linked() ? g_cams[player].flying : g_flying && !player);
    return 1;
}
// game.camera_aim([player]): x, y, z of the ground in the middle of the screen, the camera's heading, the zone there; nil if none.
int LuaCameraAim(lua_State* L) {
    Aim aim{};
    if (!AimPoint(PlayerArgument(L), aim)) return 0;
    for (float v : {aim.at.x, aim.at.y, aim.at.z, aim.yaw}) lua_pushnumber(L, v);
    lua_pushinteger(L, static_cast<lua_Integer>(reinterpret_cast<uintptr_t>(aim.zone)));
    return 5;
}
// game.place_at(id, x, y, z[, yaw]): a soldier or vehicle in play, moved there with its physics.
int LuaPlaceAt(lua_State* L) {
    const Vec at{static_cast<float>(luaL_checknumber(L, 2)), static_cast<float>(luaL_checknumber(L, 3)), static_cast<float>(luaL_checknumber(L, 4))};
    lua_pushboolean(L, PlaceAt(static_cast<int>(luaL_checkinteger(L, 1)), at, static_cast<float>(luaL_optnumber(L, 5, 0))));
    return 1;
}
// game.seat(soldier, vehicle, seat): sits him there at once; false if the seat is taken or there is none.
int LuaSeat(lua_State* L) {
    lua_pushboolean(L, Seat(static_cast<int>(luaL_checkinteger(L, 1)), static_cast<int>(luaL_checkinteger(L, 2)),
                            static_cast<int>(luaL_checkinteger(L, 3))));
    return 1;
}

// game.spot(vehicle, x, y, z, to x, to z, heading, skip, strict, first): height of the ground and its zone, or nil and why there is no room.
int LuaSpot(lua_State* L) {
    float n[9];
    for (int i = 1; i < 9; ++i) n[i] = i < 1 ? 0 : static_cast<float>(luaL_checknumber(L, i));
    if (lua_toboolean(L, 10) && !g_flying && !AnyFlying()) {   // the camera collects them only while it flies
        CollectFrom(Object(static_cast<int>(n[1])));
    }
    float height = 0;
    uint8_t* zone = nullptr;
    const char* why = Room(static_cast<int>(n[1]), {n[2], n[3], n[4]}, n[5], n[6], n[7], n[8], lua_toboolean(L, 9) != 0, height, zone);
    if (why) return lua_pushnil(L), lua_pushstring(L, why), 2;
    lua_pushnumber(L, height);
    lua_pushinteger(L, static_cast<lua_Integer>(reinterpret_cast<uintptr_t>(zone)));
    return 2;
}
// game.vehicle_near(vehicle, x, z): does another one stand within 7 m?
int LuaVehicleNear(lua_State* L) {
    lua_pushboolean(L, VehicleNear(static_cast<int>(luaL_checkinteger(L, 1)), static_cast<float>(luaL_checknumber(L, 2)), static_cast<float>(luaL_checknumber(L, 3)), 700.0f));
    return 1;
}
// game.mend(vehicle): a wreck whole again, before it is brought back: FUN_00438930 is what the game itself does with one that returns in a
// network match (its fire and smoke end, its parts are swapped back, full health). It leaves the engine's sound range (+0x2638) at 0.
int LuaMend(lua_State* L) {
    __try {
        uint8_t* o = Object(static_cast<int>(luaL_checkinteger(L, 1)));
        if (o && At<uint32_t>(o, 0) == 0x5D8A58 && At<float>(o, 0x54) <= 0.0f) {
            reinterpret_cast<int(__thiscall*)(void*)>(0x438930)(o);
            At<float>(o, 0x2638) = At<float>(At<uint8_t*>(At<uint8_t*>(o, 0x24), 0x80), 0x74);
            dslog::Write("Vehicle %d mended, health %.0f", At<int>(o, 8), At<float>(o, 0x54));
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        dslog::Write("[fail] mend: exception");
    }
    return 0;
}
// game.wreck(vehicle): test runs only, destroys it as a shell would.
int LuaWreck(lua_State* L) {
    uint8_t* o = features::ProbeTest() ? Object(static_cast<int>(luaL_checkinteger(L, 1))) : nullptr;
    if (o && At<int>(o, 4) == 0) reinterpret_cast<void(__thiscall*)(void*, int, void*, int)>(0x43E880)(o, 5000, nullptr, 0);
    return 0;
}
// game.unseat(soldier): out of a vehicle he died in; true if he sits in none any more.
int LuaUnseat(lua_State* L) {
    lua_pushboolean(L, Unseat(static_cast<int>(luaL_checkinteger(L, 1))));
    return 1;
}

void DrawAim() {
    const auto* renderer = Global<uint8_t*>(0x63C924);
    const bool online = Linked();
    if (!(online ? features::Flying(features::NetPlayer()) : g_flying) || !renderer) return;
    const DWORD since = online ? g_cams[features::NetPlayer()].failed : g_failed;
    const int w = *reinterpret_cast<const int*>(renderer + 0x40688), h = *reinterpret_cast<const int*>(renderer + 0x4068C);   // the picture, not the window
    const float x = std::floor(w / 2.0f), y = std::floor(h / 2.0f), t = std::floor(h / 540.0f) + 1;
    const float gap = std::floor(h * 0.006f), len = std::floor(h * 0.012f);
    const float bars[4][4] = {{x - gap - len, y, len, t}, {x + gap + t, y, len, t}, {x, y - gap - len, t, len}, {x, y + gap + t, t, len}};
    const bool failed = since && GetTickCount() - since < 2000;
    overlay::FillRects(bars, 4, failed ? 0xF0FF5040 : 0xF0FFFFFF);
    void* font = Global<void*>(0x60EDB8);
    if (!font) return;
    char text[64] = "CAN'T TELEPORT THERE";
    if (!failed) snprintf(text, sizeof text, features::NetPlayers() >= 2 && !features::KeyboardInUse() ? "%s  TELEPORT HERE" : "%s: TELEPORT HERE",
                          features::NetPlayers() >= 2 ? features::KeyText("teleport") : "SPACE");   // (alone the pad has no button for it)
    overlay::DrawLabel(font, text, (w - overlay::TextWidth(font, text)) / 2, static_cast<int>(h * 0.95f), 0xFFFFFFFF);
}

}  // namespace

void features::NoteView(const float* eye, const float* angles) {
    for (int i = 0; i < 3; ++i) g_eye[i] = eye[i], g_angles[i] = angles[i];
}

// The game's walk over the active vehicles (FUN_004016f0): one outside the map removes itself while it is updated. If it was
// the only one, the walk's current entry is empty then, and the game read from it. Leave the walk instead.
__declspec(naked) void NextVehicle() {
    __asm {
        test ecx, ecx
        jz gone
        mov eax, 0x43EC40
        jmp eax
    gone:
        add esp, 4
        mov eax, 0x4017C1
        jmp eax
    }
}

// FUN_004cd1f0 lets go of the part somebody is attached to. A dead crewman called again may still hang on his vehicle's wreck:
// another model, without parts (kind not 4), and the game crashed.
void __fastcall LetGo(uint8_t* parent, void*, int part) {
    auto* model = parent ? At<uint8_t*>(parent, 0xC8) : nullptr;
    if (model && At<int>(model, 8) == 4) reinterpret_cast<void(__thiscall*)(void*, int)>(0x502E60)(parent, part);
}

void features::ApplyFreeCam() {
    static bool done = false;
    if (done) return;
    done = true;
    overlay::AddLateDraw(&DrawAim);
    if (!patch::HookCall(0x4CD24A, reinterpret_cast<const void*>(&LetGo), 0x502E60))
        dslog::Write("[fail] Free camera: detach call at 0x004CD24A not recognised");
    if (!patch::HookCall(0x40174A, reinterpret_cast<const void*>(&NextVehicle), 0x43EC40))
        dslog::Write("[fail] Free camera: vehicle list call at 0x0040174A not recognised");
    if (!patch::HookCall(kZoneDrawCall, reinterpret_cast<const void*>(&DrawZones), kZoneDraw))
        dslog::Write("[fail] Free camera: zone draw call at 0x%08X not recognised - far zones stay hidden", kZoneDrawCall);
}

// game.view_yaw([player]) -> where player 0 or 1 looks, degrees, 0 = +z, 90 = +x, the same on both PCs of an online game; nil offline
int LuaViewYaw(lua_State* L) {
    float yaw = 0.0f;
    if (features::NetYaw(static_cast<int>(luaL_optinteger(L, 1, 0)), yaw)) lua_pushnumber(L, yaw);
    else lua_pushnil(L);
    return 1;
}
void features::RegisterFreeCamFunctions(lua_State* L) {
    lua_pushcfunction(L, LuaViewYaw);
    lua_setfield(L, -2, "view_yaw");
    const luaL_Reg all[] = {{"free_camera", LuaFreeCamera}, {"camera_aim", LuaCameraAim}, {"place_at", LuaPlaceAt}, {"seat", LuaSeat}, {"unseat", LuaUnseat}, {"mend", LuaMend}, {"wreck", LuaWreck}, {"spot", LuaSpot}, {"vehicle_near", LuaVehicleNear}};
    for (const luaL_Reg& f : all) {
        lua_pushcfunction(L, f.func);
        lua_setfield(L, -2, f.name);
    }
}

bool features::Flying(int player) { return Linked() && player >= 0 && player < 4 && g_cams[player].flying; }
bool features::NetHandsOff(int player) { return Flying(player) || (Linked() && CustomiseOpen()); }
bool features::HudUnseen() { return Linked() && (Flying(NetPlayer()) || LoadoutOf(NetPlayer())); }

bool features::FreeCamView(float* eye, float* angles) {
    const int viewer = Linked() ? Viewer() : -1;
    if (viewer < 0 || !g_cams[viewer].flying) return false;
    const Cam& c = g_cams[viewer];
    for (int i = 0; i < 3; ++i) eye[i] = c.eye[i], angles[i] = c.angles[i];
    if (viewer == NetPlayer()) {   // turned at once by what is on its way already
        float turn, tilt;
        NetAhead(turn, tilt);
        angles[0] = std::fmin(89.0f, std::fmax(-89.0f, angles[0] + tilt)), angles[1] += turn;
    }
    return true;
}

// This PC's player: his keys and pad go to both PCs. Turning is in degrees, 0.2 per step of the mouse as the debug camera has it.
void features::ReadFreeCam(uint16_t& keys, int8_t& side, int8_t& ahead, float& turn, float& tilt) {
    if (!Linked() || !GameFocused()) return;
    if (KeyHeld(VK_F7) && !KeyHeld(VK_CONTROL)) keys |= kLoadoutKey;
    if (BreathHeld()) keys |= kHoldBreath;
    if (!CheatsUnlocked()) return;
    padio::JoyState pad{};
    const bool havePad = padio::Fill(0, pad);
    const uint32_t buttons = ReadJoystick(0);
    if (KeyHeld(VK_F6) || ((buttons & (1u << 9)) && (buttons & (1u << 10)))) keys |= kCamToggle;
    if (!Flying(NetPlayer())) return;
    if (KeyHeld(VK_SPACE) || ((buttons & (1u << 2)) && !PadMenuOpen())) keys |= kCamPlace;
    if (KeyHeld('E')) keys |= kCamUp;
    if (KeyHeld('Q')) keys |= kCamDown;
    if (KeyHeld(VK_SHIFT)) keys |= kCamFast;
    float x = (KeyHeld('D') ? 1.0f : 0.0f) - (KeyHeld('A') ? 1.0f : 0.0f), y = (KeyHeld('W') ? 1.0f : 0.0f) - (KeyHeld('S') ? 1.0f : 0.0f);
    turn = Global<LONG>(kMouse) * 0.2f, tilt = Global<LONG>(kMouse + 4) * (Global<int>(kBlock0 + NetPlayer() * 0x478 + 0x444) ? -0.2f : 0.2f);
    if (havePad) {
        x += pad.x / 128.0f, y -= pad.y / 128.0f;
        turn += pad.z * 0.02f, tilt += pad.rz * 0.02f;
        if (pad.buttons[5] & 0x80) keys |= kCamUp;
        if (pad.buttons[4] & 0x80) keys |= kCamDown;
        if (pad.buttons[6] & 0x80) keys |= kCamFast;
    }
    auto percent = [](float v) { return static_cast<int8_t>(std::fmin(1.0f, std::fmax(-1.0f, v)) * 100.0f); };
    side = percent(x), ahead = percent(y);
}

void features::ForgetFreeCams() { for (Cam& c : g_cams) c = {}; }
void features::ForgetFreeCam(int player) { g_cams[player] = {}; }

void FlyOnline(int player) {
    Cam& c = g_cams[player];
    uint16_t keys = 0;
    float side = 0, ahead = 0, turn = 0, tilt = 0;
    if (!features::NetCam(player, keys, side, ahead, turn, tilt)) return;
    auto* block = reinterpret_cast<uint8_t*>(kBlock0 + player * 0x478);
    auto* soldier = At<uint8_t*>(block, 0x310);
    auto* game = reinterpret_cast<uint8_t*(__cdecl*)(int)>(kPlayer)(player);
    const auto* world = Global<uint8_t*>(kWorld);
    const bool can = soldier && At<float>(soldier, 0x54) > 0.0f && game && At<int>(game, 8) == 1 && InMission() && Global<int>(kFrontEndState) == kInGame &&
                     world && !(world[0x1B8C] & 1) && !features::LoadoutOf(player);
    const bool fresh = (keys & features::kCamToggle) && !c.down;
    c.down = keys & features::kCamToggle;
    if (c.flying ? !can || fresh : false) {
        c.flying = c.arrived = false;
        dslog::Write("Free camera: player %d back to his soldier", player + 1);
        return;
    }
    if (!c.flying) {
        if (!can || !fresh) return;
        auto* cameras = Global<uint8_t*>(0x63C9D8);
        if (!cameras) return;
        const int id = At<int>(cameras, 0xEC0C + player * 4);
        const float* eye = reinterpret_cast<const float*(__thiscall*)(void*, int)>(0x4D8360)(cameras, id);
        const float* angles = reinterpret_cast<const float*(__thiscall*)(void*, int)>(0x4D8390)(cameras, id);
        for (int i = 0; i < 3; ++i) c.eye[i] = eye[i], c.angles[i] = angles[i];
        c.angles[2] = 0.0f;
        c.angles[0] = c.angles[0] - 360.0f * std::floor((c.angles[0] + 180.0f) / 360.0f);
        for (float v : {c.eye[0], c.eye[1], c.eye[2], c.angles[0], c.angles[1]})
            if (!std::isfinite(v)) return;
        c.flying = true, c.arrived = false, c.space = true, c.failed = 0;
        CollectZones(At<uint8_t*>(soldier, 0x1C));
        dslog::Write("Free camera: player %d flies from %.2f %.2f %.2f, looking %.2f %.2f", player + 1, c.eye[0], c.eye[1], c.eye[2], c.angles[0], c.angles[1]);
        return;
    }
    // Space: there, and back to the soldier once the key is up again, or he would act on it.
    const bool space = keys & features::kCamPlace;
    if (space && !c.space && !c.arrived) c.arrived = Teleport(player, c.eye, c.angles), c.failed = c.arrived ? 0 : GetTickCount();
    c.space = space;
    if (c.arrived) {
        if (!space) c.flying = c.arrived = false;
        return;
    }
    c.angles[0] = std::fmin(89.0f, std::fmax(-89.0f, c.angles[0] + tilt));
    c.angles[1] += turn, c.angles[1] -= 360.0f * std::floor((c.angles[1] + 180.0f) / 360.0f);
    const float pitch = c.angles[0] / 57.2957795f, yaw = c.angles[1] / 57.2957795f;
    const float up = (keys & features::kCamUp ? 1.0f : 0.0f) - (keys & features::kCamDown ? 1.0f : 0.0f);
    const float step = (keys & features::kCamFast ? 2000.0f : 500.0f) / 60.0f;   // cm a frame: 5 m/s, 20 m/s
    const float sy = std::sin(yaw), cy = std::cos(yaw), sp = std::sin(pitch), cp = std::cos(pitch);
    c.eye[0] += (sy * cp * ahead + cy * side + sy * sp * up) * step;
    c.eye[1] += (-sp * ahead + cp * up) * step;
    c.eye[2] += (cy * cp * ahead - sy * side + cy * sp * up) * step;
}

bool features::FreeCamActive() { return g_flying || Flying(NetPlayer()); }
bool features::HudHidden() { return !Linked() && (g_flying || CustomiseHidesHud()); }   // (online: HudUnseen)

void features::OnFrameFreeCam() {
    if (NetPlayers()) {
        for (int i = 0; i < NetPlayers(); ++i) FlyOnline(i);
        return;
    }
    if (g_flying && (!InMission() || Mode() != 3)) Detach(false);   // level ended / camera switched back elsewhere
    if (!CheatsUnlocked() || !InMission() || Global<int>(kFrontEndState) != kInGame || !Focused()) {
        g_wasDown = true;   // the toggle needs a fresh press once play resumes
        return;
    }
    const int mode = Mode();
    padio::JoyState pad{};
    const int joystick = g_flying ? g_savedJoystick : Global<int>(kBlock0Joystick);
    const bool havePad = joystick >= 0 && padio::Fill(joystick, pad);
    const uint32_t buttons = joystick >= 0 ? ReadJoystick(joystick) : 0;
    // Esc / Start leave the camera too (the pause key can't reach the game while its input block is off).
    const bool down = Key(VK_F6) || ((buttons & (1u << 9)) && (buttons & (1u << 10))) ||
                      (g_flying && (Key(VK_ESCAPE) || (buttons & (1u << 11))));
    if (down && !g_wasDown && (mode == 1 || mode == 3)) {
        dslog::Write("Free camera: toggle (F6 %d, joystick %d buttons 0x%X)", Key(VK_F6), joystick, buttons);
        Toggle();
    }
    g_wasDown = down;
    if (Mode() != 3) {
        Detach(false);
        return;
    }
    Detach(true);

    // Space: there. The view goes back when the key is up again, or the soldier would act on it.
    static bool space = false, arrived = false;
    const bool pressed = Key(VK_SPACE);
    if (pressed && !space) {
        arrived = Teleport(0, g_eye, g_angles);
        g_failed = arrived ? 0 : GetTickCount();
    }
    space = pressed;
    if (arrived && !pressed) {
        arrived = false;
        Toggle();
        if (Mode() != 3) Detach(false);
        return;
    }

    // Movement: forward / back, sideways, up / down in the camera's own directions.
    float fwd = 0, side = 0, up = 0;
    if (Key('W')) fwd += 1;
    if (Key('S')) fwd -= 1;
    if (Key('D')) side += 1;
    if (Key('A')) side -= 1;
    if (Key('E')) up += 1;
    if (Key('Q')) up -= 1;
    bool fast = Key(VK_SHIFT);
    if (havePad) {
        fwd -= pad.y / 128.0f;
        side += pad.x / 128.0f;
        if (pad.buttons[5] & 0x80) up += 1;   // R2
        if (pad.buttons[4] & 0x80) up -= 1;   // L2
        if (pad.buttons[6] & 0x80) fast = true;
        // Right stick looks: added to the mouse movement the camera code reads this frame.
        Global<LONG>(kMouse) += static_cast<LONG>(pad.z / 10);
        Global<LONG>(kMouse + 4) += static_cast<LONG>(pad.rz / 10);
    }
    const float speed = fast ? 2.0f : 0.5f;   // per ms (x 1000 per second): 5 m/s, 20 m/s with Shift / L1
    const float* f = Vector(0x128);
    const float* s = Vector(0x134);
    const float* u = Vector(0x140);
    if (!f || !s || !u) return;
    float* vel = reinterpret_cast<float*>(kVelocity);
    for (int i = 0; i < 3; ++i) vel[i] = (f[i] * fwd + s[i] * side + u[i] * up) * speed;
}
