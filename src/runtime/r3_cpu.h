// CPU header handed to the generated code (DOLRECOMP_CPU_HEADER). It adds the
// function-entry check that tools/recomp/generate.py inserts at every function start.
#ifndef R3_CPU_H
#define R3_CPU_H

#include "cpu/cpu.h"

extern unsigned char r3_fn_flags[];
// Set while the callee of a native game function runs: every function entry is then
// looked at, flags or none (runtime/guest.c, "Interrupts inside a native function").
extern unsigned char r3_fn_all;
// Nonzero when the generated code is to return to the run loop: a native replacement
// ran (ctx->pc then already holds the return address), or the slice ends here.
int r3_fn_enter(CPUState *ctx, unsigned index);

#define R3_FN(index)                                                                          \
    do {                                                                                      \
        if (__builtin_expect(r3_fn_flags[index] | r3_fn_all, 0) && r3_fn_enter(ctx, (index))) \
            return;                                                                           \
    } while (0)

#endif
