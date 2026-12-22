// Small functions of 800CB000-80155000 that share nothing but their size: a scaled
// vector add, an initialiser, a 128-byte swap between two buffers chosen by a code, two
// stores through an output pointer, a search of a linked list by key, a record update,
// a walk to the n-th node of a list, field accessors and a word stored byte by byte.
//
// Time: each path's blocks as the generated code charges them
// (gen/dolrecomp/generated/chunks/); the block with a `bl` is charged before the call,
// and the callee passes its own time. Stack frames the originals build for their saved
// registers are below the caller's stack pointer and not reproduced in the functions
// that call nothing; those that call others (800EB8EC, 800F74C8, 80139FB8) build the
// original's frame (docs/NATIVE.md, "The stack frame"), described at each, and the one
// temporary whose address goes to a callee (80139FB8) is written where the original has it.
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    VEC4_FROM_VEC3_W1_800EB988 = 0x800EB988,
    COPY_WORDS_THEN_STRIDED_BYTES_800FF600 = 0x800FF600,  // (dst, src, n)
    COPY_WORD_TO_80139D14 = 0x80139D14,
    SET_LINK68_AND_MODE6C_80139D54 = 0x80139D54,
    STORE_WORD_80139D20 = 0x80139D20,
    WORD_805D9040 = 0x805D9040,  // a float in .sbss/.sdata, copied by 800EB8EC
    BUFFER_803F2B40 = 0x803F2B40,  // two 128-byte buffers (.bss), 256 bytes apart
    BUFFER_803F2C40 = 0x803F2C40,
};

static float load_float(uint32_t addr) {
    uint32_t bits = g_read32(addr);
    float value;
    memcpy(&value, &bits, sizeof value);
    return value;
}

static void store_float(uint32_t addr, float value) {
    uint32_t bits;
    memcpy(&bits, &value, sizeof bits);
    g_write32(addr, bits);
}

// 800CBF04 (v, w, f1): v[i] = w[i] * f1 + v[i] for i = 0..2, three floats, each a fused
// multiply-add (one rounding), each stored before the next is read. f1 is used as a
// single (the callers seen pass one). No call; 13. Its direct callers: 800CB0C4,
// 800CB0E8, 800CB10C, 800CB120, 800CB134, 800CB3B0, 800CB3C4.
void Vec3_AddScaled_800CBF04(void) {
    uint32_t v = G_ARG(0), w = G_ARG(1);
    float k = (float)g_fpr(1);
    g_charge(13);
    for (uint32_t i = 0; i < 3; i++) {
        float a = load_float(w + 4 * i);
        store_float(v + 4 * i, g_fmadds(a, k, load_float(v + 4 * i)));
    }
}

// 800EB8EC (p, r4, r5): sets the byte at p + 0x18 to 0, calls
// Vec4FromVec3W1_800EB988 (p + 4, r4, r5 as they came), then stores r5 at p + 0x14 and
// the word at 805D9040 (a float, copied as it is) at p + 0. Which object p is, is not
// known. r3 is left as the callee leaves it. Time: 11 before the call, 10 after (the
// function's first block is charged in one generated file and its second in the next).
// 26 direct callers in 800DDA5C-800E9868.
// Frame 0x10: the back chain, the return address, r31 and r30 saved at sp - 4 and sp - 8
// and holding r5 and p during the call.
void Init_800EB8EC(void) {
    uint32_t p = G_ARG(0), r5 = G_ARG(2);
    g_charge(11);
    uint32_t sp = g_gpr(1), saved30 = g_gpr(30), saved31 = g_gpr(31);
    g_write32(sp - 0x10, sp);
    g_write32(sp + 4, g_lr());
    g_write32(sp - 4, saved31);
    g_set_gpr(31, r5);
    g_write32(sp - 8, saved30);
    g_set_gpr(30, p);
    g_set_gpr(1, sp - 0x10);
    g_write8(p + 0x18, 0);
    g_set_gpr(3, p + 4);
    g_call(VEC4_FROM_VEC3_W1_800EB988);
    g_set_gpr(31, saved31);
    g_set_gpr(30, saved30);
    g_set_gpr(1, sp);
    g_charge(10);
    g_write32(p + 0x14, r5);
    g_write32(p + 0, g_read32(WORD_805D9040));
}

