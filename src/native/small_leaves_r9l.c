// Small functions of 8019C9F4-801D9E60 that call nothing: copies of a word (and of a
// byte), getters of a field or of a field behind a pointer, functions that return their
// second argument or their first plus 0x10, three that return a constant address, a
// setter of three words, and a postfix step of an iterator over the ordered tree whose
// end node is 80238FC8. What the records are is not known unless a comment says so;
// the names say what is read and written.
//
// Callers named are all the direct `bl` sites in the binary (tools/blocks.py
// --callers); "no direct caller" means reached through a pointer. r3 is left alone by
// every VOID function here, as the original leaves it. Time: each block as the
// generated code charges it.
#include "guest/guest.h"
#include "native.h"

enum {
    TREE_END_80238FC8 = 0x80238FC8,    // the tree's end node (as in small_leaves_r8g.c)
    DATA_802375E0 = 0x802375E0,        // an address in .data, stored as the first word
    BSS_803B5D9C = 0x803B5D9C,         // an address in .bss, returned by 801B51DC
    FUNC_801B5E74 = 0x801B5E74,        // a function (a frame of 0x40, no direct caller)
    FUNC_801B56CC = 0x801B56CC,        // a function (a frame of 0x30, no direct caller)
};

// 8019C9F4 (dst, src): the word at dst = the word at src, then the byte at dst + 4 =
// the byte at src + 4 (read after the word is written). Caller: 8019C918 (in 8019C8C8).
// Time: 5.
void CopyWordAndByte4_8019C9F4(void) {
    uint32_t dst = G_ARG(0), src = G_ARG(1);
    g_charge(5);
    g_write32(dst, g_read32(src));
    g_write8(dst + 4, g_read8(src + 4));
}

// 8019DCD8 (dst, src): the word at dst = the word at src. Caller: 8019E1FC (in
// 8019E138). Time: 3.
void CopyWord_8019DCD8(void) {
    g_charge(3);
    g_write32(G_ARG(0), g_read32(G_ARG(1)));
}

// 8019DE24 (p) -> the word at p + 8. Caller: 8019E170 (in 8019E138). Time: 2.
void GetField08_8019DE24(void) {
    uint32_t p = G_ARG(0);
    g_charge(2);
    G_RETURN(g_read32(p + 8));
}

// 801A1BB8 (p, a, b): the words at p, p + 4 and p + 8 = 802375E0 (an address in .data;
// a table of the record's functions, by the look of it, not checked), a and b, in that
// order. Callers: 8019E9F0, 8019EF54, 8019F3C4, 801A0634, 801A0E68, 801A1CDC, 801CCD40.
// Time: 6.
void SetWords0To8_801A1BB8(void) {
    uint32_t p = G_ARG(0), a = G_ARG(1), b = G_ARG(2);
    g_charge(6);
    g_write32(p, DATA_802375E0);
    g_write32(p + 4, a);
    g_write32(p + 8, b);
}

// 801A2728 (pp) -> (the word at pp) + 8. Callers: 801A26FC (in 801A24DC), 801A32D8 (in
// 801A31B0). Time: 3.
void Deref0Plus8_801A2728(void) {
    uint32_t pp = G_ARG(0);
    g_charge(3);
    G_RETURN(g_read32(pp) + 8);
}

// 801A273C (p) -> the word at p. Callers: 801A26E4 (in 801A24DC), 801A32C0 (in
// 801A31B0). Time: 2.
void GetField00_801A273C(void) {
    uint32_t p = G_ARG(0);
    g_charge(2);
    G_RETURN(g_read32(p));
}

// 801A2910 (pp) -> (the word at pp) + 4. Callers: 801A26A4 (in 801A24DC), 801A3280 (in
// 801A31B0). Time: 3.
void Deref0Plus4_801A2910(void) {
    uint32_t pp = G_ARG(0);
    g_charge(3);
    G_RETURN(g_read32(pp) + 4);
}

// 801A291C (dst, src): the word at dst = the word at src. Callers: 801A2698 (in
// 801A24DC), 801A3274 (in 801A31B0). Time: 3.
void CopyWord_801A291C(void) {
    g_charge(3);
    g_write32(G_ARG(0), g_read32(G_ARG(1)));
}

