// Round 11 batch d: functions of 80077F68-800960CC that call other game functions, most
// of them functions not native yet (800031EC and 80003100, which by their arguments
// copy and fill memory, a guess from the calls here; 8007D824 and others named below by
// address), some native ones (GetWord4_8006C4CC, GetWord0_8006C4D4, GetByte805D877C,
// GetField2C_80090048, the record tests of 80085578-800856C8, the word getters of
// 80091968-8009199C, SquareSingle). Two walk trees of records linked by a first child
// at +8 and a next sibling at +0x14 (80094780, 8008E37C) and call themselves.
// What the records are is not known unless a comment says so.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them; the block with a call is charged
// before it, the callee passes its own time; `mtlr` counts 2, `mulli` 3, `lmw`/`stmw`
// 11, `fdivs` 17. Callers named are every direct `bl` site in the binary
// (tools/blocks.py --callers).
//
// Stack frames (since round 11): every function here builds its original's frame
// around its calls, on every path: the back chain at sp - size, the return address
// g_lr() at sp + 4, each register the original saves written to its slot, r1 at the
// frame during the calls, each callee-saved register holding during a call what the
// original has in it at that point, temporaries whose address goes to a callee written
// where the original writes them; at the end the saved registers are loaded back from
// their slots, as the original does, and r1 is put back. Each callee gets the argument
// registers as the original leaves them; registers the original does not set before a
// call are left as the previous callee left them. Functions whose r3 is whatever the
// last callee leaves are declared INT and leave it so.
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    FILL_80003100 = 0x80003100,       // (to, byte, size), not native
    COPY_800031EC = 0x800031EC,       // (to, from, size), not native
    CALL_8001DCF0 = 0x8001DCF0,       // float in f1 -> float in f1, not native
    SQUARE_SINGLE_800291C4 = 0x800291C4,  // SquareSingle (f1) -> f1 * f1 (native)
    GET_BYTE_805D877C_8005E9D0 = 0x8005E9D0,  // () -> the byte at 805D877C (native)
    GET_WORD4_8006C4CC = 0x8006C4CC,  // (p) -> the word at p + 4 (native)
    GET_WORD0_8006C4D4 = 0x8006C4D4,  // (p) -> the word at p (native)
    CALL_80075964 = 0x80075964,
    CALL_80077FBC = 0x80077FBC,
    CALL_80078018 = 0x80078018,
    CALL_800782F0 = 0x800782F0,
    CALL_80078AC8 = 0x80078AC8,
    CALL_80079C18 = 0x80079C18,
    CALL_8007A81C = 0x8007A81C,
    CALL_8007C4BC = 0x8007C4BC,
    CALL_8007D824 = 0x8007D824,       // (vector) -> byte, not native
    CALL_8007D8F8 = 0x8007D8F8,
    CALL_8007DA4C = 0x8007DA4C,
    SET_HALF2E_TO_99_80085634 = 0x80085634,  // native
    HALF2E_IS_7_OR_8_80085578 = 0x80085578,  // native
    HALF2E_IS_NOT_99_80085664 = 0x80085664,  // native
    FLAGS28_HAS_BIT4_800856A8 = 0x800856A8,  // native
    CALLEE_80088A40_PLUS4_800856C8 = 0x800856C8,  // native
    CALL_8008D870 = 0x8008D870,
    CALL_8008DC58 = 0x8008DC58,
    SELF_8008E37C = 0x8008E37C,
    GET_FIELD2C_80090048 = 0x80090048,  // (p) -> the word at p + 0x2C (native)
    GET_WORD08_80091968 = 0x80091968,   // native
    GET_WORD04_80091970 = 0x80091970,   // native
    WORD4_GET_WORD24_80091978 = 0x80091978,  // native
    WORD4_GET_WORD2C_8009199C = 0x8009199C,  // native
    SELF_80094780 = 0x80094780,
    CALL_800947EC = 0x800947EC,
    CALL_80095C3C = 0x80095C3C,

    ONE_805DA790 = 0x805DA790,         // the single 1.0 (.sdata2, r2 - 0x7250)
    ONE_805DA7F0 = 0x805DA7F0,         // the single 1.0 (.sdata2, r2 - 0x71F0)
    STATE_804310CC = 0x804310CC,       // a flag word followed by 0x28-byte blocks
    TABLE_80434854 = 0x80434854,       // 0xA8-byte entries
};