// 800F74C8 (r3, q) -> q: by the signed word at q - 0xC: 0x26B copies the 128 bytes at
// 803F2C40 to 803F2B40, 0x26A the other way round, through
// CopyWordsThenStridedBytes_800FF600 (dst, src, 128); any other code, nothing. Time:
// 0x26B, 14 before the call and 7 after; 0x26A, 17 and 8; above 0x26B, 16; below 0x26A,
// 19. No direct caller (reached through a pointer).
// Frame 0x10, on every path: the back chain, the return address, r31 saved at sp - 4 and
// holding q during the call; the two calls are named by their sites.
void SwapBufferByCode_800F74C8(void) {
    uint32_t q = G_ARG(1);
    uint32_t sp = g_gpr(1), saved31 = g_gpr(31);
    g_write32(sp - 0x10, sp);
    g_write32(sp + 4, g_lr());
    g_write32(sp - 4, saved31);
    g_set_gpr(31, q);
    g_set_gpr(1, sp - 0x10);
    int32_t code = (int32_t)g_read32(q - 0xC);
    if (code == 0x26B) {
        g_charge(14);
        g_set_gpr(3, BUFFER_803F2B40);
        g_set_gpr(4, BUFFER_803F2C40);
        g_set_gpr(5, 0x80);
        g_call_from(COPY_WORDS_THEN_STRIDED_BYTES_800FF600, 0x800F7528);
        g_charge(7);
    } else if (code > 0x26B) {
        g_charge(16);
    } else if (code == 0x26A) {
        g_charge(17);
        g_set_gpr(3, BUFFER_803F2C40);
        g_set_gpr(4, BUFFER_803F2B40);
        g_set_gpr(5, 0x80);
        g_call_from(COPY_WORDS_THEN_STRIDED_BYTES_800FF600, 0x800F750C);
        g_charge(8);
    } else {
        g_charge(19);
    }
    G_RETURN(q);
    g_set_gpr(31, saved31);
    g_set_gpr(1, sp);
}

// 80116D68 (r3, r4, out) -> r4: stores 0 at out + 0 and 10 at out + 0xC. No call; 6. No
// direct caller (reached through a pointer).
void ZeroAndTen_80116D68(void) {
    uint32_t out = G_ARG(2);
    g_charge(6);
    g_write32(out + 0, 0);
    g_write32(out + 0xC, 10);
    G_RETURN(G_ARG(1));
}

// 80135054 (dst, r4, src) -> 1: copies the word at src to dst. No call; 4. No direct
// caller (reached through a pointer).
void CopyWordReturnOne_80135054(void) {
    g_charge(4);
    g_write32(G_ARG(0), g_read32(G_ARG(2)));
    G_RETURN(1);
}

// 80137A00 (list, key, out) -> 0 or -1: walks the singly linked list whose first node is
// the word at list (next node at +0) for the first node whose word at +0xC equals key;
// stores that node's word at +0x10 at out and returns 0. -1 when list or key is 0 or no
// node matches. Time: list 0, 4; key 0, 6; otherwise 8, 6 for each node passed, then 7
// when found or 2 when not. Its only direct caller: 80138CAC.
void List_FindValue_80137A00(void) {
    uint32_t list = G_ARG(0), key = G_ARG(1), out = G_ARG(2);
    if (list == 0) {
        g_charge(4);
        G_RETURN(0xFFFFFFFFu);
        return;
    }
    if (key == 0) {
        g_charge(6);
        G_RETURN(0xFFFFFFFFu);
        return;
    }
    unsigned charge = 8;
    for (uint32_t node = g_read32(list); node != 0; node = g_read32(node)) {
        if (g_read32(node + 0xC) == key) {
            g_write32(out, g_read32(node + 0x10));
            g_charge(charge + 7);
            G_RETURN(0);
            return;
        }
        charge += 6;
    }
    g_charge(charge + 2);
    G_RETURN(0xFFFFFFFFu);
}

// 80139C10 (p, src): copies four words from src to p + 4..p + 0x10 (two read, two
// written, twice) and adds 1 to the word at p + 0x5C. r3 is left as p. No call; 12.
// Its direct callers: 800600FC, 80092740, 800A00D4, 800A0AB8, 800A0D1C, 800A1640,
// 8011FEA4.
void SetFourWordsAndCount_80139C10(void) {
    uint32_t p = G_ARG(0), src = G_ARG(1);
    g_charge(12);
    for (uint32_t i = 0; i < 4; i += 2) {
        uint32_t a = g_read32(src + 4 * i), b = g_read32(src + 4 * i + 4);
        g_write32(p + 4 + 4 * i, a);
        g_write32(p + 8 + 4 * i, b);
    }
    g_write32(p + 0x5C, g_read32(p + 0x5C) + 1);
}

