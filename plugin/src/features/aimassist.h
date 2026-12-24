// Aim assist for pads (aimassist.cpp).
#pragma once
#include <cstdint>
namespace aimassist {
// The value of a looking action (0xA / 0xB, 0xE, 0xF, 0x15, 0x16, 0x25, 0x26), as turning speed, after the assist; moving = one of the player's sticks is.
bool Install();   // NONE also turns off the game's own turning towards the current target
float Look(const uint8_t* block, int player, int action, float value, bool moving);
}
