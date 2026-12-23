cmake_minimum_required(VERSION 3.20)
project(rayman3 C)

# A product and a sum stay two operations with two roundings, as the code says: the
# compiler does not merge them into one fused operation with one rounding. The game's
# float results are reproduced bit for bit (docs/NATIVE.md), and a merged operation
# differs in rare cases no test samples. The Mac's processor has the fused instruction
# and its compiler uses it within an expression by default; where one is wanted
# (PowerPC's fmadds), the code calls fma or fmaf.
add_compile_options(-ffp-contract=off)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()

# Recompile the player's main.dol into gen/ (gitignored). The script does nothing when
# gen/ is already up to date.
execute_process(
    COMMAND python3 tools/recomp/generate.py
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
    RESULT_VARIABLE GENERATE_RESULT)
if(NOT GENERATE_RESULT EQUAL 0)
    message(FATAL_ERROR "tools/recomp/generate.py failed")
endif()

set(DOLRECOMP ${CMAKE_SOURCE_DIR}/local/tools/DolRecomp)
set(GENERATED ${CMAKE_SOURCE_DIR}/gen/dolrecomp/generated)
file(GLOB GENERATED_CHUNKS CONFIGURE_DEPENDS ${GENERATED}/chunks/*.c)

# The recompiled game plus DolRecomp's CPU support file. Third-party and generated
# code: optimized, warnings off.
add_library(r3_recomp OBJECT
    ${GENERATED_CHUNKS}
    ${CMAKE_SOURCE_DIR}/gen/r3_functions.c
    ${DOLRECOMP}/src/cpu/cpu.c)
target_include_directories(r3_recomp PUBLIC
    ${DOLRECOMP}/src ${GENERATED} ${CMAKE_SOURCE_DIR}/gen ${CMAKE_SOURCE_DIR}/src/runtime)
target_compile_definitions(r3_recomp PUBLIC DOLRECOMP_CPU_HEADER="r3_cpu.h")
target_compile_options(r3_recomp PRIVATE -O2 -g0 -w)

# Native game code: every file in src/native/ (docs/NATIVE.md). Globbed, so that a new
# file needs no edit here and work on several functions at once does not collide.
file(GLOB NATIVE_SOURCES CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/src/native/*.c)

add_executable(rayman3
    src/main.c
    src/runtime/guest.c
    src/runtime/hoststack.c
    src/runtime/machine.c
    src/runtime/disc.c
    src/runtime/audio_hw.c
    src/runtime/pad_hw.c
    src/platform/video.c
    ${NATIVE_SOURCES}
    src/runtime/loader.c
    src/runtime/symbols.c
    src/sdk/sdk.c
    $<TARGET_OBJECTS:r3_recomp>)
target_include_directories(rayman3 PRIVATE
    src ${DOLRECOMP}/src ${GENERATED} ${CMAKE_SOURCE_DIR}/gen ${CMAKE_SOURCE_DIR}/src/runtime)

# The renderer needs SDL3 (window and OpenGL context). Without it the game still builds and
# runs, with no picture.
find_package(SDL3 CONFIG QUIET)
if(SDL3_FOUND)
    target_sources(rayman3 PRIVATE
        src/platform/gfx/gx_stream.c
        src/platform/gfx/gx_vertex.c
        src/platform/gfx/gx_texture.c
        src/platform/gfx/gx_shader.c
        src/platform/gfx/gx_draw.c
        src/platform/gfx/gx_cache.c
        src/platform/gfx/gx_flat.c
        src/platform/gfx/window_sdl.c)
    target_link_libraries(rayman3 PRIVATE SDL3::SDL3 "-framework OpenGL")
    # The frame player: the renderer alone, drawing recorded frames (src/player/player.c).
    add_executable(r3_player
        src/player/player.c
        src/player/main_desktop.c
        src/platform/gfx/gx_stream.c
        src/platform/gfx/gx_vertex.c
        src/platform/gfx/gx_texture.c
        src/platform/gfx/gx_shader.c
        src/platform/gfx/gx_draw.c
        src/platform/gfx/gx_cache.c
        src/platform/gfx/gx_flat.c
        src/platform/gfx/window_sdl.c)
    target_include_directories(r3_player PRIVATE src src/runtime)
    target_compile_options(r3_player PRIVATE -O2 -Wall -Wextra)
    target_link_libraries(r3_player PRIVATE SDL3::SDL3 "-framework OpenGL")
else()
    message(STATUS "SDL3 not found: building without a picture")
    target_sources(rayman3 PRIVATE src/platform/gfx/gfx_none.c)
endif()
target_compile_definitions(rayman3 PRIVATE DOLRECOMP_CPU_HEADER="r3_cpu.h")
target_compile_options(rayman3 PRIVATE -Wall -Wextra)
target_link_libraries(rayman3 PRIVATE m)

enable_testing()
# Needs the player's disc (local/), so it only runs on a machine that has one.
add_test(NAME boot_sequence
    COMMAND python3 ${CMAKE_SOURCE_DIR}/tests/boot_sequence.py $<TARGET_FILE:rayman3>
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
# Scripted controller: power-on, menus, new game, first level loads. No picture or sound.
add_test(NAME new_game
    COMMAND python3 ${CMAKE_SOURCE_DIR}/tests/new_game.py $<TARGET_FILE:rayman3>
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
set_tests_properties(new_game PROPERTIES TIMEOUT 600)
# Compares the disc layer with a full disc image, when one is present.
add_test(NAME disc_image
    COMMAND python3 ${CMAKE_SOURCE_DIR}/tests/disc_image.py $<TARGET_FILE:rayman3>
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
set_tests_properties(disc_image PROPERTIES SKIP_RETURN_CODE 77)
# Every native function against its recompiled original (rule 4).
add_test(NAME native_functions
    COMMAND python3 ${CMAKE_SOURCE_DIR}/tests/native_functions.py $<TARGET_FILE:rayman3>
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
set_tests_properties(native_functions PROPERTIES TIMEOUT 5400)
# Starts Dolphin headless (local install, private settings folder) and compares state.
add_test(NAME oracle_boot
    COMMAND python3 ${CMAKE_SOURCE_DIR}/tests/oracle_boot.py $<TARGET_FILE:rayman3>
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
set_tests_properties(oracle_boot PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 400)
# Plays to the title screen in Dolphin and checks three large functions call by call.
add_test(NAME oracle_functions
    COMMAND python3 ${CMAKE_SOURCE_DIR}/tests/oracle_functions.py $<TARGET_FILE:rayman3>
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
set_tests_properties(oracle_functions PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 900 RUN_SERIAL TRUE)
set_tests_properties(oracle_boot PROPERTIES RUN_SERIAL TRUE)
# The renderer's picture against Dolphin's. Opens a Dolphin window: runs only with
# R3_WINDOW_TESTS=1 in the environment, and is skipped otherwise.
add_test(NAME oracle_pictures
    COMMAND python3 ${CMAKE_SOURCE_DIR}/tests/oracle_pictures.py $<TARGET_FILE:rayman3>
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
set_tests_properties(oracle_pictures PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 900 RUN_SERIAL TRUE)
# The same picture in a window as without one. Opens a game window: only with R3_WINDOW_TESTS=1.
add_test(NAME window_picture
    COMMAND python3 ${CMAKE_SOURCE_DIR}/tests/window_picture.py $<TARGET_FILE:rayman3>
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
set_tests_properties(window_picture PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 300 RUN_SERIAL TRUE)
