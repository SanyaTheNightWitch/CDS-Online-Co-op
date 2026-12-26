// Joining a game that is already running (netlink.cpp): the mission so far is played again as fast as the PC can, unseen. The game's drawing
// has to run all the same: on its way it moves what hangs on vehicles and soldiers (their bones), and the dice for dust and smoke are
// rolled there. Only the orders to the graphics card are dropped: the Direct3D 8 device's methods for drawing, clearing and showing.
#include <windows.h>

#include <cstdint>

#include "core/log.h"
#include "core/patch.h"
#include "features/features.h"

namespace {
constexpr uint32_t kRenderer = 0x63C924, kDevice = 0x40530;   // renderer +0x40530: IDirect3DDevice8
HRESULT __stdcall Present(void*, const void*, const void*, HWND, const void*) { return S_OK; }
HRESULT __stdcall Clear(void*, DWORD, const void*, DWORD, DWORD, float, DWORD) { return S_OK; }
HRESULT __stdcall Draw(void*, int, UINT, UINT) { return S_OK; }
HRESULT __stdcall DrawIndexed(void*, int, UINT, UINT, UINT, UINT) { return S_OK; }
HRESULT __stdcall DrawUp(void*, int, UINT, const void*, UINT) { return S_OK; }
HRESULT __stdcall DrawIndexedUp(void*, int, UINT, UINT, UINT, const void*, int, const void*, UINT) { return S_OK; }
struct Method { int index; const void* ours; uint32_t was; } g_methods[] = {
    {15, reinterpret_cast<const void*>(&Present), 0}, {36, reinterpret_cast<const void*>(&Clear), 0}, {70, reinterpret_cast<const void*>(&Draw), 0},
    {71, reinterpret_cast<const void*>(&DrawIndexed), 0}, {72, reinterpret_cast<const void*>(&DrawUp), 0}, {73, reinterpret_cast<const void*>(&DrawIndexedUp), 0}};
uint32_t g_table = 0;   // the device's, while its methods are ours
}  // namespace

void features::DrawNothing(bool on) {
    if (on == (g_table != 0)) return;
    if (!on) {
        for (Method& m : g_methods) patch::Write(g_table + m.index * 4, &m.was, 4);
        g_table = 0;
        return;
    }
    const auto* renderer = *reinterpret_cast<const uint8_t* const*>(kRenderer);
    const auto* device = renderer ? *reinterpret_cast<const uint32_t* const*>(renderer + kDevice) : nullptr;
    if (!device) return;
    g_table = *device;
    for (Method& m : g_methods) m.was = *reinterpret_cast<const uint32_t*>(g_table + m.index * 4), patch::Write(g_table + m.index * 4, &m.ours, 4);
}
