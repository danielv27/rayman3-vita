// Functions of 80131C80-8017929C that clear or set globals and the fields of a record,
// a few of them with float constants, and a scan of a table of 1,024 words. None calls
// another function except 80179220. What the globals and records are is not known
// unless a comment says so; the names say what is written.
//
// Callers named are all the direct `bl` sites in the binary (tools/blocks.py
// --callers). Time: each block as the generated code charges it (tools/blocks.py).
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    WORD_805D9270 = 0x805D9270,   // .sbss, r13 - 0x5D10
    WORD_805D92B4 = 0x805D92B4,   // .sbss, r13 - 0x5CCC
    WORD_805D92B8 = 0x805D92B8,   // .sbss, r13 - 0x5CC8
    WORD_805D9464 = 0x805D9464,   // .sbss, r13 - 0x5B1C
    WORD_805D946C = 0x805D946C,   // .sbss, r13 - 0x5B14
    WORD_805D9558 = 0x805D9558,   // .sbss, r13 - 0x5A28
    RECORDS_80502578 = 0x80502578,  // records of 0x554 bytes (.bss)
    RECORDS_805D258C = 0x805D258C,  // 20 records of 0x1C bytes (.bss)
    TABLE_8050A040 = 0x8050A040,    // 1,024 words (.bss)
    TABLE_8050C040 = 0x8050C040,    // 1,024 words beside them (.bss)
    MARK_C0DE0005 = 0xC0DE0005u,    // what 8013B58C stores in a freed entry
    ONE_805DB69C = 0x805DB69C,      // the single 1.0 (.sdata2, r2 - 0x6344)
    TEN_805DB6F0 = 0x805DB6F0,      // the single 10.0 (.sdata2, r2 - 0x62F0)
    ZERO_805DB798 = 0x805DB798,     // the single 0.0 (.sdata2, r2 - 0x6248)
    ZERO_805DB87C = 0x805DB87C,     // the single 0.0 (.sdata2, r2 - 0x6164)
    QUARTER_805DB868 = 0x805DB868,  // the single 0.25 (.sdata2, r2 - 0x6178)
    BIG_805DB8B8 = 0x805DB8B8,      // the single 100000.0 (.sdata2, r2 - 0x6128)
    TEN_805DBDC8 = 0x805DBDC8,      // the single 10.0 (.sdata2, r2 - 0x5C18)
    ZERO_805DBDCC = 0x805DBDCC,     // the single 0.0 (.sdata2, r2 - 0x5C14)
    TRANSFORM_INIT_80075648 = 0x80075648,  // native: Transform_Init_80075648 (p)
};

