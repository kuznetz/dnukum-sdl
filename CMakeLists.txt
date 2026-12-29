cmake_minimum_required(VERSION 3.20)

project(duke_remake LANGUAGES CXX)

if(WIN32)
    # The icon resource (remake/icon/icon.rc) is compiled by rc.exe; the RC
    # language must be enabled explicitly because project() declares CXX only.
    enable_language(RC)
endif()

# ============================================================================
# Duke Nukem 1 remake: native C++20 + SDL3.
#
# Sources:
#   remake/src/main.cpp        - entry point
#   remake/src/platform        - SDL3 app, clock
#   remake/src/renderer        - palette, atlas, texture_store, renderer (M1)
#   remake/src/game            - Boot (M0), game loop
#   remake/src/data            - tables moved from world.hpp / EXE
#   remake/src/loaders         - resource loaders (ready)
#   remake/src/world           - restored world structures (world.hpp)
#
# SDL3: static libraries (SDL3-static.lib / SDL3-staticd.lib) from SDL3_DIR.
#   Default prefix: C:/Develop/CPPLIBS/build
#   (include/SDL3/SDL.h, lib/SDL3-static.lib).
#
# Build:
#   remake-build.cmd           - Release -> build/remake-release/duke_remake.exe
#   remake-build.cmd debug     - Debug   -> build/remake-debug/duke_remake.exe
# ============================================================================

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(SDL3_DIR "C:/Develop/CPPLIBS/build" CACHE PATH "SDL3 prefix (include/SDL3/SDL.h, lib/SDL3-static.lib)")
if(DEFINED ENV{SDL3_DIR} AND NOT "$ENV{SDL3_DIR}" STREQUAL "")
    if(NOT DEFINED CACHE{SDL3_DIR} OR SDL3_DIR STREQUAL "C:/Develop/CPPLIBS/build")
        set(SDL3_DIR "$ENV{SDL3_DIR}" CACHE PATH "SDL3 prefix" FORCE)
    endif()
endif()

