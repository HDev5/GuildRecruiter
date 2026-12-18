// Nexus loader glue. Builds GuildRecruiter.dll (ImGui 1.80, same as Nexus).

#include <windows.h>

#include <cstring>
#include <filesystem>
#include <string>

#include "Nexus.h"
#include "imgui.h"
#include "core.h"

namespace fs = std::filesystem;

static AddonAPI_t*      API = nullptr;
static NexusLinkData_t* NexusLink = nullptr;
static const char*      ADDON_NAME = "Guild Recruiter";
static const char*      KB_COPY = "KB_GUILDRECRUITER_COPY";

static void NexusAlert(const char* msg) { if (API) API->GUI_SendAlert(msg); }
static void NexusLog(const char* msg)   { if (API) API->Log(LOGL_INFO, ADDON_NAME, msg); }

static void Render()        { Core::Frame(!NexusLink || NexusLink->IsGameplay); }
static void RenderOptions() { Core::RenderOptions(); }

static void OnKeybind(const char* identifier, bool isRelease)
{
    if (isRelease || strcmp(identifier, KB_COPY) != 0) return;
    if (Core::CopyMessage()) NexusAlert("Recruitment message copied.");
}

static void AddonLoad(AddonAPI_t* api)
{
    API = api;

    ImGui::SetCurrentContext(static_cast<ImGuiContext*>(API->ImguiContext));
    ImGui::SetAllocatorFunctions(
        reinterpret_cast<void* (*)(size_t, void*)>(API->ImguiMalloc),
        reinterpret_cast<void (*)(void*, void*)>(API->ImguiFree));

    NexusLink = static_cast<NexusLinkData_t*>(API->DataLink_Get(DL_NEXUS_LINK));

    fs::path dir = API->Paths_GetAddonDirectory("GuildRecruiter");
    std::error_code ec;
    fs::create_directories(dir, ec);

    Core::Host host;
    host.Alert = NexusAlert;
    host.Log = NexusLog;
    host.KeybindHint = "(also bindable in Nexus keybinds)";
    Core::Init(host, (dir / "settings.ini").string(), API->DataLink_Get(DL_MUMBLE_LINK));

    API->GUI_Register(RT_Render, Render);
    API->GUI_Register(RT_OptionsRender, RenderOptions);
    API->InputBinds_RegisterWithString(KB_COPY, OnKeybind, "(null)");
}

static void AddonUnload()
{
    API->GUI_Deregister(RenderOptions);
    API->GUI_Deregister(Render);
    API->InputBinds_Deregister(KB_COPY);
    Core::Shutdown();
    NexusLink = nullptr;
    API = nullptr;
}

static AddonDefinition_t AddonDef{};

extern "C" __declspec(dllexport) AddonDefinition_t* GetAddonDef()
{
    AddonDef.Signature   = 0x6A7E0C21; // arbitrary unique ID for an unlisted addon
    AddonDef.APIVersion  = NEXUS_API_VERSION;
    AddonDef.Name        = ADDON_NAME;
    AddonDef.Version     = { 1, 1, 0, 0 };
    AddonDef.Author      = "HDev5";
    AddonDef.Description = "On zone-in, copies your guild recruitment message to the clipboard and reminds you to post it.";
    AddonDef.Load        = AddonLoad;
    AddonDef.Unload      = AddonUnload;
    AddonDef.Flags       = AF_None;
    AddonDef.Provider    = UP_GitHub;  // Nexus checks the latest GitHub release for updates
    AddonDef.UpdateLink  = "https://github.com/HDev5/GuildRecruiter";
    return &AddonDef;
}

BOOL APIENTRY DllMain(HMODULE, DWORD, LPVOID) { return TRUE; }
