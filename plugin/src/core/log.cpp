#include "core/log.h"

#if !defined DS_DIST || defined DS_CLEAN

#include <windows.h>

#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <share.h>

namespace {
FILE* g_file = nullptr;
}

void dslog::Open() {
    char path[MAX_PATH];
    DWORD n = GetModuleFileNameA(nullptr, path, MAX_PATH);
    while (n > 0 && path[n - 1] != '\\') --n;
    path[n] = '\0';
    strcat_s(path, getenv("DS_PLAYER2") ? "DesertStormFix-player2.log" : "DesertStormFix.log");
    // The last session's log stays as DesertStormFix-previous.log: after a freeze the game is usually started again before anyone looks.
    char before[MAX_PATH + 16];
    strcpy_s(before, path);
    strcpy_s(before + strlen(before) - 4, 16, "-previous.log");
    MoveFileExA(path, before, MOVEFILE_REPLACE_EXISTING);   // (fails while another copy of the game writes it)
    g_file = _fsopen(path, "w", _SH_DENYWR);
}

void dslog::Write(const char* fmt, ...) {
    if (kClean && !strncmp(fmt, "[dev]", 5)) return;
    static LARGE_INTEGER start, freq;
    if (!start.QuadPart) QueryPerformanceCounter(&start), QueryPerformanceFrequency(&freq);
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    const double s = double(now.QuadPart - start.QuadPart) / double(freq.QuadPart);
    char buf[1100];
    const int n = snprintf(buf, sizeof buf, "[%4d:%06.3f] ", static_cast<int>(s / 60), s - 60 * static_cast<int>(s / 60));
    va_list args;
    va_start(args, fmt);
    vsnprintf(buf + n, sizeof buf - n, fmt, args);
    va_end(args);
    OutputDebugStringA(buf);
    OutputDebugStringA("\n");
    if (g_file) {
        fprintf(g_file, "%s\n", buf);
        fflush(g_file);
    }
}

#endif  // DS_DIST
