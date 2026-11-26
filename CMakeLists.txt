# Coach - a GPU-accelerated, immediate-mode-UI native app shell for
# Windows and Linux, built on GLFW (windowing/input) + wgpu-native
# (WebGPU -> D3D12/Vulkan). No app framework, no Electron/Chromium, no
# GC - a small executable that talks to the GPU directly.
#
#
# Build:
#   cmake -B build -DCMAKE_BUILD_TYPE=Release
#   cmake --build build --config Release

cmake_minimum_required(VERSION 3.20)
# C is needed alongside C++: the vendored SQLite amalgamation
# (sqlite3.c, from the shared dependency dir - see below) is plain C.
project(coach CXX C)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# --- GLFW (windowing/input) -------------------------------------------------
# Fetched from source and built as part of this project so there's
# nothing to preinstall on either platform. Docs/examples/tests are
# switched off - only the library itself is needed.
include(FetchContent)
set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)
# Linux (Fedora/GNOME/KDE): build GLFW with BOTH X11 and Wayland and let
# it pick at runtime (Wayland when WAYLAND_DISPLAY is set, otherwise
# X11 / XWayland). gpu_context.cpp asks glfwGetPlatform() which one
# won, so the right wgpu surface type is used either way.
#
# Wayland needs wayland-scanner + wayland-protocols + libxkbcommon at
# build time (Fedora: wayland-devel wayland-protocols-devel
# libxkbcommon-devel). If wayland-scanner isn't installed this quietly
# falls back to X11-only (which still works on a Wayland desktop via
# XWayland). Force either way with -DCOACH_WAYLAND=ON/OFF.
if(UNIX AND NOT APPLE)
    find_program(COACH_WAYLAND_SCANNER wayland-scanner)
    if(COACH_WAYLAND_SCANNER)
        set(_coach_wayland_default ON)
    else()
        set(_coach_wayland_default OFF)
    endif()
    option(COACH_WAYLAND "Build GLFW's native Wayland backend (in addition to X11)" ${_coach_wayland_default})
    set(GLFW_BUILD_X11 ON CACHE BOOL "" FORCE)
    set(GLFW_BUILD_WAYLAND ${COACH_WAYLAND} CACHE BOOL "" FORCE)
    message(STATUS "GLFW backends: X11=ON Wayland=${COACH_WAYLAND}")
endif()

