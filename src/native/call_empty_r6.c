// Three copies of one nine-instruction wrapper: (unused, b) puts b in r3 and calls an
// empty function (a bare return, already native), then returns. The original leaves b
// in r3; its callers set r3 again, but the functions are declared INT so that the
// differential test has something to compare (a wrapper around nothing writes nothing).
// Found by the writers of round 6, who left them out as VOID functions that show
// nothing. Time: 5 before the call, 5 after (the `mtlr` counts 2).
// Callers: 80196218 from 801961B4 and 8019629C; 8018910C from 801890D0 and 801891E8;
// 801896AC from 80189670 and 80189788 (all direct ones).
// Each builds the original's frame (docs/NATIVE.md, "The stack frame"): 0x10 bytes, the
// back chain and the return address, no saved register, r1 at the frame during the call.
#include "guest/guest.h"
#include "native.h"

static void call_with_second(uint32_t empty_function) {
    g_charge(5);
    uint32_t b = G_ARG(1);
    uint32_t sp = g_gpr(1);
    g_write32(sp - 0x10, sp);
    g_write32(sp + 4, g_lr());
    g_set_gpr(1, sp - 0x10);
    g_set_gpr(3, b);
    g_call(empty_function);
    g_set_gpr(1, sp);
    g_charge(5);
    G_RETURN(b);
}

void CallEmptyWithSecond_80196218(void) { call_with_second(0x8019623C); }
void CallEmptyWithSecond_8018910C(void) { call_with_second(0x80189130); }
void CallEmptyWithSecond_801896AC(void) { call_with_second(0x801896D0); }
