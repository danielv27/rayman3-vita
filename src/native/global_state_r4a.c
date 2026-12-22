// Small functions of 80035800-80041000: tests and reads of the large structure at
// 803E7C0C (global_reads.c, global_reads_r2a.c), two r13 globals, a one-word read, a
// wrapper, and a list walk that hands a colour to SetWord805D9350_8013D174.
//
// What the structure at 803E7C0C is, and what the byte at its start counts or names,
// is not established; the values tested (2, 6, 8) look like states of a mode, a guess.
//
// Time: each path's blocks as the generated code charges them
// (gen/dolrecomp/generated/chunks/). For the functions that call others, the block with
// the `bl` is charged before the call and the callee passes its own time.
#include <math.h>
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    BIG_STRUCT = 0x803E7C0C,
    COUNT_805D85F8 = 0x805D85F8,  // r13 - 0x6988: PointerTriple_Append's count
    GET_HALF_08 = 0x80152D94,
    COPY_FOUR_WORDS_FC = 0x80152DA4,
    GET_S16_805D8410 = 0x8000FAB8,
    SET_WORD_805D9350 = 0x8013D174,
    KIND2_CHECK_AGAINST_ID = 0x8003D674,
};

// 800358EC: () -> 1 if the byte at 803E7C0C is 2, else 0. Time: 7 when it is, 5
// otherwise.
void BigStructByte0_Is2_800358EC(void) {
    bool is2 = g_read8(BIG_STRUCT) == 2;
    g_charge(is2 ? 7 : 5);
    G_RETURN(is2);
}

// 80035908: () -> 1 if the byte at 803E7C0C is 2, 6 or 8, else 0. The tests run in that
// order. Time: 7 for 2, 9 for 6, 11 for 8, 9 for anything else.
void BigStructByte0_Is2Or6Or8_80035908(void) {
    uint8_t b = g_read8(BIG_STRUCT);
    unsigned charge;
    bool yes = true;
    if (b == 2)
        charge = 7;
    else if (b == 6)
        charge = 9;
    else if (b == 8)
        charge = 11;
    else {
        charge = 9;
        yes = false;
    }
    g_charge(charge);
    G_RETURN(yes);
}

// The bits of fctiwz: a double to a 32-bit integer, rounded toward zero, saturating
// (NaN and values below -2^31 give 0x80000000, values of 2^31 and above 0x7FFFFFFF).
static uint32_t fctiwz_bits(double x) {
    if (x != x)
        return 0x80000000u;
    if (x >= 2147483648.0)
        return 0x7FFFFFFFu;
    if (x <= -2147483649.0)
        return 0x80000000u;
    return (uint32_t)(int32_t)x;
}

// The high word of the double fctiwz leaves (stored by stfd): 0xFFF80000, and bit 0 set
// for a result of 0 from a negative value (as fctiwz_bits in floats_r10f.c).
static uint32_t fctiwz_high(double x, uint32_t result) {
    return 0xFFF80000u | ((result == 0 && signbit(x)) ? 1u : 0u);
}

static float load_float(uint32_t addr) {
    uint32_t bits = g_read32(addr);
    float value;
    memcpy(&value, &bits, sizeof value);
    return value;
}

