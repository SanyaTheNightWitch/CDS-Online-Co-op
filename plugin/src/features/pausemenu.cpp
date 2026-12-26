// The menu of the co-op pause. The game's own pause menu stands in the game itself: online it would stop one PC only, or both
// players' keys would move it. This one is outside: netlink.cpp stops both games at the same frame and calls Round() until
// both players have closed their menus. What is chosen here changes nothing in the game's world.
#include "features/pausemenu.h"

#include <windows.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "core/log.h"
#include "features/click.h"
#include "features/features.h"
#include "features/overlay.h"
#include "features/padlayout.h"
#include "features/stats.h"

namespace {
enum Page { kNone, kMenu, kObjectives, kStatistics, kOptions, kKeyboard, kKeys, kProfiles, kController, kWho, kPages };
enum Row { kResume, kRowObjectives, kRowStatistics, kRowOptions, kLeave, kMusic, kFx, kAssist, kLook, kTag, kRowKeyboard, kRowController, kRowKeys, kRowProfiles,
           kSpeedX, kSpeedY, kInvert, kAcceleration, kRowBack, kRowInvite, kRowWho, kMan0, kMan1, kMan2, kMan3 };
const std::vector<int> kRowsOf[kPages] = {{}, {kResume, kRowObjectives, kRowStatistics, kRowOptions, kLeave}, {}, {},
                                          {kMusic, kFx, kAssist, kLook, kTag, kRowKeyboard, kRowController, kRowBack},
                                          {kRowKeys, kRowProfiles, kSpeedX, kSpeedY, kInvert, kAcceleration, kRowBack}, {}, {}, {}, {kMan0, kMan1, kMan2, kMan3, kRowBack}};
const std::vector<int>& RowsNow(int page) {   // (the host's menu: a friend can be invited while there is a free seat)
    if (page != kMenu) return kRowsOf[page];
    static std::vector<int> rows;
    rows = {kResume, kRowObjectives, kRowStatistics, kRowOptions};
    if (features::MayDeal()) rows.push_back(kRowWho);
    if (!features::InviteRow(0, false).empty()) rows.push_back(kRowInvite);
    rows.push_back(kLeave);
    return rows;
}
const int kParent[kPages] = {kNone, kNone, kMenu, kMenu, kMenu, kOptions, kKeyboard, kKeyboard, kOptions, kMenu};
enum : uint32_t { kUp = 1, kDown = 2, kLeft = 4, kRight = 8, kAccept = 16, kBack = 32, kSave = 64, kClear = 128 };
constexpr int kKeyPages = 4, kProfileRows = 4;
constexpr uint32_t kWhite = 0xFFFFFFFF, kDim = 0xFFA0A8B0, kGold = 0xFFE8C060, kBackdrop = 0xFF12161A, kPanel = 0xFF1C2228, kChosen = 0xFF3A4652;
constexpr int kBackSpot = 100, kSaveSpot = 101, kClearSpot = 102;

int g_page = kNone, g_rowOf[kPages] = {}, g_objective = 0;
int g_keyPage = 0;                        // KEY ASSIGNMENT: which of its lists; row 0 is that choice, then the actions, then the defaults
bool g_waitKey = false;                   // for the key the chosen action gets
std::string g_note;
bool g_all = false;   // the statistics: all missions
bool g_silent = false;                                       // nothing comes from the other PC
bool g_other = false, g_left = false, g_sure = false, g_primed = false;
uint32_t g_held = 0;
ULONGLONG g_shown = 0;
std::vector<features::ObjectiveLine> g_objectives;
struct Area { int id; float x, y, w, h; };
std::vector<Area> g_areas;   // as drawn last

// Everything held now; what is new since the last round counts.
uint32_t Held() {
    if (!features::GameFocused()) return 0;
    static const int keys[][2] = {{VK_UP, kUp}, {VK_DOWN, kDown}, {VK_LEFT, kLeft}, {VK_RIGHT, kRight}, {'W', kUp}, {'S', kDown}, {'A', kLeft}, {'D', kRight},
                                  {VK_RETURN, kAccept}, {VK_SPACE, kAccept}, {VK_ESCAPE, kBack}, {VK_BACK, kBack}};
    uint32_t in = 0;
    const bool letters = g_page != kProfiles;   // there S saves
    if (!letters && features::KeyHeld('S')) in |= kSave;
    if (features::KeyHeld(VK_DELETE)) in |= kClear;
    for (auto& k : keys)
        if ((letters || k[0] < 'A' || k[0] > 'Z') && features::KeyHeld(k[0])) in |= k[1];
    int count = std::min(*reinterpret_cast<int*>(0x754BE8), 8);
    uint32_t test = 0;
#ifndef DS_DIST
    // Test runs: DS_PAUSEPAD="<from>-<to>:<button>,...": a pad that isn't there, in rounds of this menu.
    static const char* const list = testenv("DS_PAUSEPAD");
    static int round = 0;
    if (list && features::ProbeTest()) {
        ++round, count = std::max(count, 1);
        int from = 0, to = 0, button = 0;
        for (const char* p = list; p; p = strchr(p, ',') ? strchr(p, ',') + 1 : nullptr)
            if (sscanf_s(p, "%d-%d:%d", &from, &to, &button) == 3 && round >= from && round < to) test |= 1u << button;
    }
#endif
    for (int j = 0; j < count; ++j) {
        const uint32_t b = features::ReadJoystick(j) | test;   // 1 B, 2 A, 8 View, 11 Menu, 12-15 the cross, 16-19 the left stick
        if (b & (1u << 12 | 1u << 16)) in |= kUp;
        if (b & (1u << 14 | 1u << 18)) in |= kDown;
        if (b & (1u << 15 | 1u << 19)) in |= kLeft;
        if (b & (1u << 13 | 1u << 17)) in |= kRight;
        if (b & (1u << 2)) in |= kAccept;
        if (b & (1u << 3)) in |= kSave;
        if (b & (1u << 0)) in |= kClear;
        if (b & (1u << 1 | 1u << 11 | 1u << 8)) in |= kBack;
    }
    return in;
}

void Go(int page) {
    if (page == kObjectives) g_objectives = features::Objectives(), g_objective = 0;
    if (page == kController) features::ControllerPageOpen();
    if (g_page == kController || page == kNone) g_primed = false;   // (what is still held there)
    if (page && kParent[page] == g_page) g_rowOf[page] = 0;
    g_page = page, g_sure = g_waitKey = false, g_note.clear();
    dslog::Write("Pause: page %d", page);
}

// ---- KEY ASSIGNMENT: the game's own table of actions and its own functions, as on its screen (0x446280 .. 0x4465E0) ----
struct KeyAction { int action, list; uint32_t text; int partner, group; uint32_t devices; };
constexpr uint32_t kTable = 0x60687C;
constexpr uint32_t kListNames[kKeyPages] = {0x5EB9A68D, 0x7BB260C, 0x71115093, 0x8284D6C};
std::vector<int> KeyRows(int list) {   // their places in the table
    std::vector<int> rows;
    const auto* t = static_cast<const KeyAction*>(features::KeyActions());
    for (int i = 0; i < 80 && t[i].action != 0x50; ++i)
        if (t[i].list == list) rows.push_back(i);
    return rows;
}
std::string KeysOf(int action) {
    void* table = *reinterpret_cast<void**>(kTable);
    std::string s;
    for (int slot = 0; slot < 3; ++slot) {
        const uint32_t code = reinterpret_cast<uint32_t(__thiscall*)(void*, int, int, int)>(0x40A110)(table, 0, slot, action);
        if (code == 0xFFFFFFFF || ((code >> 16) != 0 && (code >> 16) != 4)) continue;
        const char* name = reinterpret_cast<const char*(__thiscall*)(void*, uint32_t)>(0x4722C0)(table, code);
        if (name && *name) s += (s.empty() ? "" : " / ") + std::string(name);
    }
    return s.empty() ? "-" : s;
}
void AskKey(int row) {
    const uint32_t devices = static_cast<const KeyAction*>(features::KeyActions())[row].devices & 5;   // keys, mouse buttons
    if (!devices) return;
    reinterpret_cast<void(__cdecl*)(uint32_t)>(0x539BB0)(devices), g_waitKey = true, g_note.clear();
}
void KeepKeys() {
    reinterpret_cast<int(__cdecl*)()>(0x445BE0)();
    padlayout::ApplyToGame();   // (player 2 online reads another set)
}
void TakeKey(int row) {   // the answer, once everything is let go
    if (reinterpret_cast<int(__cdecl*)()>(0x539D40)()) return;
    g_waitKey = g_primed = false;
    const uint32_t key = reinterpret_cast<uint16_t(__cdecl*)()>(0x539D60)(), button = reinterpret_cast<uint16_t(__cdecl*)()>(0x539D90)();
    if (key == 1 || (key == 0xFFFF && button == 0xFFFF)) return;   // Esc
    const uint32_t code = key != 0xFFFF ? key : button | 0x40000;
    int any = 0;
    reinterpret_cast<void(__thiscall*)(void*, int, uint32_t)>(0x446400)(&any, row, code);
    KeepKeys();
    const auto& a = static_cast<const KeyAction*>(features::KeyActions())[row];
    dslog::Write("Pause: action %d gets key %X: %s", a.action, code, KeysOf(a.action).c_str());
}

float AsFloat(uint32_t v) {
    float f;
    memcpy(&f, &v, sizeof f);
    return f;
}
// In steps of 5 %. Mouse speeds are kept as 300 (slow) .. 100 (fast).
int Percent(const char* name, bool mouse) {
    const float f = AsFloat(keep::Current(name));
    return static_cast<int>((mouse ? (300.0f - f) / 2 : f * 100) + 0.5f);
}
void StepPercent(const char* name, bool mouse, int step) {
    const int p = std::clamp((Percent(name, mouse) + (step > 0 ? 5 : 4)) / 5 * 5 + (step > 0 ? 0 : -5), 0, 100);
    const float f = mouse ? 300.0f - 2 * p : p / 100.0f;
    uint32_t v;
    memcpy(&v, &f, sizeof v);
    keep::Choose(name, v);
#ifndef DS_DIST
    if (const auto* sound = *reinterpret_cast<const float* const*>(0x63C9AC); sound && !mouse) dslog::Write("Pause: %s %d%%, the game's effects %.2f, music %.2f", name, p, sound[6], sound[7]);
#endif
}

void Change(int row, int step) {
    if (row == kMusic) StepPercent("VolumeMusic", false, step);
    if (row == kFx) StepPercent("VolumeFx", false, step);
    if (row == kSpeedX) StepPercent("MouseSpeedX", true, step);
    if (row == kSpeedY) StepPercent("MouseSpeedY", true, step);
    if (row == kInvert) keep::Choose("MouseInvert", keep::Current("MouseInvert") ? 0 : 1);
    if (row == kAcceleration) features::SetMouseAcceleration(!features::MouseAcceleration());
    if (row == kAssist) padlayout::SetAimAssist(0, (padlayout::AimAssist(0) + step + padlayout::kAssistLevels) % padlayout::kAssistLevels);
    if (row == kTag) features::SetPlayerTag(!features::PlayerTag());
    if (row == kRowInvite) features::InviteRow(step, false);
    if (row >= kMan0 && row <= kMan3) features::DealRow(row - kMan0, step);
    if (row == kLook) padlayout::SetLookSensitivity(0, padlayout::LookSensitivity(0) + step * padlayout::kLookStep);
}
void Choose(int row) {
    if (row != kLeave) g_sure = false;
    switch (row) {
        case kResume: Go(kNone); break;
        case kRowObjectives: Go(kObjectives); break;
        case kRowStatistics: Go(kStatistics); break;
        case kRowOptions: Go(kOptions); break;
        case kRowKeyboard: Go(kKeyboard); break;
        case kRowController: Go(kController); break;
        case kRowKeys: Go(kKeys); break;
        case kRowProfiles: Go(kProfiles); break;
        case kRowBack: Go(kParent[g_page]); break;
        case kInvert:
        case kAcceleration:
        case kAssist:
        case kTag: Change(row, 1); break;
        case kRowInvite: features::InviteRow(0, true); break;
        case kRowWho: Go(kWho); break;
        case kMan0:
        case kMan1:
        case kMan2:
        case kMan3: Change(row, 1); break;
        case kLeave:
            if (g_sure) g_left = true, Go(kNone);
            else g_sure = true;
            break;
        default: break;
    }
}

void Profile(uint32_t in, int n) {
    char text[64];
    if (in & kSave) features::SaveKeyProfile(n), snprintf(text, sizeof text, "CURRENT KEYS SAVED TO PROFILE %d", n + 1);
    else if (in & kClear) features::ClearKeyProfile(n), snprintf(text, sizeof text, "PROFILE %d CLEARED", n + 1);
    else if (in & kAccept) snprintf(text, sizeof text, features::LoadKeyProfile(n) ? "PROFILE %d LOADED" : "PROFILE %d IS EMPTY", n + 1);
    else return;
    g_note = text;
    dslog::Write("Pause: %s", text);
}

void Input() {
    if (g_page == kController) {
        if (!features::ControllerPageRound()) Go(kOptions);
        return;
    }
    int& row = g_rowOf[g_page];
    const std::vector<int> keys = g_page == kKeys ? KeyRows(g_keyPage) : std::vector<int>();
    if (g_waitKey) return TakeKey(keys[row - 1]);
    const uint32_t held = Held();
    uint32_t in = g_primed ? held & ~g_held : 0;
    g_held = held, g_primed = true;
    int arrow = 0, id = -1;
    if (click::Pressed()) {
        arrow = click::Arrow(&id);
        for (const Area& a : g_areas)
            if (!arrow && click::In(a.x, a.y, a.w, a.h)) id = a.id;
    }
    if (g_page == kNone) {   // the other player paused: a menu of one's own
        if (in & (kBack | kAccept) || id == kBackSpot) g_rowOf[kMenu] = 0, Go(kMenu);
        return;
    }
    if (id == kBackSpot) in |= kBack;
    if (g_page == kKeys || g_page == kProfiles) {
        const int n = g_page == kKeys ? static_cast<int>(keys.size()) + 2 : kProfileRows;
        if (in & kUp) row = (row + n - 1) % n, g_note.clear();
        if (in & kDown) row = (row + 1) % n, g_note.clear();
        if (id == kSaveSpot) in |= kSave;
        if (id == kClearSpot) in |= kClear;
        if (id >= 0 && id < n) in |= kAccept, row = id;
        if (in & kBack) return Go(kParent[g_page]);
        if (g_page == kProfiles) return Profile(in, row);
        if (row == 0) {
            if (const int step = arrow ? arrow : in & kLeft ? -1 : in & (kRight | kAccept) ? 1 : 0) g_keyPage = (g_keyPage + step + kKeyPages) % kKeyPages;
        } else if (in & kAccept && row <= static_cast<int>(keys.size())) {
            AskKey(keys[row - 1]);
        } else if (in & kAccept) {
            if (g_sure) reinterpret_cast<void(__cdecl*)()>(0x445C20)(), KeepKeys(), g_note = "THE GAME'S OWN KEYS ARE BACK", dslog::Write("Pause: default keys");
            g_sure = !g_sure;
            return;
        }
        if (in) g_sure = false;
        return;
    }
    if (kRowsOf[g_page].empty()) {
        const int n = static_cast<int>(g_objectives.size());
        if (g_page == kObjectives && n) {
            if (in & kUp) g_objective = (g_objective + n - 1) % n;
            if (in & kDown) g_objective = (g_objective + 1) % n;
            if (id >= 0 && id < n) g_objective = id;
        }
        if (g_page == kStatistics && (in & (kLeft | kRight) || arrow)) g_all = !g_all;
        if (in & (kBack | kAccept)) Go(kMenu);
        return;
    }
    const std::vector<int>& rows = RowsNow(g_page);
    const int n = static_cast<int>(rows.size());
    row = std::min(row, n - 1);
    if (in & kBack) return Go(kParent[g_page]);
    if (in & kUp) row = (row + n - 1) % n, g_sure = false;
    if (in & kDown) row = (row + 1) % n, g_sure = false;
    if (in & kLeft) Change(rows[row], -1);
    if (in & kRight) Change(rows[row], 1);
    if (id >= 0 && id < n) {
        row = id;
        if (arrow) Change(rows[id], arrow);
        else Choose(rows[id]);
    } else if (in & kAccept) {
        Choose(rows[row]);
    }
}

// ---- the picture ----
float g_w = 0, g_h = 0;
void Fill(float x, float y, float w, float h, uint32_t argb) {
    const float r[1][4] = {{x, y, w, h}};
    overlay::FillRects(r, 1, argb);
}
void Text(void* font, const std::string& s, float x, float y, uint32_t argb, bool centred = false) {
    if (centred) x -= overlay::TextWidth(font, s.c_str()) / 2.0f;
    overlay::DrawLabel(font, s.c_str(), static_cast<int>(x), static_cast<int>(y), argb);
}
// Text cut into lines of at most `wide` pixels; returns the height used.
float Lines(void* font, const std::string& text, float x, float y, float wide, float step, float bottom, uint32_t argb) {
    std::string line;
    const float top = y;
    size_t at = 0;
    while (at < text.size() && y < bottom) {
        size_t end = text.find_first_of(" \n", at);
        if (end == std::string::npos) end = text.size();
        const std::string word = text.substr(at, end - at), longer = line.empty() ? word : line + " " + word;
        if (!line.empty() && overlay::TextWidth(font, longer.c_str()) > wide) Text(font, line, x, y, argb), y += step, line = word;
        else line = longer;
        if (end < text.size() && text[end] == '\n') Text(font, line, x, y, argb), y += step, line.clear();
        at = end + 1;
    }
    if (!line.empty() && y < bottom) Text(font, line, x, y, argb), y += step;
    return y - top;
}

std::string RowText(int row) {
    static const char* const kLevels[] = {"NONE", "LOW", "MEDIUM", "HIGH"};
    const auto value = [](const char* name, const std::string& v) { return std::string(name) + ":   < " + v + " >"; };
    const auto percent = [&](const char* name, int p) { return value(name, std::to_string(p) + "%"); };
    const auto onOff = [&](const char* name, bool on) { return value(name, on ? "ON" : "OFF"); };
    switch (row) {
        case kResume: return "RESUME";
        case kRowObjectives: return "OBJECTIVES";
        case kRowStatistics: return "STATISTICS";
        case kRowOptions: return "OPTIONS";
        case kRowInvite: return features::InviteRow(0, false);
        case kRowWho: return "WHO PLAYS WHOM";
        case kMan0:
        case kMan1:
        case kMan2:
        case kMan3: return features::DealRow(row - kMan0, 0);
        case kLeave: return g_sure ? "LEAVE?  PRESS AGAIN TO PLAY ON ALONE" : "LEAVE THE CO-OP GAME";
        case kMusic: return percent("MUSIC VOLUME", Percent("VolumeMusic", false));
        case kFx: return percent("FX VOLUME", Percent("VolumeFx", false));
        case kAssist: return value("AIM ASSIST (PAD)", kLevels[padlayout::AimAssist(0)]);
        case kLook: return percent("LOOK SENSITIVITY (PAD)", padlayout::LookSensitivity(0));
        case kTag: return onOff("PLAYER TAG", features::PlayerTag());
        case kRowKeyboard: return "KEYBOARD & MOUSE";
        case kRowController: return "CONTROLLER";
        case kRowKeys: return "KEY ASSIGNMENT";
        case kRowProfiles: return "KEY PROFILES";
        case kSpeedX: return percent("MOUSE SPEED LEFT / RIGHT", Percent("MouseSpeedX", true));
        case kSpeedY: return percent("MOUSE SPEED UP / DOWN", Percent("MouseSpeedY", true));
        case kInvert: return onOff("INVERT MOUSE", keep::Current("MouseInvert") != 0);
        case kAcceleration: return onOff("MOUSE ACCELERATION", features::MouseAcceleration());
        default: return "BACK";
    }
}
std::string GameName(uint32_t hash) {
    const char* t = features::ControlsText(hash);
    if (!t) t = features::GameText(hash);
    return t ? t : "?";
}

void Draw() {
    const auto* r = *reinterpret_cast<const uint8_t* const*>(0x63C924);
    void *font = overlay::MenuFont(), *large = *reinterpret_cast<void**>(0x60EDB8);
    g_areas.clear();
    if (!r || !font || !large) return;
    const float W = g_w = static_cast<float>(*reinterpret_cast<const int*>(r + 0x40688)), H = g_h = static_cast<float>(*reinterpret_cast<const int*>(r + 0x4068C));
    if (g_page == kController) {
        Fill(0, 0, W, H, kBackdrop);
        Text(large, "CONTROLLER", W / 2, H * 0.09f, kGold, true);
        features::ControllerPageDraw();
        overlay::Flush();
        if (features::GameFocused()) click::DrawPointer(0, 0, W - H * 0.035f, H - H * 0.045f);
        return;
    }
    // Always the same place and nothing to look through: the picture under it stays as it is.
    const float w = std::min(W * 0.92f, H * 1.05f), h = H * 0.74f, x = (W - w) / 2, y = (H - h) / 2, edge = std::max(2.0f, H / 480.0f);
    Fill(x - edge, y - edge, w + edge * 2, h + edge * 2, 0xFFC8A040);
    Fill(x, y, w, h, kBackdrop);
    const float left = x + w * 0.06f, wide = w * 0.88f, rowH = H * 0.062f, line = H * 0.034f, foot = y + h - H * 0.03f;
    static const char* const kTitles[kPages] = {"GAME PAUSED", "GAME PAUSED", "OBJECTIVES", "STATISTICS", "OPTIONS", "KEYBOARD & MOUSE", "KEY ASSIGNMENT", "KEY PROFILES", "", "WHO PLAYS WHOM"};
    const char* title = kTitles[g_page];
    Text(large, title, W / 2, y + H * 0.07f, kGold, true);
    const float top = y + H * 0.115f;
    if (g_page == kNone) {
        Text(large, g_silent ? "NO ANSWER FROM THE OTHER PLAYER" : g_other ? "THE OTHER PLAYER'S MENU IS OPEN" : "ONE MOMENT ...", W / 2, y + h * 0.45f, kWhite, true);
        if (g_silent || g_other) Text(font, g_silent ? "THE GAME GOES ON WHEN THE CONNECTION IS BACK" : "THE GAME GOES ON WHEN IT IS CLOSED", W / 2, y + h * 0.45f + line * 1.6f, kDim, true);
        Text(font, "ESC / START: YOUR OWN MENU", W / 2, foot, kDim, true);
        const float t = static_cast<float>(overlay::TextWidth(font, "ESC / START: YOUR OWN MENU"));
        g_areas.push_back({kBackSpot, W / 2 - t / 2, foot - line, t, line * 1.4f});
    } else if (g_page == kKeys) {
        const std::vector<int> keys = KeyRows(g_keyPage);
        const auto* t = static_cast<const KeyAction*>(features::KeyActions());
        const int n = static_cast<int>(keys.size()) + 2, row = g_rowOf[kKeys];
        const float step = std::min(rowH * 0.8f, (foot - line * 2.6f - top) / static_cast<float>(n));
        for (int i = 0; i < n; ++i) {
            const float ry = top + i * step, ty = ry + step * 0.66f;
            const bool chosen = i == row;
            const uint32_t colour = chosen ? kWhite : kDim;
            Fill(left, ry, wide, step * 0.92f, chosen ? kChosen : kPanel);
            if (i == 0 || i == n - 1) {
                const std::string text = i ? g_sure ? "SURE?  PRESS AGAIN" : "THE GAME'S OWN KEYS (RESET ALL)" : "< " + GameName(kListNames[g_keyPage]) + " >";
                const float tx = W / 2 - overlay::TextWidth(font, text.c_str()) / 2.0f;
                Text(font, text, tx, ty, i ? colour : kGold);
                if (!i) click::Note(font, text.c_str(), static_cast<int>(tx), static_cast<int>(ty), 0);
            } else {
                const KeyAction& a = t[keys[i - 1]];
                const std::string held = chosen && g_waitKey ? "PRESS A KEY ..." : KeysOf(a.action);
                Text(font, GameName(a.text), left + w * 0.02f, ty, colour);
                Text(font, held, left + wide - w * 0.02f - overlay::TextWidth(font, held.c_str()), ty, chosen && g_waitKey ? kGold : colour);
            }
            g_areas.push_back({i, left, ry, wide, step * 0.92f});
        }
        if (!g_note.empty()) Text(font, g_note, W / 2, foot - line * 1.3f, kGold, true);
        const char* help = g_waitKey ? "ESC: LEAVE IT AS IT IS" : "ENTER / A: NEW KEY     ESC / B: BACK";
        Text(font, help, W / 2, foot, kDim, true);
    } else if (g_page == kProfiles) {
        for (int i = 0; i < kProfileRows; ++i) {
            const float ry = top + i * rowH;
            Fill(left, ry, wide, rowH * 0.88f, i == g_rowOf[kProfiles] ? kChosen : kPanel);
            Text(font, "PROFILE " + std::to_string(i + 1) + (features::KeyProfileSaved(i) ? ":   SAVED" : ":   EMPTY"), W / 2, ry + rowH * 0.58f, i == g_rowOf[kProfiles] ? kWhite : kDim, true);
            g_areas.push_back({i, left, ry, wide, rowH * 0.88f});
        }
        const char* const does[] = {"S / X: SAVE THE CURRENT KEYS HERE", "DEL / Y: CLEAR THIS PROFILE"};
        for (int i = 0; i < 2; ++i) {
            const float ty = top + (kProfileRows + 1 + i * 0.7f) * rowH, tw = static_cast<float>(overlay::TextWidth(font, does[i]));
            Text(font, does[i], W / 2, ty, kDim, true);
            g_areas.push_back({kSaveSpot + i, W / 2 - tw / 2, ty - line, tw, line * 1.3f});
        }
        if (!g_note.empty()) Text(font, g_note, W / 2, top + (kProfileRows + 3) * rowH, kGold, true);
        Text(font, "ENTER / A: LOAD     ESC / B: BACK", W / 2, foot, kDim, true);
    } else if (!kRowsOf[g_page].empty()) {
        const std::vector<int>& rows = RowsNow(g_page);
        for (int i = 0; i < static_cast<int>(rows.size()); ++i) {
            const std::string line1 = RowText(rows[i]);
            const char* text = line1.c_str();
            const float ry = top + i * rowH;
            const bool chosen = i == g_rowOf[g_page];
            Fill(left, ry, wide, rowH * 0.88f, chosen ? kChosen : kPanel);
            const float tx = W / 2 - overlay::TextWidth(font, text) / 2.0f, ty = ry + rowH * 0.58f;
            Text(font, text, tx, ty, chosen ? kWhite : kDim);
            click::Note(font, text, static_cast<int>(tx), static_cast<int>(ty), i);
            g_areas.push_back({i, left, ry, wide, rowH * 0.88f});
        }
        if (g_page == kWho) Text(font, "SOLDIERS BEING PLAYED STAY WITH THEIR PLAYER", W / 2, top + 6.6f * rowH, kDim, true);
        const int here = features::OnlineNow().count;
        Text(font, g_silent ? "NO ANSWER FROM THE OTHER PLAYER" : g_other ? "THE OTHER PLAYER'S MENU IS OPEN TOO" : here > 2 ? "PAUSED FOR EVERYBODY. THIS MENU IS ONLY YOURS" : here < 2 ? "OTHERS CAN JOIN WHILE YOU PLAY" : "PAUSED FOR BOTH. THIS MENU IS ONLY YOURS", W / 2, top + static_cast<float>(rows.size()) * rowH + line * 1.2f,
             g_silent || g_other ? kGold : kDim, true);
        Text(font, g_page == kMenu ? "ENTER / A: CHOOSE     ESC / B: RESUME" : "LEFT / RIGHT: CHANGE     ENTER / A: CHOOSE     ESC / B: BACK", W / 2, foot, kDim, true);
    } else {
        if (g_page == kObjectives) {
            const int n = static_cast<int>(g_objectives.size());
            if (!n) Text(font, "NO OBJECTIVES YET", W / 2, top + rowH, kDim, true);
            const float side = std::min(w * 0.5f, foot - line * 1.6f - top);
            const bool map = features::ObjectiveMap(x + w * 0.04f, top, side, side, std::min(g_objective, n - 1));
            const float listX = map ? x + w * 0.04f + side + w * 0.03f : left, listW = map ? x + w * 0.96f - listX : wide;   // the list beside it
            const float itemH = std::min(rowH * 0.8f, h * 0.42f / std::max(n, 1));
            for (int i = 0; i < n; ++i) {
                const float ry = top + i * itemH;
                const bool chosen = i == g_objective;
                Fill(listX, ry, listW, itemH * 0.92f, chosen ? kChosen : kPanel);
                const char* state = g_objectives[i].done ? "COMPLETE" : "OPEN";
                Text(font, overlay::Fit(font, g_objectives[i].title, listW - w * 0.06f - overlay::TextWidth(font, state)), listX + w * 0.02f, ry + itemH * 0.66f, chosen ? kWhite : kDim);
                Text(font, state, listX + listW - w * 0.02f - overlay::TextWidth(font, state), ry + itemH * 0.66f, g_objectives[i].done ? 0xFF80C880 : kGold);
                g_areas.push_back({i, listX, ry, listW, itemH * 0.92f});
            }
            if (map) {
                overlay::Flush();
                static const char* const who[4] = {"PLAYER 1", "PLAYER 2", "PLAYER 3", "PLAYER 4"};
                static const uint32_t colours[4] = {0xFF40E040, 0xFFFFE040, 0xFF40C0FF, 0xFFFF80C0};
                for (int p = 0; p < std::max(2, features::NetPlayers()); ++p) if (!features::SeatEmpty(p)) Text(font, who[p], x + w * 0.04f + p * side * 0.4f, top + side + line * 0.9f, colours[p]);
            }
            if (n) Lines(font, g_objectives[std::min(g_objective, n - 1)].text, listX + w * 0.02f, top + n * itemH + line * 1.4f, listW - w * 0.04f, line, foot - line * 1.4f, kWhite);
        }
        if (g_page == kStatistics) {
            const char* which = g_all ? "<  ALL MISSIONS  >" : "<  THIS MISSION  >";
            const float tx = W / 2 - overlay::TextWidth(font, which) / 2.0f, ty = top + line * 0.3f;
            Text(font, which, tx, ty, kWhite);
            click::Note(font, which, static_cast<int>(tx), static_cast<int>(ty));
            stats::Draw(g_all, x + w * 0.03f, top + line * 0.8f, w * 0.94f, foot - line * 1.5f - top - line * 0.8f);
        }
        const char* back = "ESC / B: BACK";
        const float t = static_cast<float>(overlay::TextWidth(font, back));
        Text(font, back, W / 2, foot, kDim, true);
        g_areas.push_back({kBackSpot, W / 2 - t / 2, foot - line, t, line * 1.4f});
    }
    if (features::GameFocused()) click::DrawPointer(x, y, w - H * 0.035f, h - H * 0.045f);
}
}  // namespace

void pausemenu::Begin(int page) {
    memset(g_rowOf, 0, sizeof g_rowOf), g_page = kNone, g_waitKey = false, g_left = g_sure = g_primed = false, g_held = 0, g_areas.clear();
    Go(page == 2 ? kObjectives : page == 1 ? kMenu : kNone);
}
bool pausemenu::Round(bool otherOpen) {
    if (otherOpen != g_other) dslog::Write("Pause: the other player's menu is %s", otherOpen ? "open" : "closed");
    g_other = otherOpen, g_shown = GetTickCount64();
    Input();
    if (!features::StillPicture(&Draw)) Sleep(15);
    return g_page != kNone;
}
bool pausemenu::Released() { return g_primed && !(g_held & (kBack | kAccept)) && !*reinterpret_cast<const int*>(0x754C0C); }   // (the left button)
void pausemenu::Watch() {
    g_other = true, g_shown = GetTickCount64();
    if (!features::StillPicture(&Draw)) Sleep(15);
}
void pausemenu::NoAnswer(bool silent) { g_silent = silent; }
bool pausemenu::Shown() { return GetTickCount64() - g_shown < 300; }
bool pausemenu::Left() {
    const bool left = g_left;
    g_left = false;
    return left;
}
