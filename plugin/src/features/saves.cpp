// Unlimited saves (registry Enhancements\\UnlimitedSaves, 1 unless set to 0).
// The campaign object ([0x60EDC0]) holds how many saves each difficulty allows (+0x5B easy, +0x5C, +0x5D) and how many were
// made (+0x5A). FUN_00459190 returns what is left: the pause menu greys SAVE GAME out at 0 (0x472026) and the save screen
// prints it (0x4757C8). It answers 99 now; the text (catalog SAVEGAME_LIMIT) says so without a number (SavesText).
// A new save's name counts up from the number of saves until one is free, but gave up at 45 (0x459164): 127 now. The save
// and load lists still show the 45 newest files; older ones stay on the disk.
//
// Room in a save, always on: the saver ([0x60EDC4]) has one buffer, +0x98, of a fixed size, +0x9C = 0x2AF53 + 0x2F8 (made
// at 0x4154A1), and the writers never look at its end. A soldier takes 0x220 bytes, a vehicle 0x1E4, a gun 0x64. Mission 3
// as shipped fills 171 of the 176 KB; the sandbox's soldiers would write past it. 0x40000 more: nothing else holds the
// size, and a shorter save of before still loads (the buffer is cleared, then read as far as the file goes).
#include <cstdint>

#include "core/log.h"
#include "core/patch.h"
#include "core/settings.h"
#include "features/features.h"

namespace {
constexpr uint32_t kTextSavesLeft = 0x9ACF61C3;
bool g_on = false;

constexpr uint32_t kWriteCall = 0x4156AB, kWrite = 0x415850;
void* __fastcall WriteSave(void* saver, void*, uint8_t* buffer) {
    void* end = reinterpret_cast<void*(__thiscall*)(void*, uint8_t*)>(kWrite)(saver, buffer);
    const uint32_t size = *reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(saver) + 0x9C);
    uint32_t used = size;
    while (used && !buffer[used - 1]) --used;
    dslog::Write("Save: %u of %u bytes used", used, size);
    return end;
}
}  // namespace

const char* features::SavesText(uint32_t hash) { return g_on && hash == kTextSavesLeft ? "Unlimited saves" : nullptr; }

void features::ApplySaves() {
    static const uint8_t room[] = {0x53, 0xAF, 0x02, 0x00}, moreRoom[] = {0x53, 0xAF, 0x06, 0x00};
    static const BytePatch kRoom[] = {{"save buffer", 0x4154A7, room, moreRoom, 4, false}};
    patch::ApplyGroup("Room in saves", kRoom);
    if (!patch::HookCall(kWriteCall, reinterpret_cast<const void*>(&WriteSave), kWrite))
        dslog::Write("[fail] Saves: write call at 0x%08X not recognised", kWriteCall);
    if (!settings::Get().unlimitedSaves) return;
    static const uint8_t left[] = {0xA1, 0x78, 0xF5}, all[] = {0xB0, 0x63, 0xC3};        // mov al, 99; ret
    static const uint8_t names[] = {0x83, 0xFF, 0x2D}, more[] = {0x83, 0xFF, 0x7F};      // cmp edi, 127
    static const BytePatch kPatches[] = {{"saves left", 0x459190, left, all, 3, false}, {"save names", 0x459164, names, more, 3, false}};
    g_on = patch::ApplyGroup("Unlimited saves", kPatches);
}
