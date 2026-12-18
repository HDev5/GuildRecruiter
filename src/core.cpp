// GuildRecruiter core: zone-in detection, clipboard, reminder window, settings.
//
// When you zone into a new map, it puts your guild recruitment message on the
// clipboard and pops up a reminder. YOU post it (Enter, Ctrl+V, Enter).
//
// On purpose, this addon never sends keystrokes or chat to the game. Doing that
// automatically would break ArenaNet's one-keypress-one-action macro policy.

#include "core.h"

#include <windows.h>
#include <shellapi.h>

#include <chrono>
#include <cstring>
#include <fstream>
#include <mutex>
#include <string>
#include <unordered_map>

#include "imgui.h"

using Clock = std::chrono::steady_clock;

namespace
{
// ---------------------------------------------------------------------------
// MumbleLink layout (standard LinkedMem + GW2's context block)
// ---------------------------------------------------------------------------
struct GW2Context
{
    unsigned char ServerAddress[28];
    uint32_t      MapID;
    uint32_t      MapType;
    uint32_t      ShardID;
    uint32_t      Instance;
    uint32_t      BuildID;
    uint32_t      UIState;
};

struct LinkedMem
{
    uint32_t      UIVersion;
    uint32_t      UITick;
    float         AvatarPosition[3];
    float         AvatarFront[3];
    float         AvatarTop[3];
    wchar_t       Name[256];
    float         CameraPosition[3];
    float         CameraFront[3];
    float         CameraTop[3];
    wchar_t       Identity[256];
    uint32_t      ContextLength;
    unsigned char Context[256];
    wchar_t       Description[2048];
};

// GW2 map types (from the MumbleLink docs)
enum MapType : uint32_t
{
    MT_PvP = 2, MT_Instance = 4, MT_Public = 5, MT_Tournament = 6, MT_UserTournament = 8,
    MT_WvW_EBG = 9, MT_WvW_EotM = 15, MT_PublicMini = 16, MT_WvW_Lounge = 18,
};

constexpr size_t MSG_MAX    = 512;
constexpr int    CHAT_LIMIT = 199;   // GW2 chat line limit

struct Settings
{
    bool Enabled         = true;
    bool AutoCopy        = true;   // put the message on the clipboard on zone-in
    bool ShowPrompt      = true;   // show the little reminder window
    bool SendAlert       = true;   // loader's on-screen alert text (Nexus only)
    bool PublicMaps      = true;   // open world (incl. public mini maps)
    bool WvWMaps         = false;
    bool OtherMaps       = false;  // instances, PvP, etc.
    int  CooldownMinutes = 30;     // per map ID
    int  PromptSeconds   = 20;     // auto-hide the reminder after this long
    char Message[MSG_MAX] = "[TAG] Guild Name is recruiting! Casual & friendly, all content. Whisper me for an invite!";
};

Core::Host        H;
Settings          S;
std::mutex        SettingsMutex;
std::string       SettingsPath;

const LinkedMem*  MumbleLink = nullptr;
HANDLE            OwnMumbleMapping = nullptr;   // only when we opened it ourselves
bool              OwnsMumble = false;

uint32_t          LastMapID = 0;
uint32_t          PromptMapID = 0;
bool              PromptVisible = false;
bool              PromptCopied = false;
Clock::time_point PromptShownAt;
std::unordered_map<uint32_t, Clock::time_point> LastPromptedAt; // per map ID

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------
void Log(const char* msg)   { if (H.Log) H.Log(msg); }
void Alert(const char* msg) { if (S.SendAlert && H.Alert) H.Alert(msg); }

bool CopyToClipboard(const char* utf8)
{
    int wlen = MultiByteToWideChar(CP_UTF8, 0, utf8, -1, nullptr, 0);
    if (wlen <= 0) return false;

    HGLOBAL mem = GlobalAlloc(GMEM_MOVEABLE, (size_t)wlen * sizeof(wchar_t));
    if (!mem) return false;
    MultiByteToWideChar(CP_UTF8, 0, utf8, -1, (wchar_t*)GlobalLock(mem), wlen);
    GlobalUnlock(mem);

    if (!OpenClipboard(nullptr)) { GlobalFree(mem); return false; }
    EmptyClipboard();
    bool ok = SetClipboardData(CF_UNICODETEXT, mem) != nullptr;
    CloseClipboard();
    if (!ok) GlobalFree(mem);
    return ok;
}

bool IsWvW(uint32_t t)
{
    return (t >= MT_WvW_EBG && t <= MT_WvW_EotM) || t == MT_WvW_Lounge;
}

bool MapTypeAllowed(uint32_t t)
{
    if (t == MT_Public || t == MT_PublicMini) return S.PublicMaps;
    if (IsWvW(t))                             return S.WvWMaps;
    return S.OtherMaps;
}

const char* MapTypeName(uint32_t t)
{
    if (t == MT_Public || t == MT_PublicMini) return "Open world";
    if (IsWvW(t))                             return "WvW";
    if (t == MT_Instance)                     return "Instance";
    if (t == MT_PvP || t == MT_Tournament || t == MT_UserTournament) return "PvP";
    return "Other";
}

// ---------------------------------------------------------------------------
// Opening MumbleLink ourselves (arcdps doesn't provide it)
// ---------------------------------------------------------------------------
std::wstring MumbleLinkName()
{
    // GW2's "-mumble <name>" launch option renames the shared memory.
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    std::wstring name = L"MumbleLink";
    if (argv)
    {
        for (int i = 0; i + 1 < argc; ++i)
            if (_wcsicmp(argv[i], L"-mumble") == 0) { name = argv[i + 1]; break; }
        LocalFree(argv);
    }
    return name;
}

void OpenOwnMumbleLink()
{
    std::wstring name = MumbleLinkName();
    // Same as Mumble and other overlays: open it if the game made it already,
    // otherwise create it and the game will attach to ours.
    OwnMumbleMapping = OpenFileMappingW(FILE_MAP_READ, FALSE, name.c_str());
    if (!OwnMumbleMapping)
        OwnMumbleMapping = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE,
                                              0, sizeof(LinkedMem), name.c_str());
    if (!OwnMumbleMapping) { Log("Could not open MumbleLink."); return; }

