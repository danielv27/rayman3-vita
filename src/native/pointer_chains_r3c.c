// Small functions that read through other functions' results and fill result records.
//
// Several of them write a 16-byte record: a value at +0 (or three words at +0..+8) and a
// kind code at +0xC: 0xB after a single word, 0x15 after three words. That the code at
// +0xC names the kind of the value is a guess from those writes (and from 80135554, not
// native yet, which turns kind 8 into kind 6 while converting a float to an integer);
// what the kinds are is not known.
//
// Originals: 800FFB78 (28 instructions), 801033D4 (9), 80106D70 (28), 80116BD4 (11),
// 80116C18 (27), 80116C84 (27), 80134A80 (33), 80134F08 (23). Each charges its own blocks
// as the generated code does; the callees pass their own time. Each builds the original's
// stack frame around its calls (docs/NATIVE.md, "The stack frame").
#include "guest/guest.h"
#include "native.h"

enum {
    GET_WORD4 = 0x8006C4CC,             // GetWord4_8006C4CC: (p) -> word at p + 4
    GET_WORD0 = 0x8006C4D4,             // GetWord0_8006C4D4: (p) -> word at p
    GET_FIELD00 = 0x8004AC4C,           // GetField00: (p) -> word at p
    FIELD_ADDRESS34 = 0x8002CB28,       // FieldAddress34: (p) -> p + 0x34
    COPY_THREE_WORDS = 0x8006BC00,      // CopyThreeWords: (to, from)
    GET_WORD_803E8210 = 0x8003CE2C,     // GetWord803E8210: () -> word at 803E8210
    GET_FIELD04 = 0x8003CE24,           // GetField04: (p) -> word at p + 4
    GET_FIELD0C_OR_ZERO = 0x8004ED44,   // GetField0COrZero: (p) -> p ? word at p + 0xC : 0

    KIND_WORD = 0xB,
    KIND_THREE_WORDS = 0x15,
};

// The original's stack frame, as enter_frame, save_reg and load_reg in calls_r11d.c. The
// prologue's stwu and saved return address: the back chain at sp - size, g_lr() at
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

// 800FFB78: (p) -> a word found through three links, or 0. If p is 0, 0. Else
// q = word at +8 of GetWord4_8006C4CC(p) (p->[+4]->[+8]); if q is 0, 0. Else
// r = GetField00(q) (q->[+0]); if r is 0, 0. If bit 0x4 of r's word at +0xC is clear, 0;
// else r's word at +0x27C. What the structures and the flag are is not known.
// Frame 0x10 bytes (on every path): the back chain and the return address, no saved
// register.
void Field27CIfFlag4_800FFB78(void) {
    uint32_t sp = enter_frame(0x10);
    if (G_ARG(0) == 0) {
        g_charge(5 + 2 + 5);
        g_set_gpr(1, sp);
        G_RETURN(0);
        return;
    }
    g_charge(5 + 1);
    g_call(GET_WORD4);
    uint32_t q = g_read32(g_gpr(3) + 8);
    if (q == 0) {
        g_charge(3 + 2 + 5);
        g_set_gpr(1, sp);
        G_RETURN(0);
        return;
    }
    g_charge(3 + 1);
    g_set_gpr(3, q);
    g_call(GET_FIELD00);
    g_set_gpr(1, sp);
    uint32_t r = g_gpr(3);
    if (r == 0) {
        g_charge(2 + 2 + 5);
        G_RETURN(0);
        return;
    }
    if ((g_read32(r + 0xC) & 0x4) == 0) {
        g_charge(2 + 3 + 2 + 5);
        G_RETURN(0);
        return;
    }
    g_charge(2 + 3 + 1 + 5);
    G_RETURN(g_read32(r + 0x27C));
}

// 801033D4: (p) -> the word at +0 of GetWord4_8006C4CC(p), i.e. p->[+4]->[+0].
// Frame 0x10 bytes: the back chain and the return address, no saved register.
void GetWord4Word0_801033D4(void) {
    uint32_t sp = enter_frame(0x10);
    g_charge(4);
    g_call(GET_WORD4);
    g_set_gpr(1, sp);
    g_charge(6);
    G_RETURN(g_read32(g_gpr(3)));
}

