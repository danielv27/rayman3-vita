// Native GameCube SDK layer. The game calls the SDK; we answer natively instead of
// running the SDK's hardware code (CLAUDE.md rule 6).
//
// State: most SDK code still runs recompiled. Functions that would wait on hardware are
// replaced or hooked here. M1 replaces whole libraries (docs/M1-TASKS.md).
#include "guest/guest.h"
#include "runtime/runtime.h"

// Where the SDK libraries sit in main.dol (docs/BOUNDARIES.md, "Layout of the code").
static const uint32_t sdk_ranges[][2] = {
    {0x800A2650u, 0x800C8208u},  // VI, AR, ARQ, AX, CARD, DB, DSP, DVD, GX, MTX, OS, PAD, AI
    {0x8017C444u, 0x801813A8u},  // GBA, SI, EXI
};

void r3_sdk_trace(void) {
    for (unsigned i = 0; i < sizeof sdk_ranges / sizeof sdk_ranges[0]; i++)
        r3_trace_range(sdk_ranges[i][0], sdk_ranges[i][1]);
}

static void stub(const char *name, GuestNative fn) {
    if (!g_replace(name, fn))
        r3_log("warning: no address for SDK function %s; not replaced", name);
}

// Boots the audio DSP and waits for it to answer. There is no DSP; sound is native.
static void os_init_audio_system(void) { r3_log("SDK __OSInitAudioSystem (skipped: no DSP)"); }

// void GXDrawDone(void), void GXSetDrawSync(u16 token): the game asks the graphics chip to
// signal when it has drawn everything sent so far, and (GXDrawDone) sleeps until it does.
// Nothing is drawn at the SDK level, so the signal follows at once (runtime/machine.c).
// These hooks go away when the game's renderer block is native (M1 part B).
static void gx_draw_done(void) { r3_signal_draw_done(); }
static void gx_set_draw_sync(void) { r3_signal_draw_sync((uint16_t)G_ARG(0)); }

static void hook(const char *name, GuestNative fn) {
    uint32_t addr = g_sym(name);
    if (!addr || !g_hook_at(addr, fn))
        r3_log("warning: no address for SDK function %s; not hooked", name);
}

// Measures the audio chip's real sample rate by counting samples against the clock, with
// interrupts off, until the two agree. No samples are ever counted here.
static void ai_src_init(void) { r3_log("SDK __AI_SRC_INIT (skipped: no audio chip)"); }

void r3_sdk_install(void) {
    stub("__OSInitAudioSystem", os_init_audio_system);
    stub("__AI_SRC_INIT", ai_src_init);
    hook("GXDrawDone", gx_draw_done);
    hook("GXSetDrawSync", gx_set_draw_sync);
}