    MumbleLink = static_cast<const LinkedMem*>(
        MapViewOfFile(OwnMumbleMapping, FILE_MAP_READ, 0, 0, sizeof(LinkedMem)));
    if (!MumbleLink)
    {
        CloseHandle(OwnMumbleMapping);
        OwnMumbleMapping = nullptr;
        Log("Could not map MumbleLink.");
        return;
    }
    OwnsMumble = true;
}

// ---------------------------------------------------------------------------
// Settings persistence (simple key=value file)
// ---------------------------------------------------------------------------
void SaveSettings()
{
    if (SettingsPath.empty()) return;
    std::lock_guard<std::mutex> lock(SettingsMutex);
    std::ofstream f(SettingsPath, std::ios::trunc);
    if (!f) return;
    f << "Enabled=" << S.Enabled << "\n"
      << "AutoCopy=" << S.AutoCopy << "\n"
      << "ShowPrompt=" << S.ShowPrompt << "\n"
      << "SendAlert=" << S.SendAlert << "\n"
      << "PublicMaps=" << S.PublicMaps << "\n"
      << "WvWMaps=" << S.WvWMaps << "\n"
      << "OtherMaps=" << S.OtherMaps << "\n"
      << "CooldownMinutes=" << S.CooldownMinutes << "\n"
      << "PromptSeconds=" << S.PromptSeconds << "\n"
      << "Message=" << S.Message << "\n";
}

