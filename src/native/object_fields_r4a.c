// Functions of 80041FD8-8004B3B8 on one kind of object, the one whose fields at
// +0x6C, +0x78, +0x155, +0x158-0x178 and +0x256 are read and written
// here (the neighbours GetField7C_80041FE8, GetByte255_80049884, GetByte6D_80049C54 and
// SetByte6D_80049D64 read the same objects); and two that look up a vector by an id.
// What the object is, and what its fields mean, is not established: the names say only
// what is read or written.
//
// Time: each path's blocks as the generated code charges them
// (gen/dolrecomp/generated/chunks/). For the functions that call others, the block with
// the `bl` is charged before the call and the callee passes its own time. Loops are
// charged per pass as the generated code charges them (800473C0's copy is in a helper,
// 5 per pass).
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    BIG_STRUCT = 0x803E7C0C,
    ID_LIST_FIND = 0x8004B0A0,      // IdList803F2CC0_Find
    GET_FIELD_0C_OR_ZERO = 0x8004ED44,
    GET_FIELD_00 = 0x8004AC4C,
};

// 80041FD8 (p) -> the byte at p + 0x89. Time: 2.
void GetByte89_80041FD8(void) {
    g_charge(2);
    G_RETURN(g_read8(G_ARG(0) + 0x89));
}

// 800473C0 (p, bit, dst) -> the byte at p + 0x155 and (1 << bit), as a byte: bit is
// the low byte of r4; a shift of 8 to 31 gives 0 (the byte of a wider value), and so does one
// whose bit 0x20 is set; slw uses the low six bits of the count, so 64 to 71 and the
// like shift by 0 to 7 again. When dst is not 0, first copies the 21 words at p + 0x100
// to dst, two words a pass (both read, then both written), the last alone. Time: 9
// without dst; with it 6 + 5 + 10 passes of 5 + 2 + 3 = 66.
void Byte155BitAndCopy21_800473C0(void) {
    uint32_t p = G_ARG(0), dst = G_ARG(2);
    uint32_t shift = G_ARG(1) & 0xFF;
    uint32_t mask = (shift & 0x20) ? 0 : ((1u << (shift & 0x1F)) & 0xFF);
    if (dst != 0) {
        for (uint32_t i = 0; i < 10; i++) {
            uint32_t a = g_read32(p + 0x100 + 8 * i);
            uint32_t b = g_read32(p + 0x104 + 8 * i);
            g_write32(dst + 8 * i, a);
            g_write32(dst + 4 + 8 * i, b);
        }
        g_write32(dst + 0x50, g_read32(p + 0x150));
        g_charge(66);
    } else {
        g_charge(9);
    }
    G_RETURN(g_read8(p + 0x155) & mask);
}

// 80048BF4 (p) -> the byte at p + 0x78. Time: 2.
void GetByte78_80048BF4(void) {
    g_charge(2);
    G_RETURN(g_read8(G_ARG(0) + 0x78));
}

// (p, v): copies the three words at v to p + offset, word by word (each read just
// before its write). Time: 7. r3 is left as it came.
static void copy_three_words_to(uint32_t offset) {
    uint32_t p = G_ARG(0), v = G_ARG(1);
    g_charge(7);
    for (uint32_t i = 0; i < 3; i++)
        g_write32(p + offset + 4 * i, g_read32(v + 4 * i));
}

// 80048EAC (p, v): the three words at v to p + 0x158. Caller: 80048998 (the only `bl`).
void SetVec158_80048EAC(void) { copy_three_words_to(0x158); }
// 80048ED0 (p, v): the three words at v to p + 0x164. Caller: 800489B8 (the only `bl`).
void SetVec164_80048ED0(void) { copy_three_words_to(0x164); }
// 80048EF4 (p, v): the three words at v to p + 0x170. Caller: 800489D8 (the only `bl`).
void SetVec170_80048EF4(void) { copy_three_words_to(0x170); }

// 8004988C (p) -> the byte at p + 0x256. Time: 2.
void GetByte256_8004988C(void) {
    g_charge(2);
    G_RETURN(g_read8(G_ARG(0) + 0x256));
}

// 80049894 (p, value): stores value's low byte at p + 0x256. Time: 2. Callers:
// 800F5EE8 and 800F800C (all `bl` sites), both set r3 again after it.
void SetByte256_80049894(void) {
    g_charge(2);
    g_write8(G_ARG(0) + 0x256, (uint8_t)G_ARG(1));
}

// 80049C5C (p) -> the byte at p + 0x6C. Time: 2.
void GetByte6C_80049C5C(void) {
    g_charge(2);
    G_RETURN(g_read8(G_ARG(0) + 0x6C));
}

