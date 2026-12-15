// Three functions that compute an address and return it, reading no memory.
//
// 80092658 and 80092660 return the address of the field at +0x60 and +0x6C of the
// structure at r3: the two three-word fields that CopyVec60 and CopyVec6C
// (object_vec_copies.c) copy into, so they belong with that file. In the scripted run
// both are called from 8008F890 / 8008F8A0. What the structure is, and whether the
// fields are vectors, is not established.
//
// 800EB9AC returns r3 + 4 * r4: the address of word r4 of an array at r3. Seen called
// from 800E6A1C and 800E6A28 in the scripted run (r4 = 0 and 1).
//
// Originals: 80092658 (2 instructions), 80092660 (2), 800EB9AC (3). None calls another
// function. Address arithmetic wraps at 32 bits, as in the originals.
#include "guest/guest.h"
#include "native.h"

// 80092658: (p) -> p + 0x60.
void FieldAddress60_80092658(void) {
    g_charge(2);
    G_RETURN(G_ARG(0) + 0x60);
}

// 80092660: (p) -> p + 0x6C.
void FieldAddress6C_80092660(void) {
    g_charge(2);
    G_RETURN(G_ARG(0) + 0x6C);
}

// 800EB9AC: (array, index) -> array + 4 * index.
void WordElementAddress_800EB9AC(void) {
    g_charge(3);
    G_RETURN(G_ARG(0) + (G_ARG(1) << 2));
}
