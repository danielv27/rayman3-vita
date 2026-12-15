// Recompiler speed benchmark for the Vita (decision 0001, M0 task 9).
//
// Links the whole recompiled main.dol (~24 MB of ARM code) and runs the micro-benchmark
// from tools/recomp-eval/bench_dol.c on it. So it answers two questions: does an
// executable this large load on the Vita, and how fast is DolRecomp's output there.
//
// On the Vita: reads ux0:data/rayman3/main.dol, writes ux0:data/rayman3/bench.txt and
// exits by itself (about 5 minutes; the screen stays black). On the Mac (same sources, for
// comparison): bench <main.dol>.
#include <stdio.h>

#include "r3_functions.h"

int bench_main(int argc, char **argv);

// The generated code checks these at each function start (src/runtime/r3_cpu.h); the
// benchmark replaces and traces nothing.
unsigned char r3_fn_flags[R3_FN_COUNT];
struct CPUState;
int r3_fn_enter(struct CPUState *ctx, unsigned index) {
    (void)ctx, (void)index;
    return 0;
}


// Diagnostic: time small batches of guest calls, plus a native loop to calibrate the CPU.
#include "common.h"
#include "generated.h"
static void call(CPUState *c, uint32_t fn) {
    c->pc = fn; c->lr = SENTINEL;
    while (c->pc != SENTINEL) {
        c->downcount = (s64)1 << 40;
        if (!dolrecomp_call(c, c->pc) || c->exception) { printf("probe: stopped at %08X\n", c->pc); return; }
    }
}
static void probe(const char *dol) {
    static CPUState c;
    if (!cpu_init(&c) || !load_dol(c.ram, dol)) { printf("probe: init/load failed\n"); return; }
    c.msr = 0x00002000u; c.hid2 = 0xA0000000u;
    volatile uint32_t x = 1; double t = now();
    for (uint32_t i = 0; i < 100000000u; i++) x = x * 3 + i;
    printf("probe: native 100M loop %.3f s\n", now() - t);
    uint32_t sizes[] = {16, 1024, 65536};
    for (int k = 0; k < 3; k++)
        for (int n = 1; n <= 100; n *= 10) {
            t = now();
            for (int i = 0; i < n; i++) { c.gpr[3] = BUF + 0x80000u; c.gpr[4] = BUF; c.gpr[5] = sizes[k]; call(&c, FN_MEMCPY); }
            printf("probe: memcpy %5u bytes x %3d  %.4f s\n", sizes[k], n, now() - t);
        }
}

#ifdef __vita__
#include <psp2/io/fcntl.h>
#include <psp2/io/stat.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/power.h>
#include <string.h>

// The Vita dims, then sleeps, and pauses the app when nothing happens on screen or the
// controls. Tell it every second that the app is busy (what games do during cutscenes).
static int keep_awake(SceSize args, void *argp) {
    (void)args, (void)argp;
    for (;;) {
        sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DEFAULT);
        sceKernelDelayThread(1000 * 1000);
    }
    return 0;
}

#ifndef R3_HEAP_MB
#define R3_HEAP_MB 96
#endif
int _newlib_heap_size_user = R3_HEAP_MB * 1024 * 1024;  // 24 MB guest RAM plus headroom

// Progress marker written with the kernel's file calls, independent of newlib's stdio,
// so a failure before or during stdio setup still leaves a trace.
static void mark(const char *msg) {
    SceUID fd = sceIoOpen("ux0:data/rayman3/bench-progress.txt",
                          SCE_O_WRONLY | SCE_O_CREAT | SCE_O_APPEND, 0666);
    if (fd >= 0) {
        sceIoWrite(fd, msg, strlen(msg));
        sceIoClose(fd);
    }
}

int main(void) {
    SceUID tid = sceKernelCreateThread("keep_awake", keep_awake, 0x10000100, 0x4000, 0, 0, NULL);
    if (tid >= 0)
        sceKernelStartThread(tid, 0, NULL);
    sceIoMkdir("ux0:data/rayman3", 0777);
    mark("main reached\n");
    if (!freopen("ux0:data/rayman3/bench.txt", "w", stdout)) {
        mark("freopen failed\n");
        return 1;
    }
    setvbuf(stdout, NULL, _IONBF, 0);  // write each result as soon as it is measured
    mark("stdout ok\n");
    printf("rayman3 Vita benchmark: executable loaded\n");
    fflush(stdout);
    probe("ux0:data/rayman3/main.dol");
    char *args[] = {"bench", "ux0:data/rayman3/main.dol", NULL};
    int status = bench_main(2, args);
    printf(status == 0 ? "done\n" : "failed (%d): is main.dol in ux0:data/rayman3/?\n", status);
    fclose(stdout);
    sceKernelExitProcess(0);
    return status;
}
#else
int main(int argc, char **argv) { return bench_main(argc, argv); }
#endif
