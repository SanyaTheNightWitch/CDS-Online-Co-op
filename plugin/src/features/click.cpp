// The mouse in menus: a click on the "<" or ">" beside a value changes it.
//
// The game's lists (vtable 0x5DAC7C) test clicks on arrows with 0x4E7F50 (left) / 0x4E7FD0 (right) against rectangles
// worked out when the screen opens, and only for on / off rows (item type 1) and sliders (2); rows with several values
// (type 4) weren't tested at all. Here both ask where the arrows were really drawn: every arrow goes through
// 0x474CE0(x, y, direction 0-3; 3 = left, 1 = right), whose 11 callers are hooked to note the place. Our own rows have
// "< value >" in their text: drawn by the lists' row text (0x456A70, at 0x456C27) or with overlay::DrawLabel.
// Pressed: the game's own state [0x754C0C], made from window messages (1 = just pressed, 4 = pressed and let go at once).
#include "features/click.h"

#include <windows.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "core/log.h"
#include "features/translate.h"
#include "core/patch.h"
#include "features/features.h"
#include "features/overlay.h"
#include "features/pausemenu.h"

namespace {
constexpr uint32_t kMouseX = 0x754C18, kMouseY = 0x754C1C, kDrawArrow = 0x474CE0, kHitLeft = 0x4E7F50, kHitRight = 0x4E7FD0;
constexpr uint32_t kArrowCalls[] = {0x402846, 0x402901, 0x4562C8, 0x456325, 0x4566E2, 0x45673E,
                                    0x45A137, 0x45A1FC, 0x4713A0, 0x4713EE, 0x49AE46};
constexpr uint32_t kRowText = 0x456C27, kDrawText = 0x53A7B0, kArrowSheet = 0x60EE1C, kCursorSheet = 0x60EE28;

struct Mark { float x0, y0, x1, y1; int dir, id; bool list; char text[20]; };
struct Marks { Mark m[48]; int n; } g_drawn, g_shown;   // of the frame being drawn, and of the one on the screen

template <class T>
T& At(void* base, uint32_t offset) { return *reinterpret_cast<T*>(static_cast<uint8_t*>(base) + offset); }

void Add(const Mark& m) {
    if (g_drawn.n < static_cast<int>(sizeof g_drawn.m / sizeof g_drawn.m[0])) g_drawn.m[g_drawn.n++] = m;
}
bool On(const Mark& m) { return click::In(m.x0, m.y0, m.x1 - m.x0, m.y1 - m.y0); }

void __cdecl DrawArrow(float x, float y, int kind) {
    if (void* sheet = *reinterpret_cast<void**>(kArrowSheet); sheet && (kind & 1)) {
        const float w = reinterpret_cast<float(__thiscall*)(void*, int)>(0x53C6D0)(sheet, 0), h = reinterpret_cast<float(__thiscall*)(void*, int)>(0x53C710)(sheet, 0);
        const float r = std::max(w, h) * 0.9f;
        Add({x - r, y - r, x + r, y + r, kind == 3 ? -1 : 1, 0, true});
    }
    reinterpret_cast<void(__cdecl*)(float, float, int)>(kDrawArrow)(x, y, kind);
}
void __fastcall RowText(void* font, void*, const char* text, int x, int y, int flags) {
    click::Note(font, text, x, y), overlay::NoteLabel(font, text, x, y);
    reinterpret_cast<void(__thiscall*)(void*, const char*, int, int, int)>(kDrawText)(font, text, x, y, flags);
}

// The game's test: whether the pointer is on that arrow of the selected row (which is the row under the pointer).
int Hit(void* list, int dir) {
    const int row = At<int16_t>(list, 0x28);
    if (!At<int>(list, 0x94) || row < 0 || row >= At<int16_t>(list, 0x26)) return 0;
    void* item = At<void**>(list, 0x2C)[row];
    const int type = At<int>(item, 0x20);
    if (type != 1 && type != 2 && type != 4) return 0;
    bool drawn = false;
    for (int i = 0; i < g_shown.n; ++i)
        if (const Mark& m = g_shown.m[i]; m.list && click::Y() >= m.y0 && click::Y() <= m.y1) {   // in this row
            drawn = true;
            if (m.dir == dir && On(m)) return 1;
        }
    if (drawn || type == 4) return 0;
    const int* r = &At<int>(item, dir < 0 ? (type == 1 ? 0x58 : 0x3C) : (type == 1 ? 0x48 : 0x2C));   // the "-" and "+" of a slider
#ifndef DS_DIST
    static int told = 0;
    if (testenv("DS_CLICK") && told++ < 8) dslog::Write("Test: row %d type %d, %s at %d %d - %d %d, pointer %d %d", row, type, dir < 0 ? "-" : "+", r[0], r[1], r[2], r[3], click::X(), click::Y());
#endif
    return click::X() >= r[0] && click::X() <= r[2] && click::Y() >= r[1] && click::Y() <= r[3];
}
int __fastcall HitLeft(void* list, void*) { return Hit(list, -1); }
int __fastcall HitRight(void* list, void*) { return Hit(list, 1); }

#ifndef DS_DIST
// Test runs: DS_CLICK = "<frames after the one before>:<n>L" / "<frame>:<n>R" / "<frame>:<x>x<y>", ...: clicks the n-th left / right arrow on the screen, or a place.
int g_testX = 1, g_testY = 1;
void Test() {
    static const char* at = testenv("DS_CLICK");
    static int frame = 0, up = 0, key = 0;
    const HWND wnd = *reinterpret_cast<HWND*>(0x606A60);
    ++frame;
    static const bool test = at != nullptr;
    if (test) *reinterpret_cast<int*>(kMouseX) = g_testX + frame / 4 % 2,   // (rows follow a pointer that moves)
         *reinterpret_cast<int*>(kMouseY) = g_testY;   // (the real mouse is only read in front)
    if (up && frame >= up) {
        if (key) PostMessageA(wnd, WM_KEYUP, MapVirtualKeyA(key & 0xFF, MAPVK_VSC_TO_VK), 0xC0000001 | key << 16), key = 0;
        else PostMessageA(wnd, WM_LBUTTONUP, 0, 0);
        up = 0;
    }
    if (!at || !*at || !wnd) return;
    const char* colon = strchr(at, ':');
    if (!colon || frame < atoi(at)) return;
    int n = 0, y = 0;
    char side = 0;
    if (colon[1] == 'w') {   // "1:w": waits for the co-op pause
        frame = 0;
        if (pausemenu::Shown()) at = strchr(at, ','), at = at ? at + 1 : nullptr;
        return;
    }
    if (colon[1] == 'k') {   // "200:k39": the key with this scan code (0x100 added = an extended one)
        key = strtoul(colon + 2, nullptr, 16);
        dslog::Write("Test: key %X", key);
        PostMessageA(wnd, WM_KEYDOWN, MapVirtualKeyA(key & 0xFF, MAPVK_VSC_TO_VK), key << 16 | 1), frame = 0, up = 5;
        at = strchr(at, ',');
        if (at) ++at;
        return;
    }
    if (sscanf_s(colon + 1, "%dx%d", &n, &y) == 2) g_testX = n, g_testY = y;
    else if (sscanf_s(colon + 1, "%d%c", &n, &side, 1) == 2) {
        int seen = 0;
        bool found = false;
        for (int i = 0; i < g_shown.n && !found; ++i)
            if (const Mark& m = g_shown.m[i]; m.dir == (side == 'L' ? -1 : 1) && seen++ == n)
                g_testX = static_cast<int>((m.x0 + m.x1) / 2), g_testY = static_cast<int>((m.y0 + m.y1) / 2), found = true;
        if (!found) return;   // not there yet
    }
    dslog::Write("Test: click at %d %d (%.12s), %d arrows on the screen", g_testX, g_testY, colon + 1, g_shown.n);
    if (const auto* screen = *reinterpret_cast<uint8_t* const*>(0x617A00); screen && *reinterpret_cast<const uint32_t*>(0x617C18) == 1) {
        const auto* list = *reinterpret_cast<const uint8_t* const*>(screen + 8);
        const auto s = [&](int o) { return *reinterpret_cast<const int16_t*>(list + o); };
        dslog::Write("Test: main menu rows from %d %d, %d x %d, one every %d, type %d, selected %d", s(0x3A), s(0x3C), s(0x32), s(0x34), s(0x38), *reinterpret_cast<const int*>(list + 0x14), s(0x28));
    }
    PostMessageA(wnd, WM_LBUTTONDOWN, MK_LBUTTON, 0), frame = 0, up = 4;
    at = strchr(at, ',');
    if (at) ++at;
}
#endif
}  // namespace