// 80036288 (p): walks the list whose first node is the word at +0xC of the word at
// p + 4 (next node at +4 of each), and for the first node whose object (the word at +0
// of the node) has the 16-bit value 6 at +8 (GetHalf08): copies the object's four words
// at +0xFC (CopyFourWordsFC) to a temporary in this function's stack frame (r1 - 0x40 +
// 8, as the original has it), reads the 16-bit global at 805D8410 (GetS16_805D8410,
// called with r3 = 0 and f1 = the temporary's second float), and calls
// SetWord805D9350_8013D174(that value sign-extended, colour), where colour is 0x00BBGGRR
// with RR, GG, BB the low bytes of the temporary's first, second and third float each
// times 255 (single-precision multiply), converted toward zero as fctiwz does. Then
// stops. Nodes of another kind are skipped. Returns nothing (its caller, 80036674, the
// only `bl` to it, sets r3 again).
//
// That the three floats are a red, green, blue colour from 0 to 1 is a guess from the
// times 255 and the packing; what the list and the kind 6 are is not established. The
// original stores the temporary's second and third floats back unchanged (lfs then
// stfs): a 32-bit copy, made here too.
//
// Time: 7 to enter; 2 for each test of the list's end; per node 2 before GetHalf08 and
// 3 after it, then 1 + the end test for a node skipped; for the node found 3, 6 and 21
// before the three calls, 1 after; 6 to return.
// Frame 0x40, as the original's: the back chain at sp - 0x40, the return address at
// sp + 4, r31 saved at frame + 0x3C and holding the node during the calls, the temporary
// at frame + 8, and the three fctiwz results stored as doubles (high word first) at
// frame + 0x28 (green), + 0x18 (blue), + 0x20 (red), in that order.
void ListFindKind6_SetColour_80036288(void) {
    uint32_t sp = g_gpr(1), frame = sp - 0x40, temp = frame + 8;
    uint32_t saved31 = g_gpr(31);
    g_write32(frame, sp);
    g_write32(sp + 4, g_lr());
    g_write32(frame + 0x3C, saved31);
    g_set_gpr(1, frame);  // callees' frames go below this one, as in the original
    g_charge(7);
    uint32_t node = g_read32(g_read32(G_ARG(0) + 4) + 0xC);
    g_set_gpr(31, node);
    for (;;) {
        g_charge(2);
        if (node == 0)
            break;
        g_charge(2);
        g_set_gpr(3, g_read32(node + 0));
        g_call(GET_HALF_08);
        g_charge(3);
        if ((g_gpr(3) & 0xFFFF) != 6) {
            g_charge(1);
            node = g_read32(node + 4);
            g_set_gpr(31, node);
            continue;
        }
        g_charge(3);
        g_set_gpr(3, g_read32(node + 0));
        g_set_gpr(4, temp);
        g_call(COPY_FOUR_WORDS_FC);
        g_charge(6);
        uint32_t w1 = g_read32(temp + 4), w2 = g_read32(temp + 8);
        g_write32(temp + 4, w1);
        g_write32(temp + 8, w2);
        g_set_gpr(3, 0);
        {
            float f;
            memcpy(&f, &w1, sizeof f);
            // f1 as the original leaves it (lfs); the callee does not read it. A NaN
            // would be widened differently from lfs; no caller is known to need it.
            g_set_fpr_single(1, f);
        }
        g_call(GET_S16_805D8410);
        g_charge(21);
        uint32_t id = (uint32_t)(int32_t)(int16_t)g_gpr(3);
        float r = g_single(255.0 * load_float(temp + 0));
        float g = g_single(255.0 * load_float(temp + 4));
        float b = g_single(255.0 * load_float(temp + 8));
        uint32_t ri = fctiwz_bits(r), gi = fctiwz_bits(g), bi = fctiwz_bits(b);
        g_write32(frame + 0x28, fctiwz_high(g, gi));
        g_write32(frame + 0x2C, gi);
        g_write32(frame + 0x18, fctiwz_high(b, bi));
        g_write32(frame + 0x1C, bi);
        g_write32(frame + 0x20, fctiwz_high(r, ri));
        g_write32(frame + 0x24, ri);
        uint32_t colour = ((gi << 8) & 0xFF00) | (ri & 0xFF) | ((bi << 16) & 0xFF0000);
        g_set_gpr(3, id);
        g_set_gpr(4, colour);
        g_set_gpr(5, bi);
        g_call(SET_WORD_805D9350);
        g_charge(1);
        break;
    }
    g_charge(6);
    g_set_gpr(31, saved31);
    g_set_gpr(1, sp);
}

// 8003CE4C (p) -> the word at p. Time: 2.
void GetWord0_8003CE4C(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0)));
}

// 8003D7BC (a, unused, c) -> Kind2_CheckAgainstId_8003D674(a, c): passes its third
// argument as the callee's second (r4) and returns the callee's result. r5 keeps c, as
// in the original. Time: 5 before the call, 5 after. Frame 0x10: the back chain at
// sp - 0x10 and the return address at sp + 4.
void Kind2_CheckAgainstIdArg3_8003D7BC(void) {
    uint32_t sp = g_gpr(1);
    g_charge(5);
    g_write32(sp - 0x10, sp);
    g_write32(sp + 4, g_lr());
    g_set_gpr(1, sp - 0x10);
    g_set_gpr(4, G_ARG(2));
    g_call(KIND2_CHECK_AGAINST_ID);
    g_set_gpr(1, sp);
    g_charge(5);
}

// 8003DE7C: () -> the byte at 803E7CE0 (+0xD4 of the structure at 803E7C0C). Time: 4.
void GetByte803E7CE0_8003DE7C(void) {
    g_charge(4);
    G_RETURN(g_read8(BIG_STRUCT + 0xD4));
}

// 80040B14: () sets the byte at 805D85F8 to 0: the count of PointerTriple_Append's
// list (pointer_triple_list.c), so this empties that list. Time: 3. Caller: 800370A8
// (the only `bl` to it), which does not read r3 after it; r3 is left alone.
void PointerTriple_Clear_80040B14(void) {
    g_charge(3);
    g_write8(COUNT_805D85F8, 0);
}