void LoadSettings()
{
    std::ifstream f(SettingsPath);
    if (!f) return;
    std::lock_guard<std::mutex> lock(SettingsMutex);
    std::string line;
    while (std::getline(f, line))
    {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string k = line.substr(0, eq), v = line.substr(eq + 1);
        auto b = [&](bool& out) { out = (v == "1"); };
        auto i = [&](int& out) { try { out = std::stoi(v); } catch (...) {} };
        if      (k == "Enabled")         b(S.Enabled);
        else if (k == "AutoCopy")        b(S.AutoCopy);
        else if (k == "ShowPrompt")      b(S.ShowPrompt);
        else if (k == "SendAlert")       b(S.SendAlert);
        else if (k == "PublicMaps")      b(S.PublicMaps);
        else if (k == "WvWMaps")         b(S.WvWMaps);
        else if (k == "OtherMaps")       b(S.OtherMaps);
        else if (k == "CooldownMinutes") i(S.CooldownMinutes);
        else if (k == "PromptSeconds")   i(S.PromptSeconds);
        else if (k == "Message")
        {
            strncpy(S.Message, v.c_str(), MSG_MAX - 1);
            S.Message[MSG_MAX - 1] = '\0';
        }
    }
}

// ---------------------------------------------------------------------------
// Zone-in detection
// ---------------------------------------------------------------------------
void OnMapChanged(uint32_t mapID, uint32_t mapType)
{
    if (!S.Enabled || !MapTypeAllowed(mapType)) return;

    auto now = Clock::now();
    auto it = LastPromptedAt.find(mapID);
    if (it != LastPromptedAt.end() &&
        now - it->second < std::chrono::minutes(S.CooldownMinutes))
        return; // recently prompted for this map, stay quiet

    LastPromptedAt[mapID] = now;
    PromptMapID   = mapID;
    PromptShownAt = now;
    PromptCopied  = false;
    PromptVisible = S.ShowPrompt;

    if (S.AutoCopy && Core::CopyMessage())
    {
        PromptCopied = true;
        Alert("Recruitment message copied - press Enter, Ctrl+V, Enter to post.");
    }
    else
    {
        Alert("New map - recruitment message ready.");
    }
}

void PollMumble()
{
    if (!MumbleLink || MumbleLink->UITick == 0) return;
    const GW2Context* ctx = reinterpret_cast<const GW2Context*>(MumbleLink->Context);
    uint32_t mapID = ctx->MapID;
    if (mapID == 0 || mapID == LastMapID) return;

    bool firstSeen = (LastMapID == 0);
    LastMapID = mapID;

    // Don't fire for whatever map you're already on when the addon loads,
    // only for actual zone changes after that.
    if (firstSeen) return;

    OnMapChanged(mapID, ctx->MapType);
}

// ---------------------------------------------------------------------------
// Reminder window
// ---------------------------------------------------------------------------
void RenderPrompt(bool isGameplay)
{
    if (!PromptVisible) return;

    if (S.PromptSeconds > 0 &&
        Clock::now() - PromptShownAt > std::chrono::seconds(S.PromptSeconds))
    {
        PromptVisible = false;
        return;
    }

    if (!isGameplay) return; // hide on loading screens / char select

    ImGui::SetNextWindowPos(ImVec2(ImGui::GetIO().DisplaySize.x * 0.5f, 120.0f),
                            ImGuiCond_FirstUseEver, ImVec2(0.5f, 0.0f));

    if (ImGui::Begin("Guild Recruiter##Prompt", &PromptVisible,
                     ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_AlwaysAutoResize))
    {
        ImGui::Text("New map (ID %u). Recruitment message:", PromptMapID);
        ImGui::Separator();
        {
            std::lock_guard<std::mutex> lock(SettingsMutex);
            ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + 360.0f);
            ImGui::TextUnformatted(S.Message);
            ImGui::PopTextWrapPos();
        }
        ImGui::Separator();

        if (PromptCopied)
            ImGui::TextColored(ImVec4(0.4f, 0.9f, 0.4f, 1.0f), "On clipboard. Enter, Ctrl+V, Enter to post.");
        else
            ImGui::TextDisabled("Not copied yet.");

        if (ImGui::Button(PromptCopied ? "Copy again" : "Copy"))
            PromptCopied = Core::CopyMessage();
        ImGui::SameLine();
        if (ImGui::Button("Dismiss"))
            PromptVisible = false;
    }
    ImGui::End();
}
} // namespace

