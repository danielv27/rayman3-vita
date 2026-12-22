// Functions with float instructions: clears that store a 0.0 or 4.0 constant read from
// .sdata2 (lfs then stfs: the 32 bits are copied), one of them with a pass of calls,
// the reset of a pair of key slots and the globals beside them, and the removal of a
// vector's component along a direction (v - (v . n) n). What the records and globals
// are is not known unless a comment says so.
//
// Since round 7 a native function leaves every float register its original touches as
// the original leaves it (docs/NATIVE.md, "Scratch registers"): each comment says which
// and with what. A register filled by lfs is set with the single widened exactly
// (load_single); one holding a single-precision result with that result.
//
// Callers named are every direct `bl` site in the binary (tools/blocks.py --callers).
// Time: each block as the generated code charges it (`mtctr` counts 2).
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    CLEAR_FIELDS_80073BD8 = 0x80073BD8,  // native: ClearFields0CTo1C_80073BD8 (p)
    TABLE_8042F620 = 0x8042F620,         // records of 0xFC bytes (.bss)
    COUNT_80430900 = 0x80430900,         // 8042F620 + 0x12E0: how many 52-byte entries
    ENTRIES_80430904 = 0x80430904,       // 8042F620 + 0x12E4: the address of those entries
    ZERO_805DA750 = 0x805DA750,          // the single 0.0 (.sdata2, r2 - 0x7290)
    RECORDS_804A89BC = 0x804A89BC,       // 40 records of 0x24 bytes (.bss)
    ZERO_805DABB8 = 0x805DABB8,          // the single 0.0 (.sdata2, r2 - 0x6E28)
    FOUR_805DAC60 = 0x805DAC60,          // the single 4.0 (.sdata2, r2 - 0x6D80)
    WORD_805D90A4 = 0x805D90A4,          // .sbss, r13 - 0x5EDC
    FLOAT_805D90A8 = 0x805D90A8,         // .sbss, r13 - 0x5ED8
    WORD_805D90AC = 0x805D90AC,          // .sbss, r13 - 0x5ED4
    WORD_805D90B0 = 0x805D90B0,          // .sbss, r13 - 0x5ED0
    PAIR_805D76A0 = 0x805D76A0,          // two words (.sdata, as key_table_r2c.c)
    WORD_805D7664 = 0x805D7664,          // .sdata, r13 - 0x791C
    WORD_805D7668 = 0x805D7668,          // .sdata, r13 - 0x7918
    FLOATS_805D766C = 0x805D766C,        // .sdata: four pairs of singles, indexed like
    FLOATS_805D7674 = 0x805D7674,        //   805D76A0 (by the word at p + 0x58)
    FLOATS_805D767C = 0x805D767C,
    FLOATS_805D7684 = 0x805D7684,
    FLOAT_805D9120 = 0x805D9120,         // .sbss, r13 - 0x5E60
    WORD_805D9124 = 0x805D9124,          // .sbss, r13 - 0x5E5C
    FLOAT_804D3384 = 0x804D3384,         // (.bss) copied to 804D3394
    FLOAT_804D3394 = 0x804D3394,
    ZERO_805DAFF0 = 0x805DAFF0,          // the single 0.0 (.sdata2, r2 - 0x69F0)
    ZERO_805DB4A8 = 0x805DB4A8,          // the single 0.0 (.sdata2, r2 - 0x6538)
};

