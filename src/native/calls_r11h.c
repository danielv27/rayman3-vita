// Round 11 batch h: functions of 80168BEC-80188EB4 that call other game functions (and
// two one-store leaves called by them). Several call functions that are not native
// yet: two graphics-library functions that fill a texture object in memory (800B98C0,
// 800B9B34; which ones by name is a guess from their arguments), the byte fill
// 80003100 (to, byte, size), the registration of a global object with its destructor
// 8001DF18 (static initialisers), and game functions whose purpose is not known. What
// the records and fields are is not known unless a comment says so.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them; the block with a call is charged
// before it, the callee passes its own time; `mtlr` counts 2 and `fdivs` 17. Callers
// named are every direct `bl` site in the binary (tools/blocks.py --callers).
//
// Frames (since round 11): every function here that calls builds the original's frame
// as its prologue does, on every path the original makes it: the back chain at
// sp - size, the return address at sp + 4, each saved register in its slot, r1 at the
// frame during the calls, the callee-saved registers the original changes before a call
// holding during it what the original has in them, and the other words the original
// writes into its frame (the two words of each integer-to-float conversion of
// 8018860C). r1 and the saved registers are put back before return.
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    // callees, not native
    FILL_80003100 = 0x80003100,         // (to, byte, size) -> to: fills memory
    REGISTER_GLOBAL_8001DF18 = 0x8001DF18,  // (object, destructor, record): registers
                                        // a static object for destruction
    CALL_8007ACF8 = 0x8007ACF8,         // (p) -> f1: a value chosen by the kind at p
    CALL_800B98C0 = 0x800B98C0,         // (obj, image, w, h, fmt, wrap s, wrap t, mip):
                                        // initialises a texture object (a guess)
    CALL_800B9B34 = 0x800B9B34,         // (obj, filters..., f1-f3): its LOD settings
                                        // (a guess)
    CALL_8017B438 = 0x8017B438,         // (p): constructs a static object
    CALL_8017B5C4 = 0x8017B5C4,         // (record, b)
    // callees, native
    GET_WORD_803E8210_8003CE2C = 0x8003CE2C,
    GET_FIELD04_8003CE24 = 0x8003CE24,
    VEC3_THROUGH_TRANSFORM_8007568C = 0x8007568C,
    LIST_FIND_BY_FIELD70_8017B580 = 0x8017B580,
    ZERO_WORD_8017B93C = 0x8017B93C,
    INIT_RECORD_8018565C = 0x8018565C,
    CLEAR_SEVEN_WORDS_801906D0 = 0x801906D0,
    COPY_WORDS_SKIP30_80186834 = 0x80186834,
    CONSTRUCT_PAIR_AT_801872B8 = 0x801872B8,
    STORE_FLOAT4_8018B840 = 0x8018B840,
    STORE_FLOAT0_8018B838 = 0x8018B838,
    STORE_FLOAT8_8018B830 = 0x8018B830,
    FLOAT_TABLE_CLAMPED_8018E7C4 = 0x8018E7C4,
    UPDATE_OFFSET_VECTORS_8017ACC0 = 0x8017ACC0,

    // data
    ZERO_805DBC9C = 0x805DBC9C,         // .sdata2 (r2 - 0x5D44): the single 0.0
    TEX_803AECA0 = 0x803AECA0,
    IMAGE_803AEAA0 = 0x803AEAA0,
    BYTE_805D9528 = 0x805D9528,         // .sbss (r13 - 0x5A58)
    WORD_805D9530 = 0x805D9530,         // r13 - 0x5A50
    SINGLE_805D9534 = 0x805D9534,       // r13 - 0x5A4C
    WORD_805D9550 = 0x805D9550,         // r13 - 0x5A30
    WORD_805D9560 = 0x805D9560,         // r13 - 0x5A20
    WORD_805D9564 = 0x805D9564,         // r13 - 0x5A1C
    AREA_805D2420 = 0x805D2420,         // 16 bytes
    WORD_805D958C = 0x805D958C,         // r13 - 0x59F4
    WORD_805D9590 = 0x805D9590,         // r13 - 0x59F0
    AREA_805D53E4 = 0x805D53E4,         // 0x1800 bytes
    BYTE_805D7BC8 = 0x805D7BC8,         // .sdata (r13 - 0x73B8)
    VEC_803AECC0 = 0x803AECC0,          // a vector or record; a single at +0xC
    WORD_805D95B0 = 0x805D95B0,         // r13 - 0x59D0
    LIST_805D95B8 = 0x805D95B8,         // r13 - 0x59C8, 0x59C4: two static objects
    LIST_805D95BC = 0x805D95BC,
    DTOR_8017B444 = 0x8017B444,         // their destructor
    REC_803AECD0 = 0x803AECD0,          // registration records (12 bytes each)
    REC_803AECDC = 0x803AECDC,
    OBJ_805D95C0 = 0x805D95C0,          // r13 - 0x59C0, - 0x59BC: two static words
    OBJ_805D95C4 = 0x805D95C4,
    DTOR_8017B948 = 0x8017B948,
    REC_803AECE8 = 0x803AECE8,
    REC_803AECF4 = 0x803AECF4,
    TABLE_80236A6C = 0x80236A6C,        // .data: stored at +8 of a record (a vtable, by
                                        // the look of it, not checked)
    OBJ_805D6BE4 = 0x805D6BE4,
    DTOR_801856B0 = 0x801856B0,
    REC_803B44C0 = 0x803B44C0,
    RECORD_805D6C6C = 0x805D6C6C,
    FLOATS_805D6D38 = 0x805D6D38,       // three singles (+0, +4, +8 by the setters)
    WORD_805D6D44 = 0x805D6D44,         // two words and a byte
    WORD_805D6D48 = 0x805D6D48,
    BYTE_805D6D4C = 0x805D6D4C,
    MAGIC_805DBEC0 = 0x805DBEC0,        // .sdata2: the double 2^52 + 2^31
    SCALE_805DBEBC = 0x805DBEBC,        // .sdata2: the single 65536.0
};

