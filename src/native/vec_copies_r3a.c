// Three wrappers of CopyThreeWords (8006BC00: copies the three words at r4 to r3, in the
// order read, write, read, write, read, write), each for one offset in a structure
// (batch r3a of decision 0004). The three words are probably a float vector; that and
// what the structures are is not known.
//
// Each takes a structure (r3) and a destination (r4) and copies the three words at
// structure + offset to the destination. The original passes the destination in r3,
// structure + offset in r4 and leaves the structure itself in r5; r3 at the return is
// whatever CopyThreeWords left there, as here.
// Time: 7 before the call, 5 after it.
// Frame 0x10 bytes, as the originals': the back chain and the return address, no saved
// register; r1 at the frame during the call.
#include "guest/guest.h"
#include "native.h"

enum { COPY_THREE_WORDS = 0x8006BC00 };

static void copy_from(uint32_t offset) {
    uint32_t obj = G_ARG(0), dest = G_ARG(1);
    uint32_t sp = g_gpr(1);
    g_write32(sp - 0x10, sp);
    g_write32(sp + 4, g_lr());
    g_set_gpr(1, sp - 0x10);
    g_charge(7);
    g_set_gpr(5, obj);
    g_set_gpr(3, dest);
    g_set_gpr(4, obj + offset);
    g_call(COPY_THREE_WORDS);
    g_set_gpr(1, sp);
    g_charge(5);
}

// 8006BBD4: copies the three words at +0x34.
void CopyVec34_8006BBD4(void) { copy_from(0x34); }

// 8006CC08: copies the three words at +0x24.
void CopyVec24_8006CC08(void) { copy_from(0x24); }

// 8006CC34: copies the three words at +0x14.
void CopyVec14_8006CC34(void) { copy_from(0x14); }
