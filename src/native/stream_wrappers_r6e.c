// Two wrappers over the stream functions of stream_seek_r5d.c (StreamSeek_801976B0,
// StreamPositionOrOne_80197780, both native), taking an object whose word at +8 points
// to the stream (0: no stream). Reading +8 as "the open stream" follows the guesses of
// stream_seek_r5d.c; what the outer object is, is not known. These are the only direct
// callers of those two functions.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them; the block with the call is charged
// before it and the callee passes its own time. Both build the original's stack frame
// (docs/NATIVE.md, "The stack frame") on every path: 0x10 bytes, the back chain and the
// return address, no saved register; r1 at the frame during the call.
// Callers named are all the direct `bl` sites in the binary; both return a value their
// callers use (INT).
#include "guest/guest.h"
#include "native.h"

enum {
    STREAM_SEEK_801976B0 = 0x801976B0,               // (s, offset, mode) -> position or -1
    STREAM_POSITION_OR_ONE_80197780 = 0x80197780,    // (s) -> position, 1 when closed
};

// 801D1318 (obj) -> 0 when obj's +8 is 0; otherwise StreamPositionOrOne_80197780 (that
// word), with a negative result turned into 0. The callee gets r3 only set; r4 and up
// as they came. Time: 6 for the test; no stream, 2 + 5 (13); otherwise 1 before the call
// and 2 + 5 after it (7 and 7). Callers: 801C99E4 (in 801C9698), 801CAFF8 (in 801CAC88),
// 801CBA18 (in 801CB778), and 801D1650, which ends with a jump to it.
void StreamPositionAtLeast0_801D1318(void) {
    uint32_t sp = g_gpr(1);
    g_write32(sp - 0x10, sp);
    g_write32(sp + 4, g_lr());
    g_set_gpr(1, sp - 0x10);
    uint32_t stream = g_read32(G_ARG(0) + 8);
    if (stream == 0) {
        g_charge(13);
        G_RETURN(0);
        g_set_gpr(1, sp);
        return;
    }
    g_charge(7);
    g_set_gpr(3, stream);
    g_call(STREAM_POSITION_OR_ONE_80197780);
    g_set_gpr(1, sp);
    int32_t position = (int32_t)g_gpr(3);
    g_charge(7);
    G_RETURN(position < 0 ? 0 : position);
}

// 801D1354 (obj, offset, mode) -> 0 when obj's +8 is 0; otherwise, for mode (signed)
// 0, 1 or 2, StreamSeek_801976B0 (that word, offset, m) with m = 0, 2 and 1 in that order
// (this function's modes 1 and 2 are the seek's 2 and 1), its result returned as it
// comes; any other mode gives 0 and nothing is called. Time: 6 for the test; no stream,
// 2 + 5 (13). Then 2 to test for 1: mode 1, 2 before the call (10) and 1 + 5 after (6).
// Otherwise 1 more; above 1: 2 to test for 3 or more, then mode 2: 1 + 2 before the call
// (14), 6 after; 3 or more: 1 + 5 (17 in all). Below 1: 2 to test for 0 or more, then
// mode 0: 2 before the call (13), 6 after; negative: 1 + 1 + 5 (18 in all). Callers:
// 801C99C8 (in 801C9698), 801CAD3C, 801CAFDC (in 801CAC88), 801CB9FC (in 801CB778), and
// 801D164C, which ends with a jump to it. The seek is called from one of three sites, by
// mode (801D139C, 801D13A8, 801D13B4), named in the call.
void StreamSeekByMode_801D1354(void) {
    uint32_t sp = g_gpr(1);
    g_write32(sp - 0x10, sp);
    g_write32(sp + 4, g_lr());
    g_set_gpr(1, sp - 0x10);
    uint32_t stream = g_read32(G_ARG(0) + 8);
    int32_t mode = (int32_t)G_ARG(2);
    if (stream == 0) {
        g_charge(13);
        G_RETURN(0);
        g_set_gpr(1, sp);
        return;
    }
    uint32_t seek_mode, site;
    unsigned before;
    if (mode == 1) {
        seek_mode = 2;
        site = 0x801D13A8;
        before = 6 + 2 + 2;
    } else if (mode > 1) {
        if (mode >= 3) {
            g_charge(6 + 2 + 1 + 2 + 1 + 5);
            G_RETURN(0);
            g_set_gpr(1, sp);
            return;
        }
        seek_mode = 1;
        site = 0x801D13B4;
        before = 6 + 2 + 1 + 2 + 1 + 2;
    } else {
        if (mode < 0) {
            g_charge(6 + 2 + 1 + 2 + 1 + 1 + 5);
            G_RETURN(0);
            g_set_gpr(1, sp);
            return;
        }
        seek_mode = 0;
        site = 0x801D139C;
        before = 6 + 2 + 1 + 2 + 2;
    }
    g_charge(before);
    g_set_gpr(3, stream);
    g_set_gpr(5, seek_mode);
    g_call_from(STREAM_SEEK_801976B0, site);
    g_set_gpr(1, sp);
    g_charge(1 + 5);
}
