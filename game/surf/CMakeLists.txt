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
set(SKAAR_ROOT ${CMAKE_CURRENT_SOURCE_DIR}/../..)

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
    target_compile_options(surf PRIVATE /W4 $<$<BOOL:${SURF_WERROR}>:/WX>)
else()
    target_compile_options(surf PRIVATE -Wall -Wextra $<$<BOOL:${SURF_WERROR}>:-Werror>)
endif()

# SDL2: the copy vendored for the engine on macOS, else the system one. Without it SURF is terminal-only.
set(SURF_HAVE_SDL OFF)
if(SURF_WINDOW)
    set(VENDORED_SDL_LIB ${SKAAR_ROOT}/code/thirdparty/libs/macos/libSDL2-2.0.0.dylib)
    if(APPLE AND EXISTS ${VENDORED_SDL_LIB})
        target_include_directories(surf PRIVATE ${SKAAR_ROOT}/code/thirdparty/SDL2-2.32.8/include)
        target_link_libraries(surf PRIVATE ${VENDORED_SDL_LIB})
        # The dylib's install name is @executable_path/libSDL2-2.0.0.dylib: put it next to the binary.
        add_custom_command(TARGET surf POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different ${VENDORED_SDL_LIB} $<TARGET_FILE_DIR:surf>)
        set(SURF_HAVE_SDL ON)
    else()
        find_package(SDL2 QUIET)
        if(SDL2_FOUND)
            if(TARGET SDL2::SDL2)
                target_link_libraries(surf PRIVATE SDL2::SDL2)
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
