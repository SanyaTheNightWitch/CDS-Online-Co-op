// Statistics (stats.cpp): what the squad has done, this mission and all in all.
#pragma once
#include <cstdint>
namespace stats {
void LevelStart();                                             // a level is about to load
void OnFrame();
void Save();                                                   // now, if anything is new
void Draw(bool allTime, float x, float y, float w, float h);   // the table, right now
constexpr uint32_t kState = 0x48, kItemText = 0xC01A0001;
void* Screen();                                                // the main menu's STATISTICS
const char* Text(uint32_t hash);
void Apply();
}  // namespace stats