// lfs: a single widened to double exactly; a NaN keeps its payload. As load_single in
// float_fields_r2e.c.
static double load_single(uint32_t addr) {
    uint32_t bits = g_read32(addr);
    if (((bits >> 23) & 0xFF) != 0xFF) {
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

// stfs of a register that may hold a double: picks bits, does not round. As
// store_single_bits in float_matrix_vector.c.
static uint32_t store_single_bits(double value) {
    uint64_t bits;
    memcpy(&bits, &value, sizeof bits);
    uint32_t exponent = (uint32_t)(bits >> 52) & 0x7FF;
    uint32_t picked = (uint32_t)((bits >> 32) & 0xC0000000u) | (uint32_t)((bits >> 29) & 0x3FFFFFFFu);
    if (exponent > 896 || (bits & 0x7FFFFFFFFFFFFFFFull) == 0 || exponent < 874)
        return picked;
    uint32_t significand = 0x80000000u | (uint32_t)((bits & 0x000FFFFFFFFFFFFFull) >> 21);
    return (significand >> (905 - exponent)) | (uint32_t)((bits >> 32) & 0x80000000u);
}

// 80131C80: the word at 805D9270 = 0. r3 is left as it came. Callers: 8003B77C,
// 8003BA58, 8003C1E0. Time: 3.
void ClearWord805D9270_80131C80(void) {
    g_charge(3);
    g_write32(WORD_805D9270, 0);
}

// 80131C8C (index, count, value) -> 0: sets up record number index of the records of
// 0x554 bytes at 80502578 (index * 0x554 wraps at 32 bits as mulli does). In this order:
// the word at +0x504 = 0; the word at +0x508 = count, at most 40 (an unsigned compare:
// a count above 40 is stored as 40); the word at +0 = value; the single at +0x51C = 1.0
// and at +0x520 = 10.0 (the bits of the constants at 805DB69C and 805DB6F0); the word at
// +0x518 = 0; the byte at +0x550 = 1; the words at +0x524, +0x544, +0x548, +0x528 and
// +0x540 = 0. Returns 0 (r3 is set to 0). Float registers: f1 = 1.0 and f0 = 10.0 (as
// lfs leaves them), nothing else changed. Caller: 80131D38 (in 80131CF0, the only
// one). What the record holds (a counter of up to 40, two speeds?) is not known.
// Time: 10 + 16, and 1 more when count is above 40.
void InitRecord554_80131C8C(void) {
    uint32_t index = G_ARG(0), count = G_ARG(1), value = G_ARG(2);
    g_charge(10);
    uint32_t r = RECORDS_80502578 + index * 0x554u;
    g_write32(r + 0x504, 0);
    if (count > 0x28) {
        g_charge(1);
        count = 0x28;
    }
    g_charge(16);
    g_write32(r + 0x508, count);
    double one = load_single(ONE_805DB69C);
    g_write32(r + 0x0, value);
    double ten = load_single(TEN_805DB6F0);
    g_write32(r + 0x51C, g_read32(ONE_805DB69C));
    g_write32(r + 0x520, g_read32(TEN_805DB6F0));
    g_write32(r + 0x518, 0);
    g_write8(r + 0x550, 1);
    g_write32(r + 0x524, 0);
    g_write32(r + 0x544, 0);
    g_write32(r + 0x548, 0);
    g_write32(r + 0x528, 0);
    g_write32(r + 0x540, 0);
    g_set_fpr_single(1, one);
    g_set_fpr_single(0, ten);
    G_RETURN(0);
}

// 801395CC (value): the word at 805D92B8 = value, then the word at 805D92B4 = 0. r3 is
// left as it came. Callers: 800359F8, 80035AC8, 80035AE4, 8003BC88. Time: 4.
void SetWord805D92B8_801395CC(void) {
    g_charge(4);
    g_write32(WORD_805D92B8, G_ARG(0));
    g_write32(WORD_805D92B4, 0);
}

// 80139EFC (p, which): clears bits of the byte at p + 0x6F by which (compared signed):
// 0 clears 0x16, 1 clears 0x10, 2 clears 0x06; below 0 or above 2 nothing. For any
// which but 0 it first compares the singles at p + 0x7C and p + 0x80 with 0.0 (read
// from 805DB798; a NaN is not equal) and returns at once when both are 0.0 (the second
// is read only when the first is 0.0). That the two singles go with the bits is what
// the code shows; what the singles and the bits mean is not known. r3 is left as it
// came. Float registers, for which not 0 only: f1 = 0.0, f0 = the single at p + 0x7C,
// or at p + 0x80 when the first is 0.0; nothing else changed. Callers: 8012E024,
// 8012E0C4 (both in 8012DF60).
// Time: which 0: 12. Otherwise 9 when both singles are 0.0; else 6 when the first is
// not 0.0 or 9 when only the second is not, and then which 1: + 6; 2: + 10; 3 and
// above: + 5; below 0: + 6.
void ClearByte6FBits_80139EFC(void) {
    uint32_t p = G_ARG(0);
    int32_t which = (int32_t)G_ARG(1);
    g_charge(2);
    if (which != 0) {
        g_charge(4);
        double zero = load_single(ZERO_805DB798);
        double first = load_single(p + 0x7C);
        g_set_fpr_single(1, zero);
        g_set_fpr_single(0, first);
        if (zero == first) {
            g_charge(3);
            double second = load_single(p + 0x80);
            g_set_fpr_single(0, second);
            if (zero == second)
                return;
        }
    }
    g_charge(2);
    if (which == 1) {
        g_charge(4);
        g_write8(p + 0x6F, (uint8_t)(g_read8(p + 0x6F) & 0xEF));
        return;
    }
    g_charge(1);
    if (which >= 1) {
        g_charge(2);
        if (which >= 3)
            return;
        g_charge(1 + 4);
        g_write8(p + 0x6F, (uint8_t)(g_read8(p + 0x6F) & 0xF9));
        return;
    }
    g_charge(2);
    if (which >= 0) {
        g_charge(5);
        g_write8(p + 0x6F, (uint8_t)(g_read8(p + 0x6F) & 0xE9));
        return;
    }
    g_charge(1);
}

// 8013B58C (id) -> 0: for every one of the 1,024 words at 8050A040 that equals the low
// byte of id (as a whole word), that word = C0DE0005 and the word at the same place in
// the table at 8050C040 = 0, entry by entry in order. Returns 0 (r3 is set to 0). What
// the tables hold (owners of slots, freed with a marker?) is a guess. Caller: 8013B360
// (in 8013B344, the only one).
// Time: 12, then 35 for each of the 128 passes of eight entries, 2 for each match, and
// 1 at the end: 4,493 + 2 per match.
void FreeSlotsOwnedBy_8013B58C(void) {
    uint32_t id = G_ARG(0) & 0xFF;
    g_charge(12);
    for (uint32_t i = 0; i < 1024; i++) {
        g_charge((i & 7) == 0 ? 3 : 4);
        if (g_read32(TABLE_8050A040 + 4 * i) == id) {
            g_charge(2);
            g_write32(TABLE_8050A040 + 4 * i, MARK_C0DE0005);
            g_write32(TABLE_8050C040 + 4 * i, 0);
        }
        if ((i & 7) == 7)
            g_charge(4);
    }
    g_charge(1);
    G_RETURN(0);
}

// 8013DCF0 (p; f2): the single at p + 0x60 = 0.25 (the bits at 805DB868); the single at
// p + 0x64 = f2 (stored as stfs does), or 100000.0 (the bits at 805DB8B8) when f2 is
// 0.0 (compared with the 0.0 at 805DB87C; a NaN is not equal). r3 is left as it came.
// Float registers: f1 = 0.25, f0 = 0.0, or 100000.0 when f2 is 0.0; f2 unchanged.
// Caller: 8003EAFC (in 8003EAA8, the only one). Time: 8 when f2 is 0.0, else 7.
void SetFloats60And64_8013DCF0(void) {
    uint32_t p = G_ARG(0);
    g_charge(5);
    double zero = load_single(ZERO_805DB87C);
    double quarter = load_single(QUARTER_805DB868);
    double f2 = g_fpr(2);
    g_write32(p + 0x60, g_read32(QUARTER_805DB868));
    g_set_fpr_single(1, quarter);
    if (zero == f2) {
        g_charge(3);
        double big = load_single(BIG_805DB8B8);
        g_write32(p + 0x64, g_read32(BIG_805DB8B8));
        g_set_fpr_single(0, big);
        return;
    }
    g_charge(2);
    g_write32(p + 0x64, store_single_bits(f2));
    g_set_fpr_single(0, zero);
}

// 8015CD68: the word at 805D9464 = 0. r3 is left as it came. Caller: 800C80A8 (in
// 800C8038, the only one). Time: 3.
void ClearWord805D9464_8015CD68(void) {
    g_charge(3);
    g_write32(WORD_805D9464, 0);
}

// 8015DF00: the word at 805D946C = 0. r3 is left as it came. Caller: 800C80AC (in
// 800C8038, the only one). Time: 3.
void ClearWord805D946C_8015DF00(void) {
    g_charge(3);
    g_write32(WORD_805D946C, 0);
}

// 8016A6EC -> 805D258C: the word at 805D9558 = 0, then the halfword at + 0x18 of each of
// the 20 records of 0x1C bytes at 805D258C = 0, first to last. The original leaves the
// table's address 805D258C in r3, and so does this. What the records are is not known.
// Caller: 80154A70 (in 801549F0, the only one). Time: 25.
void ClearRecords805D258C_8016A6EC(void) {
    g_charge(25);
    g_write32(WORD_805D9558, 0);
    for (uint32_t i = 0; i < 20; i++)
        g_write16(RECORDS_805D258C + 0x18 + 0x1C * i, 0);
    G_RETURN(RECORDS_805D258C);
}

// 80179220 (p) -> p: clears a record. In this order: the words at p + 0, + 4, + 0x68,
// + 0x78, + 0x108, + 0x10C, + 0x114 and + 0x104 = 0; the single at p + 0x7C = 10.0 (the
// bits at 805DBDC8); then Transform_Init_80075648 (p + 0x84) sets up the transform
// there (a flag, a 4x4 matrix, four floats; see its comment); then the words at
// p + 0xD8 and + 0xDC = 0 and the singles at p + 0xE8, + 0xE4 and + 0xE0 = 0.0 (the bits
// at 805DBDCC). Returns p. Float registers: f0 = 10.0 for the call (as the original
// has it), 0.0 at the end; the others as the callee leaves them. Caller: 8017B768 (in
// 8017B720, the only one). What the record is is not known. Time: 18 before the call,
// 14 after.
// Frame 0x10 bytes (since round 12): r31 saved at +0xC and = p during the call.
void InitRecordWithTransform_80179220(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp = g_gpr(1), frame = sp - 0x10, saved31 = g_gpr(31);
    g_charge(18);
    g_write32(frame, sp);
    g_write32(sp + 4, g_lr());
    g_write32(frame + 0xC, saved31);
    g_set_gpr(31, p);
    g_set_gpr(1, frame);
    double ten = load_single(TEN_805DBDC8);
    g_write32(p + 0x0, 0);
    g_write32(p + 0x4, 0);
    g_write32(p + 0x68, 0);
    g_write32(p + 0x78, 0);
    g_write32(p + 0x108, 0);
    g_write32(p + 0x10C, 0);
    g_write32(p + 0x114, 0);
    g_write32(p + 0x104, 0);
    g_write32(p + 0x7C, g_read32(TEN_805DBDC8));
    g_set_fpr_single(0, ten);
    g_set_gpr(3, p + 0x84);
    g_call(TRANSFORM_INIT_80075648);
    g_set_gpr(31, saved31);
    g_set_gpr(1, sp);
    g_charge(14);
    double zero = load_single(ZERO_805DBDCC);
    uint32_t zero_bits = g_read32(ZERO_805DBDCC);
    g_write32(p + 0xD8, 0);
    g_write32(p + 0xDC, 0);
    g_write32(p + 0xE8, zero_bits);
    g_write32(p + 0xE4, zero_bits);
    g_write32(p + 0xE0, zero_bits);
    g_set_fpr_single(0, zero);
    G_RETURN(p);
}