// lfs: a single widened to double exactly; a NaN keeps its payload (a signalling one
// stays signalling). As load_single in small_fields_r8f.c.
static double single_from_bits(uint32_t bits) {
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

static double load_single(uint32_t addr) { return single_from_bits(g_read32(addr)); }

static uint32_t float_bits(float f) {
    uint32_t bits;
    memcpy(&bits, &f, sizeof bits);
    return bits;
}

// stfs of a register that holds a double: the bits are picked out, not rounded. As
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

// The prologue's stwu and saved return address: the back chain at sp - size, g_lr() at
// sp + 4, r1 lowered to the frame. Returns the caller's sp.
static uint32_t enter_frame(uint32_t size) {
    uint32_t sp = g_gpr(1);
    g_write32(sp - size, sp);
    g_write32(sp + 4, g_lr());
    g_set_gpr(1, sp - size);
    return sp;
}

// stw rN to its slot.
static void save_reg(int n, uint32_t slot) { g_write32(slot, g_gpr(n)); }

// lwz rN from its slot, as the epilogue does.
static void load_reg(int n, uint32_t slot) { g_set_gpr(n, g_read32(slot)); }

// stmw rFIRST..r31 at slot / lmw back.
static void save_regs_from(int first, uint32_t slot) {
    for (int n = first; n <= 31; n++)
        g_write32(slot + 4 * (uint32_t)(n - first), g_gpr(n));
}
static void load_regs_from(int first, uint32_t slot) {
    for (int n = first; n <= 31; n++)
        g_set_gpr(n, g_read32(slot + 4 * (uint32_t)(n - first)));
}

// 80077F68 (p, a, b): when p is a or b (the same address), 80078018 (frame + 8, a, b)
// fills a temporary in this function's frame and 80077FBC (p, frame + 8) takes it, so
// that the result does not overwrite an input while it is computed; otherwise
// 80078018 (p, a, b) writes p directly. By the shape (an output that may alias one of
// two inputs) an operation on two matrices or vectors, a guess; 0x40 bytes of
// temporary at frame + 8. r3 is left as the last callee leaves it. Frame 0x50 bytes:
// r31 saved at +0x4C, r31 = p during the calls. Callers: 800761E4, 80076644, 80078FEC,
// 80079024, 80079250, 80079294, 80079E2C, 80079E48. Time: 7, then p == a: 2 + 3 + 1;
// p == b: 2 + 2 + 3 + 1; neither: 2 + 1; then 6.
void ThroughTemporaryIfAliased_80077F68(void) {
    uint32_t p = G_ARG(0), a = G_ARG(1), b = G_ARG(2);
    uint32_t sp = enter_frame(0x50), frame = sp - 0x50;
    save_reg(31, frame + 0x4C);
    g_set_gpr(31, p);
    g_charge(7);
    bool aliased = p == a;
    if (!aliased) {
        g_charge(2);
        aliased = p == b;
    }
    if (aliased) {
        g_charge(2);
        g_set_gpr(3, frame + 8);
        g_call(CALL_80078018);
        g_charge(3);
        g_set_gpr(3, p);
        g_set_gpr(4, frame + 8);
        g_call(CALL_80077FBC);
        g_charge(1);
    } else {
        g_charge(1);
        g_call_from(CALL_80078018, 0x80077FA4u);  // the second of the original's two calls of it
    }
    g_charge(6);
    load_reg(31, frame + 0x4C);
    g_set_gpr(1, sp);
}

// 8007A230 (args as they come) -> f1 = 1.0 / 8001DCF0 (the f1 that 800782F0 leaves):
// both callees get the registers as they come. The quotient is rounded to single
// (fdivs). Float registers left: f1 = the quotient, f0 = 1.0 (both halves); the
// others as the callees leave them. Frame 0x10 bytes, no saved register. Caller:
// 8007A208 (in 8007A1E8). Time: 4, 1, then 23 (the divide counts 17).
void ReciprocalOfCalls_8007A230(void) {
    uint32_t sp = enter_frame(0x10);
    g_charge(4);
    g_call(CALL_800782F0);
    g_charge(1);
    g_call(CALL_8001DCF0);
    g_charge(23);
    double one = load_single(ONE_805DA790);
    float q = g_single(one / g_fpr(1));
    g_set_fpr_single(0, one);
    g_set_fpr_single(1, (double)q);
    g_set_gpr(1, sp);
}

// 8007C534 (p, q) -> (signed byte) 8007C4BC (&d, q), where d = p - q, three singles
// each (p's words copied into the frame at frame + 8..0x10, then each replaced by the
// difference, rounded to single). Float registers at the call: f4, f3, f2 = p's three
// singles, f0 = the last difference (all both halves); after it, as the callee leaves
// them. Frame 0x20 bytes, no saved register. Callers: 8007C780, 8007D104 (in 8007C5F8).
// Time: 23, then 6.
void SignedByteOfDifference_8007C534(void) {
    uint32_t p = G_ARG(0), q = G_ARG(1);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    g_charge(23);
    uint32_t x = g_read32(p);
    g_write32(frame + 8, x);
    uint32_t y = g_read32(p + 4);
    double f4 = single_from_bits(x);
    g_write32(frame + 0xC, y);
    uint32_t z = g_read32(p + 8);
    double f3 = single_from_bits(y);
    g_write32(frame + 0x10, z);
    double q0 = load_single(q);
    double f2 = single_from_bits(z);
    float d0 = g_single(f4 - q0);
    g_write32(frame + 8, float_bits(d0));
    float d1 = g_single(f3 - load_single(q + 4));
    g_write32(frame + 0xC, float_bits(d1));
    float d2 = g_single(f2 - load_single(q + 8));
    g_write32(frame + 0x10, float_bits(d2));
    g_set_fpr_single(4, f4);
    g_set_fpr_single(3, f3);
    g_set_fpr_single(2, f2);
    g_set_fpr_single(0, (double)d2);
    g_set_gpr(3, frame + 8);
    g_call(CALL_8007C4BC);
    g_charge(6);
    G_RETURN((int32_t)(int8_t)g_gpr(3));
    g_set_gpr(1, sp);
}

// 8007DA2C (args as they come) -> 8007D8F8 (the same): a wrapper; r3 as the callee
// leaves it. Frame 0x10 bytes, no saved register. Caller: 8004A9C8 (in 8004A97C).
// Time: 4, then 5.
void Call8007D8F8_8007DA2C(void) {
    uint32_t sp = enter_frame(0x10);
    g_charge(4);
    g_call(CALL_8007D8F8);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 8007DE8C (a, b): when the word at b is 1, 8007DA4C (a, b); then the word at a + 4 =
// b. r3 is a, or as the callee leaves it. Frame 0x10 bytes: r31 saved at +0xC (= b
// during the call), r30 at +8 (= a). Callers: 8003B194, 8011D0D4, 8011F79C, 8011F850.
// Time: 10, [1 with the call], 8.
void SetWord4AfterCall_8007DE8C(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, b);
    save_reg(30, frame + 8);
    g_set_gpr(30, a);
    g_charge(10);
    if ((int32_t)g_read32(b) == 1) {
        g_charge(1);
        g_call(CALL_8007DA4C);
    }
    g_write32(a + 4, b);
    g_charge(8);
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 8);
    g_set_gpr(1, sp);
}