// 801A29DC (out, it): a postfix step of the one-word iterator at `it` over the ordered
// tree whose end node is 80238FC8; the same steps as TreeIterator_PostStep_8019A724
// (small_leaves_r8g.c), at another address. node = the word at it. If the word at
// node + 8 is not the end node, the iterator goes to it and from there along the words
// at +0 until the next would be the end node (the leftmost node of the right subtree,
// if +8 is the right child and +0 the left). Otherwise it climbs: n = the word at
// node + 4 (the parent); while the iterator's node is the word at n + 8, the iterator
// takes n and n becomes the word at +4 of it; at the end the iterator takes n unless
// the word at +8 of its node is n (the case of the header node, by the look of it).
// Last, the old node is stored at out. The iterator's word is read again from memory
// each time, as the original does. Which child is which and what the header is are
// readings of the shape. Callers: 801A2668 (in 801A24DC), 801A3244 (in 801A31B0).
// Time: with a node at +8, 14 and 1 more for each further node along +0 (what the
// generated loop charges for its 4 instructions); otherwise 17, 3 for each step up
// (the generated loop's charge for its 7 instructions), and 1 more when the iterator
// is stored at the end.
void TreeIterator_PostStep_801A29DC(void) {
    uint32_t out = G_ARG(0), it = G_ARG(1);
    uint32_t node = g_read32(it);
    uint32_t n = g_read32(node + 8);
    if (n != TREE_END_80238FC8) {
        unsigned charge = 14;
        uint32_t below;
        while ((below = g_read32(n)) != TREE_END_80238FC8) {
            n = below;
            charge++;
        }
        g_charge(charge);
        g_write32(it, n);
    } else {
        unsigned charge = 17;
        n = g_read32(node + 4);
        uint32_t current;
        for (;;) {
            current = g_read32(it);
            if (current != g_read32(n + 8))
                break;
            g_write32(it, n);
            n = g_read32(g_read32(it) + 4);
            charge += 3;
        }
        if (g_read32(current + 8) != n) {
            g_charge(charge + 1);
            g_write32(it, n);
        } else {
            g_charge(charge);
        }
    }
    g_write32(out, node);
}

// 801A2A4C (dst, src): the word at dst = the word at src. Callers: 801A2640 (in
// 801A24DC), 801A321C (in 801A31B0), 801A3430 (in 801A3404). Time: 3.
void CopyWord_801A2A4C(void) {
    g_charge(3);
    g_write32(G_ARG(0), g_read32(G_ARG(1)));
}

// 801A91CC (p, value): the word at p = value. Callers: 801A9194 (in 801A9128),
// 801AE014 (in 801ADD88). Time: 2.
void SetField00_801A91CC(void) {
    g_charge(2);
    g_write32(G_ARG(0), G_ARG(1));
}

// 801AB0E4 (pp) -> (the word at pp) + 4. Caller: 801AD934 (in 801AD8B8). Time: 3.
void Deref0Plus4_801AB0E4(void) {
    uint32_t pp = G_ARG(0);
    g_charge(3);
    G_RETURN(g_read32(pp) + 4);
}

// 801AC008 (p) -> the word at p. Caller: 801ABF88 (in 801ABE38). Time: 2.
void GetField00_801AC008(void) {
    uint32_t p = G_ARG(0);
    g_charge(2);
    G_RETURN(g_read32(p));
}

// 801AC868 (dst, word_src, byte_src): the word at dst = the word at word_src, then the
// byte at dst + 4 = the byte at byte_src (read after the word is written). Caller:
// 801AC840 (in 801AC7EC). Time: 5.
void CopyWordAndByteFrom_801AC868(void) {
    uint32_t dst = G_ARG(0), word_src = G_ARG(1), byte_src = G_ARG(2);
    g_charge(5);
    g_write32(dst, g_read32(word_src));
    g_write8(dst + 4, g_read8(byte_src));
}

// 801AC87C (dst, src): the word at dst = the word at src, then the byte at dst + 4 =
// the byte at src + 4 (read after the word is written). Caller: 801AC830 (in 801AC7EC).
// Time: 5.
void CopyWordAndByte4_801AC87C(void) {
    uint32_t dst = G_ARG(0), src = G_ARG(1);
    g_charge(5);
    g_write32(dst, g_read32(src));
    g_write8(dst + 4, g_read8(src + 4));
}

