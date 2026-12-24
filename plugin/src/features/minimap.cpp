// The compass as a small map: the level's own map turns inside the ring, the soldiers on it are arrows that point where they
// look, the open objectives are numbered discs (at the ring's edge while they are further away), and the nearest one the
// mission is about has its name and distance under the ring.
//
// The game's radar is 0x477980 (block): the ring (picture 0x42 of the HUD sheet, 0x477AC7), then for every soldier it lets
// the player see a square of 2 or 4 pixels (0x477D94, ebx = the soldier, colours as arguments), one for the player himself
// (0x477E0D) and the yellow arrow to the nearest tracked objective (0x477E30 -> 0x477630). Who is seen, and when, stays its
// decision: only what is drawn is ours. Its squares lie at sin(d2 / R2) instead of d / R, which would not fit a map.
// Nothing here changes the game's state (online both PCs draw their own).
#include "features/features.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "core/log.h"
#include "core/patch.h"
#include "features/overlay.h"

namespace {
constexpr uint32_t kRing = 0x53DC30, kRingSite = 0x477AC7, kSquare = 0x4D2960, kDotSite = 0x477D94, kSelfSite = 0x477E0D,
                   kArrow = 0x477630, kArrowSite = 0x477E30, kRadar = 0x477980;
constexpr uint32_t kBlock0 = 0x60F5B8, kBlockSize = 0x478, kHudSheet = 0x60EE18, kDifficulty = 0x63C948;
constexpr float kInner = 41.5f, kPi = 3.14159265f;   // the ring's inside in the sheet's pixels
constexpr uint32_t kWhite = 0xFFFFFFFF, kGold = 0xFFFFC832, kGreen = 0xFF50E150, kRed = 0xFFEB3228, kBlue = 0xFF4696FF, kBlack = 0xFF000000;

template <class T> T& At(void* p, uint32_t offset) { return *reinterpret_cast<T*>(static_cast<uint8_t*>(p) + offset); }
struct Point { float x, y, u, v; };

bool g_on = false;
uint8_t* g_dot = nullptr;
float g_x = 0, g_y = 0, g_r = 0, g_scale = 1, g_range = 1, g_ox = 0, g_oy = 0;   // the ring on the screen; how far it shows; the view's corner
float g_at[3] = {}, g_sin = 0, g_cos = 1;

// How far the map shows, each player's own choice (MapZoom<n> in the registry); the last is as far as the game's radar does.
constexpr float kZooms[] = {3000, 5000, 8000, 0};
constexpr int kZoomCount = static_cast<int>(std::size(kZooms)), kZoomFirst = 1;
constexpr char kKey[] = "SOFTWARE\\Pivotal Games\\Conflict Desert Storm\\Enhancements";
struct Zoom {
    int level = -1;
    float now = 0;
    bool held = false;
    DWORD changed = 0, frame = 0;
} g_zooms[4];
int g_player = 0;
float g_radar = 1;   // how far the game's radar sees

float ZoomFor(int player, float radar) {
    Zoom& z = g_zooms[player];
    char name[16];
    snprintf(name, sizeof name, "MapZoom%d", player + 1);
    if (z.level < 0) {
        DWORD v = kZoomFirst, size = sizeof v;
        if (features::ProbeTest() || RegGetValueA(HKEY_LOCAL_MACHINE, kKey, name, RRF_RT_REG_DWORD, nullptr, &v, &size) != ERROR_SUCCESS || v >= kZoomCount) v = kZoomFirst;
        z.level = static_cast<int>(v);
    }
    const bool held = features::MapZoomHeld(player);
    if (held && !z.held) {
        z.level = (z.level + 1) % kZoomCount;
        if (kZooms[z.level] >= radar) z.level = kZoomCount - 1;   // (the same there)
        z.changed = GetTickCount() | 1;
        dslog::Write("Mini map: player %d zooms to step %d of %d", player + 1, z.level + 1, kZoomCount);
        HKEY key = nullptr;
        if (!features::ProbeTest() && RegCreateKeyExA(HKEY_LOCAL_MACHINE, kKey, 0, nullptr, 0, KEY_SET_VALUE, nullptr, &key, nullptr) == ERROR_SUCCESS) {
            const DWORD v = static_cast<DWORD>(z.level);
            RegSetValueExA(key, name, 0, REG_DWORD, reinterpret_cast<const BYTE*>(&v), sizeof v);
            RegCloseKey(key);
        }
    }
    z.held = held;
    const float to = kZooms[z.level] > 0 ? std::min(kZooms[z.level], radar) : radar;
    const float passed = static_cast<float>(GetTickCount() - z.frame) / 1000;
    z.frame = GetTickCount();
    z.now = z.now <= 0 || passed > 0.5f || std::fabs(z.now - to) < 20 ? to : z.now + (to - z.now) * std::min(1.0f, passed * 10);
    return z.now;
}

void Where(uint8_t* thing, float (&at)[3]) {
    auto* inst = At<uint8_t*>(thing, 0x2C);
    if (At<int>(inst, 0x1C8)) reinterpret_cast<void(__thiscall*)(void*, float*)>(0x4CD890)(inst, at);
    else memcpy(at, inst + 0xF4, sizeof at);
}
float Yaw(uint8_t* soldier) {
    auto* seat = At<uint8_t*>(soldier, 0x267C);
    float turned[3] = {};
    reinterpret_cast<void(__thiscall*)(void*, float*)>(0x4C9A40)(seat ? seat : soldier, turned);
    return turned[1] / 57.2957795f;
}
// From the player: how far right and up on the ring, in parts of its radius.
void Place(float x, float z, float& right, float& up) {
    const float dx = (x - g_at[0]) / g_range, dz = (z - g_at[2]) / g_range;
    right = dx * g_cos - dz * g_sin, up = dx * g_sin + dz * g_cos;
}

void Fan(void* texture, const std::vector<Point>& p, uint32_t colour) {   // a convex shape
    for (size_t i = 1; i + 1 < p.size(); ++i) {
        const Point* q[4] = {&p[i], &p[0], &p[i + 1], &p[i + 1]};
        float c[4][2], uv[4][2];
        for (int k = 0; k < 4; ++k) c[k][0] = q[k]->x + g_ox, c[k][1] = q[k]->y + g_oy, uv[k][0] = q[k]->u, uv[k][1] = q[k]->v;
        overlay::QueueScreenShape(texture, c, uv, colour);
    }
}
std::vector<Point> Disc(float x, float y, float r, int sides) {
    std::vector<Point> p;
    for (int i = 0; i < sides; ++i) {
        const float a = 2 * kPi * i / sides;
        p.push_back({x + r * std::sin(a), y - r * std::cos(a), 0, 0});
    }
    return p;
}
// Only the part with `side` * (u or v) >= side * edge.
std::vector<Point> Cut(const std::vector<Point>& p, float Point::*axis, float side, float edge) {
    std::vector<Point> out;
    for (size_t i = 0; i < p.size(); ++i) {
        const Point &a = p[i], &b = p[(i + 1) % p.size()];
        const float da = side * (a.*axis - edge), db = side * (b.*axis - edge);
        if (da >= 0) out.push_back(a);
        if ((da >= 0) != (db >= 0)) {
            const float t = da / (da - db);
            out.push_back({a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.u + (b.u - a.u) * t, a.v + (b.v - a.v) * t});
        }
    }
    return out;
}
void Map() {
    Fan(nullptr, Disc(g_x, g_y, g_r, 48), 0x90141812);
    void* texture;
    float uv[4];
    const float ox = *reinterpret_cast<float*>(0x6107D0), oz = *reinterpret_cast<float*>(0x6107D8),
                ex = *reinterpret_cast<float*>(0x6107C4), ez = *reinterpret_cast<float*>(0x6107CC);
    if (!features::LevelMap(texture, uv) || ex == 0 || ez == 0) return;
    std::vector<Point> p = Disc(g_x, g_y, g_r, 48);
    for (Point& q : p) {
        const float right = (q.x - g_x) / g_r * g_range, up = (g_y - q.y) / g_r * g_range;
        q.u = (g_at[0] + right * g_cos + up * g_sin - ox) / ex;
        q.v = 1.0f - (g_at[2] - right * g_sin + up * g_cos - oz) / ez;
    }
    p = Cut(p, &Point::u, 1, 0), p = Cut(p, &Point::u, -1, 1), p = Cut(p, &Point::v, 1, 0), p = Cut(p, &Point::v, -1, 1);
    for (Point& q : p) q.u = uv[0] + q.u * (uv[2] - uv[0]), q.v = uv[1] + q.v * (uv[3] - uv[1]);
    Fan(texture, p, 0xE0FFFFFF);
}

void Arrow(float right, float up, float turned, float size, uint32_t colour) {
    const float x = g_x + right * g_r, y = g_y - up * g_r, s = std::sin(turned), c = std::cos(turned);
    for (int pass = 0; pass < 2; ++pass) {
        const float k = size * g_scale * (pass ? 1.0f : 1.45f), low = pass ? 0.0f : 0.06f * k;
        const float shape[4][2] = {{-0.72f * k, -0.8f * k}, {0, k}, {0, -0.4f * k - low}, {0.72f * k, -0.8f * k}};   // left, tip, notch, right
        float at[4][2];
        const float uv[4][2] = {};
        for (int i = 0; i < 4; ++i)
            at[i][0] = g_ox + x + shape[i][0] * c + shape[i][1] * s, at[i][1] = g_oy + y + shape[i][0] * s - shape[i][1] * c;
        overlay::QueueScreenShape(nullptr, at, uv, pass ? colour : kBlack);
    }
}

void __fastcall Ring(uint8_t* sheet, void*, int picture, int x, int y, float turned) {
    const auto original = reinterpret_cast<void(__thiscall*)(void*, int, int, int, float)>(kRing);
    if (!g_on) return original(sheet, picture, x, y, turned);
    g_x = static_cast<float>(x), g_y = static_cast<float>(y), g_scale = At<float>(sheet, 0x24), g_r = kInner * g_scale;
    Map();
    overlay::Flush();
    original(sheet, picture, x, y, turned);
}

void __fastcall Dot(void* self, void*, int x, int y, int w, int h, uint32_t r, uint32_t g, uint32_t b, uint32_t a, int m, int n) {
    if (!g_on) return reinterpret_cast<void(__thiscall*)(void*, int, int, int, int, uint32_t, uint32_t, uint32_t, uint32_t, int, int)>(kSquare)(self, x, y, w, h, r, g, b, a, m, n);
    float at[3], right, up;
    Where(g_dot, at), Place(at[0], at[2], right, up);
    if (right * right + up * up > 0.92f) return;
    bool player = false;
    for (int i = 0; i < 4; ++i) player = player || (std::max(features::NetPlayers(), features::CoopPlayers()) > i && *reinterpret_cast<uint8_t**>(kBlock0 + i * kBlockSize + 0x310) == g_dot);
    const bool enemy = (r & 0xFF) && !(g & 0xFF);
    Arrow(right, up, Yaw(g_dot) - std::atan2(g_sin, g_cos), 5.0f, player ? kGold : enemy ? kRed : kGreen);
}
__declspec(naked) void DotStub() {
    __asm {
        mov g_dot, ebx
        jmp Dot
    }
}
void __fastcall Self(void* self, void*, int x, int y, int w, int h, uint32_t r, uint32_t g, uint32_t b, uint32_t a, int m, int n) {
    if (!g_on) return reinterpret_cast<void(__thiscall*)(void*, int, int, int, int, uint32_t, uint32_t, uint32_t, uint32_t, int, int)>(kSquare)(self, x, y, w, h, r, g, b, a, m, n);
    Arrow(0, 0, 0, 6.0f, kWhite);
}

void __fastcall Marks(uint8_t* block, void*, const float* centre, float radius) {
    if (!g_on) return reinterpret_cast<void(__thiscall*)(void*, const float*, float)>(kArrow)(block, centre, radius);
    static std::vector<features::ObjectiveMark> marks;
    static DWORD read = 0;
    if (GetTickCount() - read > 250) marks = features::ObjectiveMarks(), read = GetTickCount();
    struct Label { float x, y; char text[8]; };
    std::vector<Label> labels;
    const features::ObjectiveMark* about = nullptr;
    float nearest = 0;
    for (const auto& m : marks) {
        const float dx = m.x - g_at[0], dz = m.z - g_at[2], far_ = std::sqrt(dx * dx + dz * dz);
        if (!about || (m.tracked && !about->tracked) || (m.tracked == about->tracked && far_ < nearest)) about = &m, nearest = far_;
    }
    // One disc for the parts of an objective that lie together, and at the edge one for each objective (its nearest part). Discs
    // at the edge make room for each other. The one it is about is placed first and drawn last.
    struct Spot { float x, y, far_; const features::ObjectiveMark* mark; bool edge; };
    std::vector<Spot> spots;
    const float size = 6.5f * g_scale;
    std::vector<Spot> all;
    for (const auto& m : marks) {
        float right, up;
        Place(m.x, m.z, right, up);
        const float out = std::sqrt(right * right + up * up), k = out > 1 ? 1 / out : 1;
        all.push_back({g_x + right * k * g_r, g_y - up * k * g_r, out, &m, out > 1});
    }
    std::stable_sort(all.begin(), all.end(), [&](const Spot& a, const Spot& b) { return (a.mark == about) != (b.mark == about) ? a.mark == about : a.far_ < b.far_; });
    const auto near_ = [&](float x, float y, const Spot& o, float d) { return (x - o.x) * (x - o.x) + (y - o.y) * (y - o.y) < d * d; };
    for (Spot s : all) {
        bool same = false;
        for (const Spot& o : spots) same = same || (o.mark->number == s.mark->number && ((o.edge && s.edge) || near_(s.x, s.y, o, 1.5f * size)));
        if (same) continue;
        if (s.edge) {
            const float a = std::atan2(s.x - g_x, g_y - s.y);
            for (int step = 0; step < 5; ++step) {   // 0, +1, -1, +2, -2 discs along the edge
                const float b = a + ((step + 1) / 2) * (step & 1 ? 1 : -1) * 2.1f * size / g_r, x = g_x + g_r * std::sin(b), y = g_y - g_r * std::cos(b);
                bool free = true;
                for (const Spot& o : spots) free = free && !near_(x, y, o, 2.0f * size);
                if (free) { s.x = x, s.y = y; break; }
            }
        }
        spots.push_back(s);
    }
    for (size_t i = spots.size(); i-- > 0;) {
        const Spot& s = spots[i];
        Fan(nullptr, Disc(s.x, s.y, size + std::max(1.0f, g_scale), 20), kBlack);
        Fan(nullptr, Disc(s.x, s.y, size, 20), s.mark->tracked || s.mark == about ? kGold : kBlue);
        Label l{s.x, s.y, ""};
        snprintf(l.text, sizeof l.text, "%d", s.mark->number);
        labels.push_back(l);
    }
    overlay::Flush();
    void* font = *reinterpret_cast<void**>(0x60EDB4);
    if (!font) return;
    const float line = overlay::TextWidth(font, "0") * 1.7f;
    for (const Label& l : labels)
        overlay::DrawLabel(font, l.text, static_cast<int>(l.x - overlay::TextWidth(font, l.text) / 2.0f), static_cast<int>(l.y + line * 0.3f), kWhite);
    const float room = 3.2f * g_r;
    float y = g_y + g_r * 1.42f + line * 0.7f;
    if (const Zoom& z = g_zooms[g_player]; z.changed && GetTickCount() - z.changed < 1500) {   // just zoomed: how far it shows now
        char text[32];
        snprintf(text, sizeof text, "MAP  %.0f m", (kZooms[z.level] > 0 ? std::min(kZooms[z.level], g_radar) : g_radar) / 100);
        overlay::DrawLabel(font, text, static_cast<int>(g_x - overlay::TextWidth(font, text) / 2.0f), static_cast<int>(y), kWhite);
        return;
    }
    if (!about) return;
    char far_[24];
    snprintf(far_, sizeof far_, "%d m", static_cast<int>(nearest / 100 + 0.5f));
    std::string name = about->title;
    for (char& ch : name) ch = static_cast<char>(toupper(static_cast<unsigned char>(ch)));
    std::vector<std::string> rows;
    if (overlay::TextWidth(font, (name + "  " + far_).c_str()) <= room) rows = {name + "  " + far_};
    else rows = {name, far_};
    for (const std::string& row : rows) {
        overlay::DrawLabel(font, row.c_str(), static_cast<int>(g_x - overlay::TextWidth(font, row.c_str()) / 2.0f), static_cast<int>(y), kGold);
        y += line * 1.3f;
    }
}
}  // namespace

