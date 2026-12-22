// Rayman 3 native port: entry point for the desktop build.
#include <stdlib.h>
#include <string.h>

#include "native/native.h"
#include "platform/gfx/gfx.h"
#include "platform/platform.h"
#include "runtime/runtime.h"

void r3_sdk_trace(void);

// Always log the SDK's Init functions: they mark how far startup got.
static void trace_init_functions(uint32_t addr, const char *name) {
    size_t length = strlen(name);
    if (length > 4 && !strcmp(name + length - 4, "Init"))
        r3_trace_range(addr, addr + 1);
}

// "NAME[:N]" or "ADDRESS[:N]" -> dump when that function is entered the Nth time.
static bool install_dump(const char *spec, const char *path) {
    char name[64];
    unsigned hits = 1;
    if (sscanf(spec, "%63[^:]:%u", name, &hits) < 1)
        return false;
    char *end;
    uint32_t addr = (uint32_t)strtoul(name, &end, 16);
    if (*end || end == name)
        addr = r3_symbol_address(name);
    if (!addr || !r3_dump_at(addr, hits, path)) {
        fprintf(stderr, "--dump-at: %s is not a known function start\n", name);
        return false;
    }
    return true;
}

static void usage(const char *program) {
    fprintf(stderr,
            "usage: %s [options]\n"
            "  --disc DIR          extracted disc (default: local/work/disc)\n"
            "  --symbols FILE      function names (default: config/GRHE41.sym)\n"
            "  --max N             stop after N million guest instructions\n"
            "  --frames N          stop after N video frames (retraces)\n"
            "  --verify-disc ISO   compare the disc as the game reads it with a full disc image, and exit\n"
            "  --input FILE        input script for the controller in port 1 (src/runtime/pad_hw.c)\n"
            "  --trace-sdk         log every call into the SDK\n"
            "  --trace-all         log every guest function call\n"
            "  --log-hardware      log every hardware register access\n"
            "  --log-interrupts    log every interrupt delivered to the game\n"
            "  --log-threads       log every thread that sleeps or is switched away from inside a call made\n"
            "                      by native code, and every change of host stack (src/runtime/guest.c)\n"
            "  --long-calls N      at the end, list the native functions with a call that ran more than N\n"
            "                      instructions with no interrupt taken (use with --atomic-natives too)\n"
            "  --window            show the game in a window; keyboard: arrows move, Return START,\n"
            "                      Space A, X B, C X, V Y, Z Z, Q/E L/R, IJKL camera; or a controller\n"
            "  --record FILE       with --window: write what is pressed as an input script\n"
            "  --screenshot N FILE write the picture of the first frame shown at or after video frame N\n"
            "                      to FILE (BMP) and stop; works without a window\n"
            "  --record-frame N FILE  record the first whole frame after video frame N for the frame\n"
            "                      player (build/r3_player), and stop\n"
            "  --strings N         during frame N, log every call that is handed a text string\n"
            "  --trace-frame N     during frame N, log every guest function call\n"
            "  --gx-frame N PREFIX record the graphics commands up to and including frame N in\n"
            "                      PREFIX.fifo/.mark and the state after it in PREFIX.r3st, then stop\n"
            "                      (tools/gx_decode.py)\n"
            "  --log-disc          log every disc read\n"
            "  --log-sound         log audio RAM transfers and unknown sound-processor mail\n"
            "  --dump-at FN[:N]    when function FN (name or hex address) is entered for the\n"
            "                      Nth time (default 1), write the state and stop\n"
            "  --dump FILE         where --dump-at writes (default local/oracle/rayman3.r3st)\n"
            "  --replay IN OUT     run the function state file IN stops at, from that state, and\n"
            "                      write the state at its return to OUT (tools/oracle/funcdiff.py)\n"
            "  --written FILE      with --replay: also list the bytes of RAM the function wrote\n"
            "  --replay-picture N FILE  with --replay: start the replay at video frame N, draw it,\n"
            "                      and write the picture to FILE (tools/oracle/framediff.py)\n"
            "  --replay-at NAME    with --replay-picture: start when our own run next enters this function\n"
            "  --no-native         run every game function recompiled (the reference for native code)\n"
            "  --atomic-natives    in place of each native function, its recompiled original run in one\n"
            "                      piece, with no interrupt inside it: the reference for comparing runs\n"
            "  --native-range F,N  install only N native functions from number F of natives.def (from 0):\n"
            "                      for finding which one changes a run (tools/native_run_diff.py)\n"
            "  --count-calls FILE  count the calls of every function and write address, calls, first\n"
            "                      and last frame for each one called (use with --no-native)\n"
            "  --difftest NAMES    run recompiled and, at sampled calls of the native functions named\n"
            "                      (comma-separated, or 'all'), compare the native version with the\n"
            "                      original on the spot; one result line per function at the end\n"
            "  --difftest-every K, --difftest-samples N, --difftest-from FRAME   which calls (211, 400, 0)\n"
            "  --difftest-stack    with --difftest: for a function whose original calls others, also compare\n"
            "                      what is written to the stack below it (its frame and its callees')\n"
            "  --capture FN DIR N  write the state at N calls of function FN into DIR, then stop;\n"
            "                      --capture-every K takes every Kth call, --capture-from F starts\n"
            "                      at frame F (tools/difftest.py)\n",
            program);
}