// 801ACD8C (pp) -> (the word at pp) + 8. Callers: nine in 801AC890 (the first 801AC9B8)
// and 801ADD30 (in 801ADC08). Time: 3.
void Deref0Plus8_801ACD8C(void) {
    uint32_t pp = G_ARG(0);
    g_charge(3);
    G_RETURN(g_read32(pp) + 8);
}

// 801ACDA4 (p) -> p + 0x10. Callers: 801AC968, 801ACAC0, 801ACC84 (all in 801AC890).
// Time: 2.
void Plus10_801ACDA4(void) {
    uint32_t p = G_ARG(0);
    g_charge(2);
    G_RETURN(p + 0x10);
}

// 801ACDAC (unused, x) -> x. Callers: 801AC978, 801ACAD0, 801ACC94 (all in 801AC890).
// Time: 2.
void ReturnSecond_801ACDAC(void) {
    g_charge(2);
    G_RETURN(G_ARG(1));
}

// 801B51DC () -> 803B5D9C (an address in .bss). Callers: 801A9AB4, 801AA7D0, 801AA9CC,
// 801AAC60. Time: 3.
void Return803B5D9C_801B51DC(void) {
    g_charge(3);
    G_RETURN(BSS_803B5D9C);
}

// 801B617C () -> 801B5E74, the address of a function. No direct caller. Time: 3.
// NOT LISTED in natives.def: not a function but case 4 of the jump-table switch in the
// leaf 801B6138 (table at 80237EC0); it becomes dead code when 801B6138 is native.
void Return801B5E74_801B617C(void) {
    g_charge(3);
    G_RETURN(FUNC_801B5E74);
}

// 801B623C () -> 801B56CC, the address of a function. No direct caller. Time: 3.
// NOT LISTED in natives.def: not a function but case 20 of the jump-table switch in the
// leaf 801B6138 (table at 80237EC0); it becomes dead code when 801B6138 is native.
void Return801B56CC_801B623C(void) {
    g_charge(3);
    G_RETURN(FUNC_801B56CC);
}

// 801C5634 (p) -> the word at p + 8. No direct caller. Time: 2.
void GetField08_801C5634(void) {
    uint32_t p = G_ARG(0);
    g_charge(2);
    G_RETURN(g_read32(p + 8));
}

// 801C74B4 (p) -> p + 0x10. Callers: 801C70EC, 801C71F4 (in 801C70A0). Time: 2.
void Plus10_801C74B4(void) {
    uint32_t p = G_ARG(0);
    g_charge(2);
    G_RETURN(p + 0x10);
}

// 801C74BC (unused, x) -> x. Callers: 801C70FC, 801C71E4 (in 801C70A0). Time: 2.
void ReturnSecond_801C74BC(void) {
    g_charge(2);
    G_RETURN(G_ARG(1));
}

// 801C79DC (p) -> p + 0x10. Callers: 801C762C, 801C7734 (in 801C75E0), 801CE378 (in
// 801CE31C), 801CE498 (in 801CE43C). Time: 2.
void Plus10_801C79DC(void) {
    uint32_t p = G_ARG(0);
    g_charge(2);
    G_RETURN(p + 0x10);
}

// 801C79E4 (unused, x) -> x. Callers: 801C763C, 801C7724 (in 801C75E0). Time: 2.
void ReturnSecond_801C79E4(void) {
    g_charge(2);
    G_RETURN(G_ARG(1));
}

// 801CC44C (p) -> the word at p + 8. Caller: 801CBE60 (in 801CBD54). Time: 2.
void GetField08_801CC44C(void) {
    uint32_t p = G_ARG(0);
    g_charge(2);
    G_RETURN(g_read32(p + 8));
}

// 801D9E60 (p): the words at p + 0x3C, p + 0x40 and p + 0x44 = -1, 0 and 0, in that
// order. Caller: 801C4E88 (in 801C4D90). Time: 6.
void SetWords3CTo44_801D9E60(void) {
    uint32_t p = G_ARG(0);
    g_charge(6);
    g_write32(p + 0x3C, 0xFFFFFFFFu);
    g_write32(p + 0x40, 0);
    g_write32(p + 0x44, 0);
}