// 8007DED4 (dst, src): copies record src over dst, 0x328 bytes when bit 0x4 of the word
// at src + 0xC is set, else 0x1D4 bytes when bit 0x2 is, else 0x14C (800031EC); dst's
// pointer at +0x148 survives the copy when dst's word +0xC has bit 0x4000: it is read
// first, written back afterwards, and when src's word +0xC also has bit 0x4000 the
// 0x16C bytes at src's +0x148 are copied to it. Three sizes of one record kind by a
// flag, a guess. r3 as the last callee leaves it. Frame 0x20 bytes: r31 at +0x1C (= the
// kept pointer or 0 during the calls), r30 at +0x18 (= src), r29 at +0x14 (= dst).
// Caller: 8004ABDC (in 8004AACC). Time: 12, [1 with bit 0x4000], 3, then 4 + 1 (bit 4)
// or 2 + 4 + 1 (bit 2) or 2 + 4; then 2, [4 with a kept pointer, [4 with src's bit
// 0x4000]], 8.
void CopyRecordKeepPointer148_8007DED4(void) {
    uint32_t dst = G_ARG(0), src = G_ARG(1);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    uint32_t kept = 0;
    g_set_gpr(31, kept);
    save_reg(30, frame + 0x18);
    g_set_gpr(30, src);
    save_reg(29, frame + 0x14);
    g_set_gpr(29, dst);
    g_charge(12);
    if (g_read32(dst + 0xC) & 0x4000u) {
        g_charge(1);
        kept = g_read32(dst + 0x148);
        g_set_gpr(31, kept);
    }
    g_charge(3);
    uint32_t flags = g_read32(src + 0xC);
    uint32_t size;
    if (flags & 4u) {
        g_charge(4);
        size = 0x328;
    } else {
        g_charge(2);
        if (flags & 2u) {
            g_charge(4);
            size = 0x1D4;
        } else {
            g_charge(4);
            size = 0x14C;
        }
    }
    g_set_gpr(3, dst);
    g_set_gpr(4, src);
    g_set_gpr(5, size);
    g_call(COPY_800031EC);
    if (size != 0x14C)
        g_charge(1);  // the branch to the join
    g_charge(2);
    if (kept != 0) {
        g_charge(4);
        g_write32(dst + 0x148, kept);
        if (g_read32(src + 0xC) & 0x4000u) {
            g_charge(4);
            uint32_t from = g_read32(src + 0x148);
            g_set_gpr(3, kept);
            g_set_gpr(4, from);
            g_set_gpr(5, 0x16C);
            g_call(COPY_800031EC);
        }
    }
    g_charge(8);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    load_reg(29, frame + 0x14);
    g_set_gpr(1, sp);
}

// 8007E008 (p): the single at p + 0x18 = 8001DCF0 (1 / (1 + SquareSingle (the single
// at p + 0x14))), the sum and the quotient each rounded to single; the callee's double
// result is stored as stfs stores it (bits picked out). Float registers: before the
// second call f2 = 1.0, f0 = the sum, f1 = the quotient (all both halves); after it as
// the callee leaves them. r3 as the callees leave it (p, unless they change it). Frame
// 0x10 bytes: r31 at +0xC (= p during the calls). Callers: 8007DDF4 (in 8007DA4C),
// 801282A4 (in 80128290). Time: 7, 20 (the divide counts 17), then 7.
void SetField18FromField14_8007E008(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, p);
    g_charge(7);
    g_set_fpr_single(1, load_single(p + 0x14));
    g_call(SQUARE_SINGLE_800291C4);
    g_charge(20);
    double one = load_single(ONE_805DA7F0);
    float sum = g_single(one + g_fpr(1));
    float q = g_single(one / (double)sum);
    g_set_fpr_single(2, one);
    g_set_fpr_single(0, (double)sum);
    g_set_fpr_single(1, (double)q);
    g_call(CALL_8001DCF0);
    g_write32(p + 0x18, store_single_bits(g_fpr(1)));
    g_charge(7);
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
}