int main(int argc, char **argv) {
    R3Options options = {.disc_root = "local/work/disc", .symbols_path = "config/GRHE41.sym"};
    const char *dump_at = NULL, *dump_path = "local/oracle/rayman3.r3st", *verify_disc = NULL;
    unsigned frames = 0, capture_every = 1, capture_count = 0, capture_from = 0;
    const char *capture = NULL, *capture_dir = NULL, *replay_in = NULL, *replay_out = NULL, *replay_written = NULL;
    bool no_native = false;
    unsigned native_first = 0, native_count = ~0u;
    bool atomic_natives = false;
    const char *difftest = NULL, *count_calls = NULL;
    unsigned difftest_every = 211, difftest_samples = 400, difftest_from = 0;
    bool difftest_stack = false;
    R3GfxOptions gfx = {0};
    unsigned gx_frame = 0, replay_frame = 0, record_frame = 0;
    const char *record_frame_path = NULL;
    const char *replay_picture = NULL, *replay_at = NULL;
    const char *gx_prefix = NULL;
    for (int i = 1; i < argc; i++) {
        const char *arg = argv[i];
        const char *value = i + 1 < argc ? argv[i + 1] : NULL;
        if (!strcmp(arg, "--disc") && value)
            options.disc_root = value, i++;
        else if (!strcmp(arg, "--symbols") && value)
            options.symbols_path = value, i++;
        else if (!strcmp(arg, "--max") && value)
            options.max_instructions = strtoull(value, NULL, 10) * 1000000ull, i++;
        else if (!strcmp(arg, "--verify-disc") && value)
            verify_disc = value, i++;
        else if (!strcmp(arg, "--input") && value) {
            if (!r3_input_load(value)) {
                fprintf(stderr, "cannot read input script %s\n", value);
                return 2;
            }
            i++;
        } else if (!strcmp(arg, "--frames") && value)
            frames = (unsigned)strtoul(value, NULL, 10), i++;
        else if (!strcmp(arg, "--trace-sdk"))
            options.trace_sdk = true;
        else if (!strcmp(arg, "--trace-all"))
            options.trace_all = true;
        else if (!strcmp(arg, "--log-hardware"))
            options.log_hardware = true;
        else if (!strcmp(arg, "--log-interrupts"))
            options.log_interrupts = true;
        else if (!strcmp(arg, "--log-threads"))
            options.log_threads = true;
        else if (!strcmp(arg, "--long-calls") && value)
            options.long_calls = strtoull(value, NULL, 10), i++;
        else if (!strcmp(arg, "--strings") && value)
            r3_set_trace_frame((unsigned)strtoul(value, NULL, 10), true), i++;
        else if (!strcmp(arg, "--window"))
            gfx.window = true;
        else if (!strcmp(arg, "--record") && value) {
            if (!r3_input_record(value)) {
                fprintf(stderr, "cannot write %s\n", value);
                return 2;
            }
            i++;
        }
        else if (!strcmp(arg, "--screenshot") && i + 2 < argc)
            gfx.screenshot_frame = (unsigned)strtoul(argv[i + 1], NULL, 10), gfx.screenshot_path = argv[i + 2],
            gfx.stop_after_screenshot = true, i += 2;
        else if (!strcmp(arg, "--record-frame") && i + 2 < argc)
            record_frame = (unsigned)strtoul(argv[i + 1], NULL, 10), record_frame_path = argv[i + 2], gfx.screenshot_path = "", i += 2;
        else if (!strcmp(arg, "--gx-frame") && i + 2 < argc)
            gx_frame = (unsigned)strtoul(argv[i + 1], NULL, 10), gx_prefix = argv[i + 2], i += 2;
        else if (!strcmp(arg, "--trace-frame") && value)
            r3_set_trace_frame((unsigned)strtoul(value, NULL, 10), false), i++;
        else if (!strcmp(arg, "--log-disc"))
            options.log_disc = true;
        else if (!strcmp(arg, "--log-sound"))
            options.log_sound = true;
        else if (!strcmp(arg, "--dump-at") && value)
            dump_at = value, i++;
        else if (!strcmp(arg, "--dump") && value)
            dump_path = value, i++;
        else if (!strcmp(arg, "--no-native"))
            no_native = true;
        else if (!strcmp(arg, "--atomic-natives"))
            atomic_natives = true;
        else if (!strcmp(arg, "--native-range") && value)  // FIRST,COUNT
            native_first = (unsigned)strtoul(value, NULL, 10), native_count = strchr(value, ',') ? (unsigned)strtoul(strchr(value, ',') + 1, NULL, 10) : ~0u, i++;
        else if (!strcmp(arg, "--count-calls") && value)
            count_calls = value, i++;
        else if (!strcmp(arg, "--difftest") && value)
            difftest = value, no_native = true, i++;
        else if (!strcmp(arg, "--difftest-every") && value)
            difftest_every = (unsigned)strtoul(value, NULL, 10), i++;
        else if (!strcmp(arg, "--difftest-samples") && value)
            difftest_samples = (unsigned)strtoul(value, NULL, 10), i++;
        else if (!strcmp(arg, "--difftest-from") && value)
            difftest_from = (unsigned)strtoul(value, NULL, 10), i++;
        else if (!strcmp(arg, "--difftest-stack"))
            difftest_stack = true;
        else if (!strcmp(arg, "--capture") && i + 3 < argc)
            capture = argv[i + 1], capture_dir = argv[i + 2], capture_count = (unsigned)strtoul(argv[i + 3], NULL, 10), i += 3;
        else if (!strcmp(arg, "--capture-every") && value)
            capture_every = (unsigned)strtoul(value, NULL, 10), i++;
        else if (!strcmp(arg, "--capture-from") && value)
            capture_from = (unsigned)strtoul(value, NULL, 10), i++;
        else if (!strcmp(arg, "--replay") && i + 2 < argc)
            replay_in = argv[i + 1], replay_out = argv[i + 2], i += 2;
        else if (!strcmp(arg, "--written") && value)
            replay_written = value, i++;
        else if (!strcmp(arg, "--replay-at") && value)
            replay_at = value, i++;
        else if (!strcmp(arg, "--replay-picture") && i + 2 < argc)
            replay_frame = (unsigned)strtoul(argv[i + 1], NULL, 10), replay_picture = argv[i + 2], gfx.screenshot_path = "", i += 2;
        else {
            usage(argv[0]);
            return 2;
        }
    }
    setvbuf(stdout, NULL, _IOLBF, 0);
    if (!r3_init(&options))
        return 1;
    if (verify_disc) {
        unsigned long long compared;
        long long different = r3_disc_verify(verify_disc, &compared);
        if (different < 0)
            fprintf(stderr, "cannot compare with %s\n", verify_disc);
        else
            printf("%lld of %llu file bytes differ from %s\n", different, compared, verify_disc);
        return different == 0 ? 0 : 1;
    }
    if (replay_in)
        r3_set_replay(replay_in, replay_out, replay_written);
    if (replay_picture) {
        uint32_t at = replay_at ? r3_symbol_address(replay_at) : 0;
        if ((replay_at && !at) || !r3_set_replay_picture(replay_frame, replay_picture, at)) {
            fprintf(stderr, "--replay-at: %s is not a known function\n", replay_at);
            return 2;
        }
    }
    r3_set_frame_limit(frames);
    if (dump_at && !install_dump(dump_at, dump_path))
        return 2;
    if (gx_frame)
        r3_set_gx_frame(gx_frame, gx_prefix);  // after r3_init: it looks up a function name
    if (gfx.window || gfx.screenshot_path) {
        if (r3_gfx_init(&gfx)) {
            r3_watch_display_lists();
            if (record_frame_path)
                r3_gfx_record_frame(record_frame, record_frame_path);
        }
        else
            fprintf(stderr, "no picture: the renderer could not start\n");
    }
    if (capture) {
        char *end;
        uint32_t addr = (uint32_t)strtoul(capture, &end, 16);
        if (*end || end == capture)
            addr = r3_symbol_address(capture);
        if (!addr || !capture_count || !r3_capture(addr, capture_dir, capture_count, capture_every ? capture_every : 1, capture_from)) {
            fprintf(stderr, "--capture: %s is not a known function start\n", capture);
            return 2;
        }
    }
    r3_symbols_each(trace_init_functions);
    if (options.trace_sdk)
        r3_sdk_trace();
    r3_sdk_install();
    r3_video_install();
    if (!no_native || atomic_natives)
        r3_native_install(native_first, native_count, atomic_natives);
    if (difftest) {
        if (!r3_native_difftest(strcmp(difftest, "all") ? difftest : NULL)) {
            fprintf(stderr, "--difftest: no such native function\n");
            return 2;
        }
        r3_difftest_options(difftest_every, difftest_samples, difftest_from);
        if (difftest_stack)
            r3_difftest_stack();
        int status = r3_run();
        return r3_difftest_report() ? 1 : status;
    }
    if (count_calls) {
        r3_count_calls();
        int status = r3_run();
        if (!r3_count_calls_write(count_calls))
            fprintf(stderr, "--count-calls: cannot write %s\n", count_calls);
        return status;
    }
    return r3_run();
}
