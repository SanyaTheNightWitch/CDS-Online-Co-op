#include "core/settings.h"

#include <windows.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "core/log.h"
#include "core/patch.h"

namespace {
constexpr char kKey[] = "SOFTWARE\\Pivotal Games\\Conflict Desert Storm\\Enhancements";
settings::Values g_values;

void Read(HKEY key, const char* name, uint32_t& value, uint32_t lo, uint32_t hi) {
    DWORD v, size = sizeof v, type;
    if (RegQueryValueExA(key, name, nullptr, &type, reinterpret_cast<BYTE*>(&v), &size) == ERROR_SUCCESS &&
        type == REG_DWORD)
        value = std::clamp<uint32_t>(v, lo, hi);
}

void Read(HKEY key, const char* name, bool& value) {
    uint32_t v = value;
    Read(key, name, v, 0, 1);
    value = v != 0;
}

bool Put(HKEY key, const char* name, uint32_t value) {
    DWORD v = value;
    return RegSetValueExA(key, name, 0, REG_DWORD, reinterpret_cast<const BYTE*>(&v), sizeof v) == ERROR_SUCCESS;
}
// Tests: DS_GFX = "DrawDistance=1,Shadows=0,..." instead of the launcher's own display options.
int __fastcall Option(void* key, void*, const char* name, uint32_t* out) {
    const int had = reinterpret_cast<int(__thiscall*)(void*, const char*, uint32_t*)>(0x4C1440)(key, name, out);
    const char* at = strstr(testenv("DS_GFX"), name);
    dslog::Write("Option %s: saved %d (%u)%s%s", name, had, had ? *out : 0, at ? ", test " : "", at ? at : "");
    if (!at) return had;
    *out = atoi(at + strlen(name) + 1);
    return 1;
}
}  // namespace

const settings::Values& settings::Get() { return g_values; }

void settings::Load() {
    if (testenv("DS_GFX"))
        for (uint32_t site : {0x447D7C, 0x447D9A, 0x447DB8, 0x447DD6, 0x447DF4, 0x447E12, 0x447E30, 0x447E51, 0x447E6F, 0x447E8D, 0x447EAB})
            patch::HookCall(site, reinterpret_cast<const void*>(&Option), 0x4C1440);
    HKEY key;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, kKey, 0, KEY_READ, &key) == ERROR_SUCCESS) {
        Read(key, "HudScaling", g_values.hudScaling);
        Read(key, "HudScalePercent", g_values.hudScalePercent, 25, 400);
        Read(key, "Controller", g_values.controller);
        Read(key, "PadDeadzone", g_values.padDeadzone, 0, 90);
        Read(key, "FpsCap", g_values.fpsCap, 0, 1000);
        if (g_values.fpsCap == 0 || g_values.fpsCap > 240) g_values.fpsCap = 240;  // 240 is the most (older "unlimited")
        Read(key, "FpsCapToRefresh", g_values.fpsCapToRefresh);
        Read(key, "UnlimitedSaves", g_values.unlimitedSaves);
        Read(key, "SplitScreenLayout", g_values.splitScreenLayout, 0, 1);
        Read(key, "DiscordPresence", g_values.discordPresence);
        Read(key, "DisplayMode", g_values.displayMode, 0, 2);
        Read(key, "SkipIntro", g_values.skipIntro);
        Read(key, "SkipCutscenes", g_values.skipCutscenes);
        Read(key, "Language", g_values.language, 0, 5);
        Read(key, "Antialiasing", g_values.antialiasing, 0, 16);
        Read(key, "Anisotropy", g_values.anisotropy, 0, 16);
        Read(key, "MouseAcceleration", g_values.mouseAcceleration);
        Read(key, "VSync", g_values.vsync);
        Read(key, "PerfOverlay", g_values.perfOverlay);
        RegCloseKey(key);
    }
    if (const char* t = testenv("DS_SET")) sscanf(t, "%u,%u,%u", &g_values.fpsCap, &g_values.padDeadzone, &g_values.displayMode), g_values.discordPresence = false, g_values.skipIntro = true;   // tests
    if (const char* t = testenv("DS_LANG")) g_values.language = std::clamp(atoi(t), 0, 5);
    const Values& v = g_values;
    dslog::Write("Settings: HudScaling=%d HudScalePercent=%u Controller=%d PadDeadzone=%u FpsCap=%u FpsCapToRefresh=%d "
                "SplitScreenLayout=%u DiscordPresence=%d DisplayMode=%u SkipIntro=%d SkipCutscenes=%d "
                "Antialiasing=%u Anisotropy=%u",
                v.hudScaling, v.hudScalePercent, v.controller, v.padDeadzone, v.fpsCap, v.fpsCapToRefresh,
                v.splitScreenLayout, v.discordPresence, v.displayMode, v.skipIntro, v.skipCutscenes,
                v.antialiasing, v.anisotropy);
}

bool settings::Save(const Values& v) {
    HKEY key;
    if (RegCreateKeyExA(HKEY_LOCAL_MACHINE, kKey, 0, nullptr, 0, KEY_WRITE, nullptr, &key, nullptr) != ERROR_SUCCESS) {
        dslog::Write("Settings: cannot open the registry key for writing");
        return false;
    }
    bool ok = Put(key, "HudScaling", v.hudScaling) && Put(key, "HudScalePercent", v.hudScalePercent) &&
              Put(key, "Controller", v.controller) && Put(key, "PadDeadzone", v.padDeadzone) &&
              Put(key, "FpsCap", v.fpsCap) && Put(key, "FpsCapToRefresh", v.fpsCapToRefresh) &&
              Put(key, "SplitScreenLayout", v.splitScreenLayout) && Put(key, "DiscordPresence", v.discordPresence) &&
              Put(key, "DisplayMode", v.displayMode) && Put(key, "SkipIntro", v.skipIntro) &&
              Put(key, "SkipCutscenes", v.skipCutscenes) && Put(key, "Language", v.language) && Put(key, "Antialiasing", v.antialiasing) &&
              Put(key, "Anisotropy", v.anisotropy) && Put(key, "MouseAcceleration", v.mouseAcceleration) &&
              Put(key, "VSync", v.vsync) && Put(key, "PerfOverlay", v.perfOverlay);
    RegCloseKey(key);
    if (ok) g_values = v;
    return ok;
}