// 8007E634 (p) -> p: 80003100 (p, 0, 0x16C), clearing 0x16C bytes at p. Frame 0x10
// bytes: r31 at +0xC (= p during the call). Caller: 8007D95C (in 8007D8F8). Time: 8,
// then 7.
void Clear16CBytes_8007E634(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    g_set_gpr(4, 0);
    g_set_gpr(5, 0x16C);
    save_reg(31, frame + 0xC);
    g_set_gpr(31, p);
    g_charge(8);
    g_call(FILL_80003100);
    g_charge(7);
    G_RETURN(p);
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
}

// 800804BC (p, a, b): when bit 0x800 of the word at p + 0xC is set, 80075964 (a, b)
// (r5 as it came, b) and then the bit is cleared, the word stored twice. r3 is the word
// at p + 0xC as read again after the call (before the bit is cleared), or p when the bit is clear
// (declared INT). Frame 0x10 bytes: r31 at +0xC (= p during the call). Callers:
// 8007EE94, 8007F73C, 80087004, 800876FC, 8008789C, 80087A54, 80087E04, 80087FB4. Time:
// 8, [3 + 5 with the bit], 6.
void CallAndClearBit800_800804BC(void) {
    uint32_t p = G_ARG(0), a = G_ARG(1), b = G_ARG(2);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, p);
    g_charge(8);
    if (g_read32(p + 0xC) & 0x800u) {
        g_charge(3);
        g_set_gpr(3, a);
        g_set_gpr(4, b);
        g_call(CALL_80075964);
        g_charge(5);
        uint32_t flags = g_read32(p + 0xC);
        uint32_t cleared = flags & 0xFFFFF7FFu;
        g_write32(p + 0xC, cleared);
        g_write32(p + 0xC, cleared);
        G_RETURN(flags);
    }
    g_charge(6);
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
}

// 800861AC (p): when bit 0x4000 of the word at p + 0xC is set and the word at 804310CC
// is not 0, copies the 0x28 bytes at 804310D0 to r + 8, r being the record at p + 0x148,
// and then, for each bit of the word at 804310CC (read again each time) among 0x10000,
// 0x40, 0x1, 0x4, 0x10, in that order, sets the bit in the word at r + 4 and copies the
// 0x28 bytes at 804310CC + 0x13C, + 0x1A4, + 0x6C, + 0xD4, + 0x20C to r + 0x80, + 0xA8,
// + 0x30, + 0x58, + 0xD0 (800031EC). A set of optional blocks marked present by a bit
// each, by the look of it. r3 is p when nothing is copied, 80430000 (the high half of
// 804310CC, which each test loads) when bit 0x10 is clear, else as the last callee
// leaves it (declared INT). Frame 0x10 bytes:
// r31 at +0xC (= r during the calls). Callers: 8007EEEC, 8007F824 (in 8007E9D8). Time:
// 7, then 6 (bit clear) or 4 and 6 (word 0) or 4 + 5, then for each bit 5, + 8 for the
// first when set, + 7 for the others when set, then 6.
void CopyBlocksFrom804310CC_800861AC(void) {
    static const struct { uint32_t bit, to, from, charge; } blocks[5] = {
        {0x10000u, 0x80, 0x13C, 8}, {0x40u, 0xA8, 0x1A4, 7}, {0x1u, 0x30, 0x6C, 7},
        {0x4u, 0x58, 0xD4, 7},      {0x10u, 0xD0, 0x20C, 7},
    };
    uint32_t p = G_ARG(0);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_charge(7);
    if (g_read32(p + 0xC) & 0x4000u) {
        g_charge(4);
        g_set_gpr(4, STATE_804310CC);
        if (g_read32(STATE_804310CC) != 0) {
            g_charge(5);
            uint32_t r = g_read32(p + 0x148);
            g_set_gpr(31, r);
            g_set_gpr(3, r + 8);
            g_set_gpr(4, STATE_804310CC + 4);
            g_set_gpr(5, 0x28);
            g_call(COPY_800031EC);
            for (int i = 0; i < 5; i++) {
                g_charge(5);
                g_set_gpr(3, STATE_804310CC & 0xFFFF0000u);
                g_set_gpr(4, STATE_804310CC);
                if (g_read32(STATE_804310CC) & blocks[i].bit) {
                    g_charge(blocks[i].charge);
                    uint32_t w = g_read32(r + 4);
                    g_write32(r + 4, w | blocks[i].bit);
                    g_set_gpr(3, r + blocks[i].to);
                    g_set_gpr(4, STATE_804310CC + blocks[i].from);
                    g_set_gpr(5, 0x28);
                    g_call(COPY_800031EC);
                }
            }
        }
    }
    g_charge(6);
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
}