// 80049EFC (p) -> the byte at p + 0x41. Time: 2.
void GetByte41_80049EFC(void) {
    g_charge(2);
    G_RETURN(g_read8(G_ARG(0) + 0x41));
}

// 8004A044 (p) -> bit 0x10 of the byte at +0x42 of q, q being the word at +0x14 of the
// word at p + 4; 0 when p or q is 0. The result is the bit as it stands (0x10 or 0).
// Time: 8 when p is 0, 10 when q is 0, 12 otherwise.
void Field4_14_Byte42Bit10_8004A044(void) {
    uint32_t p = G_ARG(0);
    if (p == 0) {
        g_charge(8);
        G_RETURN(0);
        return;
    }
    uint32_t q = g_read32(g_read32(p + 4) + 0x14);
    if (q == 0) {
        g_charge(10);
        G_RETURN(0);
        return;
    }
    g_charge(12);
    G_RETURN(g_read8(q + 0x42) & 0x10);
}

// The frame of 8004B0D8 and 8004B264 (size 0x20 and 0x40): the back chain at
// sp - size, the return address at sp + 4, r31 saved at frame + size - 4 and set to 0,
// r30 saved at frame + size - 8 and set to out; r1 = the frame.
typedef struct {
    uint32_t sp, frame, saved30, saved31;
} Frame;

static void open_frame(Frame *f, uint32_t size, uint32_t out) {
    f->sp = g_gpr(1);
    f->frame = f->sp - size;
    f->saved31 = g_gpr(31);
    f->saved30 = g_gpr(30);
    g_write32(f->frame, f->sp);
    g_write32(f->sp + 4, g_lr());
    g_write32(f->frame + size - 4, f->saved31);
    g_set_gpr(31, 0);
    g_write32(f->frame + size - 8, f->saved30);
    g_set_gpr(30, out);
    g_set_gpr(1, f->frame);
}

// r31, r30 and r1 back as they came.
static void close_frame(const Frame *f) {
    g_set_gpr(31, f->saved31);
    g_set_gpr(30, f->saved30);
    g_set_gpr(1, f->sp);
}

// 8004B0D8 (id, out) -> 1 if found, else 0: with out not 0, looks id up
// (IdList803F2CC0_Find, r3 and r4 passed as they came), takes the word at +4 of the
// entry through GetField0COrZero (8004ED44), and if that is not 0 copies the three
// words at +0x34 of the word at its +0x24 to out (all three read before any is written;
// the original moves them through its stack frame and float registers, lfs then stfs,
// which keeps the bits). Nothing is written when out, the entry or the second pointer is
// 0. That the three words are a position is a guess.
//
// Time: 8 to enter, 8 to return; 1 before the lookup, 2 after; 2 before the second
// call, 2 after; 14 for the copy. 16 with out 0, 19 when the lookup fails, 23 when the
// second call gives 0, 37 found.
// Frame 0x20 (open_frame): r31 at frame + 0x1C, r30 at + 0x18; the copy goes through
// frame + 8, + 0xC, + 0x10, written in that order before out.
void IdLookupVec34_8004B0D8(void) {
    uint32_t out = G_ARG(1);
    Frame f;
    g_charge(8);
    open_frame(&f, 0x20, out);
    if (out == 0) {
        g_charge(8);
        close_frame(&f);
        G_RETURN(0);
        return;
    }
    g_charge(1);
    g_call(ID_LIST_FIND);
    g_charge(2);
    if (g_gpr(3) == 0) {
        g_charge(8);
        close_frame(&f);
        G_RETURN(0);
        return;
    }
    g_charge(2);
    g_set_gpr(3, g_read32(g_gpr(3) + 4));
    g_call(GET_FIELD_0C_OR_ZERO);
    g_charge(2);
    uint32_t q = g_gpr(3);
    if (q == 0) {
        g_charge(8);
        close_frame(&f);
        G_RETURN(0);
        return;
    }
    g_charge(14 + 8);
    uint32_t src = g_read32(q + 0x24);
    uint32_t a = g_read32(src + 0x34);
    uint32_t b = g_read32(src + 0x38);
    uint32_t c = g_read32(src + 0x3C);
    g_write32(f.frame + 8, a);
    g_write32(f.frame + 0xC, b);
    g_write32(f.frame + 0x10, c);
    close_frame(&f);
    g_write32(out + 0, a);
    g_write32(out + 4, b);
    g_write32(out + 8, c);
    G_RETURN(1);
}

static float bits_float(uint32_t bits) {
    float f;
    memcpy(&f, &bits, sizeof f);
    return f;
}

static uint32_t float_bits(float f) {
    uint32_t bits;
    memcpy(&bits, &f, sizeof bits);
    return bits;
}