// 80106D70: (obj, out) -> 1. Copies the three words at FieldAddress34(obj's word at
// +0x24) (that is, at +0x34 of the structure obj +0x24 points to) to out +0, +4, +8,
// calling FieldAddress34 again before each word and reading obj +0x24 again each time,
// as the original does; then stores 0x15 at out +0xC. Three words and their own kind
// suggest a vector (three floats, moved as bits), but that is a guess.
// Frame 0x10 bytes: the back chain, the return address, r31 saved at +0xC and r30 at +8
// (r31 = out, r30 = obj during the calls).
void TypedValue_SetThreeWordsFrom34_80106D70(void) {
    uint32_t obj = G_ARG(0), out = G_ARG(1);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, out);
    save_reg(30, frame + 8);
    g_set_gpr(30, obj);
    g_charge(9);
    g_set_gpr(3, g_read32(obj + 0x24));
    g_call_from(FIELD_ADDRESS34, 0x80106D90u);
    g_charge(4);
    g_write32(out + 0, g_read32(g_gpr(3) + 0));
    g_set_gpr(3, g_read32(obj + 0x24));
    g_call_from(FIELD_ADDRESS34, 0x80106DA0u);
    g_charge(4);
    g_write32(out + 4, g_read32(g_gpr(3) + 4));
    g_set_gpr(3, g_read32(obj + 0x24));
    g_call_from(FIELD_ADDRESS34, 0x80106DB0u);
    g_charge(12);
    g_write32(out + 8, g_read32(g_gpr(3) + 8));
    g_write32(out + 0xC, KIND_THREE_WORDS);
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 8);
    g_set_gpr(1, sp);
    G_RETURN(1);
}

// 80116BD4: (from, to) -> nothing. CopyThreeWords(to, from + 4): the three words at
// from +4..+0xC to to +0..+8. r3 ends as `to`, as in the original (the callee leaves it).
// In the scripted program, its one direct caller (80115EA4) does not read r3.
// Frame 0x10 bytes: the back chain and the return address, no saved register.
void CopyThreeWordsFrom4_80116BD4(void) {
    uint32_t from = G_ARG(0), to = G_ARG(1);
    uint32_t sp = enter_frame(0x10);
    g_charge(7);
    g_set_gpr(5, from);
    g_set_gpr(3, to);
    g_set_gpr(4, from + 4);
    g_call(COPY_THREE_WORDS);
    g_set_gpr(1, sp);
    g_charge(5);
}

// 80116C18: (p, keep, out) -> keep. If GetWord0_8006C4D4(p) (p's word at +0) is 2,
// stores GetWord4_8006C4CC(p) (p's word at +4) at out +0, else 0; then 0xB at out +0xC.
// Returns its second argument unchanged. What kind 2 of p is, is not known.
// Frame 0x20 bytes: the back chain, the return address, r31, r30, r29 saved at +0x1C,
// +0x18, +0x14 (r31 = out, r30 = keep, r29 = p during the calls).
void TypedValue_SetWord4IfKind2_80116C18(void) {
    uint32_t p = G_ARG(0), keep = G_ARG(1), out = G_ARG(2);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    g_set_gpr(31, out);
    save_reg(30, frame + 0x18);
    g_set_gpr(30, keep);
    save_reg(29, frame + 0x14);
    g_set_gpr(29, p);
    g_charge(10);
    g_call(GET_WORD0);
    uint32_t value;
    if (g_gpr(3) != 2) {
        g_charge(2 + 2);
        value = 0;
    } else {
        g_charge(2 + 2);
        g_set_gpr(3, p);
        g_call(GET_WORD4);
        value = g_gpr(3);
    }
    g_charge(12);
    g_write32(out + 0, value);
    g_write32(out + 0xC, KIND_WORD);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    load_reg(29, frame + 0x14);
    g_set_gpr(1, sp);
    G_RETURN(keep);
}