// 80087B90 (p) -> 80079C18 (p + 0xCC, p + 0x120): r3 as the callee leaves it. Frame
// 0x10 bytes, no saved register. Callers: 8007ED70, 8007F188 (in 8007E9D8). Time: 7,
// then 5.
void CallOnFieldsCCAnd120_80087B90(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp = enter_frame(0x10);
    g_set_gpr(4, p);
    g_set_gpr(3, p + 0xCC);
    g_set_gpr(4, p + 0x120);
    g_charge(7);
    g_call(CALL_80079C18);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 80088DB4 (n, records, c): records is an array of n records of 0x68 bytes. For each
// record i that passes Half2EIsNot99_80085664, Callee80088A40Plus4_800856C8 (c, i), has
// the halfword at +0x2E equal to 8 and fails Flags28_HasBit4_800856A8, every other
// record j that passes Half2EIsNot99, Half2EIs7Or8_80085578 and 800856C8 (c, j) gets
// 8007D824 (&d) with d = i's three singles at +0x10 less j's (rounded to single, in the
// frame at frame + 8..0x10); a nonzero byte from it clears a flag that starts at 1 and
// is never set again (so once one test hits, no later record i is marked either); when
// the flag is still set, SetHalf2ETo99_80085634 (i). All byte results are tested on
// their low 8 bits. Float registers before each call of 8007D824: f1 = i's single at
// +0x18, f0 = the last difference (both halves); after it as the callees leave them.
// r3 as the last callee leaves it (n with no call). Frame 0x40 bytes: r24-r31 saved
// at +0x20..+0x3C (stmw); during the calls r24 = n, r25 = records, r26 = c, r27 = the
// flag, r28 = j, r29 = i, r30 = record i, r31 = record j (r28 and r31 hold the caller's
// values until the first inner loop, and the last inner loop's after it). The two
// functions called from two places each (80085664, 800856C8) name their bl
// (g_call_from). Caller: 80083B18 (in 800832FC). Time per block below.
void MarkUnobstructedRecords_80088DB4(void) {
    uint32_t n = G_ARG(0), records = G_ARG(1), c = G_ARG(2);
    uint32_t sp = enter_frame(0x40), frame = sp - 0x40;
    save_regs_from(24, frame + 0x20);
    g_set_gpr(25, records);
    g_set_gpr(24, n);
    g_set_gpr(26, c);
    uint32_t flag = 1;
    g_set_gpr(27, flag);
    uint32_t ri = records;
    g_set_gpr(30, ri);
    int32_t i = 0;
    g_set_gpr(29, (uint32_t)i);
    g_charge(21);
    for (;;) {
        g_charge(2);
        if (!(i < (int32_t)n))
            break;
        g_charge(2);
        g_set_gpr(3, ri);
        g_call_from(HALF2E_IS_NOT_99_80085664, 0x80088DE4);
        g_charge(2);
        if ((g_gpr(3) & 0xFF) == 0)
            goto next_i;
        g_charge(3);
        g_set_gpr(3, c);
        g_set_gpr(4, ri);
        g_call_from(CALLEE_80088A40_PLUS4_800856C8, 0x80088DF8);
        g_charge(2);
        if ((g_gpr(3) & 0xFF) == 0)
            goto next_i;
        g_charge(3);
        if ((int32_t)(int16_t)g_read16(ri + 0x2E) != 8)
            goto next_i;
        g_charge(2);
        g_set_gpr(3, ri);
        g_call(FLAGS28_HAS_BIT4_800856A8);
        g_charge(2);
        if ((g_gpr(3) & 0xFF) != 0)
            goto next_i;
        g_charge(3);
        uint32_t rj = records;
        g_set_gpr(31, rj);
        int32_t j = 0;
        g_set_gpr(28, (uint32_t)j);
        for (;;) {
            g_charge(2);
            if (!(j < (int32_t)n))
                break;
            g_charge(2);
            if (j == i)
                goto next_j;
            g_charge(2);
            g_set_gpr(3, rj);
            g_call_from(HALF2E_IS_NOT_99_80085664, 0x80088E38);
            g_charge(2);
            if ((g_gpr(3) & 0xFF) == 0)
                goto next_j;
            g_charge(2);
            g_set_gpr(3, rj);
            g_call(HALF2E_IS_7_OR_8_80085578);
            g_charge(2);
            if ((g_gpr(3) & 0xFF) == 0)
                goto next_j;
            g_charge(3);
            g_set_gpr(3, c);
            g_set_gpr(4, rj);
            g_call_from(CALLEE_80088A40_PLUS4_800856C8, 0x80088E5C);
            g_charge(2);
            if ((g_gpr(3) & 0xFF) == 0)
                goto next_j;
            {
                g_charge(14);
                double a = load_single(ri + 0x10);
                double b = load_single(rj + 0x10);
                float d0 = g_single(a - b);
                g_write32(frame + 8, float_bits(d0));
                a = load_single(ri + 0x14);
                b = load_single(rj + 0x14);
                float d1 = g_single(a - b);
                g_write32(frame + 0xC, float_bits(d1));
                a = load_single(ri + 0x18);
                b = load_single(rj + 0x18);
                float d2 = g_single(a - b);
                g_write32(frame + 0x10, float_bits(d2));
                g_set_fpr_single(1, a);
                g_set_fpr_single(0, (double)d2);
                g_set_gpr(3, frame + 8);
                g_call(CALL_8007D824);
                g_charge(2);
                if ((g_gpr(3) & 0xFF) != 0) {
                    g_charge(1);
                    flag = 0;
                    g_set_gpr(27, flag);
                }
            }
        next_j:
            g_charge(2);
            rj += 0x68;
            g_set_gpr(31, rj);
            j++;
            g_set_gpr(28, (uint32_t)j);
        }
        g_charge(2);
        if ((flag & 0xFF) != 0) {
            g_charge(2);
            g_set_gpr(3, ri);
            g_call(SET_HALF2E_TO_99_80085634);
        }
    next_i:
        g_charge(2);
        ri += 0x68;
        g_set_gpr(30, ri);
        i++;
        g_set_gpr(29, (uint32_t)i);
    }
    g_charge(16);
    load_regs_from(24, frame + 0x20);
    g_set_gpr(1, sp);
}

// 80089E68 (a, b): 80078AC8 (b, b) and then 8007A81C (b, a + 0x48). r3 as the second
// callee leaves it. Frame 0x10 bytes: r31 at +0xC (= b during the calls), r30 at +8
// (= a). Callers: 8007EE14, 8007F5B0 (in 8007E9D8). Time: 9, 3, then 7.
void TwoCallsOnB_80089E68(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, b);
    save_reg(30, frame + 8);
    g_set_gpr(30, a);
    g_set_gpr(3, b);
    g_charge(9);
    g_call(CALL_80078AC8);
    g_charge(3);
    g_set_gpr(3, b);
    g_set_gpr(4, a + 0x48);
    g_call(CALL_8007A81C);
    g_charge(7);
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 8);
    g_set_gpr(1, sp);
}

