// Two helpers of a chain of objects linked through words at +0x18 and +0x1C (8019xxxx-
// 801Axxxx). The code shows +0x18 as the link a new object is pushed on with (the old
// head goes to the object's +0x18) and +0x1C as the other direction (unlinking writes the
// neighbour's +0x18 through +0x1C and the neighbour's +0x1C through +0x18): a doubly
// linked list, +0x18 next and +0x1C previous, is the likeliest reading, but that is a
// guess. The pusher does not set +0x1C of either object; what kind of objects these are
// is not known. Their callers (all direct `bl` sites in the binary) are 801AA030,
// 801AA508, 801AA598 and 801AAC24, each calling both.
//
// Neither calls another function, and neither writes r3 (both are VOID: r3 is left as it
// came). Time: each path's blocks as the generated code charges them (tools/blocks.py).
#include "guest/guest.h"
#include "native.h"

// 801A49E0 (head, obj): obj's +0x18 = the word at head, then the word at head = obj
// (pushed at the front). One path, 4 instructions. Callers: 801AA0F8, 801AA558,
// 801AA750, 801AAD40.
void LinkPushFront18_801A49E0(void) {
    uint32_t head = G_ARG(0), obj = G_ARG(1);
    g_charge(4);
    g_write32(obj + 0x18, g_read32(head));
    g_write32(head, obj);
}

// 801A98FC (obj): takes obj out of its chain. When its +0x1C is not 0, that object's
// +0x18 = obj's +0x18; then (+0x18 read again) when obj's +0x18 is not 0, that object's
// +0x1C = obj's +0x1C (read again); then obj's +0x18 and +0x1C are set to 0, in that
// order. Time: 3 for the first test, 2 for its store, 3 for the second test, 2 for its
// store, 4 for the end: 10, 12 (one neighbour) or 14 (both). Callers: 801AA0E4,
// 801AA544, 801AA6C0, 801AAD08.
void LinkUnlink18_801A98FC(void) {
    uint32_t obj = G_ARG(0);
    unsigned charge = 3 + 3 + 4;
    uint32_t prev = g_read32(obj + 0x1C);
    if (prev != 0) {
        charge += 2;
        g_write32(prev + 0x18, g_read32(obj + 0x18));
    }
    uint32_t next = g_read32(obj + 0x18);
    if (next != 0) {
        charge += 2;
        g_write32(next + 0x1C, g_read32(obj + 0x1C));
    }
    g_write32(obj + 0x18, 0);
    g_write32(obj + 0x1C, 0);
    g_charge(charge);
}
