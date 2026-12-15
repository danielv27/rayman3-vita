// Small functions that set globals or fields, or return constants, with no calls.
//
// 801349B0, 80134A10, 80134BCC, 80135024 and 80135B98 have no direct caller in the
// binary: they are reached through pointers (function tables, by their shape: most
// take three arguments and return 1). Callers named for the others are every direct
// call in the binary. What the globals, records and fields are is not known unless a
// comment says so.
#include "guest/guest.h"
#include "native.h"

enum {
    BYTE_805D85B5 = 0x805D85B5,      // a byte (.sbss)
    RECORDS_80475EB4 = 0x80475EB4,   // 200 records of 0x28 bytes (.bss)
    RECORD_COUNT = 200,
    WORD_805D8C30 = 0x805D8C30,      // a word (.sbss), copied into each record
    BYTE_805D8C2C = 0x805D8C2C,
    BYTE_805D8C2D = 0x805D8C2D,
    FLOAT_805D8C24 = 0x805D8C24,
    FLOAT_805D8C28 = 0x805D8C28,
    FLOAT_805D74EC = 0x805D74EC,     // (.sdata)
    ONE_BITS = 0x3F800000,           // 1.0, the constant at 805DAA48
    WORD_805D9224 = 0x805D9224,
    WORD_805D9330 = 0x805D9330,
};

// 8009D950 () -> 1 if the byte at 805D85B5 is 7, else 0. Caller: 80061DDC. Time: 5.
void Byte805D85B5Is7_8009D950(void) {
    g_charge(5);
    G_RETURN(g_read8(BYTE_805D85B5) == 7);
}

// 8009F708 (index, src, a, b) -> r3: for a signed index below 200 (a negative one is
// not refused), fills record index of the table at 80475EB4: word a at +0, the word at
// 805D8C30 at +0x14, byte b at +0x18, 1 at +0x24, 0 at +0x19, the three singles at
// src copied to +4, +8, +0xC (each read just before its write; lfs/stfs move the bits),
// then 0 at +0x1A and 0xFF at +0x21; r3 is left 0. At 200 or more nothing, and r3 keeps
// index. Callers: 80051604, 80121C88; the second sets r3 again, the first was not
// followed far enough to tell, so the function is INT and r3 held to the original.
// Time: 2 when refused, 26 otherwise.
void FillRecord80475EB4_8009F708(void) {
    int32_t index = (int32_t)G_ARG(0);
    if (index >= (int32_t)RECORD_COUNT) {  // signed, as the original: the constant's enum is unsigned
        g_charge(2);
        return;
    }
    g_charge(26);
    uint32_t src = G_ARG(1), a = G_ARG(2), b = G_ARG(3);
    uint32_t r = RECORDS_80475EB4 + (uint32_t)index * 0x28;
    uint32_t word = g_read32(WORD_805D8C30);
    g_write32(r + 0x00, a);
    g_write32(r + 0x14, word);
    g_write8(r + 0x18, (uint8_t)b);
    g_write8(r + 0x24, 1);
    g_write8(r + 0x19, 0);
    g_write32(r + 0x04, g_read32(src + 0));
    g_write32(r + 0x08, g_read32(src + 4));
    g_write32(r + 0x0C, g_read32(src + 8));
    g_write8(r + 0x1A, 0);
    g_write8(r + 0x21, 0xFF);
    G_RETURN(0);
}

// 800A1C10 (): sets the byte at 805D8C2D to 50, the floats at 805D8C28, 805D8C24 and
// 805D74EC to 1.0, and the byte at 805D8C2C to 0, in that order; r3 is left 50 (none of
// its callers reads it; INT holds it to the original anyway). Callers: 8009FB8C,
// 8009FBAC, 800A1E0C, 800A1E98. Time: 9.
void ResetGlobals805D8C24_800A1C10(void) {
    g_charge(9);
    g_write8(BYTE_805D8C2D, 0x32);
    g_write32(FLOAT_805D8C28, ONE_BITS);
    g_write32(FLOAT_805D8C24, ONE_BITS);
    g_write32(FLOAT_805D74EC, ONE_BITS);
    g_write8(BYTE_805D8C2C, 0);
    G_RETURN(0x32);
}

// 80113024 (value): stores value at 805D9224. Caller: 801315BC. Time: 2.
void SetWord805D9224_80113024(void) {
    g_charge(2);
    g_write32(WORD_805D9224, G_ARG(0));
}

// 801349B0 () -> 4. No direct caller. Time: 2.
void Return4_801349B0(void) {
    g_charge(2);
    G_RETURN(4);
}

// 80134A10 () -> 12. No direct caller. Time: 2.
void Return12_80134A10(void) {
    g_charge(2);
    G_RETURN(0xC);
}

// 80134BCC (src, unused, out) -> 1: out[0] = the word at src, out[3] (+0xC) = 0x2C.
// No direct caller. Time: 6.
void CopyWordTag2C_80134BCC(void) {
    uint32_t src = G_ARG(0), out = G_ARG(2);
    g_charge(6);
    uint32_t word = g_read32(src);
    g_write32(out + 0, word);
    g_write32(out + 0xC, 0x2C);
    G_RETURN(1);
}

// 80135024 (dst, unused, src) -> 1: the word at src is copied to dst. No direct caller.
// Time: 4.
void CopyWordReturn1_80135024(void) {
    g_charge(4);
    g_write32(G_ARG(0), g_read32(G_ARG(2)));
    G_RETURN(1);
}

// 80135B98 (unused, src, out) -> src + 0xC: out[0] = the word at src, out[3] (+0xC) =
// 9. No direct caller. Time: 6.
void CopyWordTag9_80135B98(void) {
    uint32_t src = G_ARG(1), out = G_ARG(2);
    g_charge(6);
    uint32_t word = g_read32(src);
    g_write32(out + 0, word);
    g_write32(out + 0xC, 9);
    G_RETURN(src + 0xC);
}

// 8013A6C8 (p, slot, value) -> 1 or 0: for a signed slot 0..3, stores the low byte of
// value at p + slot * 0x48 + 0x6C and returns 1; otherwise returns 0. Callers:
// 8005FFFC, 8006008C, 80060118, 80064BF4, 80064C54, 8013ED1C. Time: 4 for a negative
// slot, 6 for 4 or more, 11 when stored.
void SetSlotByte6C_8013A6C8(void) {
    int32_t slot = (int32_t)G_ARG(1);
    if (slot < 0) {
        g_charge(4);
        G_RETURN(0);
        return;
    }
    if (slot >= 4) {
        g_charge(6);
        G_RETURN(0);
        return;
    }
    g_charge(11);
    g_write8(G_ARG(0) + (uint32_t)slot * 0x48 + 0x6C, (uint8_t)G_ARG(2));
    G_RETURN(1);
}

// 8013B338 (value): stores the low byte of value, as a word, at 805D9330. Caller:
// 8013EE64. Time: 3.
void SetWord805D9330FromByte_8013B338(void) {
    g_charge(3);
    g_write32(WORD_805D9330, G_ARG(0) & 0xFF);
}