// 8008AC1C (n, records): for each of n records of 0x68 bytes that passes
// Half2EIsNot99_80085664 and whose vector at +0x30 gets a nonzero byte from 8007D824
// (r4 as the previous callee leaves it), SetHalf2ETo99_80085634 (record). Byte results
// are tested on their low 8 bits. r3 as the last callee leaves it (n with no record).
// Frame 0x20 bytes: r31 at +0x1C (= the record during the calls), r30 at +0x18 (= its
// index), r29 at +0x14 (= n). Callers: 800806F0, 800807F8 (in 8008053C), 800834AC,
// 8008353C, 80083F40, 8008404C, 80084200 (in 800832FC). Time: 10, then per record 2
// (test) + 2 + 2 [+ 2 + 2 [+ 2]] + 2, then 2 and 8.
void MarkRecordsByTest_8008AC1C(void) {
    uint32_t n = G_ARG(0), records = G_ARG(1);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    uint32_t r = records;
    g_set_gpr(31, r);
    save_reg(30, frame + 0x18);
    int32_t i = 0;
    g_set_gpr(30, (uint32_t)i);
    save_reg(29, frame + 0x14);
    g_set_gpr(29, n);
    g_charge(10);
    for (;;) {
        g_charge(2);
        if (!(i < (int32_t)n))
            break;
        g_charge(2);
        g_set_gpr(3, r);
        g_call(HALF2E_IS_NOT_99_80085664);
        g_charge(2);
        if ((g_gpr(3) & 0xFF) != 0) {
            g_charge(2);
            g_set_gpr(3, r + 0x30);
            g_call(CALL_8007D824);
            g_charge(2);
            if ((g_gpr(3) & 0xFF) != 0) {
                g_charge(2);
                g_set_gpr(3, r);
                g_call(SET_HALF2E_TO_99_80085634);
            }
        }
        g_charge(2);
        r += 0x68;
        g_set_gpr(31, r);
        i++;
        g_set_gpr(30, (uint32_t)i);
    }
    g_charge(8);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    load_reg(29, frame + 0x14);
    g_set_gpr(1, sp);
}

// 8008DDF0 (p): when the byte at p is not 0, 80003100 (p, 0, 0xA8) clears the 0xA8
// bytes at p and then the byte at p is written 0 again. r3 is p, or as the callee
// leaves it. Frame 0x10 bytes: r31 at +0xC (= p during the call). Callers: 8008DF8C
// (in 8008DE38), 8008E100 (in 8008E0A0), 8008E34C (in 8008E2CC). Time: 8, [3 + 2 when
// cleared], 6.
void ClearA8BytesIfInUse_8008DDF0(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, p);
    g_charge(8);
    if (g_read8(p) != 0) {
        g_charge(3);
        g_set_gpr(4, 0);
        g_set_gpr(5, 0xA8);
        g_call(FILL_80003100);
        g_charge(2);
        g_write8(p, 0);
    }
    g_charge(6);
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
}

// 8008E37C (node, key, flag) -> 1 or 0: a depth-first search of a tree (first child at
// +8, next sibling at +0x14) for the node whose GetWord4_8006C4CC (node), its word at
// +4, equals key (unsigned compare); that node gets the word 8 at +0 when flag is not 0
// and 1 when it is, and flag at +4, and 1 is returned. Children are searched by calling
// itself (each with r4 = key, r5 = flag), stopping at the first that returns a nonzero
// low byte. Frame 0x20 bytes: r31 at +0x1C (= node, then the child), r30 at +0x18
// (= flag), r29 at +0x14 (= key). Callers: 8008CF54 (in 8008CE64), 8008E308 (in
// 8008E2CC), 8008E3E0 (itself), 8008E520 (in 8008E484). Time: 10, 2, then found: 3
// [+ 1 when flag] + 4; else 2, per child 2 + 4 + 2 [+ 2 found, to the end] + 1, then
// 2 + 1; then 8.
void FindNodeByWord4AndMark_8008E37C(void) {
    uint32_t node = G_ARG(0), key = G_ARG(1), flag = G_ARG(2);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    g_set_gpr(31, node);
    save_reg(30, frame + 0x18);
    g_set_gpr(30, flag);
    save_reg(29, frame + 0x14);
    g_set_gpr(29, key);
    g_charge(10);
    g_call(GET_WORD4_8006C4CC);
    g_charge(2);
    uint32_t result;
    if (g_gpr(3) == key) {
        g_charge(3);
        uint32_t mark = 1;
        if (flag != 0) {
            g_charge(1);
            mark = 8;
        }
        g_charge(4);
        g_write32(node, mark);
        result = 1;
        g_write32(node + 4, flag);
    } else {
        g_charge(2);
        uint32_t child = g_read32(node + 8);
        g_set_gpr(31, child);
        result = 0;
        for (;;) {
            g_charge(2);
            if (child == 0) {
                g_charge(1);
                break;
            }
            g_charge(4);
            g_set_gpr(3, child);
            g_set_gpr(4, key);
            g_set_gpr(5, flag);
            g_call(SELF_8008E37C);
            g_charge(2);
            if ((g_gpr(3) & 0xFF) != 0) {
                g_charge(2);
                result = 1;
                break;
            }
            g_charge(1);
            child = g_read32(child + 0x14);
            g_set_gpr(31, child);
        }
    }
    G_RETURN(result);
    g_charge(8);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    load_reg(29, frame + 0x14);
    g_set_gpr(1, sp);
}

