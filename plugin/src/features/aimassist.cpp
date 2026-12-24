// Aim assist for pads (CONTROLLER screen, AIM ASSIST: NONE / LOW / MEDIUM / HIGH).
//
// Near an enemy the player's own soldier has seen, the looking stick turns the view more slowly, and while the player
// moves a stick the view is drawn a little towards the enemy. It never turns by itself, never through walls (only the
// soldier's own list of known targets, +0x290, counts) and does nothing for mouse and keyboard.
// It changes the stick's value where it is read (splitscreen.cpp AxisValue): online that is before the value is sent, so
// both PCs still play the same game and each player has a setting of their own.
//
// The game has an aim assist of its own, for keys and pads alike: whenever the looking stick is in the middle, the soldier
// turns to his current target (+0x255C) and stays on him: his gun and the view (0x42AC50 "may he?" -> 0x406940) and his body
// (0x407926 -> 0x423120). NONE turns that off as well. The target buttons (+0x25C0 = 1: picked by hand) still turn him once,
// and a mission that makes him aim at something (+0x2564 / +0x2568) still can. Online NONE travels with the player's buttons.
#include "features/aimassist.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>

#include "core/log.h"
#include "core/patch.h"
#include "features/features.h"
#include "features/padlayout.h"

namespace {
constexpr uint32_t kBlocks = 0x60F5B8, kBlockSize = 0x478, kCameras = 0x63C9D8, kCameraPlace = 0x4D8360;
constexpr float kDeg = 57.2957795f;
struct Strength { float slow, pull; };   // part of the stick taken away on the enemy; part of a full stick added towards him
constexpr Strength kStrength[padlayout::kAssistLevels] = {{0.0f, 0.0f}, {0.30f, 0.015f}, {0.45f, 0.04f}, {0.60f, 0.08f}};   // (a full stick: some 90 degrees a second)
constexpr float kNear = 5.0f, kFar = 12000.0f, kHalfWidth = 35.0f, kLow = 25.0f, kHigh = 150.0f;   // degrees beside the body; cm

template <class T>
T At(const void* base, uint32_t offset) { return *reinterpret_cast<const T*>(static_cast<const uint8_t*>(base) + offset); }
float Wrap(float a) { return a - 360.0f * std::floor((a + 180.0f) / 360.0f); }

struct Aim {
    float beside = 1e9f;        // all in all, degrees
    float yaw = 0, pitch = 0;   // degrees from the crosshair to the nearest point of the body, 0 = on it
    float toYaw = 0;            // ... to its middle
    float weight = 0;           // 1 on the body .. 0 kNear degrees beside it (through a sight: as much of the picture)
};

Aim Find(const uint8_t* block, int slot) {
    Aim best;
    const auto* soldier = At<const uint8_t*>(block, 0x310);
    auto* cameras = *reinterpret_cast<uint8_t**>(kCameras);
    if (!soldier || !cameras || At<void*>(soldier, 0x267C)) return best;
    const int camera = At<int>(cameras, 0xEC0C + slot * 4);
    if (camera < 0 || camera >= 128) return best;
    const float* eye = reinterpret_cast<const float*(__thiscall*)(void*, int)>(kCameraPlace)(cameras, camera);
    const float* rot = reinterpret_cast<const float*>(cameras + camera * 0x1D8 + 0x58);   // pitch (> 0 down), yaw
    if (!eye) return best;
    const float fov = reinterpret_cast<float(__thiscall*)(void*, int)>(0x4D83D0)(cameras, camera), reach = kNear * (fov > 1.0f && fov < 170.0f ? std::min(1.0f, fov / 70.0f) : 1.0f);
    for (int i = 0; i < 3; ++i) {
        const auto* enemy = At<const uint8_t*>(soldier, 0x290 + i * 0x18);
        if (!enemy || At<int>(enemy, 4) != 1 || At<float>(enemy, 0x54) <= 0.0f) continue;   // people, living
        const float *at = reinterpret_cast<const float*>(enemy + 0x30), dx = at[0] - eye[0], dz = at[2] - eye[2], d = std::sqrt(dx * dx + dz * dz);
        if (d < 100.0f || d > kFar) continue;
        const float wide = std::atan2(kHalfWidth, d) * kDeg, middle = Wrap(std::atan2(dx, dz) * kDeg - rot[1]);
        const float top = -std::atan2(at[1] + kHigh - eye[1], d) * kDeg - rot[0], low = -std::atan2(at[1] + kLow - eye[1], d) * kDeg - rot[0];   // top < low
        const float yaw = middle > wide ? middle - wide : middle < -wide ? middle + wide : 0.0f, pitch = top > 0.0f ? top : low < 0.0f ? low : 0.0f;
        const float beside = std::sqrt(yaw * yaw + pitch * pitch);
        if (beside < best.beside) best = {beside, yaw, pitch, middle, std::max(0.0f, 1.0f - beside / reach)};
    }
    return best;
}

constexpr uint32_t kMayTurn = 0x42AC50, kMayTurnSite = 0x42AD5A, kBodyTurn = 0x423120, kBodyTurnSite = 0x407926, kClock = 0x63C954;
constexpr uint32_t kPickedTurn = 700;   // ms the game may turn him after a target button

// Is this a player's soldier whose player wants no help, so the game must not turn him now?
bool LeaveAlone(uint8_t* soldier) {
    const auto* block = At<const uint8_t*>(soldier, 0x23C0);
    const uint32_t place = reinterpret_cast<uint32_t>(block) - kBlocks;
    if (!block || place >= 4 * kBlockSize || place % kBlockSize || At<const uint8_t*>(block, 0x310) != soldier || At<int>(block, 0x318) == 2) return false;
    if (!At<void*>(soldier, 0x255C) || At<int>(soldier, 0x2564) || At<int>(soldier, 0x2568)) return false;
    if (!(features::PadAim(block) & features::kPadNoAssist)) return false;
    const uint32_t now = At<uint32_t>(*reinterpret_cast<uint8_t* const*>(kClock), 0x10);
    // Previous / next / switch target (16, 17, 18) just pressed: the game only takes them when he knows a second enemy, since
    // it has him face the first one already. Here he may not, so a press also picks the one he has.
    if (At<int>(block, 0x318) == 0 && (At<uint8_t>(block, 0xC4) | At<uint8_t>(block, 0xC8) | At<uint8_t>(block, 0xCC)) & 2)
        *reinterpret_cast<int*>(soldier + 0x25C0) = 1, *reinterpret_cast<uint32_t*>(soldier + 0x2F4) = now;
    return !(At<int>(soldier, 0x25C0) == 1 && At<float>(block, 0x40) == 0.0f && now - At<uint32_t>(soldier, 0x2F4) < kPickedTurn);
}
// The game only turns his upper body, which swings back once it stops: after a turn by button (time over, or the player
// looks around himself) his whole body takes the direction over, as the game does it when he starts to aim (0x44DA39).
void KeepTurn(uint8_t* soldier, bool may, bool alone) {
    if (At<int>(soldier, 0x25C0) != 1 || (may && !alone)) return;
    const auto* block = At<const uint8_t*>(soldier, 0x23C0);
    const uint32_t place = reinterpret_cast<uint32_t>(block) - kBlocks;
    if (!block || place >= 4 * kBlockSize || place % kBlockSize || At<const uint8_t*>(block, 0x310) != soldier || !(features::PadAim(block) & features::kPadNoAssist)) return;
    *reinterpret_cast<int*>(soldier + 0x25C0) = 2;   // still picked by hand (the game asks for "not 0"), the turn is done
    if (At<int>(block, 0x318) != 0 || At<void*>(soldier, 0x267C)) return;
    using Turn = void(__thiscall*)(void*, float*);
    float body[3], upper[3];
    reinterpret_cast<Turn>(0x4C9A40)(soldier, body), reinterpret_cast<Turn>(0x432860)(soldier, upper);
    body[1] += upper[1], upper[1] = 0.0f;
    reinterpret_cast<Turn>(0x4C9A70)(soldier, body), reinterpret_cast<Turn>(0x4328B0)(soldier, upper), reinterpret_cast<Turn>(0x432AF0)(soldier, upper);
}
int __fastcall MayTurn(uint8_t* soldier) {
    const int may = reinterpret_cast<int(__fastcall*)(uint8_t*)>(kMayTurn)(soldier);
    const bool alone = LeaveAlone(soldier);
    KeepTurn(soldier, may != 0, alone);
#ifndef DS_DIST
    static const bool test = testenv("DS_ASSIST") != nullptr;
    static int reads = 0;
    const auto* block = At<const uint8_t*>(soldier, 0x23C0);
    if (test && block == reinterpret_cast<const uint8_t*>(kBlocks) && ++reads % 10 == 0) {
        auto* cameras = *reinterpret_cast<uint8_t**>(kCameras);
        const float* rot = reinterpret_cast<const float*>(cameras + At<int>(cameras, 0xEC0C) * 0x1D8 + 0x58);
        dslog::Write("Turn: read %d, may %d, left alone %d, target %08X, picked %d, view %.2f %.2f", reads, may, alone, At<uint32_t>(soldier, 0x255C), At<int>(soldier, 0x25C0), rot[1], rot[0]);
    }
#endif
    return may && !alone;
}
void __fastcall BodyTurn(uint8_t* soldier) {
    if (!LeaveAlone(soldier)) reinterpret_cast<void(__fastcall*)(uint8_t*)>(kBodyTurn)(soldier);
}
}  // namespace

