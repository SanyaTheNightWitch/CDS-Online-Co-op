#pragma once
// Included into every file by the build. Test runs steer the plugin with environment variables (DS_...). The clean version, for
// players, has none of that: there testenv() is always "not set", and what depends on it falls out of the build.
#include <cstdlib>
#ifdef DS_CLEAN
constexpr bool kClean = true;
#else
constexpr bool kClean = false;
#endif
#if defined DS_CLEAN && !defined DS_CLEANTEST
constexpr const char* testenv(const char*) noexcept { return nullptr; }
#else
inline const char* testenv(const char* name) noexcept { return getenv(name); }
#endif