// 8008E43C (index): entry = 80434854 + (signed halfword index) * 0xA8; 8008DC58 (entry,
// offset) when the byte at entry + 0x1E is 5, else 8008D870 (entry, offset), offset
// being index * 0xA8 (r4). r3 as the callee leaves it. Frame 0x10 bytes, no saved
// register. Caller: 80059930 (in 80059824). Time: 13 (the multiply counts 3), then 1 + 1
// (8008D870) or 1, then 5.
void DispatchTableA8Entry_8008E43C(void) {
    uint32_t sp = enter_frame(0x10);
    g_charge(13);
    uint32_t offset = (uint32_t)((int32_t)(int16_t)G_ARG(0) * 0xA8);
    uint32_t entry = TABLE_80434854 + offset;
    g_set_gpr(4, offset);
    g_set_gpr(3, entry);
    if (g_read8(entry + 0x1E) == 5) {
        g_charge(1);
        g_call(CALL_8008DC58);
    } else {
        g_charge(1);
        g_call(CALL_8008D870);
        g_charge(1);
    }
    g_charge(5);
    g_set_gpr(1, sp);
}

// 80090430 (a, node, c, d, buf, count): the halfword at count = 0; unless
// GetByte805D877C_8005E9D0 () is not 0 (low byte): GetWord4_8006C4CC (node) (result
// unused); unless GetField2C_80090048 (node) has bit 0x10000000, 800947EC (a, node, c,
// d, count, 6); then buf's words up to the (signed) halfword at count = node. Then
// k = (signed halfword) Word4_GetWord2C_8009199C (node) children are walked, from
// Word4_GetWord24_80091978 (node), the next by GetWord08_80091968: for each, with its
// GetWord04_80091970 (x) = w, unless GetField2C (w) has bit 0x10000000,
// 800947EC (a, w, c, d, count, 6); then GetWord4 (w) (result unused); and buf's words
// from the halfword at count as it was before that call up to the halfword at count now
// = w (each read again by GetWord04 (x)). 800947EC seems to add to the count, so buf
// gets, for each entry it added, the node that added it (a guess). r3 as the last
// callee leaves it. Frame 0x30 bytes: r23-r31 saved at +0xC..+0x2C (stmw); during the
// calls r23 = k, r24 = node then x, r25 = the count before, r26 = the buf pointer,
// r27 = a, r28 = c, r29 = d, r30 = buf, r31 = count (r23, r25, r26 hold the caller's
// values until set). Caller: 80090738 (in 80090658). Time per block below; the first
// fill loop is a generated loop helper that charges 3 per pass.
void CollectNodesIntoBuffer_80090430(void) {
    uint32_t a = G_ARG(0), node = G_ARG(1), c = G_ARG(2), d = G_ARG(3);
    uint32_t buf = G_ARG(4), count = G_ARG(5);
    uint32_t sp = enter_frame(0x30), frame = sp - 0x30;
    save_regs_from(23, frame + 0xC);
    g_set_gpr(31, count);
    g_set_gpr(27, a);
    g_set_gpr(24, node);
    g_set_gpr(28, c);
    g_set_gpr(29, d);
    g_set_gpr(30, buf);
    g_charge(23);
    g_write16(count, 0);
    g_call(GET_BYTE_805D877C_8005E9D0);
    g_charge(2);
    if ((g_gpr(3) & 0xFF) == 0) {
        g_charge(2);
        g_set_gpr(3, node);
        g_call(GET_WORD4_8006C4CC);
        g_charge(2);
        g_set_gpr(3, node);
        g_call(GET_FIELD2C_80090048);
        g_charge(2);
        if ((g_gpr(3) & 0x10000000u) == 0) {
            g_charge(7);
            g_set_gpr(3, a);
            g_set_gpr(4, node);
            g_set_gpr(5, c);
            g_set_gpr(6, d);
            g_set_gpr(7, count);
            g_set_gpr(8, 6);
            g_call(CALL_800947EC);
        }
        g_charge(3 + 4);
        uint32_t p = buf, m = 0;
        while ((int32_t)(int16_t)m < (int32_t)(int16_t)g_read16(count)) {
            g_charge(3);
            g_write32(p, node);
            p += 4;
            m++;
        }
        g_set_gpr(4, p);
        g_set_gpr(5, m);
        g_set_gpr(3, (uint32_t)(int32_t)(int16_t)m);
        g_charge(2);
        g_set_gpr(3, node);
        g_call(WORD4_GET_WORD2C_8009199C);
        g_charge(3);
        uint32_t k = (uint32_t)(int32_t)(int16_t)g_gpr(3);
        g_set_gpr(23, k);
        g_set_gpr(3, node);
        g_call(WORD4_GET_WORD24_80091978);
        g_charge(2);
        uint32_t x = g_gpr(3);
        g_set_gpr(24, x);
        for (;;) {
            g_charge(2);
            if (!((int32_t)(int16_t)k > 0))
                break;
            g_charge(3);
            uint32_t before = (uint32_t)(int32_t)(int16_t)g_read16(count);
            g_set_gpr(25, before);
            g_set_gpr(3, x);
            g_call(GET_WORD04_80091970);
            g_charge(1);
            g_call(GET_FIELD2C_80090048);
            g_charge(2);
            if ((g_gpr(3) & 0x10000000u) == 0) {
                g_charge(2);
                g_set_gpr(3, x);
                g_call(GET_WORD04_80091970);
                g_charge(7);
                g_set_gpr(4, g_gpr(3));
                g_set_gpr(3, a);
                g_set_gpr(5, c);
                g_set_gpr(6, d);
                g_set_gpr(7, count);
                g_set_gpr(8, 6);
                g_call(CALL_800947EC);
            }
            g_charge(2);
            g_set_gpr(3, x);
            g_call(GET_WORD04_80091970);
            g_charge(1);
            g_call(GET_WORD4_8006C4CC);
            g_charge(3);
            uint32_t q = buf + (before << 2);
            g_set_gpr(26, q);
            uint32_t m2 = before;
            for (;;) {
                g_charge(4);
                if (!((int32_t)(int16_t)m2 < (int32_t)(int16_t)g_read16(count)))
                    break;
                g_charge(2);
                g_set_gpr(3, x);
                g_call(GET_WORD04_80091970);
                g_charge(3);
                g_write32(q, g_gpr(3));
                q += 4;
                g_set_gpr(26, q);
                m2++;
                g_set_gpr(25, m2);
            }
            g_set_gpr(3, (uint32_t)(int32_t)(int16_t)m2);
            g_charge(3);
            g_set_gpr(3, x);
            k--;
            g_set_gpr(23, k);
            g_call(GET_WORD08_80091968);
            g_charge(1);
            x = g_gpr(3);
            g_set_gpr(24, x);
        }
    }
    g_charge(16);
    load_regs_from(23, frame + 0xC);
    g_set_gpr(1, sp);
}

