// Online co-op: a tag over the soldier the other player is controlling right now, so it moves over when he changes soldiers. Seen
// through walls, not while he is off the picture. PLAYER TAG in the pause menu (kept per PC; only drawing, so the two players may choose
// differently and the games stay the same).
#include <windows.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

#include "core/log.h"
#include "features/features.h"
#include "features/overlay.h"
#include "features/steam.h"

namespace {
constexpr uint32_t kBlocks = 0x60F5B8, kBlockSize = 0x478, kRenderer = 0x63C924, kFrontEndState = 0x617C18;
constexpr char kKey[] = "SOFTWARE\\Pivotal Games\\Conflict Desert Storm\\Enhancements";
constexpr float kHead = 190.0f, kHeadInVehicle = 300.0f;   // cm over his feet / over the vehicle's middle

int g_on = -1;                   // -1 = not read yet
float g_view[16], g_proj[16];    // of this player's picture, as the 3D world was drawn
uint32_t g_width = 0, g_height = 0;
bool g_seen = false;             // taken this frame

template <class T>
T At(const void* base, uint32_t offset) { return *reinterpret_cast<const T*>(static_cast<const uint8_t*>(base) + offset); }

// Row vector x matrix (Direct3D's way round).
void Times(const float (&v)[4], const float (&m)[16], float (&out)[4]) {
    for (int c = 0; c < 4; ++c) out[c] = v[0] * m[c] + v[1] * m[4 + c] + v[2] * m[8 + c] + v[3] * m[12 + c];
}

void Draw() {
    const bool seen = g_seen;
    g_seen = false;
    if (!seen || !features::PlayerTag() || features::HudHidden() || features::HudUnseen() || features::NetPlayers() < 2 || *reinterpret_cast<const int*>(kFrontEndState) != 0xE) return;
    const int other = 1 - features::NetPlayer();
    const auto* soldier = At<const uint8_t*>(reinterpret_cast<const uint8_t*>(kBlocks + other * kBlockSize), 0x310);
    if (!soldier) return;
    const auto* vehicle = At<const uint8_t*>(soldier, 0x267C);
    const auto* at = reinterpret_cast<const float*>((vehicle ? vehicle : soldier) + 0x30);
    const float place[4] = {at[0], at[1] + (vehicle ? kHeadInVehicle : kHead), at[2], 1.0f};
    float eye[4], clip[4];
    Times(place, g_view, eye);
    Times(eye, g_proj, clip);
#ifndef DS_DIST
    static int calls = 0;
    if (features::ProbeTest() && ++calls % 300 == 1)
        dslog::Write("Tag: at %.0f %.0f %.0f, seen from here %.0f %.0f %.0f, picture %.2f %.2f %.2f", at[0], at[1], at[2], eye[0], eye[1], eye[2], clip[0], clip[1], clip[3]);
#endif
    if (!(clip[3] > 1.0f)) return;   // behind
    const float x = (clip[0] / clip[3] * 0.5f + 0.5f) * g_width, y = (0.5f - clip[1] / clip[3] * 0.5f) * g_height;
    if (!(x > 0.0f && x < g_width && y > 0.0f && y < g_height)) return;
    void* font = overlay::MenuFont();
    if (!font) return;
    static std::string name;
    static DWORD asked = 0;
    if (name.empty() || GetTickCount() - asked > 3000) {
        asked = GetTickCount(), name = steam::HostName();
        if (name.empty()) name = other ? "PLAYER 2" : "PLAYER 1";
    }
    const float k = std::max(1.0f, g_height / 600.0f), w = static_cast<float>(overlay::TextWidth(font, name.c_str())), size = 5.0f * k;
    for (int i = 0; i < 5; ++i) {   // a small arrow pointing at him
        const float part = size * (1.0f - i / 5.0f);
        const float row[1][4] = {{x - part, y - size + i * size / 5.0f, part * 2.0f, size / 5.0f + 1.0f}};
        overlay::FillRects(row, 1, 0xFFFFD060);
    }
    overlay::DrawLabel(font, name.c_str(), static_cast<int>(x - w / 2.0f), static_cast<int>(y - size - 5.0f * k), 0xFFFFD060);
}
}  // namespace

bool features::PlayerTag() {
    if (g_on < 0) {
        DWORD v = 1, size = sizeof v;
        g_on = RegGetValueA(HKEY_LOCAL_MACHINE, kKey, "PlayerTag", RRF_RT_REG_DWORD, nullptr, &v, &size) != ERROR_SUCCESS || v != 0;
    }
    return g_on != 0;
}
void features::SetPlayerTag(bool on) {
    g_on = on;
    HKEY key = nullptr;
    if (RegCreateKeyExA(HKEY_LOCAL_MACHINE, kKey, 0, nullptr, 0, KEY_SET_VALUE, nullptr, &key, nullptr) == ERROR_SUCCESS) {
        const DWORD v = on;
        RegSetValueExA(key, "PlayerTag", 0, REG_DWORD, reinterpret_cast<const BYTE*>(&v), sizeof v);
        RegCloseKey(key);
    }
    dslog::Write("Player tag: %s", on ? "on" : "off");
}

// The own player's view was drawn, its HUD comes next.
void features::TagView() {
    static bool added = false;
    if (!added) added = true, overlay::AddLateDraw(&Draw);
    const auto renderer = *reinterpret_cast<const uintptr_t*>(kRenderer);
    auto device = renderer ? *reinterpret_cast<uintptr_t**>(renderer + 0x40530) : nullptr;   // IDirect3DDevice8
    if (!device) return;
    using Get = long(__stdcall*)(void*, uint32_t, float*);
    const auto get = reinterpret_cast<Get>(reinterpret_cast<uintptr_t*>(*device)[38]);
    g_width = *reinterpret_cast<const uint32_t*>(renderer + 0x40688), g_height = *reinterpret_cast<const uint32_t*>(renderer + 0x4068C);
    g_seen = get(device, 2, g_view) >= 0 && get(device, 3, g_proj) >= 0;
}
