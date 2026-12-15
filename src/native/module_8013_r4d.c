// Functions of 80134000-8013B000: getters and setters of single words and floats, two
// result-record setters, a walk along a linked list, and the setting of a link and a
// mode byte from flag bits.
//
// Time: each path charges what the generated code charges for its blocks
// (gen/dolrecomp/generated/chunks/), loops included (moved into loop_XXXXXXXX helpers
// and charged per pass as those charge). None of these functions calls another.
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum { FLOAT_805D92A8 = 0x805D92A8, FLOAT_805D92AC = 0x805D92AC };

// The value lfs leaves in a register for the single at addr (PowerPC ISA, Book I):
// widened exactly, NaNs keep their payload. As load_single in float_fields_r2e.c.
static double load_single(uint32_t addr) {
    uint32_t bits = g_read32(addr);
    uint32_t exponent = (bits >> 23) & 0xFF;
    if (exponent != 0xFF) {
        float f;
        memcpy(&f, &bits, sizeof f);
        return (double)f;
    }
    uint64_t wide = ((uint64_t)(bits & 0x80000000u) << 32) | 0x7FF0000000000000ull |
                    ((uint64_t)(bits & 0x007FFFFFu) << 29);
    double d;
    memcpy(&d, &wide, sizeof d);
    return d;
}

// 80134B24 (p, unused, out) -> 1 if the word at p is nonzero, else 0. Stores that word
// at out and 0x21 at out + 0xC. Like 80134BE4 and 801071D8: a value and a type code in
// a result record (what code 0x21 means is not known). No direct caller. Time 8.
void StoreWordType21_IsNonZero_80134B24(void) {
    uint32_t out = G_ARG(2);
    g_charge(8);
    uint32_t value = g_read32(G_ARG(0));
    g_write32(out, value);
    g_write32(out + 0xC, 0x21);
    G_RETURN(value != 0);
}

// 80134BE4 (p, unused, out) -> 1. Stores the word at p at out and 0x2D at out + 0xC.
// No direct caller. Time 6.
void StoreWordType2D_80134BE4(void) {
    uint32_t out = G_ARG(2);
    g_charge(6);
    g_write32(out, g_read32(G_ARG(0)));
    g_write32(out + 0xC, 0x2D);
    G_RETURN(1);
}

// 80139280 (p) -> the word at p + 8. Called directly from 8011411C, 801141B4, 80114248,
// 801142E8, 80114860, 80114CC4, 801150BC, 8012FBD0, 8012FE94, 8013820C. Time 2.
void GetField08_80139280(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0) + 8));
}

// 80139288 (p, n, out) -> a word. Starts at the node whose address is the word at p and
// follows the link at +0 of each node n times (none when n <= 0, signed); stores the
// word at +0x10 of the node reached at out and returns its word at +0xC. A singly linked
// list with two fields per node; what they hold is not known. Called directly from
// 80114888, 80114CF8, 801150E4, 8012FBEC, 8012FEB0, 80138220, 80138298.
// Time: 7 when n <= 0; otherwise 13 + 2n for n < 8, and for n >= 8, 13 + 9 per eight
// links, plus 2 + 2 per link left over when n is not a multiple of 8.
void ListNth_Field10Field0C_80139288(void) {
    int32_t n = (int32_t)G_ARG(1);
    uint32_t out = G_ARG(2);
    uint32_t node = g_read32(G_ARG(0));
    unsigned charge = 3 + 4;  // the first block and the last
    if (n > 0) {
        uint32_t eights = (uint32_t)n >> 3, rest = eights ? (uint32_t)n & 7 : (uint32_t)n;
        charge += 4;
        if (eights)
            charge += 9 * eights + 2;
        if (rest)
            charge += 2 + 2 * rest;
        for (int32_t i = 0; i < n; i++)
            node = g_read32(node);
    }
    g_charge(charge);
    g_write32(out, g_read32(node + 0x10));
    G_RETURN(g_read32(node + 0xC));
}

// 80139490 () -> f1 = the single at 805D92A8. Called from 801147E8 and 80114AA8. Time 2.
void GetFloat805D92A8_80139490(void) {
    g_charge(2);
    g_set_fpr_single(1, load_single(FLOAT_805D92A8));
}

// 80139498 () -> f1 = the single at 805D92AC. Called from 801147E0 and 80114AA0. Time 2.
void GetFloat805D92AC_80139498(void) {
    g_charge(2);
    g_set_fpr_single(1, load_single(FLOAT_805D92AC));
}

// 80139D14 (src, dst): the word at dst = the word at src. Called directly from 8013A02C,
// 8013A258. Time 3.
void CopyWordTo_80139D14(void) {
    g_charge(3);
    g_write32(G_ARG(1), g_read32(G_ARG(0)));
}

// 80139D20 (p, value): the word at p = value. Called directly from 8003C09C, 8005FFC8,
// 80060058, 80092768, 8013A048, 8013A274. Time 2.
void StoreWord_80139D20(void) {
    g_charge(2);
    g_write32(G_ARG(0), G_ARG(1));
}

// 80139D54 (p, q): stores q at p + 0x68, the byte 0 at p + 0x6E and 2 at p + 0x6D, then
// a mode byte at p + 0x6C, chosen by the first test that holds:
//   q == 0: 2 (time 9);
//   word at p + 0x70 has bit 0x40: 8 (13); 0x20: 1 (15); 0x80: 0 (16); 0x100: 5 (19);
//   word at q + 0x14 has bit 0x8: 3 (22); 0x200: 3 (24);
//   otherwise 2 (23).
// What p and q are (an object and something it is linked to) and what the modes mean
// is not known. Called directly from 8005FFEC, 8006007C, 80092784, 800A00E0, 8013A03C,
// 8013A268.
void SetLink68AndMode6C_80139D54(void) {
    uint32_t p = G_ARG(0), q = G_ARG(1);
    g_write32(p + 0x68, q);
    g_write8(p + 0x6E, 0);
    g_write8(p + 0x6D, 2);
    uint8_t mode;
    unsigned charge;
    if (q == 0) {
        mode = 2, charge = 9;
    } else {
        uint32_t flags = g_read32(p + 0x70);
        if (flags & 0x40) {
            mode = 8, charge = 13;
        } else if (flags & 0x20) {
            mode = 1, charge = 15;
        } else if (flags & 0x80) {
            mode = 0, charge = 16;
        } else if (flags & 0x100) {
            mode = 5, charge = 19;
        } else {
            uint32_t other = g_read32(q + 0x14);
            if (other & 0x8)
                mode = 3, charge = 22;
            else if (other & 0x200)
                mode = 3, charge = 24;
            else
                mode = 2, charge = 23;
        }
    }
    g_charge(charge);
    g_write8(p + 0x6C, mode);
}

// 8013A060 (p): sets bit 0 of the halfword at p + 0x5A (read, or, written back). Called
// directly from 80094094, 8011FF98. Time 4.
void SetHalf5ABit0_8013A060(void) {
    g_charge(4);
    uint32_t p = G_ARG(0);
    g_write16(p + 0x5A, (uint16_t)(g_read16(p + 0x5A) | 1));
}