// 8004B264 (id, out) -> 1 if found, else 0: with out not 0, looks id up as 8004B0D8
// does (IdList803F2CC0_Find, then GetField0COrZero on the entry's word at +4), then
// takes the word at +8 of the word at +4 of the result and, when not 0, the object it
// names (GetField00: the word at +0 of it). When the object's word at +0 is not 0, out
// gets the three words at +0x3C of the object (their bits). When it is 0, out gets the
// three floats at +0xF8 of the structure named by the object's word at +0x148, each
// times 1000 / n, n being the word at 803E7CC0 (+0xB4 of the structure at 803E7C0C)
// taken as unsigned and rounded to single: one single-precision division, then three
// single-precision products. (n = 0 gives an infinite factor, as in the original.)
// Nothing is written when out or any step is 0. The original moves the three values
// through two copies in its stack frame and the float registers; the bits are kept, so
// only the three stores to out are made here.
//
// What the two kinds of object, the vectors and the global count are is not established;
// a speed scaled by a time step in milliseconds (1000 / n) is a guess.
//
// Time: 8 to enter, 8 to return; 1 and 2 around the lookup; 2 and 2 around the second
// call; 4 for the test of +8; 1 and 2 around GetField00; 3 for the test of the word at
// +0, then 38 (the `fdivs` counts 17) or 6; then 6 + 6 + 13. 16 with out 0, 19, 23, 27
// and 30 when a step gives 0, 96 for the scaled vector, 64 for the copied one.
// Frame 0x40 (open_frame): r31 at frame + 0x3C, r30 at + 0x38. The scaled path writes
// the integer-to-float conversion's two words at frame + 0x30 (0x43300000) and + 0x34
// (n); both paths then write the vector at frame + 0x20, 0 three times at + 8, the
// vector at + 8 and at + 0x14, in that order, then out.
void IdLookupScaledVec_8004B264(void) {
    uint32_t out = G_ARG(1);
    Frame f;
    g_charge(8);
    open_frame(&f, 0x40, out);
    if (out == 0) {
        g_charge(8);
        close_frame(&f);
        G_RETURN(0);
        return;
    }
    g_charge(1);
    g_call(ID_LIST_FIND);
    g_charge(2);
    if (g_gpr(3) == 0) {
        g_charge(8);
        close_frame(&f);
        G_RETURN(0);
        return;
    }
    g_charge(2);
    g_set_gpr(3, g_read32(g_gpr(3) + 4));
    g_call(GET_FIELD_0C_OR_ZERO);
    g_charge(2);
    if (g_gpr(3) == 0) {
        g_charge(8);
        close_frame(&f);
        G_RETURN(0);
        return;
    }
    g_charge(4);
    uint32_t r = g_read32(g_read32(g_gpr(3) + 4) + 8);
    if (r == 0) {
        g_charge(8);
        close_frame(&f);
        G_RETURN(0);
        return;
    }
    g_charge(1);
    g_set_gpr(3, r);
    g_call(GET_FIELD_00);
    g_charge(2);
    uint32_t obj = g_gpr(3);
    if (obj == 0) {
        g_charge(8);
        close_frame(&f);
        G_RETURN(0);
        return;
    }
    g_charge(3);
    uint32_t v0, v1, v2;
    if (g_read32(obj) == 0) {
        g_charge(38);
        uint32_t s = g_read32(obj + 0x148);
        uint32_t n = g_read32(BIG_STRUCT + 0xB4);
        g_write32(f.frame + 0x30, 0x43300000u);
        g_write32(f.frame + 0x34, n);
        float factor = g_single(1000.0 / (float)n);
        v0 = float_bits(g_single((double)bits_float(g_read32(s + 0xF8)) * factor));
        v1 = float_bits(g_single((double)bits_float(g_read32(s + 0xFC)) * factor));
        v2 = float_bits(g_single((double)bits_float(g_read32(s + 0x100)) * factor));
    } else {
        g_charge(6);
        v0 = g_read32(obj + 0x3C);
        v1 = g_read32(obj + 0x40);
        v2 = g_read32(obj + 0x44);
    }
    g_charge(6 + 6 + 13 + 8);
    static const uint32_t vec_at[3] = {0x20, 8, 0x14};
    for (int k = 0; k < 3; k++) {
        g_write32(f.frame + vec_at[k] + 0, v0);
        g_write32(f.frame + vec_at[k] + 4, v1);
        g_write32(f.frame + vec_at[k] + 8, v2);
        if (k == 0)
            for (int z = 0; z < 3; z++) g_write32(f.frame + 8, 0);
    }
    close_frame(&f);
    g_write32(out + 0, v0);
    g_write32(out + 4, v1);
    g_write32(out + 8, v2);
    G_RETURN(1);
}
