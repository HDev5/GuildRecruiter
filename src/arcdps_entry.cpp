// arcdps loader glue. Builds arcdps_guildrecruiter.dll against arcdps's ImGui.
//
// arcdps has no MumbleLink feed, keybind API or alert API, so Core opens
// MumbleLink itself and the reminder window is the only notification.

#include <windows.h>

#include <string>

#include "arcdps_api.h"
#include "imgui.h"
#include "core.h"

static constexpr uint32_t SIG = 0x6A7E0C22;
static arcdps_exports     Exports{};
static HMODULE            SelfModule = nullptr;
static char               ErrorText[256];

static std::string SettingsPathNextToDll()
{
    // Keep settings beside our DLL, wherever arcdps loaded it from.
    char path[MAX_PATH] = {};
    GetModuleFileNameA(SelfModule, path, MAX_PATH);
    std::string p = path;
    size_t slash = p.find_last_of("\\/");
    p = (slash == std::string::npos) ? std::string() : p.substr(0, slash + 1);
    return p + "arcdps_guildrecruiter.ini";
}

static uintptr_t cb_imgui(uint32_t not_charsel_or_loading, uint32_t)
{
    Core::Frame(not_charsel_or_loading != 0);
    return 0;
}

static uintptr_t cb_options_tab()
{
    Core::RenderOptions();
    return 0;
}

static arcdps_exports* mod_init()
{
    Exports = {};
    Exports.size        = sizeof(arcdps_exports);
    Exports.sig         = SIG;
    Exports.imguivers   = IMGUI_VERSION_NUM;
    Exports.out_name    = "Guild Recruiter";
    Exports.out_build   = "1.1.0";
    Exports.imgui       = cb_imgui;
    Exports.options_tab = cb_options_tab;

    Core::Host host;
    Core::Init(host, SettingsPathNextToDll(), nullptr);
    return &Exports;
}

static arcdps_exports* mod_init_error()
{
    // arcdps convention: sig == 0 means "failed", and size points to the reason.
    Exports = {};
    Exports.sig  = 0;
    Exports.size = reinterpret_cast<uintptr_t>(ErrorText);
    return &Exports;
}

static void mod_release()
{
    Core::Shutdown();
}

extern "C" __declspec(dllexport)
void* get_init_addr(char* /*arcversion*/, void* imguictx, void* /*id3dptr*/,
                    HANDLE /*arcdll*/, void* mallocfn, void* freefn, uint32_t imguiversion)
{
    // Our ImGui must match arcdps's exactly, or we'd corrupt its context.
    if (imguiversion != IMGUI_VERSION_NUM)
    {
        snprintf(ErrorText, sizeof(ErrorText),
                 "Guild Recruiter was built for ImGui %d but arcdps uses %u. Rebuild with ARCDPS_IMGUI_TAG set to match.",
                 IMGUI_VERSION_NUM, imguiversion);
        return reinterpret_cast<void*>(mod_init_error);
    }

    ImGui::SetCurrentContext(static_cast<ImGuiContext*>(imguictx));
    if (mallocfn && freefn)
        ImGui::SetAllocatorFunctions(reinterpret_cast<ImGuiMemAllocFunc>(mallocfn),
                                     reinterpret_cast<ImGuiMemFreeFunc>(freefn));
    return reinterpret_cast<void*>(mod_init);
}

extern "C" __declspec(dllexport)
void* get_release_addr()
{
    return reinterpret_cast<void*>(mod_release);
}

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID)
{
    if (reason == DLL_PROCESS_ATTACH) SelfModule = module;
    return TRUE;
}