// Before the radar of `player` is drawn, in a view whose corner is at ox, oy.
void features::MiniMapFor(int player, float ox, float oy) {
    g_on = false;
    if (player < 0 || player > 3 || (NetPlayers() >= 2 && player != NetPlayer())) return;
    auto* soldier = *reinterpret_cast<uint8_t**>(kBlock0 + player * kBlockSize + 0x310);
    auto* rules = *reinterpret_cast<uint8_t**>(kDifficulty);
    auto* rule = rules ? At<uint8_t*>(rules, 0x1A58) : nullptr;
    if (!soldier || !At<void*>(soldier, 0x2C) || !rule) return;
    const float range = At<float>(rule, 0x10);
    if (!(range > 100.0f)) return;
    if (range != g_radar) dslog::Write("Mini map: the radar sees %.0f m, the level is %.0f x %.0f m", range / 100, *reinterpret_cast<float*>(0x6107C4) / 100, *reinterpret_cast<float*>(0x6107CC) / 100);
    g_player = player, g_radar = range, g_range = ZoomFor(player, range), g_ox = ox, g_oy = oy;
    Where(soldier, g_at);
    float turned[3] = {};
    reinterpret_cast<void(__thiscall*)(void*, float*)>(0x4C9A40)(soldier, turned);   // as the ring turns
    g_sin = std::sin(turned[1] / 57.2957795f), g_cos = std::cos(turned[1] / 57.2957795f);
    g_on = true;
}

void features::ApplyMiniMap() {
    if (!patch::HookCall(kRingSite, reinterpret_cast<const void*>(static_cast<void(__fastcall*)(uint8_t*, void*, int, int, int, float)>(&Ring)), kRing) || !patch::HookCall(kDotSite, reinterpret_cast<const void*>(&DotStub), kSquare) ||
        !patch::HookCall(kSelfSite, reinterpret_cast<const void*>(&Self), kSquare) || !patch::HookCall(kArrowSite, reinterpret_cast<const void*>(&Marks), kArrow))
        dslog::Write("[fail] Mini map");
}
