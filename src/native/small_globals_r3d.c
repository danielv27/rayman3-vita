// Small reads and clears of globals in .sbss (r13-relative), and a constant.
//
// What the globals hold is not known; the names say only what is read or written.
//
// Originals: 80140528 (2 instructions), 80140540 (4), 80148870 (2), 801528CC (3),
// 80163664 (3), 8016BD3C (3). None calls another function; none branches.
#include "guest/guest.h"
#include "native.h"

enum {
    BYTE_805D93C0 = 0x805D93C0,
    BYTE_805D93C1 = 0x805D93C1,
    WORD_805D92E0 = 0x805D92E0,
    WORD_805D94E8 = 0x805D94E8,
    WORD_805D954C = 0x805D954C,
};

// 80140528: () -> the byte at 805D93C1, zero-extended. SetByte805D93C1 (80140520,
// another file) writes it.
void GetByte805D93C1(void) {
    g_charge(2);
    G_RETURN(g_read8(BYTE_805D93C1));
}

// 80140540: () -> bit 0 of the byte at 805D93C0, as 0 or 1 (the original sign-extends
// the masked byte, which cannot change it).
void GetBit0Of805D93C0(void) {
    g_charge(4);
    G_RETURN(g_read8(BYTE_805D93C0) & 1);
}

// 80148870: () -> 1.
void ReturnOne_80148870(void) {
    g_charge(2);
    G_RETURN(1);
}

// 801528CC: () -> nothing. Stores 0 in the word at 805D92E0.
void ClearWord805D92E0(void) {
    g_charge(3);
    g_write32(WORD_805D92E0, 0);
}

// 80163664: () -> nothing. Stores 0 in the word at 805D94E8, which 801637C8 (not native)
// reads as the number of 0x110-byte records at 805C5D38 to pass on.
void ClearWord805D94E8(void) {
    g_charge(3);
    g_write32(WORD_805D94E8, 0);
}

// 8016BD3C: () -> nothing. Stores 0 in the word at 805D954C.
void ClearWord805D954C(void) {
    g_charge(3);
    g_write32(WORD_805D954C, 0);
}