set(REMAKE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set(REMAKE_SRC "${REMAKE_DIR}/src")

# --- sanity checks -----------------------------------------------------------

set(SDL3_INCLUDE_DIR "${SDL3_DIR}/include")
set(SDL3_LIB_DIR "${SDL3_DIR}/lib")
set(SDL3_LIB_RELEASE "${SDL3_LIB_DIR}/SDL3-static.lib")
set(SDL3_LIB_DEBUG "${SDL3_LIB_DIR}/SDL3-staticd.lib")

if(NOT EXISTS "${SDL3_INCLUDE_DIR}/SDL3/SDL.h")
    message(FATAL_ERROR
        "SDL3/SDL.h not found in ${SDL3_INCLUDE_DIR}. "
        "Set -DSDL3_DIR=<prefix> (or the SDL3_DIR environment variable) to the "
        "directory that has include/SDL3/SDL.h and lib/SDL3-static*.lib.")
endif()

if(NOT EXISTS "${SDL3_LIB_RELEASE}")
    message(FATAL_ERROR
        "SDL3-static.lib not found in ${SDL3_LIB_DIR}. Set -DSDL3_DIR=<prefix>.")
endif()

if(NOT EXISTS "${SDL3_LIB_DEBUG}")
    # Debug SDL3 may be absent; fall back to the release static library.
    set(SDL3_LIB_DEBUG "${SDL3_LIB_RELEASE}")
endif()

# --- target ------------------------------------------------------------------

set(DUKE_REMAKE_SOURCES
    "${REMAKE_SRC}/main.cpp"
    "${REMAKE_SRC}/platform/sdl_app.cpp"
    "${REMAKE_SRC}/platform/clock.cpp"
    "${REMAKE_SRC}/platform/input.cpp"
    "${REMAKE_SRC}/platform/audio.cpp"
    "${REMAKE_SRC}/platform/speaker_synth.cpp"
    "${REMAKE_SRC}/renderer/palette.cpp"
    "${REMAKE_SRC}/renderer/atlas.cpp"
    "${REMAKE_SRC}/renderer/texture_store.cpp"
    "${REMAKE_SRC}/renderer/renderer.cpp"
    "${REMAKE_SRC}/game/game.cpp"
    "${REMAKE_SRC}/game/boot.cpp"
    "${REMAKE_SRC}/game/level.cpp"
    "${REMAKE_SRC}/game/spawn.cpp"
    "${REMAKE_SRC}/game/objects.cpp"
    "${REMAKE_SRC}/game/objects_m6.cpp"
    "${REMAKE_SRC}/game/objects_far_m6.cpp"
    "${REMAKE_SRC}/game/objects_far_m12.cpp"
    "${REMAKE_SRC}/game/projectiles.cpp"
    "${REMAKE_SRC}/game/sound.cpp"
    "${REMAKE_SRC}/game/hud.cpp"
    "${REMAKE_SRC}/game/demo.cpp"
    "${REMAKE_SRC}/game/menu.cpp"
    "${REMAKE_SRC}/game/intro.cpp"
    "${REMAKE_SRC}/game/finale.cpp"
    "${REMAKE_SRC}/game/scores.cpp"
    "${REMAKE_SRC}/game/save.cpp"
    "${REMAKE_SRC}/game/player.cpp"
    "${REMAKE_SRC}/game/player_draw.cpp"
    "${REMAKE_SRC}/game/collision.cpp"
    "${REMAKE_SRC}/game/camera.cpp"
    "${REMAKE_SRC}/game/hooks.cpp"
    "${REMAKE_SRC}/loaders/file_io.cpp"
    "${REMAKE_SRC}/loaders/level_loader.cpp"
    "${REMAKE_SRC}/loaders/sprite_loader.cpp"
    "${REMAKE_SRC}/loaders/sound_loader.cpp"
    "${REMAKE_SRC}/loaders/config_loader.cpp"
    "${REMAKE_SRC}/loaders/demo_loader.cpp"
    "${REMAKE_SRC}/loaders/highscores_loader.cpp"
    "${REMAKE_SRC}/loaders/resource_dir.cpp"
    "${REMAKE_SRC}/loaders/screen_image.cpp"
)

if(WIN32)
    # .exe icon (Explorer, taskbar): resource file remake/icon/icon.rc.
    # CMake on Windows invokes rc.exe from MSVC Build Tools automatically.
    list(APPEND DUKE_REMAKE_SOURCES "${REMAKE_DIR}/icon/icon.rc")
endif()

add_executable(duke_remake ${DUKE_REMAKE_SOURCES})

target_include_directories(duke_remake PRIVATE
    "${REMAKE_SRC}"            # "loaders/...", "platform/...", "game/...", "data/..."
    "${SDL3_INCLUDE_DIR}"      # <SDL3/SDL.h>
)

target_compile_definitions(duke_remake PRIVATE
    _CRT_SECURE_NO_WARNINGS
    NOMINMAX
)

target_compile_options(duke_remake PRIVATE
    "$<$<CXX_COMPILER_ID:MSVC>:/utf-8>"
    "$<$<CXX_COMPILER_ID:MSVC>:/W3>"
    "$<$<CXX_COMPILER_ID:MSVC>:/EHsc>"
    "$<$<CXX_COMPILER_ID:MSVC>:/MP>"
)

target_link_libraries(duke_remake PRIVATE
    optimized "${SDL3_LIB_RELEASE}"
    debug "${SDL3_LIB_DEBUG}"
    kernel32 user32 gdi32 winmm imm32 ole32 oleaut32 version uuid advapi32
    setupapi shell32 dinput8
)

# build/remake-release/duke_remake.exe and build/remake-debug/duke_remake.exe
set_target_properties(duke_remake PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
    RUNTIME_OUTPUT_DIRECTORY_DEBUG "${CMAKE_BINARY_DIR}"
    RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}"
    RUNTIME_OUTPUT_DIRECTORY_RELWITHDEBINFO "${CMAKE_BINARY_DIR}"
    RUNTIME_OUTPUT_DIRECTORY_MINSIZEREL "${CMAKE_BINARY_DIR}"
)

