// Small functions of 8009C2D0-80116A90 that call nothing: getters and setters of
// globals and of one field, a table lookup, a pick among arguments by a mode, and a
// word rounded up to a multiple. What the globals and records are is not known unless a
// comment says so. Callers named are all the direct callers (tools/blocks.py
// --callers); "none" means the function is reached only through a pointer.
//
// Time: one charge per block as the generated code has it (docs/NATIVE.md).
#include "guest/guest.h"
#include "native.h"

enum {
    WORD_805D8B38 = 0x805D8B38,
    BYTE_805D85B4 = 0x805D85B4,
    WORD_805D8B4C = 0x805D8B4C,
    WORD_805D85B0 = 0x805D85B0,
    TABLE_801F4F38 = 0x801F4F38,  // a table of words in .data
    WORD_805D8BE8 = 0x805D8BE8,
    BUS_CLOCK_800000F8 = 0x800000F8,  // the OS's bus clock in Hz (public GameCube docs)
    RECORD_80475E9C = 0x80475E9C,
    WORD_805D7778 = 0x805D7778,
};

// 8009C2D0 () -> the word at 805D8B38. Caller: 80039674 (in 80039668). Time: 2.
void GetWord805D8B38_8009C2D0(void) {
    g_charge(2);
    G_RETURN(g_read32(WORD_805D8B38));
}

// 8009D78C (): the byte at 805D85B4 = 0. r3 is left as it came. Callers: 80032268 (in
// 80032234), 80122FA4 (in 80122F98). Time: 3.
void ClearByte805D85B4_8009D78C(void) {
    g_charge(3);
    g_write8(BYTE_805D85B4, 0);
}

// 8009D8F4 (): the words at 805D8B4C and 805D85B0 = 0, in that order. r3 is left as it
// came. Callers: 80062298 (in 8006228C), 800622EC (in 800622D4). Time: 4.
void ClearWords805D8B4C_805D85B0_8009D8F4(void) {
    g_charge(4);
    g_write32(WORD_805D8B4C, 0);
    g_write32(WORD_805D85B0, 0);
}

// 8009DEB0 (i) -> w: w = the word at 801F4F38 + 4 * i (i shifted left by 2, wrapping
// at 32 bits; no bounds check), stored at 805D8BE8 as well. Caller: 8009DE8C (in
// 8009DE54). Time: 6.
void SelectTable801F4F38Word_8009DEB0(void) {
    uint32_t i = G_ARG(0);
    g_charge(6);
    uint32_t w = g_read32(TABLE_801F4F38 + (i << 2));
    g_write32(WORD_805D8BE8, w);
    G_RETURN(w);
}

// 8009F1AC () -> the word at 800000F8 shifted right by 2 (logical). In the GameCube
// OS's low-memory globals (public documentation) that word is the bus clock, and a
// quarter of it is the rate of the time base: so this is the timer's ticks per second.
// Caller: 8009F10C (in 8009F0B8). Time: 4.
void TimerTicksPerSecond_8009F1AC(void) {
    g_charge(4);
    G_RETURN(g_read32(BUS_CLOCK_800000F8) >> 2);
}

// 8009F550 () -> 80475E9C: the byte at 80475E9C + 0x17 = 1. r3 is left at 80475E9C, as
// the original leaves it (INT). Callers: 80061914 (in 8006183C), 80062034 (in
// 80061FF4), 80062084 (in 8006204C), 8012268C and 801226F0 (in 801225EC). Time: 5.
void SetByte17Of80475E9C_8009F550(void) {
    g_charge(5);
    g_write8(RECORD_80475E9C + 0x17, 1);
    G_RETURN(RECORD_80475E9C);
}

// 800EBE74 (p, n): the word v at p is rounded up to a multiple of n (unsigned): when
// v mod n is not 0, the word at p = v + (n - v mod n); otherwise nothing is written.
// n = 0 is taken as the reference takes divwu by 0 (quotient 0): then v mod n is v, and
// a non-zero v becomes 0. r3 is left as it came. Caller: 800ECE84 (in 800EC780).
// Time: 48 (divwu 40, mullw 5) for no write, 52 with it.
void RoundWordUpToMultiple_800EBE74(void) {
    uint32_t p = G_ARG(0), n = G_ARG(1);
    g_charge(48);
    uint32_t v = g_read32(p);
    uint32_t q = n == 0 ? 0 : v / n;
    uint32_t r = v - q * n;
    if (r == 0)
        return;
    g_charge(4);
    g_write32(p, v + (n - r));
}

// 800EE518 (p) -> the word at p + 8. Callers: 800EDCA0 (in 800ED3D0), 8010B250 (in
// 8010B1EC). Time: 2.
void GetWord8_800EE518(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0) + 8));
}

// 800EEAE4 (p, v): the word at p + 8 = v. r3 is left as it came. Caller: 800EE87C (in
// 800EE82C). Time: 2.
void SetWord8_800EEAE4(void) {
    g_charge(2);
    g_write32(G_ARG(0) + 8, G_ARG(1));
}

// 800F4EFC (p, a, b, c, d, mode) -> one of a, b, c, d. mode 1: c when bit 0 of the byte
// at p + 0x74 is set, else b. mode -1: a. Any other mode: d when bit 1 (0x2) of the
// byte at p + 0x75 is set, else b. (r6 is changed as the original changes it, to the
// result; it is a scratch register.) What the bits and the four values are is not
// known. Callers: 800F5018, 800F503C, 800F5060 (all in 800F4F4C). Time: mode 1 and bit
// set 8, mode 1 and clear 9, mode -1 8, other and bit set 11, other and clear 10.
void PickByModeAndFlags_800F4EFC(void) {
    uint32_t p = G_ARG(0), a = G_ARG(1), b = G_ARG(2), c = G_ARG(3), d = G_ARG(4);
    int32_t mode = (int32_t)G_ARG(5);
    uint32_t result;
    g_charge(2);
    if (mode == 1) {
        g_charge(3);
        if (g_read8(p + 0x74) & 1) {
            g_charge(1);
            result = c;
        } else {
            g_charge(2);
            result = b;
        }
    } else {
        g_charge(2);
        if (mode == -1) {
            g_charge(2);
            result = a;
        } else {
            g_charge(3);
            if (g_read8(p + 0x75) & 2) {
                g_charge(2);
                result = d;
            } else {
                g_charge(1);
                result = b;
            }
        }
    }
    g_charge(2);
    g_set_gpr(6, result);
    G_RETURN(result);
}

// 80116A60 (context, node, out) -> node: a script handler of the shape the 8010xxxx
// ones in handlers_r10f.c have (that shape is a guess). With kind = the signed word at
// node - 0xC: for kind 0xE9, value = the word at 805D7778, which is then set to 0
// (taken once); for any other kind, value = 0. The word at out = value and the word at
// out + 0xC = 6 (the result's type, a guess). Callers: none direct. Time: 0xE9 12,
// otherwise 9.
void TakeWord805D7778IfKindE9_80116A60(void) {
    uint32_t node = G_ARG(1), out = G_ARG(2);
    g_charge(4);
    int32_t kind = (int32_t)g_read32(node - 0xC);
    uint32_t value = 0;
    if (kind == 0xE9) {
        g_charge(3);
        value = g_read32(WORD_805D7778);
        g_write32(WORD_805D7778, 0);
    }
    g_charge(5);
    g_write32(out, value);
    g_write32(out + 0xC, 6);
    G_RETURN(node);
}
