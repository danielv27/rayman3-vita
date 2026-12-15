# Vita builds (M0 task 9). Configure with the VitaSDK toolchain:
#   . tools/env.sh
#   cmake -S vita -B build-vita -G Ninja -DCMAKE_TOOLCHAIN_FILE=$VITASDK/share/vita.toolchain.cmake
#   cmake --build build-vita
# The benchmark needs gen/ (run the main build, or tools/recomp/generate.py, first).
cmake_minimum_required(VERSION 3.20)
project(rayman3_vita C)

# A product and a sum stay two operations with two roundings, as the code says: the
# compiler does not merge them into one fused operation with one rounding. The game's
# float results are reproduced bit for bit (docs/NATIVE.md), and a merged operation
# differs in rare cases no test samples. The Mac's processor has the fused instruction
# and its compiler uses it within an expression by default; where one is wanted
# (PowerPC's fmadds), the code calls fma or fmaf.
add_compile_options(-ffp-contract=off)
include("$ENV{VITASDK}/share/vita.cmake" REQUIRED)

set(CMAKE_C_STANDARD 11)
set(ROOT ${CMAKE_SOURCE_DIR}/..)
set(VITA_APP_VERSION "00.01")

# --- smoke test: vitaGL triangle
add_executable(r3_smoke smoke/main.c)
target_link_libraries(r3_smoke vitaGL vitashark SceShaccCgExt mathneon taihen_stub
    SceShaccCg_stub SceKernelDmacMgr_stub SceDisplay_stub SceGxm_stub SceSysmodule_stub
    SceCtrl_stub SceCommonDialog_stub SceAppMgr_stub SceIofilemgr_stub stdc++ m)
vita_create_self(r3_smoke.self r3_smoke)
vita_create_vpk(r3_smoke.vpk RMVT00001 r3_smoke.self VERSION ${VITA_APP_VERSION} NAME "R3 Smoke Test")

# --- recompiler benchmark: the whole recompiled game plus tools/recomp-eval's benchmark
set(DOLRECOMP ${ROOT}/local/tools/DolRecomp)
set(GENERATED ${ROOT}/gen/dolrecomp/generated)
file(GLOB GENERATED_CHUNKS CONFIGURE_DEPENDS ${GENERATED}/chunks/*.c)
add_executable(r3_bench bench/main.c ${ROOT}/tools/recomp-eval/bench_dol.c
    ${GENERATED_CHUNKS} ${DOLRECOMP}/src/cpu/cpu.c)
target_include_directories(r3_bench PRIVATE ${DOLRECOMP}/src ${GENERATED} ${ROOT}/gen
    ${ROOT}/src/runtime ${ROOT}/tools/recomp-eval)
target_compile_definitions(r3_bench PRIVATE DOLRECOMP_CPU_HEADER="r3_cpu.h")
set_source_files_properties(${ROOT}/tools/recomp-eval/bench_dol.c PROPERTIES COMPILE_DEFINITIONS "main=bench_main;BENCH_PROGRESS=printf")
target_compile_options(r3_bench PRIVATE -O2 -w)
target_link_libraries(r3_bench ScePower_stub SceIofilemgr_stub m)
vita_create_self(r3_bench.self r3_bench UNSAFE)
vita_create_vpk(r3_bench.vpk RMVT00002 r3_bench.self VERSION ${VITA_APP_VERSION} NAME "R3 Benchmark")

# --- frame player: the native renderer drawing recorded frames (src/player/player.c),
# with no game code. Frame files go to ux0:data/rayman3/frames/ (tools/vita/deploy.sh).
set(GFX ${ROOT}/src/platform/gfx)
add_executable(r3_player
    ${ROOT}/src/player/player.c ${ROOT}/src/player/main_vita.c
    ${GFX}/gx_stream.c ${GFX}/gx_vertex.c ${GFX}/gx_texture.c ${GFX}/gx_shader.c ${GFX}/gx_draw.c ${GFX}/gx_cache.c ${GFX}/gx_flat.c
    ${GFX}/window_vita.c)
target_include_directories(r3_player PRIVATE ${ROOT}/src ${ROOT}/src/runtime)
target_compile_options(r3_player PRIVATE -O2 -Wall)
target_link_libraries(r3_player
    vitaGL vitashark SceShaccCgExt mathneon taihen_stub SceShaccCg_stub SceKernelDmacMgr_stub
    SceDisplay_stub SceGxm_stub SceSysmodule_stub SceCtrl_stub SceCommonDialog_stub SceAppMgr_stub
    ScePower_stub SceIofilemgr_stub stdc++ m)
vita_create_self(r3_player.self r3_player UNSAFE)
vita_create_vpk(r3_player.vpk RMVT00003 r3_player.self VERSION ${VITA_APP_VERSION} NAME "R3 Frame Player")
