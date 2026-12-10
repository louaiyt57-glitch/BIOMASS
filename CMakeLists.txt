cmake_minimum_required(VERSION 3.16)
project(biomass VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(BIOMASS_BUILD_GAME "Build the raylib game executable" ON)
option(BIOMASS_FETCH_RAYLIB "Fetch raylib when no system package is found" ON)
option(BIOMASS_ENABLE_SCREENSHOT_TESTS "Enable automated visual QA capture hooks" OFF)

# ------------------------------------------------------------------ raylib 5.5
# Prefer a system raylib; otherwise fetch the pinned release. The fetched tree
# is shared between builds, so CI can cache it instead of re-cloning.
if(BIOMASS_BUILD_GAME)
    find_package(raylib 5.5 QUIET)
    if(NOT raylib_FOUND)
        if(NOT BIOMASS_FETCH_RAYLIB)
            message(FATAL_ERROR "raylib 5.5 not found and BIOMASS_FETCH_RAYLIB=OFF")
        endif()
        include(FetchContent)
        set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
        set(BUILD_GAMES OFF CACHE BOOL "" FORCE)
        FetchContent_Declare(raylib
            GIT_REPOSITORY https://github.com/raysan5/raylib.git
            GIT_TAG 5.5
            GIT_SHALLOW TRUE)
        FetchContent_MakeAvailable(raylib)
    endif()

    add_executable(biomass src/main.cpp)
    target_include_directories(biomass PRIVATE src)
    target_link_libraries(biomass PRIVATE raylib)
    if(BIOMASS_ENABLE_SCREENSHOT_TESTS)
        target_compile_definitions(biomass PRIVATE BM_SHOTS)
    endif()
    # Assets (backgrounds, audio) sit next to the executable at run time.
    add_custom_command(TARGET biomass POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
                ${CMAKE_SOURCE_DIR}/assets $<TARGET_FILE_DIR:biomass>/assets)
endif()

# ------------------------------------------------------------------ tests
# Headless: game.h / ui.h have no raylib dependency, so tests build anywhere.
enable_testing()
foreach(t physics fuzz regression rig sprite_pose_rig player_layer_rig tentacle_motion character_motion)
    add_executable(test_${t} tests/test_${t}.cpp)
    target_include_directories(test_${t} PRIVATE src)
    add_test(NAME ${t} COMMAND test_${t})
    set_tests_properties(${t} PROPERTIES TIMEOUT 180)
endforeach()
