cmake_minimum_required(VERSION 3.20)
project(GuildRecruiter VERSION 1.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Static CRT so the DLLs don't depend on a specific VC++ redistributable.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# Each loader shares its own ImGui context with us, so each DLL must be built
# against that loader's exact ImGui version. That's why there are two DLLs.
#   Nexus  -> ImGui 1.80
#   arcdps -> set ARCDPS_IMGUI_TAG to the version your arcdps build uses.
#             (The arcdps DLL refuses to load and says so if it doesn't match.)
set(NEXUS_IMGUI_TAG  "v1.80"   CACHE STRING "ImGui git tag matching Nexus")
set(ARCDPS_IMGUI_TAG "v1.92.7" CACHE STRING "ImGui git tag matching arcdps")

include(FetchContent)
FetchContent_Declare(imgui_nexus
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG        ${NEXUS_IMGUI_TAG}
    GIT_SHALLOW    TRUE)
FetchContent_Declare(imgui_arcdps
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG        ${ARCDPS_IMGUI_TAG}
    GIT_SHALLOW    TRUE)
FetchContent_MakeAvailable(imgui_nexus imgui_arcdps)

function(add_recruiter_dll target output_name imgui_dir entry_source)
    add_library(${target} SHARED
        src/core.cpp
        ${entry_source}
        ${imgui_dir}/imgui.cpp
        ${imgui_dir}/imgui_draw.cpp
        ${imgui_dir}/imgui_tables.cpp
        ${imgui_dir}/imgui_widgets.cpp)
    set_target_properties(${target} PROPERTIES PREFIX "" OUTPUT_NAME ${output_name})
    target_include_directories(${target} PRIVATE include src ${imgui_dir})
    target_compile_definitions(${target} PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN _CRT_SECURE_NO_WARNINGS)
    target_link_libraries(${target} PRIVATE shell32)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W3 /utf-8)
    endif()
endfunction()

add_recruiter_dll(GuildRecruiter        "GuildRecruiter"        ${imgui_nexus_SOURCE_DIR}  src/nexus_entry.cpp)
add_recruiter_dll(GuildRecruiterArcdps  "arcdps_guildrecruiter" ${imgui_arcdps_SOURCE_DIR} src/arcdps_entry.cpp)