# --- tests -------------------------------------------------------------------
# Console tests without SDL initialization: headless player physics run (M4)
# for comparison against original DGROUP dumps (see remake/src/tests/m4_sim.cpp).
set(DUKE_REMAKE_TEST_SOURCES
    "${REMAKE_SRC}/tests/m4_sim.cpp"
    "${REMAKE_SRC}/game/player.cpp"
    "${REMAKE_SRC}/game/player_draw.cpp"
    "${REMAKE_SRC}/game/collision.cpp"
    "${REMAKE_SRC}/game/camera.cpp"
    "${REMAKE_SRC}/game/hooks.cpp"
    "${REMAKE_SRC}/game/level.cpp"
    "${REMAKE_SRC}/game/demo.cpp"
    "${REMAKE_SRC}/game/spawn.cpp"
    "${REMAKE_SRC}/game/objects.cpp"
    "${REMAKE_SRC}/game/objects_m6.cpp"
    "${REMAKE_SRC}/game/objects_far_m6.cpp"
    "${REMAKE_SRC}/game/objects_far_m12.cpp"
    "${REMAKE_SRC}/game/projectiles.cpp"
    "${REMAKE_SRC}/game/sound.cpp"
    "${REMAKE_SRC}/renderer/palette.cpp"
    "${REMAKE_SRC}/renderer/atlas.cpp"
    "${REMAKE_SRC}/renderer/texture_store.cpp"
    "${REMAKE_SRC}/renderer/renderer.cpp"
    "${REMAKE_SRC}/platform/sdl_app.cpp"
    "${REMAKE_SRC}/platform/audio.cpp"
    "${REMAKE_SRC}/platform/speaker_synth.cpp"
    "${REMAKE_SRC}/loaders/file_io.cpp"
    "${REMAKE_SRC}/loaders/level_loader.cpp"
    "${REMAKE_SRC}/loaders/sprite_loader.cpp"
    "${REMAKE_SRC}/loaders/sound_loader.cpp"
    "${REMAKE_SRC}/loaders/config_loader.cpp"
    "${REMAKE_SRC}/loaders/demo_loader.cpp"
    "${REMAKE_SRC}/loaders/highscores_loader.cpp"
    "${REMAKE_SRC}/loaders/resource_dir.cpp"
    "${REMAKE_SRC}/loaders/screen_image.cpp"
    "${REMAKE_SRC}/game/menu.cpp"
    "${REMAKE_SRC}/game/intro.cpp"
    "${REMAKE_SRC}/game/finale.cpp"
    "${REMAKE_SRC}/game/scores.cpp"
    "${REMAKE_SRC}/game/save.cpp"
)

add_executable(duke_remake_tests ${DUKE_REMAKE_TEST_SOURCES})
target_include_directories(duke_remake_tests PRIVATE
    "${REMAKE_SRC}"
    "${SDL3_INCLUDE_DIR}"
)
target_compile_definitions(duke_remake_tests PRIVATE
    _CRT_SECURE_NO_WARNINGS
    NOMINMAX
)
target_compile_options(duke_remake_tests PRIVATE
    "$<$<CXX_COMPILER_ID:MSVC>:/utf-8>"
    "$<$<CXX_COMPILER_ID:MSVC>:/W3>"
    "$<$<CXX_COMPILER_ID:MSVC>:/EHsc>"
    "$<$<CXX_COMPILER_ID:MSVC>:/MP>"
)
target_link_libraries(duke_remake_tests PRIVATE
    optimized "${SDL3_LIB_RELEASE}"
    debug "${SDL3_LIB_DEBUG}"
    kernel32 user32 gdi32 winmm imm32 ole32 oleaut32 version uuid advapi32
    setupapi shell32 dinput8
)
set_target_properties(duke_remake_tests PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
    RUNTIME_OUTPUT_DIRECTORY_DEBUG "${CMAKE_BINARY_DIR}"
    RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}"
    RUNTIME_OUTPUT_DIRECTORY_RELWITHDEBINFO "${CMAKE_BINARY_DIR}"
    RUNTIME_OUTPUT_DIRECTORY_MINSIZEREL "${CMAKE_BINARY_DIR}"
)

set_property(DIRECTORY PROPERTY VS_STARTUP_PROJECT duke_remake)
