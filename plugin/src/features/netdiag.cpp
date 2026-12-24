// Online co-op: what the log needs when two PCs don't stay the same. The processor, what its approximate and curved maths
// answers (makers differ in the last digits), the game's files, and every unit's place in the first frames and at the first
// frame that differed. The two logs side by side then show what went apart.
#include <windows.h>
#include <intrin.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "core/log.h"
#include "features/features.h"

namespace {
uint32_t Fnv(const void* p, size_t n, uint32_t h = 2166136261u) {
    for (size_t i = 0; i < n; ++i) h = (h ^ static_cast<const uint8_t*>(p)[i]) * 16777619u;
    return h;
}

void Processor() {
    int r[4];
    char name[49] = "";
    __cpuid(r, 0x80000000);
    if (static_cast<uint32_t>(r[0]) >= 0x80000004)
        for (int i = 0; i < 3; ++i) __cpuid(r, 0x80000002 + i), memcpy(name + 16 * i, r, 16);
    __cpuid(r, 1);
    uint32_t rcp = 2166136261u, root = rcp, sines = rcp, angles = rcp, logs = rcp;
    for (int i = 1; i <= 4000; ++i) {
        float x = i * 0.0173f;
        const float a = _mm_cvtss_f32(_mm_rcp_ss(_mm_set_ss(x))), b = _mm_cvtss_f32(_mm_rsqrt_ss(_mm_set_ss(x)));
        double v1, v2, v3, v4;
        __asm {
            fld dword ptr [x]
            fsincos
            fstp v2
            fstp v1
            fld dword ptr [x]
            fld1
            fpatan
            fstp v3
            fld1
            fld dword ptr [x]
            fyl2x
            fstp v4
        }
        rcp = Fnv(&a, 4, rcp), root = Fnv(&b, 4, root), sines = Fnv(&v1, 8, Fnv(&v2, 8, sines)), angles = Fnv(&v3, 8, angles), logs = Fnv(&v4, 8, logs);
    }
    unsigned short control;
    __asm { fnstcw control }
    dslog::Write("PC: %s, family %X, 1/x %08X, 1/root %08X, sine %08X, angle %08X, log %08X, control %X/%X", name, r[0], rcp, root, sines, angles, logs, control, _mm_getcsr());
}

// Length and both ends of each file: the archives are too big to read them whole.
void Files(const std::string& dir, const std::string& shown, int depth, uint32_t& all, int& count) {
    WIN32_FIND_DATAA f;
    HANDLE h = FindFirstFileA((dir + "*").c_str(), &f);
    if (h == INVALID_HANDLE_VALUE) return;
    std::vector<std::string> dirs, lines;
    do {
        std::string name = f.cFileName;
        if (name[0] == '.') continue;
        std::transform(name.begin(), name.end(), name.begin(), [](char c) { return static_cast<char>(tolower(c)); });
        if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            if (depth && name != "desertstormmod" && name != "cdslauncher") dirs.push_back(name);
            continue;
        }
        const auto dot = name.rfind('.');
        const std::string end = dot == std::string::npos ? "" : name.substr(dot);
        if (end == ".log" || end == ".csv" || end == ".pdb" || end == ".sav" || end == ".txt" || end == ".conf" || end == ".ico" || end == ".bin") continue;
        uint32_t sum = Fnv(&f.nFileSizeLow, 4);
        if (FILE* in = _fsopen((dir + f.cFileName).c_str(), "rb", _SH_DENYNO)) {
            static uint8_t part[32768];
            size_t n = fread(part, 1, sizeof part, in);
            sum = Fnv(part, n, sum);
            if (f.nFileSizeLow > sizeof part) fseek(in, -static_cast<long>(sizeof part), SEEK_END), n = fread(part, 1, sizeof part, in), sum = Fnv(part, n, sum);
            fclose(in);
        }
        char text[24];
        snprintf(text, sizeof text, " %08X", sum);
        lines.push_back(name + text);
    } while (FindNextFileA(h, &f));
    FindClose(h);
    std::sort(lines.begin(), lines.end()), std::sort(dirs.begin(), dirs.end());
    std::string row;
    for (size_t i = 0; i < lines.size(); ++i) {
        all = Fnv(lines[i].data(), lines[i].size(), all), ++count;
        row += (row.empty() ? "" : ", ") + lines[i];
        if (row.size() > 700 || i + 1 == lines.size()) dslog::Write("File: %s%s", shown.c_str(), row.c_str()), row.clear();
    }
    for (const auto& d : dirs) Files(dir + d + "\\", shown + d + "\\", depth - 1, all, count);
}

struct Unit { int id; uint32_t kind; uint32_t at[3], turn, health; };
struct Shot { uint32_t tick = 0; std::vector<Unit> units; };
constexpr int kShots = 40;
Shot g_shots[kShots];
}  // namespace

void features::DiagSession() {
    Processor();
    static bool once = false;
    if (once) return;
    once = true;
    char path[MAX_PATH];
    GetModuleFileNameA(nullptr, path, MAX_PATH);
    *(strrchr(path, '\\') + 1) = 0;
    uint32_t all = 2166136261u;
    int count = 0;
    const DWORD t = GetTickCount();
    Files(path, "", 4, all, count);
    dslog::Write("Files: %d, together %08X, %lu ms", count, all, GetTickCount() - t);
}

void features::DiagUnit(uint32_t tick, int id, uint32_t kind, const float* at, const float* turn, uint32_t health) {
    Shot& s = g_shots[tick / 10 % kShots];
    if (s.tick != tick) s.tick = tick, s.units.clear();
    Unit u{id, kind, {}, Fnv(turn, 36), health};
    memcpy(u.at, at, 12);
    s.units.push_back(u);
}

void features::DiagShow(uint32_t tick, const char* why) {
    const Shot& s = g_shots[tick / 10 % kShots];
    if (s.tick != tick) return dslog::Write("State: frame %u is no longer known (%s)", tick, why);
    dslog::Write("State: frame %u, %u units (%s): id kind place turn health", tick, static_cast<unsigned>(s.units.size()), why);
    std::string row;
    for (size_t i = 0; i < s.units.size(); ++i) {
        const Unit& u = s.units[i];
        char text[96];
        snprintf(text, sizeof text, "%d %u %08X %08X %08X %08X %X", u.id, u.kind, u.at[0], u.at[1], u.at[2], u.turn, u.health);
        row += (row.empty() ? "" : " | ") + std::string(text);
        if (i % 5 == 4 || i + 1 == s.units.size()) dslog::Write("U %u %s", tick, row.c_str()), row.clear();
    }
}