// 80139FB8 (obj, n): when the word at obj + 0x4C is not 0, walks the list that starts at
// the word at obj + 0x48 (next node at +8) to its n-th node, counting from 1 (stopping
// at the end of the list), and makes that node, or the first node when the walk ran off
// the end, the word at obj + 0x4C. Then CopyWordTo_80139D14 (obj, &count),
// SetLink68AndMode6C_80139D54 (obj, the word at (obj + 0x4C)) and StoreWord_80139D20
// (obj, count), with count read again after the first call. count lives in the stack
// frame (r1 - 0x20 + 8), whose address goes to the first callee; r1 is the frame during
// the calls, as in the original, and put back afterwards. Time: 0 at +0x4C, 10 + 6.
// Otherwise 12, 9 for each node passed, then 9 more when the walk stopped at a node (2
// to test it, 3 to compare, 2 + 2 after) and 5 when it ran off the end (2 + 2 + 1);
// then 4 before the first call, 4 before the second, 3 before the third and 6 after.
// Direct callers: 8009408C, 8011FFF0.
// Frame 0x20, on every path: the back chain, the return address, r31 saved at sp - 4
// and holding obj during the calls, count at frame + 8.
void List_SelectNth_80139FB8(void) {
    uint32_t obj = G_ARG(0);
    int32_t n = (int32_t)G_ARG(1);
    uint32_t sp = g_gpr(1), frame = sp - 0x20, count_at = frame + 8;
    uint32_t saved31 = g_gpr(31);
    g_write32(frame, sp);
    g_write32(sp + 4, g_lr());
    g_write32(sp - 4, saved31);
    g_write32(count_at, 1);
    if (g_read32(obj + 0x4C) == 0) {
        g_charge(16);
        return;
    }
    g_set_gpr(31, obj);
    unsigned charge = 12;
    int32_t count = 1;
    uint32_t node = g_read32(obj + 0x48);
    while (node != 0 && count != n) {
        count++;
        g_write32(count_at, (uint32_t)count);
        node = g_read32(node + 8);
        charge += 9;
    }
    uint32_t selected;
    if (node != 0) {
        charge += 2 + 3 + 2 + 2;
        selected = node;
    } else {
        charge += 2 + 2 + 1;
        selected = g_read32(obj + 0x48);
    }
    g_write32(obj + 0x4C, selected);
    g_charge(charge + 4);
    g_set_gpr(1, frame);
    g_set_gpr(3, obj);
    g_set_gpr(4, count_at);
    g_call(COPY_WORD_TO_80139D14);
    g_charge(4);
    g_set_gpr(3, obj);
    g_set_gpr(4, g_read32(g_read32(obj + 0x4C)));
    g_call(SET_LINK68_AND_MODE6C_80139D54);
    g_charge(3);
    g_set_gpr(3, obj);
    g_set_gpr(4, g_read32(count_at));
    g_call(STORE_WORD_80139D20);
    g_set_gpr(31, saved31);
    g_set_gpr(1, sp);
    g_charge(6);
}

// Field accessors of one structure (its callers are all in 8009FFB0).
// 8013BA0C (p) -> the halfword at p + 0x1C. No call; 2. Caller: 800A0118.
void GetHalf1C_8013BA0C(void) {
    g_charge(2);
    G_RETURN(g_read16(G_ARG(0) + 0x1C));
}
// 8013BA14 (p) -> the halfword at p + 0x1E. No call; 2. Caller: 800A00E8.
void GetHalf1E_8013BA14(void) {
    g_charge(2);
    G_RETURN(g_read16(G_ARG(0) + 0x1E));
}
// 8013BA1C (p) -> the word at p + 0x14. No call; 2. Caller: 800A00B8.
void GetWord14_8013BA1C(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0) + 0x14));
}
// 8013BA24 (p, value): stores value at p + 0x14. r3 is left as p. No call; 2. Caller:
// 800A00C4.
void SetWord14_8013BA24(void) {
    g_charge(2);
    g_write32(G_ARG(0) + 0x14, G_ARG(1));
}

// 80154D5C (v, p): stores the word v at p as bytes 2, 1, 0, 3 of v counted from the low
// end (bits 16-23, 8-15, 0-7, then 24-31), in that order: an ARGB word written as RGBA,
// perhaps (a guess). r3 is left as v. No call; 8. 11 direct callers in
// 801555A8-8015CAE4.
void StoreWordRotated_80154D5C(void) {
    uint32_t v = G_ARG(0), p = G_ARG(1);
    g_charge(8);
    g_write8(p + 0, (uint8_t)(v >> 16));
    g_write8(p + 1, (uint8_t)(v >> 8));
    g_write8(p + 2, (uint8_t)v);
    g_write8(p + 3, (uint8_t)(v >> 24));
}