// 80094780 (node) -> 1 or 0: 1 when GetWord0_8006C4D4 (node) has any of the bits 0x250,
// or this function returns nonzero for some child (first child at +8, next sibling at
// +0x14; stopping at the first), else 0. Frame 0x10 bytes: r31 at +0xC (= node, then
// the child). Callers: 800918BC (in 800918A0), 800947B4 (itself). Time: 6, 2, then 2
// (bits set) or 2, per child 2 + 2 + 2 [+ 2, to the end] + 1, then 2 + 1; then 6.
void SubtreeHasFlags250_80094780(void) {
    uint32_t node = G_ARG(0);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, node);
    g_charge(6);
    g_call(GET_WORD0_8006C4D4);
    g_charge(2);
    uint32_t result;
    if (g_gpr(3) & 0x250u) {
        g_charge(2);
        result = 1;
    } else {
        g_charge(2);
        uint32_t x = g_read32(node + 8);
        g_set_gpr(31, x);
        result = 0;
        for (;;) {
            g_charge(2);
            if (x == 0) {
                g_charge(1);
                break;
            }
            g_charge(2);
            g_set_gpr(3, x);
            g_call(SELF_80094780);
            g_charge(2);
            if ((int32_t)g_gpr(3) != 0) {
                g_charge(2);
                result = 1;
                break;
            }
            g_charge(1);
            x = g_read32(x + 0x14);
            g_set_gpr(31, x);
        }
    }
    G_RETURN(result);
    g_charge(6);
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
}

// 800960CC (a, b, c) -> 1 or 0: 80095C3C (a, b, c, 0, &word, &half) with a word and a
// halfword of 0 in the frame (word at frame + 0xC, halfword at frame + 8); 1 when the
// callee's result, as a signed byte, is not 0. Frame 0x10 bytes, no saved register.
// Callers: 8010102C (in 80100F48), 801012B0, 80101314, 801013A4, 80101464 (in
// 8010106C), 80104DAC, 80104DD4, 80104E24 (in 80104D1C), 80114E7C, 801151E0 (in
// 801149EC). Time: 10, then 9.
void CallWithZeroedOutputs_800960CC(void) {
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    g_set_gpr(6, 0);
    g_set_gpr(7, frame + 0xC);
    g_set_gpr(8, frame + 8);
    g_write32(frame + 0xC, 0);
    g_write16(frame + 8, 0);
    g_charge(10);
    g_call(CALL_80095C3C);
    g_charge(9);
    G_RETURN(((int8_t)g_gpr(3) != 0) ? 1 : 0);
    g_set_gpr(1, sp);
}