// ---------------------------------------------------------------------------
// Public API
// ---------------------------------------------------------------------------
namespace Core
{
void Init(const Host& host, const std::string& settingsPath, const void* mumbleLink)
{
    H = host;
    SettingsPath = settingsPath;
    LoadSettings();

    if (mumbleLink) MumbleLink = static_cast<const LinkedMem*>(mumbleLink);
    else            OpenOwnMumbleLink();

    Log("Loaded.");
}

void Shutdown()
{
    SaveSettings();
    if (OwnsMumble)
    {
        UnmapViewOfFile(MumbleLink);
        CloseHandle(OwnMumbleMapping);
        OwnMumbleMapping = nullptr;
        OwnsMumble = false;
    }
    MumbleLink = nullptr;
}

void Frame(bool isGameplay)
{
    PollMumble();
    RenderPrompt(isGameplay);
}

bool CopyMessage()
{
    std::string msg;
    {
        std::lock_guard<std::mutex> lock(SettingsMutex);
        msg = S.Message;
    }
    if (msg.empty()) return false;
    return CopyToClipboard(msg.c_str());
}

void RenderOptions()
{
    bool changed = false;

    ImGui::TextWrapped("When you zone into a new map, this copies your recruitment message to the "
                       "clipboard and shows a reminder. You post it yourself (Enter, Ctrl+V, Enter); "
                       "the addon never types into chat for you.");
    ImGui::Spacing();

    changed |= ImGui::Checkbox("Enabled", &S.Enabled);

    ImGui::Spacing();
    ImGui::Text("Recruitment message");
    int len = 0;
    {
        std::lock_guard<std::mutex> lock(SettingsMutex);
        ImGui::InputTextMultiline("##msg", S.Message, MSG_MAX, ImVec2(-1.0f, 70.0f));
        if (ImGui::IsItemDeactivatedAfterEdit())
        {
            // GW2 chat is single-line: turn newlines into spaces.
            for (char* c = S.Message; *c; ++c) if (*c == '\n' || *c == '\r') *c = ' ';
            changed = true;
        }
        len = MultiByteToWideChar(CP_UTF8, 0, S.Message, -1, nullptr, 0) - 1;
    }
    if (len > CHAT_LIMIT)
        ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f), "%d / %d characters - too long, chat will cut it off.", len, CHAT_LIMIT);
    else
        ImGui::TextDisabled("%d / %d characters", len, CHAT_LIMIT);

    if (ImGui::Button("Copy message now")) CopyMessage();
    if (H.KeybindHint)
    {
        ImGui::SameLine();
        ImGui::TextDisabled("%s", H.KeybindHint);
    }

    ImGui::Spacing();
    ImGui::Text("Trigger on these maps");
    changed |= ImGui::Checkbox("Open world", &S.PublicMaps);
    ImGui::SameLine();
    changed |= ImGui::Checkbox("WvW", &S.WvWMaps);
    ImGui::SameLine();
    changed |= ImGui::Checkbox("Instances / PvP / other", &S.OtherMaps);

    ImGui::Spacing();
    ImGui::SetNextItemWidth(200.0f);
    changed |= ImGui::SliderInt("Cooldown per map (minutes)", &S.CooldownMinutes, 0, 240);
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Won't remind you again for the same map within this time. Keeps you from spamming one zone.");

    ImGui::Spacing();
    changed |= ImGui::Checkbox("Copy to clipboard automatically on zone-in", &S.AutoCopy);
    changed |= ImGui::Checkbox("Show reminder window", &S.ShowPrompt);
    if (H.Alert)
        changed |= ImGui::Checkbox("Show alert text", &S.SendAlert);
    ImGui::SetNextItemWidth(200.0f);
    changed |= ImGui::SliderInt("Hide reminder after (seconds, 0 = never)", &S.PromptSeconds, 0, 120);

    ImGui::Spacing();
    if (ImGui::Button("Reset map cooldowns")) LastPromptedAt.clear();
    ImGui::SameLine();
    if (MumbleLink)
    {
        const GW2Context* ctx = reinterpret_cast<const GW2Context*>(MumbleLink->Context);
        ImGui::TextDisabled("Current map: %u (%s)", ctx->MapID, MapTypeName(ctx->MapType));
    }
    else
    {
        ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f), "MumbleLink not available - zone detection off.");
    }

    if (changed) SaveSettings();
}
} // namespace Core
