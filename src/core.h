// Shared logic and UI for Guild Recruiter. Loader-specific code lives in
// nexus_entry.cpp and arcdps_entry.cpp; this file knows nothing about either.
#pragma once

#include <string>

namespace Core
{
    struct Host
    {
        const char* Name = "Guild Recruiter";
        void (*Alert)(const char* msg) = nullptr;   // on-screen alert, may be null
        void (*Log)(const char* msg)   = nullptr;   // may be null
        const char* KeybindHint = nullptr;          // shown in options, may be null
    };

    // mumbleLink: the MumbleLink memory if the loader provides it, or nullptr
    // to have Core open the shared memory itself.
    void Init(const Host& host, const std::string& settingsPath, const void* mumbleLink);
    void Shutdown();

    // Call once per frame from the loader's render callback.
    // isGameplay: false on loading screens / character select.
    void Frame(bool isGameplay);

    // Draws the settings UI (inside whatever options panel the loader gives us).
    void RenderOptions();

    bool CopyMessage();
}