int click::X() { return *reinterpret_cast<const int*>(kMouseX); }
int click::Y() { return *reinterpret_cast<const int*>(kMouseY); }
bool click::Pressed() { return features::GameFocused() && reinterpret_cast<int(__cdecl*)(int)>(0x539840)(0) != 0; }
bool click::In(float x, float y, float w, float h) {
    const float mx = static_cast<float>(X()), my = static_cast<float>(Y());
    return mx >= x && mx < x + w && my >= y && my < y + h;
}

void click::Note(void* font, const char* text, int x, int y, int id) {
    if (!font || !text) return;
    text = lang::Tr(text);
    const char *left = strchr(text, '<'), *right = strrchr(text, '>');
    if (!left && !right) return;
    const float cap = static_cast<float>(overlay::TextWidth(font, "M")), wide = static_cast<float>(overlay::TextWidth(font, "<"));
    auto add = [&](const char* at, int dir) {
        char before[160];
        const size_t n = std::min<size_t>(at - text, sizeof before - 1);
        memcpy(before, text, n), before[n] = 0;
        const float x0 = x + static_cast<float>(overlay::TextWidth(font, before));
        Mark m{x0 - cap * 0.8f, y - cap * 2.0f, x0 + wide + cap * 0.8f, y + cap * 1.0f, dir, id, false};
        strncpy_s(m.text, text, _TRUNCATE);
        Add(m);
    };
    if (left) add(left, -1);
    if (right) add(right, 1);
}
int click::Arrow(int* id, const char** text) {
    if (!Pressed()) return 0;
    for (int i = 0; i < g_shown.n; ++i)
        if (const Mark& m = g_shown.m[i]; !m.list && On(m)) {
            if (id) *id = m.id;
            if (text) *text = m.text;
            static int told = 0;
            if (told++ < 20) dslog::Write("Menus: arrow %s clicked", m.dir < 0 ? "<" : ">");
            return m.dir;
        }
    return 0;
}
void click::Poll() { reinterpret_cast<int(__cdecl*)()>(0x5386D0)(); }

