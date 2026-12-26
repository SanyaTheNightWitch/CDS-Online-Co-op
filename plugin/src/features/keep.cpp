// Settings the game forgets: MUSIC and FX volume (OPTIONS), mouse sensitivity and INVERT (MOUSE OPTIONS) are only written into saved games
// (0x415AA0), so a new start has the defaults and loading a save (0x415ED0) brings back what was set when it was made. Here the player's last
// choice is kept in the registry and put back at the start, and whenever the game changes screens, so also after a save was loaded.
// Also a small store for our own menus' choices (keep::Get / Set).
#include <winsock2.h>
#include <windows.h>

#include <cstdint>
#include <cstdlib>
#include <cstring>

#include "core/log.h"
#include "features/features.h"
#include "features/netlink.h"

namespace {
constexpr uint32_t kState = 0x617C18, kSound = 0x63C9AC, kLook = 0x60F9F4;   // player 1's block +0x43C: sensitivity x, y, invert
constexpr uint32_t kStateOptions = 4, kStateMouse = 0x1F;

bool Place(HKEY& root, const char*& key) {   // test runs keep theirs apart from the user's
    root = HKEY_LOCAL_MACHINE, key = "SOFTWARE\\Pivotal Games\\Conflict Desert Storm\\Enhancements";
    if (!features::ProbeTest()) return true;
    root = HKEY_CURRENT_USER, key = "Software\\CDSModTest";
    return testenv("DS_STATKEY") != nullptr;
}

struct Item {
    const char* name;
    uint32_t screen;     // where the player changes it
    bool number;         // float (else 0 / 1)
    float low, high;
    uint32_t value;
    bool known;
};
// The sound object's +0x18 is FX (it goes into every sound in the world, 0x55ED82; slider FX_VOL at 0x471B0A), +0x1C music. Until 0.25 the two
// had each other's names here, so old choices are read under the wrong one (Load).
Item g_items[] = {{"VolumeFx", kStateOptions, true, 0.0f, 1.0f}, {"VolumeMusic", kStateOptions, true, 0.0f, 1.0f},
                  {"MouseSpeedX", kStateMouse, true, 100.0f, 300.0f}, {"MouseSpeedY", kStateMouse, true, 100.0f, 300.0f}, {"MouseInvert", kStateMouse, false}};

uint32_t* Where(int i) {
    if (i >= 2) return features::NetPlayers() >= 2 ? nullptr : reinterpret_cast<uint32_t*>(kLook + (i - 2) * 4);   // (online each block holds its player's)
    auto* sound = *reinterpret_cast<uint8_t**>(kSound);
    return sound ? reinterpret_cast<uint32_t*>(sound + 0x18 + i * 4) : nullptr;
}
bool Good(const Item& item, uint32_t v) {
    float f;
    memcpy(&f, &v, sizeof f);
    return item.number ? f >= item.low - 0.01f && f <= item.high + 0.01f : v <= 1;
}
void Load() {
    static bool done = false;
    if (done) return;
    done = true;
    for (Item& item : g_items) item.known = keep::Get(item.name, item.value) && Good(item, item.value);
    static const char* const kOld[2] = {"MusicVolume", "FxVolume"};
    for (int i = 0; i < 2; ++i)
        if (Item& item = g_items[i]; !item.known) item.known = keep::Get(kOld[i], item.value) && Good(item, item.value);
}
void PutBack(const char* when) {
    Load();
    for (int i = 0; i < static_cast<int>(sizeof g_items / sizeof *g_items); ++i) {
        uint32_t* at = Where(i);
        if (!g_items[i].known || !at || *at == g_items[i].value) continue;
        *at = g_items[i].value;
        dslog::Write("Settings: %s put back (%s)", g_items[i].name, when);
    }
}
}  // namespace

bool keep::Get(const char* name, uint32_t& v) {
    HKEY root;
    const char* path;
    DWORD read = 0, size = sizeof read;
    if (!Place(root, path) || RegGetValueA(root, path, name, RRF_RT_REG_DWORD, nullptr, &read, &size) != ERROR_SUCCESS) return false;
    v = read;
    return true;
}
void keep::Set(const char* name, uint32_t v) {
    HKEY root, key = nullptr;
    const char* path;
    if (features::LocalTest() == 2 || !Place(root, path) || RegCreateKeyExA(root, path, 0, nullptr, 0, KEY_SET_VALUE, nullptr, &key, nullptr) != ERROR_SUCCESS) return;
    const DWORD d = v;
    RegSetValueExA(key, name, 0, REG_DWORD, reinterpret_cast<const BYTE*>(&d), sizeof d);
    RegCloseKey(key);
}

uint32_t keep::Current(const char* name) {
    for (int i = 0; i < static_cast<int>(sizeof g_items / sizeof *g_items); ++i)
        if (!strcmp(g_items[i].name, name)) {
            if (i >= 2) return net::Choice().v[i - 2];
            const uint32_t* at = Where(i);
            return at ? *at : g_items[i].value;
        }
    return 0;
}
void keep::Choose(const char* name, uint32_t v) {
    for (int i = 0; i < static_cast<int>(sizeof g_items / sizeof *g_items); ++i) {
        Item& item = g_items[i];
        if (strcmp(item.name, name) || !Good(item, v)) continue;
        item.value = v, item.known = true;
        Set(item.name, v);
        if (i >= 2) {
            net::Look look = net::Choice();
            look.v[i - 2] = v;
            net::Choose(look);
        } else if (uint32_t* at = Where(i)) {
            *at = v;
        }
        float f;
        memcpy(&f, &v, sizeof f);
        if (item.number) dslog::Write("Settings: %s %.2f chosen", name, f);
        else dslog::Write("Settings: %s %u chosen", name, v);
    }
}

void keep::OnFrame() {
    static uint32_t last = ~0u;
    static const void* sound = nullptr;
    const uint32_t state = *reinterpret_cast<const uint32_t*>(kState);
    constexpr int kItems = sizeof g_items / sizeof *g_items;
    static uint32_t before[kItems];
    for (int i = 0; i < kItems; ++i) {   // changed on its screen: the player's choice
        Item& item = g_items[i];
        const uint32_t* at = Where(i);
        if (!at) continue;
        if (last == item.screen && *at != before[i] && Good(item, *at)) {
            item.value = *at, item.known = true;
            Set(item.name, item.value);
            float f;
            memcpy(&f, at, sizeof f);
            if (item.number) dslog::Write("Settings: %s %.2f saved", item.name, f);
            else dslog::Write("Settings: %s %u saved", item.name, *at);
        }
    }
    if (const void* now = *reinterpret_cast<void* const*>(kSound); now != sound) sound = now, PutBack("start");
    else if (state != last) PutBack("new screen");
    for (int i = 0; i < kItems; ++i)
        if (const uint32_t* at = Where(i)) before[i] = *at;
    last = state;
}