// 80116C84: (unused, keep, out) -> keep. Like 80116C18, with p taken from a global
// instead of an argument: p = GetField04(GetWord803E8210()), the word at +4 of the
// structure whose address is at 803E8210. If p's word at +0 is 2, stores p's word at +4
// (p fetched again through the same two calls) at out +0, else 0; then 0xB at out +0xC.
// The first argument is not read.
// Frame 0x10 bytes: the back chain, the return address, r31 saved at +0xC and r30 at +8
// (r31 = out, r30 = keep during the calls).
void TypedValue_SetGlobalWord4IfKind2_80116C84(void) {
    uint32_t keep = G_ARG(1), out = G_ARG(2);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, out);
    save_reg(30, frame + 8);
    g_set_gpr(30, keep);
    g_charge(8);
    g_call_from(GET_WORD_803E8210, 0x80116CA0u);
    g_charge(1);
    g_call_from(GET_FIELD04, 0x80116CA4u);
    g_charge(1);
    g_call(GET_WORD0);
    uint32_t value;
    if (g_gpr(3) != 2) {
        g_charge(2 + 2);
        value = 0;
    } else {
        g_charge(2 + 1);
        g_call_from(GET_WORD_803E8210, 0x80116CBCu);
        g_charge(1);
        g_call_from(GET_FIELD04, 0x80116CC0u);
        g_charge(1);
        g_call(GET_WORD4);
        value = g_gpr(3);
    }
    g_charge(11);
    g_write32(out + 0, value);
    g_write32(out + 0xC, KIND_WORD);
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 8);
    g_set_gpr(1, sp);
    G_RETURN(keep);
}

// 80134A80: (pp, unused, out) -> p != 0, where p is the word at pp. Stores at out +0 the
// word at p +4 if p is not 0 and p's word at +0 is 2 (read with GetWord0_8006C4D4 and
// GetWord4_8006C4CC), else 0; then 0xB at out +0xC. The second argument is not read.
// Frame 0x10 bytes (on every path): the back chain, the return address, r31 saved at
// +0xC and r30 at +8 (r31 = p, r30 = out during the calls).
void TypedValue_SetFromPointerIfKind2_80134A80(void) {
    uint32_t out = G_ARG(2);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    save_reg(30, frame + 8);
    g_set_gpr(30, out);
    uint32_t p = g_read32(G_ARG(0));
    g_set_gpr(31, p);
    uint32_t value;
    if (p == 0) {
        g_charge(9 + 2);
        value = 0;
    } else {
        g_charge(9 + 2);
        g_set_gpr(3, p);
        g_call(GET_WORD0);
        if (g_gpr(3) != 2) {
            g_charge(2 + 2);
            value = 0;
        } else {
            g_charge(2 + 2);
            g_set_gpr(3, p);
            g_call(GET_WORD4);
            value = g_gpr(3);
        }
    }
    g_write32(out + 0, value);
    g_write32(out + 0xC, KIND_WORD);
    g_charge(5 + (p == 0 ? 2 : 1) + 7);
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 8);
    g_set_gpr(1, sp);
    G_RETURN(p != 0);
}

// 80134F08: (out, unused, pp) -> 1. Let p be the word at pp. If p is not 0 and p's word
// at +4 (q) is not 0, stores GetField0COrZero(q) (q's word at +0xC) at out; else stores 0.
// Only the word at out +0 is written (no kind code). The second argument is not read.
// Frame 0x10 bytes (on every path): the back chain, the return address, r31 saved at
// +0xC; r31 = out during the call.
void StoreLinkedField0C_80134F08(void) {
    uint32_t out = G_ARG(0);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, out);
    uint32_t p = g_read32(G_ARG(2));
    if (p == 0) {
        g_charge(8 + 3 + 6);
        g_write32(out, 0);
        load_reg(31, frame + 0xC);
        g_set_gpr(1, sp);
        G_RETURN(1);
        return;
    }
    uint32_t q = g_read32(p + 4);
    if (q == 0) {
        g_charge(8 + 3 + 3 + 6);
        g_write32(out, 0);
        load_reg(31, frame + 0xC);
        g_set_gpr(1, sp);
        G_RETURN(1);
        return;
    }
    g_charge(8 + 3 + 1);
    g_set_gpr(4, p);
    g_set_gpr(3, q);
    g_call(GET_FIELD0C_OR_ZERO);
    g_charge(3 + 6);
    g_write32(out, g_gpr(3));
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
    G_RETURN(1);
}
