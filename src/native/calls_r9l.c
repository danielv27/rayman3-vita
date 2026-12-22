// A function of 801CFE8C that calls another game function (the empty Nothing_80199078
// with the address of a two-word temporary in its own frame) and copies two words of a
// 12-byte entry read from one buffer to the end of another. What the buffers hold is
// not known.
//
// The original's stack frame is built (since round 12; docs/NATIVE.md, "The stack
// frame"), the temporary whose address goes to the callee at the original's address,
// and r1 is set to the frame for the call. Time: the function's own blocks as
// the generated code charges them, the block with the `bl` before the call; the callee
// passes its own.
#include "guest/guest.h"
#include "native.h"

enum {
    NOTHING_80199078 = 0x80199078,  // native: Nothing_80199078 (does nothing; here
                                    // given the temporary's address in r3)
};

// 801CFE8C (obj) -> the word at obj + 0xC as it was. No direct caller (reached through
// a pointer), so r3 is returned as the original leaves it. First calls 80199078 with
// r3 = a two-word temporary at the frame's offset 8 (r1 - 0x20 + 8), which does
// nothing. Then, with base = the word at obj + 0x24 and pos = the word at obj + 0x10:
// the words at base + pos + 4 and + 8 go to the temporary, the word at obj + 0x10
// becomes pos + 0xC, and the two words of the temporary are stored at
// (the word at obj + 0x18) + (the word at obj + 0xC) and 4 bytes after (both words
// read again before the second store, as the original does); last, the word at
// obj + 0xC grows by 8. So: the second and third words of the 12-byte entry at pos in
// one buffer are appended to another, and both positions move on. Time: 7 before the
// call and 27 after. Frame 0x20 bytes (the original's, since round 12): the back chain,
// the return address, r31 saved at +0x1C and = obj during the call.
void CopyEntryWords4And8_801CFE8C(void) {
    uint32_t obj = G_ARG(0);
    uint32_t sp = g_gpr(1), frame = sp - 0x20, temp = frame + 8;
    uint32_t saved31 = g_gpr(31);
    g_charge(7);
    g_write32(frame, sp);
    g_write32(sp + 4, g_lr());
    g_write32(frame + 0x1C, saved31);
    g_set_gpr(31, obj);
    g_set_gpr(3, temp);
    g_set_gpr(1, frame);
    g_call(NOTHING_80199078);
    g_set_gpr(31, saved31);
    g_set_gpr(1, sp);
    g_charge(27);
    uint32_t pos = g_read32(obj + 0x10);
    uint32_t base = g_read32(obj + 0x24);
    uint32_t entry = pos + base;
    g_write32(temp, g_read32(entry + 4));
    g_write32(temp + 4, g_read32(entry + 8));
    g_write32(obj + 0x10, pos + 0xC);
    uint32_t first = g_read32(temp);
    uint32_t out = g_read32(obj + 0x18);
    uint32_t at = g_read32(obj + 0xC);
    g_write32(out + at, first);
    out = g_read32(obj + 0x18);
    at = g_read32(obj + 0xC);
    uint32_t second = g_read32(temp + 4);
    g_write32(at + out + 4, second);
    at = g_read32(obj + 0xC);
    g_write32(obj + 0xC, at + 8);
    G_RETURN(at);
}
