# Third-party libraries, fetched at pinned versions (DEC-023). Changing a version is a
# decision (coding-standards.md section 6): raylib DEC-033, Box2D DEC-020, GoogleTest DEC-023,
# Dear ImGui and rlImGui DEC-063, nlohmann/json DEC-49.1, nativefiledialog-extended DEC-80.3.
include(FetchContent)

# nlohmann/json v3.12.0 (MIT, DEC-49.1) reads and writes .scene files in engine/scene.
# Fetched as a shallow clone of its tag, like the other libraries here: the release asset
# download (releases/download/.../json.tar.xz) failed on the macOS runner with HTTP 618.
# Header-only; its tests stay off because it is not the top-level project.
FetchContent_Declare(
    nlohmann_json
    GIT_REPOSITORY https://github.com/nlohmann/json.git
    GIT_TAG v3.12.0 # 55f93686c01528224f448c19128836e7df245f72
    GIT_SHALLOW TRUE
    SYSTEM
)
FetchContent_MakeAvailable(nlohmann_json)

# Box2D v3.1.1 (DEC-020). Its samples and unit tests are only built when Box2D is the
# top-level project, so nothing else needs switching off.
FetchContent_Declare(
    box2d
    GIT_REPOSITORY https://github.com/erincatto/box2d.git
    GIT_TAG v3.1.1 # 8c661469c9507d3ad6fbd2fea3f1aa71669c2fe3
    GIT_SHALLOW TRUE
    SYSTEM
)
FetchContent_MakeAvailable(box2d)

# raylib 6.2 (DEC-033). Not fetched at all in the headless preset.
if(ENGINE_WITH_RAYLIB)
    set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(
        raylib
        GIT_REPOSITORY https://github.com/raysan5/raylib.git
        GIT_TAG 6.2 # 02566453880e06bec97f5b8160fa6fe1e98397ca
        GIT_SHALLOW TRUE
        SYSTEM
    )
    FetchContent_MakeAvailable(raylib)
    # The game loop collects input as the first step of a render frame (srs.fr.1.1, DEC-051).
    # With this flag EndDrawing() no longer presents, waits or polls input; RaylibWindow does
    # each of them itself, in the order of srs.fr.1.1. raylib's config.h honours the definition.
    target_compile_definitions(raylib PRIVATE SUPPORT_CUSTOM_FRAME_CONTROL=1)

    # Dear ImGui v1.93.0, docking branch, draws the Editor's menus, toolbar and panels (DEC-063).
    # The library has no CMake file, so its core files become the `imgui` target here. Only
    # the editor and engine/rendering-raylib link it; the headless preset fetches neither.
    FetchContent_Declare(
        imgui
        GIT_REPOSITORY https://github.com/ocornut/imgui.git
        GIT_TAG v1.93.0-docking # b916186e66aa3c02b72c6ca17455516512ed8049
        GIT_SHALLOW TRUE
        SYSTEM
    )
    FetchContent_MakeAvailable(imgui)
    add_library(imgui STATIC
        ${imgui_SOURCE_DIR}/imgui.cpp
        ${imgui_SOURCE_DIR}/imgui_draw.cpp
        ${imgui_SOURCE_DIR}/imgui_tables.cpp
        ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    )
    target_include_directories(imgui SYSTEM PUBLIC ${imgui_SOURCE_DIR})

    # rlImGui, the raylib backend of Dear ImGui (DEC-063). It has no release tags, so it is
    # pinned to a commit. engine/rendering-raylib compiles its one source file, because it
    # includes raylib.h (R-4).
    FetchContent_Declare(
        rlimgui
        GIT_REPOSITORY https://github.com/raylib-extras/rlImGui.git
        GIT_TAG 5c17e70e98ae9f50ca94bdcad0e3b3536b46a203 # main, 2026-11-09
        SYSTEM
    )
    FetchContent_MakeAvailable(rlimgui)

    # nativefiledialog-extended v1.4.1 (zlib, DEC-80.3) opens the operating system's file picker
    # for File > Open Scene... and Save As... (srs.fr.15.2, 15.9). Only the editor executable
    # links it; on Linux it needs GTK 3 (libgtk-3-dev).
    set(NFD_BUILD_TESTS OFF CACHE BOOL "" FORCE)
    set(NFD_INSTALL OFF CACHE BOOL "" FORCE)
    # raylib's window is X11 on Linux, so nfd needs no Wayland support (or its submodule).
    set(NFD_WAYLAND OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(
        nfd
        GIT_REPOSITORY https://github.com/btzy/nativefiledialog-extended.git
        GIT_TAG v1.4.1 # 65b2f070a0fcfee0d453a64e770a217ab0b6ff4f
        GIT_SHALLOW TRUE
        # Its only submodule, wayland-protocols, is for the Linux Wayland portal we do not use.
        GIT_SUBMODULES ""
        SYSTEM
    )
    # nfd's macOS picker is Objective-C. raylib enables OBJC only in its own directory, so the
    # language must be enabled here too or CMake has no rule to compile nfd's .m file.
    if(APPLE)
        enable_language(OBJC)
    endif()
    FetchContent_MakeAvailable(nfd)
endif()

if(ENGINE_BUILD_TESTS)
    # Use the same C runtime as our targets on MSVC.
    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
    set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
    set(BUILD_GMOCK OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(
        googletest
        GIT_REPOSITORY https://github.com/google/googletest.git
        GIT_TAG v1.17.0 # 52eb8108c5bdec04579160ae17225d66034bd723
        GIT_SHALLOW TRUE
        SYSTEM
    )
    FetchContent_MakeAvailable(googletest)
endif()
