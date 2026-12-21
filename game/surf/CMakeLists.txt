# SURF: a standalone surf / bhop micro-game (docs/plan-SURF.md). GPLv2 or later.
# Builds on its own, without the engine:
#   cmake -S game/surf -B build-surf -G Ninja && cmake --build build-surf
cmake_minimum_required(VERSION 3.20)
project(surf LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

option(SURF_WINDOW "Build the SDL2 window frontend (surf --window)" ON)
# Release downloads (.github/workflows/surf.yml) turn this on: link SDL2 and the C++ runtime statically on Linux,
# so the binary runs on any glibc 2.35+ distro without SDL2 installed.
option(SURF_PORTABLE "Build a self-contained binary for the prebuilt downloads" OFF)
set(SKAAR_ROOT ${CMAKE_CURRENT_SOURCE_DIR}/../..)

# MSVC: the static C++ runtime, so players don't need the Visual C++ redistributable.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

add_executable(surf
    src/main.cpp
    src/agent.cpp
    src/world.cpp
    src/move.cpp
    src/maps.cpp
    src/game.cpp
    src/bot.cpp
    src/render.cpp
    src/term.cpp
    src/window.cpp)

find_package(Threads REQUIRED)
target_link_libraries(surf PRIVATE Threads::Threads)

# Dev builds treat warnings as errors. The `surf` launcher turns this off for players, so a newer
# compiler's new warning can't break someone's install.
option(SURF_WERROR "Treat warnings as errors" ON)
if(MSVC)
    target_compile_options(surf PRIVATE /W4 /utf-8 $<$<BOOL:${SURF_WERROR}>:/WX>)
    target_compile_definitions(surf PRIVATE NOMINMAX _CRT_SECURE_NO_WARNINGS)
else()
    target_compile_options(surf PRIVATE -Wall -Wextra $<$<BOOL:${SURF_WERROR}>:-Werror>)
endif()
if(SURF_PORTABLE AND CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_link_options(surf PRIVATE -static-libstdc++ -static-libgcc)
endif()

# SDL2: the copy vendored for the engine on macOS and Windows, else the system one. Without it SURF is terminal-only.
set(SURF_HAVE_SDL OFF)
if(SURF_WINDOW)
    set(VENDORED_SDL_LIB ${SKAAR_ROOT}/code/thirdparty/libs/macos/libSDL2-2.0.0.dylib)
    set(VENDORED_SDL_WIN ${SKAAR_ROOT}/code/thirdparty/libs/win64)
    if(WIN32 AND MSVC AND CMAKE_SIZEOF_VOID_P EQUAL 8 AND EXISTS ${VENDORED_SDL_WIN}/SDL2.lib)
        target_include_directories(surf PRIVATE ${SKAAR_ROOT}/code/thirdparty/SDL2-2.32.8/include)
        target_link_libraries(surf PRIVATE ${VENDORED_SDL_WIN}/SDL2.lib)
        add_custom_command(TARGET surf POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different ${VENDORED_SDL_WIN}/SDL2.dll $<TARGET_FILE_DIR:surf>)
        set(SURF_HAVE_SDL ON)
    elseif(APPLE AND EXISTS ${VENDORED_SDL_LIB})
        target_include_directories(surf PRIVATE ${SKAAR_ROOT}/code/thirdparty/SDL2-2.32.8/include)
        target_link_libraries(surf PRIVATE ${VENDORED_SDL_LIB})
        # The dylib's install name is @executable_path/libSDL2-2.0.0.dylib: put it next to the binary.
        add_custom_command(TARGET surf POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different ${VENDORED_SDL_LIB} $<TARGET_FILE_DIR:surf>)
        set(SURF_HAVE_SDL ON)
    else()
        find_package(SDL2 QUIET)
        if(SDL2_FOUND)
            if(SURF_PORTABLE AND TARGET SDL2::SDL2-static)
                target_link_libraries(surf PRIVATE SDL2::SDL2-static)
            elseif(TARGET SDL2::SDL2)
                target_link_libraries(surf PRIVATE SDL2::SDL2)
            elseif(TARGET SDL2::SDL2-static)
                target_link_libraries(surf PRIVATE SDL2::SDL2-static)
            else()
                target_include_directories(surf PRIVATE ${SDL2_INCLUDE_DIRS})
                target_link_libraries(surf PRIVATE ${SDL2_LIBRARIES})
            endif()
            set(SURF_HAVE_SDL ON)
        endif()
    endif()
endif()
if(SURF_HAVE_SDL)
    target_compile_definitions(surf PRIVATE SURF_HAVE_SDL=1)
    message(STATUS "surf: window frontend ON (SDL2)")
else()
    message(STATUS "surf: window frontend OFF (no SDL2); terminal only")
endif()
