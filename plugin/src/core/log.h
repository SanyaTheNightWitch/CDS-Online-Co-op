#pragma once

// DesertStormFix.log next to the exe, rewritten every launch. Diagnostics only - not a settings file.
// Compiled out of distribution builds (DS_DIST), but not out of the clean version (DS_CLEAN): crashes and hitches are found with it.
namespace dslog {
#if defined DS_DIST && !defined DS_CLEAN
inline void Open() {}
template <class... Args>
inline void Write(const char*, const Args&...) {}
#else
void Open();
void Write(const char* fmt, ...);
#endif
}  // namespace dslog