// lfs: these 32 bits as the register holds them, the single widened to double exactly;
// a NaN keeps its payload (a signalling one stays signalling). As load_single in
// small_fields_r8f.c, from the bits.
static double widen_single(uint32_t bits) {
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

static float bits_to_float(uint32_t bits) {
    float f;
    memcpy(&f, &bits, sizeof f);
    return f;
}

static uint32_t float_to_bits(float f) {
    uint32_t bits;
    memcpy(&bits, &f, sizeof bits);
    return bits;
}

// 80073BFC (): for each of the entries of 52 bytes whose address is the word at
// 80430904 (read again for each store), as many as the word at 80430900 says (read
// again before each, unsigned): the word at +0x28 = -2 and the single at +0x2C = 0.0
// (the bits of the constant at 805DA750). Then ClearFields0CTo1C on +0xE0 of each of
// the 18 records of 0xFC bytes at 8042F620 (8042F700, 8042F7FC, ...). r3 is left as the
// last call leaves it; of the callers, 8003C448 (in 8003C160) calls 80056CF4 next, and
// 80073CC0 (in 80073C94) ends with it in r3, as the native leaves it too. Float
// registers: f0 = the constant (lfs), set before the calls; the callee loads the same
// constant into f0 itself. Time: 12; 3 for each test and 8 for each entry; 3; 2
// before and 4 after each of the 18 calls; 7.
// Frame 0x10 bytes (since round 12): r31 saved at +0xC, r30 at +8; during call k,
// r30 = k and r31 = the record's address (8042F620 + k * 0xFC).
void ResetEntriesAndRecords_80073BFC(void) {
    uint32_t sp = g_gpr(1), frame = sp - 0x10;
    uint32_t saved31 = g_gpr(31), saved30 = g_gpr(30);
    g_charge(12);
    g_write32(frame, sp);
    g_write32(sp + 4, g_lr());
    g_write32(frame + 0xC, saved31);
    g_write32(frame + 8, saved30);
    uint32_t zero = g_read32(ZERO_805DA750);
    g_set_fpr_single(0, widen_single(zero));
    for (uint32_t i = 0;; i++) {
        g_charge(3);
        if (!(i < g_read32(COUNT_80430900)))
            break;
        g_charge(8);
        g_write32(g_read32(ENTRIES_80430904) + i * 0x34 + 0x28, 0xFFFFFFFEu);
        g_write32(g_read32(ENTRIES_80430904) + i * 0x34 + 0x2C, zero);
    }
    g_charge(3);
    g_set_gpr(1, frame);
    for (uint32_t k = 0; k < 18; k++) {
        g_charge(2);
        g_set_gpr(30, k);
        g_set_gpr(31, TABLE_8042F620 + k * 0xFC);
        g_set_gpr(3, TABLE_8042F620 + 0xE0 + k * 0xFC);
        g_call(CLEAR_FIELDS_80073BD8);
        g_charge(4);
    }
    g_set_gpr(31, saved31);
    g_set_gpr(30, saved30);
    g_set_gpr(1, sp);
    g_charge(7);
}

// 800C897C () -> r3: in each of the 40 records of 0x24 bytes at 804A89BC, the word at
// +0x1C = 0 and the single at +0x18 = 0.0 (the bits of the constant at 805DABB8, read
// once), in that order, eight records to a pass. r3 is left just past the last record
// (804A8F5C, where the records 800C89E0 clears begin): INT, as the original leaves it;
// the caller, 800C8088 in 800C8038, calls 800C89E0 next, which sets r3 first. Float
// registers: f0 = the constant (lfs). Time: 7, 18 for each of 5 passes, 1.
void ClearRecords804A89BC_800C897C(void) {
    g_charge(7);
    uint32_t zero = g_read32(ZERO_805DABB8);
    g_set_fpr_single(0, widen_single(zero));
    uint32_t r = RECORDS_804A89BC;
    for (int pass = 0; pass < 5; pass++) {
        g_charge(18);
        for (int k = 0; k < 8; k++, r += 0x24) {
            g_write32(r + 0x1C, 0);
            g_write32(r + 0x18, zero);
        }
    }
    g_charge(1);
    G_RETURN(r);
}

// 800D47E8 (): the words at 805D90B0 and 805D90AC = 0, the single at 805D90A8 = 4.0 (the
// bits of the constant at 805DAC60), the word at 805D90A4 = 0, in that order. Callers:
// 800C80A0 (in 800C8038), 800D3B20 (in 800D1538). Float registers: f0 = the constant
// (lfs). Time: 7.
void ResetGlobals805D90A4_800D47E8(void) {
    g_charge(7);
    uint32_t four = g_read32(FOUR_805DAC60);
    g_set_fpr_single(0, widen_single(four));
    g_write32(WORD_805D90B0, 0);
    g_write32(WORD_805D90AC, 0);
    g_write32(FLOAT_805D90A8, four);
    g_write32(WORD_805D90A4, 0);
}

// 800E5998 (p): with i = the word at p + 0x58 (read again before each indexed store
// after the first; 4 * i wraps): word i of the pair at 805D76A0 = 0; the word at
// 805D7664 = 1 and at 805D7668 = 0; the single at 805D9120 = 0.0 (the constant at
// 805DAFF0) and the word at 805D9124 = 0; the single at 804D3384 copied to 804D3394;
// then single i of each of 805D766C, 805D7674, 805D767C and 805D7684 = 0.0. In that
// order. r3 is left p. No direct caller: it is reached through a pointer. Pairs of
// values for two slots (two players or two cameras?) are a guess. Float registers:
// f1 = the 0.0 constant, f0 = the single at 804D3384 (both lfs). Time: 33.
void ResetPairSlot_800E5998(void) {
    uint32_t p = G_ARG(0);
    g_charge(33);
    uint32_t i = g_read32(p + 0x58);
    g_write32(PAIR_805D76A0 + (i << 2), 0);
    uint32_t zero = g_read32(ZERO_805DAFF0);
    g_write32(WORD_805D7664, 1);
    g_write32(WORD_805D7668, 0);
    uint32_t copied = g_read32(FLOAT_804D3384);
    g_write32(FLOAT_805D9120, zero);
    g_write32(WORD_805D9124, 0);
    g_write32(FLOAT_804D3394, copied);
    g_write32(FLOATS_805D766C + (g_read32(p + 0x58) << 2), zero);
    g_write32(FLOATS_805D7674 + (g_read32(p + 0x58) << 2), zero);
    g_write32(FLOATS_805D767C + (g_read32(p + 0x58) << 2), zero);
    g_write32(FLOATS_805D7684 + (g_read32(p + 0x58) << 2), zero);
    g_set_fpr_single(1, widen_single(zero));
    g_set_fpr_single(0, widen_single(copied));
}

// 800FFBE8 (out, v, n): d = v . n (v.y * n.y rounded, then v.x * n.x and v.z * n.z added
// with fused multiply-adds). When d equals the 0.0 at 805DB4A8 (either sign; a NaN does
// not), v is copied to out word by word. Otherwise out = v - d * n, each product
// rounded, and v.y and v.z read again from v just before their differences (after out.x
// and out.y are written; out may be v). v and n are three singles each. n of length 1
// makes this the part of v across n, a guess from the shape. r3 is left out. Callers:
// 800F1120, 800F1160 (in 800F10AC), 800F31F8 (in 800F3194). Float registers: f3 = n.y,
// f4 = n.z, f5 = n.x, f6 = v.x (lfs, the first reads); when d is 0.0, f0 = d, f1 =
// v.z, f2 = the 0.0 constant; otherwise f0 = out.z, f1 = v.z and f2 = v.y as read again.
// Time: 12, then 7 when d is 0.0, 12 otherwise.
void RemoveAlong_800FFBE8(void) {
    uint32_t out = G_ARG(0), v = G_ARG(1), n = G_ARG(2);
    g_charge(12);
    uint32_t vy_bits = g_read32(v + 4);
    uint32_t ny_bits = g_read32(n + 4);
    uint32_t vx_bits = g_read32(v + 0);
    uint32_t nx_bits = g_read32(n + 0);
    uint32_t vz_bits = g_read32(v + 8);
    uint32_t nz_bits = g_read32(n + 8);
    uint32_t zero_bits = g_read32(ZERO_805DB4A8);
    float vy = bits_to_float(vy_bits), ny = bits_to_float(ny_bits);
    float vx = bits_to_float(vx_bits), nx = bits_to_float(nx_bits);
    float vz = bits_to_float(vz_bits), nz = bits_to_float(nz_bits);
    float d = g_single((double)vy * ny);
    d = g_fmadds(vx, nx, d);
    d = g_fmadds(vz, nz, d);
    g_set_fpr_single(3, widen_single(ny_bits));
    g_set_fpr_single(4, widen_single(nz_bits));
    g_set_fpr_single(5, widen_single(nx_bits));
    g_set_fpr_single(6, widen_single(vx_bits));
    if (widen_single(zero_bits) == (double)d) {
        g_charge(7);
        g_write32(out + 0, g_read32(v + 0));
        g_write32(out + 4, g_read32(v + 4));
        g_write32(out + 8, g_read32(v + 8));
        g_set_fpr_single(0, (double)d);
        g_set_fpr_single(1, widen_single(vz_bits));
        g_set_fpr_single(2, widen_single(zero_bits));
        return;
    }
    g_charge(12);
    float px = g_single((double)d * nx);
    float py = g_single((double)d * ny);
    float pz = g_single((double)d * nz);
    float rx = g_single((double)vx - px);
    g_write32(out + 0, float_to_bits(rx));
    uint32_t vy2_bits = g_read32(v + 4);
    float ry = g_single((double)bits_to_float(vy2_bits) - py);
    g_write32(out + 4, float_to_bits(ry));
    uint32_t vz2_bits = g_read32(v + 8);
    float rz = g_single((double)bits_to_float(vz2_bits) - pz);
    g_write32(out + 8, float_to_bits(rz));
    g_set_fpr_single(0, (double)rz);
    g_set_fpr_single(1, widen_single(vz2_bits));
    g_set_fpr_single(2, widen_single(vy2_bits));
}