// The game's own pointer, as its render loop draws it (0x40F3AE).
void click::DrawPointer(float x, float y, float w, float h) {
    void* sheet = *reinterpret_cast<void**>(kCursorSheet);
    if (!sheet || !features::GameFocused()) return;
    reinterpret_cast<void(__thiscall*)(void*, int, int)>(0x53BD40)(sheet, -1, 0);
    reinterpret_cast<void(__thiscall*)(void*, int, int, int)>(0x53C9E0)(sheet, 0x52, static_cast<int>(std::clamp(static_cast<float>(X()), x, x + w)), static_cast<int>(std::clamp(static_cast<float>(Y()), y, y + h)));
}

void click::NextFrame() {
    g_shown = g_drawn, g_drawn.n = 0;
#ifndef DS_DIST
    overlay::CheckLabels();
    Test();
#endif
}

void click::Apply() {
    static const uint8_t hit[] = {0x8B, 0x81, 0x94, 0x00, 0x00, 0x00, 0x85, 0xC0, 0x74, 0x67};
    bool ok = patch::Matches(kHitLeft, hit, sizeof hit) && patch::Matches(kHitRight, hit, sizeof hit);
    for (const uint32_t site : kArrowCalls) ok = ok && patch::HookCall(site, reinterpret_cast<const void*>(&DrawArrow), kDrawArrow);
    ok = ok && patch::WriteJump(kHitLeft, reinterpret_cast<const void*>(&HitLeft)) && patch::WriteJump(kHitRight, reinterpret_cast<const void*>(&HitRight));
    ok = patch::HookCall(kRowText, reinterpret_cast<const void*>(&RowText), kDrawText) && ok;
    dslog::Write(ok ? "[ok]   Menus: clicks on the arrows beside a value" : "[fail] Menus: arrows not recognised");
}

#ifndef DS_DIST
void features::TestPointerCentre() {
    const auto* r = *reinterpret_cast<const uint8_t* const*>(0x63C924);
    if (r) g_testX = *reinterpret_cast<const int*>(r + 0x40688) / 2, g_testY = *reinterpret_cast<const int*>(r + 0x4068C) / 2;
}
bool features::TestPointer(int& x, int& y) { return x = g_testX, y = g_testY, true; }
#else
void features::TestPointerCentre() {}   // (dev.cpp is whole in the test build of the clean version)
#endif