bool aimassist::Install() {
    return patch::HookCall(kMayTurnSite, reinterpret_cast<const void*>(&MayTurn), kMayTurn) && patch::HookCall(kBodyTurnSite, reinterpret_cast<const void*>(&BodyTurn), kBodyTurn);
}

float aimassist::Look(const uint8_t* block, int player, int action, float value, bool moving) {
    const int level = padlayout::AimAssist(player);
    const bool turns = action == 0xB || action == 0xA || action == 0xE || action == 0x15 || action == 0x26, tilts = action == 0x16 || action == 0x25 || action == 0xF;
#ifndef DS_DIST
    static const bool test = testenv("DS_ASSIST") != nullptr;
#else
    constexpr bool test = false;
#endif
    if ((level <= 0 && !test) || !moving || !(turns || tilts)) return value;
    __try {
        const int slot = static_cast<int>((reinterpret_cast<uintptr_t>(block) - kBlocks) / kBlockSize);
        const bool aiming = At<int>(block, 0x318) == 1;
        const Aim aim = Find(block, slot);
        float out = value;
        if (aim.weight > 0.0f) {
            const Strength& s = kStrength[level];
            out *= 1.0f - s.slow * aim.weight * (aiming ? 1.0f : 0.5f);
            // Towards him: over the last degree less and less, so it never swings past; not against the player's own stick beyond its slowing.
            if (aiming && action >= 0x15) {
                const float away = turns ? aim.toYaw : (At<int>(block, 0x3B8) ? -aim.pitch : aim.pitch);
                out += s.pull * aim.weight * std::clamp(away, -1.0f, 1.0f);
            }
        }
#ifndef DS_DIST
        static int reads = 0;
        if (test && value != 0.0f && (aiming ? action == 0x26 || action == 0x15 : action == 0xB) && ++reads % 4 == 0) {
            auto* cameras = *reinterpret_cast<uint8_t**>(kCameras);
            const float* rot = reinterpret_cast<const float*>(cameras + At<int>(cameras, 0xEC0C + slot * 4) * 0x1D8 + 0x58);
            dslog::Write("Assist: read %d, action %X, mode %d, view %.2f %.2f, enemy %.2f beside: %.2f %.2f, middle %.2f, weight %.2f, stick %.3f -> %.3f", reads, action, At<int>(block, 0x318), rot[1], rot[0],
                         aim.beside, aim.yaw, aim.pitch, aim.toYaw, aim.weight, value, out);
        }
#endif
        return out;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return value;
    }
}
