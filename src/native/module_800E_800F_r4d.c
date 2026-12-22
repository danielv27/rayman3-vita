// Functions of 800E9000-80100000: a search for a free slot in a table of 2048 words, a
// three-float vector widened with w = 1.0, a forward to Field27CIfFlag4, and a copy
// routine.
//
// Time: each path charges what the generated code charges for its blocks
// (gen/dolrecomp/generated/chunks/), loops included (some are moved into loop_XXXXXXXX
// helpers and charged per pass as those charge); the block with a `bl` is charged
// before the call, and the callee passes its own time.
#include "guest/guest.h"
#include "native.h"

enum {
    SLOT_TABLE = 0x804D1150,
    SLOT_COUNT = 0x800,
    ONE_BITS_ADDR = 0x805DAFE0,  // the single 1.0 (.sdata2, r2-relative)
    FIELD27C_IF_FLAG4 = 0x800FFB78,
};

// 800E982C () -> the index of the first zero word of the 2048-word table at 804D1150,
// or -1 when none is zero. What the table holds is not known. Caller: 800E98B0 (the
// only direct one). Time: 11 + 7 per nonzero word before the zero one; 14346 when
// none is zero.
void FindZeroSlot804D1150_800E982C(void) {
    for (uint32_t i = 0; i < SLOT_COUNT; i++) {
        if (g_read32(SLOT_TABLE + 4 * i) == 0) {
            g_charge(11 + 7 * i);
            G_RETURN(i);
            return;
        }
    }
    g_charge(10 + 7 * SLOT_COUNT);
    G_RETURN(0xFFFFFFFFu);
}

// 800EB988 (out, v): out[0..2] = v[0..2], out[3] = 1.0, as 32-bit copies (single loaded
// and stored again), each stored before the next is read. The same effect as
// Vec4_FromVec3W1 (800782CC). Called directly from 800DDB18, 800DE700, 800E0620,
// 800E1438, 800E3E80, 800EB914. Time 9.
void Vec4FromVec3W1_800EB988(void) {
    uint32_t out = G_ARG(0), v = G_ARG(1);
    g_charge(9);
    uint32_t one = g_read32(ONE_BITS_ADDR);
    g_write32(out + 0, g_read32(v + 0));
    g_write32(out + 4, g_read32(v + 4));
    g_write32(out + 8, g_read32(v + 8));
    g_write32(out + 0xC, one);
}

// 800F46C4 (p) -> Field27CIfFlag4 (800FFB78) of the word at +0x68 of the object whose
// address is the word at p + 0xC; the callee's result is returned as it comes. What the
// two objects are is not known. Caller: 800F472C (the only direct one). Time: 6 before
// the call, 5 after. Frame 0x10: the back chain at sp - 0x10 and the return address at
// sp + 4.
void Field27CIfFlag4Of0C68_800F46C4(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp = g_gpr(1);
    g_charge(6);
    g_write32(sp - 0x10, sp);
    g_write32(sp + 4, g_lr());
    g_set_gpr(3, g_read32(g_read32(p + 0xC) + 0x68));
    g_set_gpr(1, sp - 0x10);
    g_call(FIELD27C_IF_FLAG4);
    g_set_gpr(1, sp);
    g_charge(5);
}

// 800FF600 (dst, src, n): n is a signed byte count. When n >= 4, the first n / 4 words
// are copied word by word (eight to a pass, then one at a time), dst and src moving on,
// and n keeps its remainder modulo 4. Then, when n != 0, n bytes are copied, but taken
// and stored 4 bytes apart (bytes 0, 4, 8, ... of what is left), as the original does:
// a quirk of the original, kept. Each word or byte is stored before the next is read.
// For a negative n the original treats n >> 3 as unsigned (a huge count); so does this.
// Leaves dst advanced in r3; both direct callers (800F750C, 800F7528) overwrite r3, so
// it is declared VOID.
// Time: 3; for n >= 4, w = n / 4 words: 6, then 19 per eight words, then (when there
// were whole eights) 2, then for w % 8 > 0 2 + 5 per word, then 1; then 2; for a byte
// count m > 0 left: 4, then 19 per eight, then (when there were whole eights) 2, and
// for m % 8 > 0 2 + 5 per byte + 1.
void CopyWordsThenStridedBytes_800FF600(void) {
    uint32_t dst = G_ARG(0), src = G_ARG(1);
    int32_t n = (int32_t)G_ARG(2);
    unsigned charge = 3;
    if (n >= 4) {
        uint32_t words = (uint32_t)n >> 2;
        uint32_t eights = words >> 3, rest = words;
        charge += 6;
        if (eights) {
            charge += 19 * eights + 2;
            for (uint32_t i = 0; i < eights; i++) {
                for (uint32_t k = 0; k < 8; k++)
                    g_write32(dst + 4 * k, g_read32(src + 4 * k));
                src += 0x20;
                dst += 0x20;
            }
            rest = words & 7;
        }
        if (rest) {
            charge += 2 + 5 * rest;
            for (uint32_t i = 0; i < rest; i++) {
                g_write32(dst, g_read32(src));
                src += 4;
                dst += 4;
            }
        }
        charge += 1;
        n -= (int32_t)(words << 2);
    }
    charge += 2;
    if (n != 0) {
        uint32_t count = (uint32_t)n;
        uint32_t eights = count >> 3, rest = count;
        charge += 4;
        if (eights) {
            charge += 19 * eights + 2;
            for (uint32_t i = 0; i < eights; i++) {
                for (uint32_t k = 0; k < 8; k++)
                    g_write8(dst + 4 * k, g_read8(src + 4 * k));
                src += 0x20;
                dst += 0x20;
            }
            rest = count & 7;
        }
        if (rest) {
            charge += 2 + 5 * rest + 1;
            for (uint32_t i = 0; i < rest; i++) {
                g_write8(dst, g_read8(src));
                src += 4;
                dst += 4;
            }
        }
    }
    g_charge(charge);
    g_set_gpr(3, dst);
}
