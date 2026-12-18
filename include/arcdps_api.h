// Minimal arcdps extension API: only what Guild Recruiter needs.
// Layout follows deltaconnected's published arcdps_exports struct.
#pragma once

#include <windows.h>
#include <cstdint>

typedef uintptr_t (*arc_fn_wnd)(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
typedef uintptr_t (*arc_fn_combat)(void* ev, void* src, void* dst, const char* skillname, uint64_t id, uint64_t revision);
typedef uintptr_t (*arc_fn_imgui)(uint32_t not_charsel_or_loading, uint32_t hide_if_combat_or_ooc);
typedef uintptr_t (*arc_fn_opts)();
typedef uintptr_t (*arc_fn_optwin)(const char* windowname);

struct arcdps_exports
{
    uintptr_t     size;            // sizeof(arcdps_exports); if sig == 0, pointer to an error string
    uint32_t      sig;             // unique non-zero signature
    uint32_t      imguivers;       // IMGUI_VERSION_NUM we built against
    const char*   out_name;
    const char*   out_build;
    arc_fn_wnd    wnd_nofilter;
    arc_fn_combat combat;
    arc_fn_imgui  imgui;
    arc_fn_opts   options_tab;
    arc_fn_combat combat_local;
    arc_fn_wnd    wnd_filter;
    arc_fn_optwin options_windows;
};