FetchContent_Declare(
    glfw
    GIT_REPOSITORY https://github.com/glfw/glfw.git
    GIT_TAG        3.4
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(glfw)

# --- Shared dependency directory (stb, wgpu-native, sqlite, fonts) ---------
# One variable, not five scattered relative paths - the exact bug that
# broke this build (a missing `/` and a wrong `..` count, in five
# different places) is much harder to reintroduce when every
# dependency path derives from a single, validated root instead of
# each spelling out its own "../../Project_Dependency/...".
#
# Override on the command line if your dependency folder lives
# somewhere else: cmake -B build -DPROJECT_DEPS_DIR=D:/deps
set(PROJECT_DEPS_DIR "${CMAKE_SOURCE_DIR}/../../Project_Dependency" CACHE PATH
    "Directory containing shared third-party dependencies (wgpu-native, sqlite, stb, fonts) reused across projects")
# Normalizes away any ../.. and makes the path absolute, so a typo'd
# dot-count fails loudly (a nonexistent absolute path) rather than
# silently resolving to the wrong directory.
get_filename_component(PROJECT_DEPS_DIR "${PROJECT_DEPS_DIR}" ABSOLUTE)
if(NOT EXISTS "${PROJECT_DEPS_DIR}")
    message(FATAL_ERROR "PROJECT_DEPS_DIR does not exist: ${PROJECT_DEPS_DIR}\n"
        "Set it explicitly: cmake -B build -DPROJECT_DEPS_DIR=/path/to/Project_Dependency")
endif()

# --- wgpu-native (precompiled binary, WebGPU -> D3D12/Vulkan) ---------------
# The release zip's folder name differs per platform; override the whole
# thing with -DWGPU_NATIVE_DIR=/path/to/extracted/zip if yours is named
# differently.
if(WIN32)
    set(_wgpu_default_name "wgpu-windows-x86_64-msvc-release")
elseif(UNIX AND NOT APPLE)
    if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(aarch64|arm64)$")
        set(_wgpu_default_name "wgpu-linux-aarch64-release")
    else()
        set(_wgpu_default_name "wgpu-linux-x86_64-release")
    endif()
else()
    set(_wgpu_default_name "wgpu-native")
endif()
set(WGPU_NATIVE_DIR "${PROJECT_DEPS_DIR}/${_wgpu_default_name}" CACHE PATH
    "Extracted wgpu-native release (contains include/ and lib/)")
set(WGPU_NATIVE_INCLUDE_DIR "${WGPU_NATIVE_DIR}/include/webgpu" CACHE PATH
    "Directory containing webgpu.h/wgpu.h")
set(WGPU_NATIVE_LIB_DIR "${WGPU_NATIVE_DIR}/lib" CACHE PATH
    "Directory containing the downloaded wgpu-native binary for this platform")
if(NOT EXISTS "${WGPU_NATIVE_INCLUDE_DIR}/wgpu.h")
    message(FATAL_ERROR "wgpu.h not found at ${WGPU_NATIVE_INCLUDE_DIR}/wgpu.h\n"
        "Expected the extracted wgpu-native release at ${WGPU_NATIVE_DIR} "
        "(folder name \"${_wgpu_default_name}\"). Either rename the folder, or point at it with "
        "-DWGPU_NATIVE_DIR=/path/to/it")
endif()

find_package(Threads REQUIRED)  # std::thread (llm/ollama_client.cpp) needs -pthread on Linux/MinGW

# --- SQLite -----------------------------------------------------------------
# Default: compile the vendored amalgamation from the shared dependency
# dir (exact version pinned, same on every OS). On Linux, if that folder
# isn't there - or you pass -DCOACH_USE_SYSTEM_SQLITE=ON - the distro's
# own SQLite is used instead (Fedora: `sudo dnf install sqlite-devel`),
# so there's nothing extra to download.
set(SQLITE_AMALGAMATION_DIR "${PROJECT_DEPS_DIR}/sqlite/sqlite-amalgamation-3530400" CACHE PATH
    "Directory containing sqlite3.c/sqlite3.h")
option(COACH_USE_SYSTEM_SQLITE "Link the system SQLite instead of compiling the vendored amalgamation" OFF)
if(NOT COACH_USE_SYSTEM_SQLITE AND NOT EXISTS "${SQLITE_AMALGAMATION_DIR}/sqlite3.c" AND UNIX AND NOT APPLE)
    message(STATUS "Vendored SQLite not found at ${SQLITE_AMALGAMATION_DIR} - using the system SQLite")
    set(COACH_USE_SYSTEM_SQLITE ON)
endif()

if(COACH_USE_SYSTEM_SQLITE)
    find_package(SQLite3 REQUIRED)  # Fedora: sqlite-devel
    add_library(sqlite3 INTERFACE)
    target_link_libraries(sqlite3 INTERFACE SQLite::SQLite3)
else()
    if(NOT EXISTS "${SQLITE_AMALGAMATION_DIR}/sqlite3.c")
        message(FATAL_ERROR "sqlite3.c not found at ${SQLITE_AMALGAMATION_DIR}/sqlite3.c\n"
            "Check the actual folder name under ${PROJECT_DEPS_DIR}/sqlite (the amalgamation zip's "
            "version-numbered folder name must match exactly), or override with "
            "-DSQLITE_AMALGAMATION_DIR=/path/to/sqlite-amalgamation-XXXXXXX")
    endif()
    add_library(sqlite3 STATIC "${SQLITE_AMALGAMATION_DIR}/sqlite3.c")
    target_include_directories(sqlite3 PUBLIC "${SQLITE_AMALGAMATION_DIR}")
    target_compile_definitions(sqlite3 PUBLIC
        SQLITE_THREADSAFE=1
        SQLITE_OMIT_LOAD_EXTENSION
        SQLITE_DQS=0
        SQLITE_DEFAULT_MEMSTATUS=0
    )
    target_link_libraries(sqlite3 PRIVATE Threads::Threads)
    if(UNIX AND NOT APPLE)
        target_link_libraries(sqlite3 PRIVATE dl)
    endif()
endif()

# stb_truetype.h - same "fail loud, not deep in a compile error" check.
set(STB_DIR "${PROJECT_DEPS_DIR}/stb" CACHE PATH "Directory containing stb_truetype.h")
if(NOT EXISTS "${STB_DIR}/stb_truetype.h")
    message(FATAL_ERROR "stb_truetype.h not found at ${STB_DIR}/stb_truetype.h\n"
        "Override with -DSTB_DIR=/path/to/stb")
endif()

# --- nlohmann/json (single header, used by llm/ollama_client.cpp to
# build/parse Ollama's /api/chat requests and streamed responses) -----------
set(NLOHMANN_JSON_DIR "${PROJECT_DEPS_DIR}/nlohmann" CACHE PATH "Directory containing json.hpp")
if(NOT EXISTS "${NLOHMANN_JSON_DIR}/json.hpp")
    message(FATAL_ERROR "json.hpp not found at ${NLOHMANN_JSON_DIR}/json.hpp\n"
        "Download it from https://github.com/nlohmann/json (single_include/nlohmann/json.hpp) "
        "into that folder, or override with -DNLOHMANN_JSON_DIR=/path/to/dir")
endif()

# --- miniaudio (single header: speaker playback for the Listen buttons) -----------------
# Optional: without it the app builds and runs, just without audio playback.
set(MINIAUDIO_DIR "${PROJECT_DEPS_DIR}/miniaudio" CACHE PATH "Directory containing miniaudio.h")
if(EXISTS "${MINIAUDIO_DIR}/miniaudio.h")
    set(COACH_HAS_AUDIO ON)
else()
    set(COACH_HAS_AUDIO OFF)
    message(WARNING "miniaudio.h not found at ${MINIAUDIO_DIR}/miniaudio.h - building WITHOUT audio playback.\n"
        "Download it from https://github.com/mackron/miniaudio (miniaudio.h) into that folder, or override with -DMINIAUDIO_DIR=...")
endif()

add_executable(coach
    src/main.cpp
    src/audio/audio_io.cpp
    src/speech/process.cpp
    src/speech/voice.cpp
    src/window/window.cpp
    src/gpu/gpu_context.cpp
    src/ui/ui_renderer.cpp
    src/data/database.cpp
    src/llm/http_client.cpp
    src/llm/ollama_client.cpp
    src/coach/app.cpp
    src/coach/session.cpp
    src/coach/export.cpp
    src/coach/panes_dock.cpp
    src/coach/panes_session.cpp
    src/coach/panes_misc.cpp
)

# The local voice server (see tools/coach_tts.py) sits next to the binary so the app can start it.
add_custom_command(TARGET coach POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:coach>/tools"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_SOURCE_DIR}/tools/coach_tts.py" "$<TARGET_FILE_DIR:coach>/tools/coach_tts.py"
)

target_include_directories(coach PRIVATE
    src
    "${WGPU_NATIVE_INCLUDE_DIR}"
    "${STB_DIR}"             # stb_truetype.h (see src/ui/ui_renderer.cpp) lives directly under here
    "${NLOHMANN_JSON_DIR}"   # json.hpp (see src/llm/ollama_client.cpp) lives directly under here
)

# We render through wgpu, never OpenGL, so don't make glfw3.h pull in
# <GL/gl.h> - that would force every build machine to install the Mesa
# GL development headers (mesa-libGL-devel on Fedora) for nothing.
target_compile_definitions(coach PRIVATE GLFW_INCLUDE_NONE)

if(COACH_HAS_AUDIO)
    target_compile_definitions(coach PRIVATE COACH_HAS_AUDIO)
    target_include_directories(coach PRIVATE "${MINIAUDIO_DIR}")
    target_link_libraries(coach PRIVATE ${CMAKE_DL_LIBS} m)   # miniaudio loads PulseAudio/ALSA/JACK with dlopen
endif()

if(UNIX AND NOT APPLE AND COACH_WAYLAND)
    target_compile_definitions(coach PRIVATE COACH_HAS_WAYLAND)
endif()

target_link_directories(coach PRIVATE ${WGPU_NATIVE_LIB_DIR})
target_link_libraries(coach PRIVATE glfw sqlite3 Threads::Threads)

# --- Fonts -----------------------------------------------------------------
# The UI uses three static TrueType fonts, copied next to the built
# binary (src/assets/fonts/, resolved relative to the executable - see
# main.cpp) so the app finds them no matter where it is launched from:
#
#   Inter-Regular.ttf          body text
#   Inter-SemiBold.ttf         headings, labels
#   JetBrainsMono-Regular.ttf  numbers, timestamps, shortcuts, model names
#   NotoSansJP-Regular.ttf     Japanese kana + kanji (rasterized on demand)
#   NotoSansSC-Regular.ttf     Simplified Chinese hanzi (rasterized on demand)
#
# They live in the shared dependency folder (${PROJECT_DEPS_DIR}/fonts).
# Use the *static* .ttf files, not the variable-font or .otf/.woff
# variants - stb_truetype can't select weights in a variable font.
# A missing font is not fatal: the app falls back to a similar system
# font (Linux), and to a built-in bitmap font as a last resort.
set(COACH_FONT_DIR "${PROJECT_DEPS_DIR}/fonts" CACHE PATH "Directory containing the UI fonts")
set(COACH_FONT_FILES Inter-Regular.ttf Inter-SemiBold.ttf JetBrainsMono-Regular.ttf
    NotoSansJP-Regular.ttf NotoSansSC-Regular.ttf)
foreach(_font ${COACH_FONT_FILES})
    # Each name may be provided as .otf or .ttf (the static Noto CJK files are .otf; if both exist, .otf wins).
    get_filename_component(_stem "${_font}" NAME_WE)
    set(_found "")
    foreach(_ext otf ttf)
        if(EXISTS "${COACH_FONT_DIR}/${_stem}.${_ext}")
            set(_found "${_stem}.${_ext}")
            break()
        endif()
    endforeach()
    if(_found)
        add_custom_command(TARGET coach POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:coach>/src/assets/fonts"
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${COACH_FONT_DIR}/${_found}" "$<TARGET_FILE_DIR:coach>/src/assets/fonts/${_found}"
        )
    else()
        message(WARNING "Font not found: ${COACH_FONT_DIR}/${_stem}.ttf (or .otf)\n"
            "The app will still build and run (system-font / bitmap fallback), but text will look better with it.")
    endif()
endforeach()

if(WIN32)
    # v25.0.2.2, wgpu-windows-x86_64-msvc-release.zip -> wgpu_native.dll.lib
    # winhttp: the OS-provided HTTP client llm/http_client.cpp uses to
    # talk to Ollama - built into Windows since XP, nothing to
    # download for this one.
    target_link_libraries(coach PRIVATE
        "${WGPU_NATIVE_LIB_DIR}/wgpu_native.dll.lib"
        userenv ws2_32 bcrypt advapi32 ntdll winhttp
    )
    add_custom_command(TARGET coach POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${WGPU_NATIVE_LIB_DIR}/wgpu_native.dll"
            "$<TARGET_FILE_DIR:coach>"
    )
elseif(UNIX AND NOT APPLE)
    # v25.0.2.2, wgpu-linux-x86_64-release.zip -> libwgpu_native.a (static)
    # or libwgpu_native.so (shared). Static is preferred; if only the
    # .so is present it's linked instead (and, via RPATH, found next to
    # the build - copy it beside the binary if you move it).
    if(EXISTS "${WGPU_NATIVE_LIB_DIR}/libwgpu_native.a")
        target_link_libraries(coach PRIVATE "${WGPU_NATIVE_LIB_DIR}/libwgpu_native.a")
    elseif(EXISTS "${WGPU_NATIVE_LIB_DIR}/libwgpu_native.so")
        target_link_libraries(coach PRIVATE "${WGPU_NATIVE_LIB_DIR}/libwgpu_native.so")
        set_target_properties(coach PROPERTIES BUILD_RPATH "${WGPU_NATIVE_LIB_DIR}" INSTALL_RPATH "$ORIGIN")
        add_custom_command(TARGET coach POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${WGPU_NATIVE_LIB_DIR}/libwgpu_native.so" "$<TARGET_FILE_DIR:coach>")
    else()
        message(FATAL_ERROR "Neither libwgpu_native.a nor libwgpu_native.so found in ${WGPU_NATIVE_LIB_DIR}")
    endif()
    # The static wgpu-native archive is Rust code: it needs libm, libdl
    # and pthread from glibc. GLFW already brings in X11/Wayland libs.
    target_link_libraries(coach PRIVATE m dl)
endif()

# --- Tests (optional): cmake -DCOACH_BUILD_TESTS=ON, then ctest ---------------------------
option(COACH_BUILD_TESTS "Build the unit tests" OFF)
if(COACH_BUILD_TESTS)
    enable_testing()
    foreach(t partial dock schemas)
        add_executable(test_${t} tests/test_${t}.cpp)
        target_include_directories(test_${t} PRIVATE src ${NLOHMANN_JSON_DIR})
        target_compile_features(test_${t} PRIVATE cxx_std_17)
        add_test(NAME ${t} COMMAND test_${t})
    endforeach()
    add_executable(test_db tests/test_db.cpp src/data/database.cpp)
    target_include_directories(test_db PRIVATE src ${NLOHMANN_JSON_DIR})
    target_link_libraries(test_db PRIVATE sqlite3)
    target_compile_features(test_db PRIVATE cxx_std_17)
    add_test(NAME db COMMAND test_db)
endif()
