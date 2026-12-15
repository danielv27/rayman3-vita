// CPU header handed to the generated code (DOLRECOMP_CPU_HEADER). It adds the
// function-entry check that tools/recomp/generate.py inserts at every function start.
#ifndef R3_CPU_H
#define R3_CPU_H

#include "cpu/cpu.h"

extern unsigned char r3_fn_flags[];
// Nonzero when a native replacement ran; ctx->pc then already holds the return address.
int r3_fn_enter(CPUState *ctx, unsigned index);

#define R3_FN(index)                                                              \
    do {                                                                          \
        if (__builtin_expect(r3_fn_flags[index], 0) && r3_fn_enter(ctx, (index))) \
            return;                                                               \
    } while (0)

#endif