// lfs: a single widened to double exactly; a NaN keeps its payload (a signalling one
// stays signalling). As load_single in small_fields_r8f.c.
static double single_bits_to_double(uint32_t bits) {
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

static double load_single(uint32_t addr) { return single_bits_to_double(g_read32(addr)); }

// lfd: a double from two big-endian words.
static double load_double(uint32_t addr) {
    uint64_t bits = ((uint64_t)g_read32(addr) << 32) | g_read32(addr + 4);
    double d;
    memcpy(&d, &bits, sizeof d);
    return d;
}

static uint32_t float_bits(float f) {
    uint32_t bits;
    memcpy(&bits, &f, sizeof bits);
    return bits;
}

// The second factor of a single-precision multiply as the CPU takes it: its
// significand rounded to 25 bits (by adding the first dropped bit). Changes nothing
// when the factor is a single already. As round_to_25_bits in floats_r10h.c, after the
// reference's force_25_bit.
static double round_to_25_bits(double value) {
    uint64_t bits;
    memcpy(&bits, &value, sizeof bits);
    uint64_t fraction = bits & 0x000FFFFFFFFFFFFFull;
    uint64_t keep = 0xFFFFFFFFF8000000ull, round = 0x0000000008000000ull;
    if ((bits & 0x7FF0000000000000ull) == 0 && fraction != 0) {
        unsigned shift = (unsigned)__builtin_clzll(fraction) - 11;
        if (shift < 28) {
            keep = ~((1ull << (27 - shift)) - 1);
            round >>= shift;
        } else {
            keep = ~0ull;
            round = 0;
        }
    }
    bits = (bits + round) & keep;
    double out;
    memcpy(&out, &bits, sizeof out);
    return out;
}

// The prologue of a frame of `size` bytes: the back chain at sp - size and the return
// address at sp + 4 (the caller's link-register slot). Returns the caller's sp; r1 is
// lowered by the caller of this helper where the original has it lowered for a call.
static uint32_t frame_open(uint32_t size) {
    uint32_t sp = g_gpr(1);
    g_write32(sp - size, sp);
    g_write32(sp + 4, g_lr());
    return sp;
}

// 80168BEC (): 800B98C0 (803AECA0, 803AEAA0, 16, 16, 3, 1, 1, 0), then 800B9B34
// (803AECA0, 1, 1, 0, 0, 0, with f1 = f2 = f3 = the single 0.0 at 805DBC9C): a 16 x 16
// texture object at 803AECA0 over the image at 803AEAA0, by the arguments (a guess).
// r3 as the last callee leaves it. Caller: 80168CF4 (in 80168C60). Frame 0x10. Time:
// 14, 11, 5. Float registers at the second call: f1 = 0.0 in both halves (lfs), f2 and
// f3 = 0.0 in the first half only (fmr); after it, what the callee leaves.
void InitTexture803AECA0_80168BEC(void) {
    uint32_t sp = frame_open(0x10);
    g_charge(14);
    g_set_gpr(1, sp - 0x10);
    g_set_gpr(3, TEX_803AECA0);
    g_set_gpr(4, IMAGE_803AEAA0);
    g_set_gpr(5, 0x10);
    g_set_gpr(6, 0x10);
    g_set_gpr(7, 3);
    g_set_gpr(8, 1);
    g_set_gpr(9, 1);
    g_set_gpr(10, 0);
    g_call(CALL_800B98C0);
    g_charge(11);
    double zero = load_single(ZERO_805DBC9C);
    g_set_fpr_single(1, zero);
    g_set_gpr(3, TEX_803AECA0);
    g_set_gpr(4, 1);
    g_set_fpr(2, zero);
    g_set_gpr(5, 1);
    g_set_fpr(3, zero);
    g_set_gpr(6, 0);
    g_set_gpr(7, 0);
    g_set_gpr(8, 0);
    g_call(CALL_800B9B34);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 80172084 (): clears state: the byte at 805D9528 and the word at 805D9530 = 0; fills
// 16 bytes at 805D2420 and four at 805D9564 and at 805D9560 with 0 (80003100); the word
// at 805D9550 = 0 and the single at 805D9534 = 0.0 (the bits of the single at
// 805DBC9C). r3 as the last fill leaves it. Caller: 800D4038 (in 800D1538). Frame 0x10.
// Time: 11, 4, 4 before the calls, 9 after. Float registers: f0 = 0.0 (both halves).
void ClearState805D9528_80172084(void) {
    uint32_t sp = frame_open(0x10);
    g_charge(11);
    g_write8(BYTE_805D9528, 0);
    g_write32(WORD_805D9530, 0);
    g_set_gpr(1, sp - 0x10);
    g_set_gpr(3, AREA_805D2420);
    g_set_gpr(4, 0);
    g_set_gpr(5, 0x10);
    g_call(FILL_80003100);
    g_charge(4);
    g_set_gpr(3, WORD_805D9564);
    g_set_gpr(4, 0);
    g_set_gpr(5, 4);
    g_call(FILL_80003100);
    g_charge(4);
    g_set_gpr(3, WORD_805D9560);
    g_set_gpr(4, 0);
    g_set_gpr(5, 4);
    g_call(FILL_80003100);
    g_charge(9);
    uint32_t zero = g_read32(ZERO_805DBC9C);
    g_write32(WORD_805D9550, 0);
    g_write32(SINGLE_805D9534, zero);
    g_set_fpr_single(0, single_bits_to_double(zero));
    g_set_gpr(1, sp);
}

// 80174E84 (): the words at 805D958C and 805D9590 = 0, 0x1800 bytes at 805D53E4 filled
// with 0 (80003100), then the byte at 805D7BC8 = 1. r3 as the fill leaves it. Caller:
// 80154A30 (in 801549F0). Frame 0x10. Time: 11 before the call, 7 after.
void ClearArea805D53E4_80174E84(void) {
    uint32_t sp = frame_open(0x10);
    g_charge(11);
    g_write32(WORD_805D958C, 0);
    g_write32(WORD_805D9590, 0);
    g_set_gpr(1, sp - 0x10);
    g_set_gpr(3, AREA_805D53E4);
    g_set_gpr(4, 0);
    g_set_gpr(5, 0x1800);
    g_call(FILL_80003100);
    g_charge(7);
    g_write8(BYTE_805D7BC8, 1);
    g_set_gpr(1, sp);
}

// The kind test of 80178EC0: true for 4, 3, 7, 6 and 8, tested in that order. Returns
// the time of the tests after the first block's (2 per further test, 1 for the store
// of the match, 2 for the test of it).
static unsigned kind_in_set(int32_t kind, bool *match) {
    static const int32_t kinds[5] = {4, 3, 7, 6, 8};
    for (unsigned i = 0; i < 5; i++) {
        if (kind == kinds[i]) {
            *match = true;
            return 2 * i + 3;
        }
    }
    *match = false;
    return 10;
}

// 80178EC0 (obj): with R = GetField04 (8003CE24) of GetWord803E8210 (8003CE2C), V = the
// word at R + 0x34, A = the word at R + 0x24 and B = 4 + the word at (the word at
// obj + 0x68): the single at 803AECCC (+0xC of 803AECC0) = the single at V + 0xC; for
// each of A and B whose first word (a kind) is 4, 3, 7, 6 or 8, it is multiplied by
// 8007ACF8 (that record) (read again after the call; fmuls); then
// Vec3_ThroughTransformByKind (803AECC0, A, V) and (803AECC0, B, 803AECC0). r3 as the
// last callee leaves it. Caller: 8008FEF8 (in 8008FE84). Frame 0x20: back chain,
// return address, r31, r30, r29, r28 at sp - 4 .. sp - 0x10; r28 = obj during the
// first two calls, then r28 = A, r29 = B, r30 = V, r31 = 803AECC0. Time: 9, 1, 13 and
// the kind tests (kind_in_set), 2 and 3 around a 8007ACF8 call; 4 and the tests for B;
// 5, 5 before the last calls, 9 after. Float registers: f0 = the single at 803AECCC as
// loaded or the product (both halves) at each later call; after the last, what the
// callees leave.
void ScaleAndTransformPair_80178EC0(void) {
    uint32_t obj = G_ARG(0);
    uint32_t s31 = g_gpr(31), s30 = g_gpr(30), s29 = g_gpr(29), s28 = g_gpr(28);
    uint32_t sp = frame_open(0x20), frame = sp - 0x20;
    g_write32(sp - 4, s31);
    g_write32(sp - 8, s30);
    g_write32(sp - 0xC, s29);
    g_write32(sp - 0x10, s28);
    g_charge(9);
    g_set_gpr(1, frame);
    g_set_gpr(28, obj);
    g_call(GET_WORD_803E8210_8003CE2C);
    g_charge(1);
    g_call(GET_FIELD04_8003CE24);
    g_charge(13);
    uint32_t r = g_gpr(3);
    uint32_t v = g_read32(r + 0x34);
    uint32_t p68 = g_read32(obj + 0x68);
    uint32_t a = g_read32(r + 0x24);
    uint32_t b = g_read32(p68) + 4;
    uint32_t bits = g_read32(v + 0xC);
    g_set_fpr_single(0, single_bits_to_double(bits));
    g_write32(VEC_803AECC0 + 0xC, bits);
    g_set_gpr(4, 0x803B0000);
    g_set_gpr(5, p68);
    g_set_gpr(28, a);
    g_set_gpr(29, b);
    g_set_gpr(30, v);
    g_set_gpr(31, VEC_803AECC0);
    for (int i = 0; i < 2; i++) {
        uint32_t rec = i == 0 ? a : b;
        if (i == 1)
            g_charge(4);
        bool match;
        g_charge(kind_in_set((int32_t)g_read32(rec), &match));
        if (match) {
            g_charge(2);
            g_set_gpr(3, rec);
            g_call(CALL_8007ACF8);
            g_charge(3);
            double scale = load_single(VEC_803AECC0 + 0xC);
            float product = g_single(scale * round_to_25_bits(g_fpr(1)));
            g_set_fpr_single(0, (double)product);
            g_write32(VEC_803AECC0 + 0xC, float_bits(product));
        }
    }
    g_charge(5);
    g_set_gpr(3, VEC_803AECC0);
    g_set_gpr(4, a);
    g_set_gpr(5, v);
    g_call(VEC3_THROUGH_TRANSFORM_8007568C);
    g_charge(5);
    g_set_gpr(3, VEC_803AECC0);
    g_set_gpr(4, b);
    g_set_gpr(5, VEC_803AECC0);
    g_call(VEC3_THROUGH_TRANSFORM_8007568C);
    g_charge(9);
    g_set_gpr(31, s31);
    g_set_gpr(30, s30);
    g_set_gpr(29, s29);
    g_set_gpr(28, s28);
    g_set_gpr(1, sp);
}

// 8017ACC0 (rec, src) -> r3: nothing when the word at rec + 0x108 is 0. Otherwise, the
// first time (the word at rec + 0xD8 is 0): the vector at rec + 0xB8 = the one at
// src + 0x34, added to the vectors at rec + 0x20 and rec + 0x10 (three singles each,
// fadds, read back from rec + 0xB8), rec + 0xD8 = 1, and when the word at 805D95B0 is
// nonzero 8017B5C4 (rec, src). Then always (while +0x108 is nonzero): the vector at
// rec + 0xB8 = the one at src + 0x34 plus the one at rec + 0xE0. A position, an offset
// and a first-time flag by the look of it (a guess). r3 = rec, or as 8017B5C4 leaves
// it. Caller: 8017B708 (in 8017B6DC). Frame 0x10: back chain, return address, r31 at
// sp - 4, r30 at sp - 8 (rec in r30, src in r31 during the call). Time: 10 and 7 (the
// +0x108 test fails); 10, 3, 12, 7 (+0xD8 nonzero); 10, 3, 35, 12, 7, and 1 more before
// the call. Float registers: f1 = the single at src + 0x3C, f0 = the last sum (both
// halves), unless +0x108 is 0 (none touched); at the call f1 = the old single at
// rec + 0x18 and f0 = the new one.
void UpdateOffsetVectors_8017ACC0(void) {
    uint32_t rec = G_ARG(0), src = G_ARG(1);
    uint32_t s31 = g_gpr(31), s30 = g_gpr(30);
    uint32_t sp = frame_open(0x10);
    g_write32(sp - 4, s31);
    g_write32(sp - 8, s30);
    g_charge(10);
    if (g_read32(rec + 0x108) == 0) {
        g_charge(7);
        return;
    }
    g_charge(3);
    if (g_read32(rec + 0xD8) == 0) {
        g_charge(35);
        for (uint32_t i = 0; i < 3; i++)
            g_write32(rec + 0xB8 + 4 * i, g_read32(src + 0x34 + 4 * i));
        static const uint32_t to[6] = {0x20, 0x24, 0x28, 0x10, 0x14, 0x18};
        double x = 0, sum = 0;
        for (unsigned i = 0; i < 6; i++) {
            x = load_single(rec + to[i]);
            double y = load_single(rec + 0xB8 + 4 * (i % 3));
            float s = g_single(x + y);
            sum = (double)s;
            g_write32(rec + to[i], float_bits(s));
        }
        g_write32(rec + 0xD8, 1);
        if (g_read32(WORD_805D95B0) != 0) {
            g_charge(1);
            g_set_fpr_single(1, x);
            g_set_fpr_single(0, sum);
            g_set_gpr(30, rec);
            g_set_gpr(31, src);
            g_set_gpr(1, sp - 0x10);
            g_call(CALL_8017B5C4);
            g_set_gpr(1, sp);
            g_set_gpr(31, s31);
            g_set_gpr(30, s30);
        }
    }
    g_charge(12);
    double x = 0, sum = 0;
    for (uint32_t i = 0; i < 3; i++) {
        x = load_single(src + 0x34 + 4 * i);
        double y = load_single(rec + 0xE0 + 4 * i);
        float s = g_single(x + y);
        sum = (double)s;
        g_write32(rec + 0xB8 + 4 * i, float_bits(s));
    }
    g_set_fpr_single(1, x);
    g_set_fpr_single(0, sum);
    g_charge(7);
}

// 8017B6DC (key, src): the record ListFindByField70 (805D95B8, key) (8017B580) finds;
// when there is one, UpdateOffsetVectors_8017ACC0 (it, src). r3 as the last callee
// leaves it. Caller: 80142580 (in 8014241C). Frame 0x10: back chain, return address,
// r31 at sp - 4 (= src during the calls). Time: 8, 2, 2 before the second call (when
// found), 6.
void FindAndUpdateOffsets_8017B6DC(void) {
    uint32_t key = G_ARG(0), src = G_ARG(1);
    uint32_t s31 = g_gpr(31);
    uint32_t sp = frame_open(0x10);
    g_write32(sp - 4, s31);
    g_charge(8);
    g_set_gpr(1, sp - 0x10);
    g_set_gpr(31, src);
    g_set_gpr(4, key);
    g_set_gpr(3, LIST_805D95B8);
    g_call(LIST_FIND_BY_FIELD70_8017B580);
    g_charge(2);
    if (g_gpr(3) != 0) {
        g_charge(2);
        g_set_gpr(4, src);
        g_call(UPDATE_OFFSET_VECTORS_8017ACC0);
    }
    g_charge(6);
    g_set_gpr(31, s31);
    g_set_gpr(1, sp);
}

// 8017B8E8 (): a static initialiser: 8017B438 (805D95B8) and 8017B438 (805D95BC), each
// registered with its destructor 8017B444 and a record (803AECD0, 803AECDC) through
// 8001DF18 (r3 as 8017B438 leaves it). Called once, at start-up (no direct caller).
// Frame 0x10. Time: 5, 5, 2, 5 before the four calls, 5 after.
void StaticInit805D95B8_8017B8E8(void) {
    uint32_t sp = frame_open(0x10);
    g_charge(5);
    g_set_gpr(1, sp - 0x10);
    g_set_gpr(3, LIST_805D95B8);
    g_call(CALL_8017B438);
    g_charge(5);
    g_set_gpr(4, DTOR_8017B444);
    g_set_gpr(5, REC_803AECD0);
    g_call(REGISTER_GLOBAL_8001DF18);
    g_charge(2);
    g_set_gpr(3, LIST_805D95BC);
    g_call(CALL_8017B438);
    g_charge(5);
    g_set_gpr(4, DTOR_8017B444);
    g_set_gpr(5, REC_803AECDC);
    g_call(REGISTER_GLOBAL_8001DF18);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 8017B93C (p): the word at p = 0. r3 is left as it came. Callers: 8017C3E0, 8017C3FC
// (both in 8017C3D0). Time: 3.
void ZeroWord_8017B93C(void) {
    g_charge(3);
    g_write32(G_ARG(0), 0);
}

// 8017C3D0 (): a static initialiser: ZeroWord_8017B93C (805D95C0) and (805D95C4), each
// registered with its destructor 8017B948 and a record (803AECE8, 803AECF4) through
// 8001DF18 (r3 as the first callee leaves it). Called once, at start-up (no direct
// caller). Frame 0x10. Time: 5, 5, 2, 5 before the calls, 5 after.
void StaticInit805D95C0_8017C3D0(void) {
    uint32_t sp = frame_open(0x10);
    g_charge(5);
    g_set_gpr(1, sp - 0x10);
    g_set_gpr(3, OBJ_805D95C0);
    g_call(ZERO_WORD_8017B93C);
    g_charge(5);
    g_set_gpr(4, DTOR_8017B948);
    g_set_gpr(5, REC_803AECE8);
    g_call(REGISTER_GLOBAL_8001DF18);
    g_charge(2);
    g_set_gpr(3, OBJ_805D95C4);
    g_call(ZERO_WORD_8017B93C);
    g_charge(5);
    g_set_gpr(4, DTOR_8017B948);
    g_set_gpr(5, REC_803AECF4);
    g_call(REGISTER_GLOBAL_8001DF18);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 8018565C (p) -> p: the word at p + 8 = 80236A6C, the word at p = 0, then
// ClearSevenWordsStart4C_801906D0 (p + 0xC) (with r4 = 80230000 as the original leaves
// it), then the words at p + 0x74 and p + 0x78 = 0. A constructor by the look of it (a
// guess). Callers: 80185AB4, 80185B2C, 80185B74, 80187AE4. Frame 0x10: back chain,
// return address, r31 at sp - 4 (= p during the call). Time: 12, 10.
void InitRecord80236A6C_8018565C(void) {
    uint32_t p = G_ARG(0);
    uint32_t s31 = g_gpr(31);
    uint32_t sp = frame_open(0x10);
    g_write32(sp - 4, s31);
    g_charge(12);
    g_write32(p + 8, TABLE_80236A6C);
    g_write32(p, 0);
    g_set_gpr(1, sp - 0x10);
    g_set_gpr(31, p);
    g_set_gpr(3, p + 0xC);
    g_set_gpr(4, 0x80230000);
    g_call(CLEAR_SEVEN_WORDS_801906D0);
    g_charge(10);
    g_write32(p + 0x74, 0);
    g_write32(p + 0x78, 0);
    g_set_gpr(31, s31);
    g_set_gpr(1, sp);
    G_RETURN(p);
}

// 80185B60 (): a static initialiser: InitRecord80236A6C_8018565C (805D6BE4), registered
// with its destructor 801856B0 and the record 803B44C0 through 8001DF18. Called once,
// at start-up (no direct caller). Frame 0x10. Time: 6, 5, 5.
void StaticInit805D6BE4_80185B60(void) {
    uint32_t sp = frame_open(0x10);
    g_charge(6);
    g_set_gpr(1, sp - 0x10);
    g_set_gpr(3, OBJ_805D6BE4);
    g_call(INIT_RECORD_8018565C);
    g_charge(5);
    g_set_gpr(4, DTOR_801856B0);
    g_set_gpr(5, REC_803B44C0);
    g_call(REGISTER_GLOBAL_8001DF18);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 801865F0 (unused, p) -> 0 when p is 0; otherwise CopyWordsSkip30_80186834 (805D6C6C,
// p) and 1. Caller: 8018E1BC (in 8018E1A0). Frame 0x10. Time: 6, then 5 (p = 0) or 3,
// 1 and 5.
void CopyInto805D6C6C_801865F0(void) {
    uint32_t p = G_ARG(1);
    uint32_t sp = frame_open(0x10);
    g_charge(6);
    if (p == 0) {
        g_charge(5);
        G_RETURN(0);
        return;
    }
    g_charge(3);
    g_set_gpr(1, sp - 0x10);
    g_set_gpr(3, RECORD_805D6C6C);
    g_call(COPY_WORDS_SKIP30_80186834);
    g_charge(6);
    g_set_gpr(1, sp);
    G_RETURN(1);
}

// 80187290 (unused, p, a) -> ConstructPairAt_801872B8 (p, a), r3 as it leaves it (r5
// still a). Caller: 80187184 (in 80187130). Frame 0x10. Time: 6, 5.
void ConstructPairAtArg1_80187290(void) {
    uint32_t p = G_ARG(1), a = G_ARG(2);
    uint32_t sp = frame_open(0x10);
    g_charge(6);
    g_set_gpr(1, sp - 0x10);
    g_set_gpr(3, p);
    g_set_gpr(4, a);
    g_call(CONSTRUCT_PAIR_AT_801872B8);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 8018860C (unused, p): the two words at p are copied to 805D6D44 and 805D6D48 and the
// byte at 805D6D4C = 0; then StoreFloat4_8018B840 (805D6D38, x) and
// StoreFloat0_8018B838 (805D6D38, y) with x and y the two words (y read again after the
// first call) as signed integers over 65536 (converted the usual way: 2^52 + 2^31 +
// (n ^ 0x80000000) as a double in the frame less that constant, fsubs, then fdivs);
// then FloatTableClamped_8018E7C4 (the byte at 805D6D4C) and StoreFloat8_8018B830
// (805D6D38). A 16.16 fixed-point pair made floats (a guess). r3 as the last callee
// leaves it. Callers: 8019470C (in 8019468C), 801947F0 (in 801947D4). Frame 0x20: back
// chain, return address, r31 at sp - 4 (= 805D6D44 during the calls), r30 at sp - 8
// (= p), and the conversions' words 43300000, x ^ 0x80000000 at frame + 8 and
// 43300000, y ^ 0x80000000 at frame + 0x10, in the original's order. Time: 42 (the
// divide counts 17), 29, 2, 3 before the four calls, 7 after. Float registers at each
// of the first two calls: f0 = 65536.0 and f1 = the quotient (both halves), f2 = 2^52 +
// 2^31 (the first half, as lfd leaves it); after the last call, what the callees leave.
void SetFixedPairAsFloats_8018860C(void) {
    uint32_t p = G_ARG(1);
    uint32_t s31 = g_gpr(31), s30 = g_gpr(30);
    uint32_t sp = frame_open(0x20), frame = sp - 0x20;
    g_charge(42);
    double magic = load_double(MAGIC_805DBEC0);
    double scale = load_single(SCALE_805DBEBC);
    g_write32(sp - 4, s31);
    g_write32(sp - 8, s30);
    uint32_t x = g_read32(p);
    g_write32(frame + 8, 0x43300000);
    g_write32(frame + 0xC, x ^ 0x80000000u);
    double wide = load_double(frame + 8);
    g_write32(WORD_805D6D44, x);
    float diff = g_single(wide - magic);
    uint32_t y = g_read32(p + 4);
    float q = g_single((double)diff / scale);
    g_write32(WORD_805D6D48, y);
    g_write8(BYTE_805D6D4C, 0);
    g_set_fpr(2, magic);
    g_set_fpr_single(0, scale);
    g_set_fpr_single(1, (double)q);
    g_set_gpr(1, frame);
    g_set_gpr(30, p);
    g_set_gpr(31, WORD_805D6D44);
    g_set_gpr(3, FLOATS_805D6D38);
    g_set_gpr(4, 0);
    g_set_gpr(5, y);
    g_call(STORE_FLOAT4_8018B840);
    g_charge(29);
    y = g_read32(p + 4);
    g_write32(frame + 0x10, 0x43300000);
    magic = load_double(MAGIC_805DBEC0);
    g_write32(frame + 0x14, y ^ 0x80000000u);
    scale = load_single(SCALE_805DBEBC);
    wide = load_double(frame + 0x10);
    diff = g_single(wide - magic);
    q = g_single((double)diff / scale);
    g_set_fpr(2, magic);
    g_set_fpr_single(0, scale);
    g_set_fpr_single(1, (double)q);
    g_set_gpr(3, FLOATS_805D6D38);
    g_set_gpr(4, 0x805D0000);
    g_call(STORE_FLOAT0_8018B838);
    g_charge(2);
    g_set_gpr(3, g_read8(BYTE_805D6D4C));
    g_call(FLOAT_TABLE_CLAMPED_8018E7C4);
    g_charge(3);
    g_set_gpr(3, FLOATS_805D6D38);
    g_call(STORE_FLOAT8_8018B830);
    g_charge(7);
    g_set_gpr(31, s31);
    g_set_gpr(30, s30);
    g_set_gpr(1, sp);
}

// 80188EB4 (p, value): the word at p = value. r3 is left as it came. Callers: 80188E70
// (in 80188E08), 80189AD4 (in 80189AA4). Time: 2.
void StoreWord_80188EB4(void) {
    g_charge(2);
    g_write32(G_ARG(0), G_ARG(1));
}
