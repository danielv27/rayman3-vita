// Functions of 80186AE4-80189F34 around the word readers and stores of 80186988-80189C4C:
// a word read through a call and an offset added, a word copied through StoreWord,
// two-word copies. They look like the accessors of small containers (an iterator's
// node and the address of a field in it); what the containers are is not known.
//
// Callers named are all the direct `bl` sites in the binary (tools/blocks.py
// --callers). Those that call others build the original's stack frame around their
// calls (since round 12; docs/NATIVE.md, "The stack frame"): the back chain, the return
// address, the saved registers in their slots and holding the original's values during
// the call, r1 lowered to the frame. Time: each block as the generated code
// charges it, the block with the `bl` before the call; the callee passes its own.
#include "guest/guest.h"
#include "native.h"

enum {
    READ_WORD_80186988 = 0x80186988,       // native: ReadWord_80186988 (p) -> word at p
    NOTHING_80186BD4 = 0x80186BD4,         // native: Nothing_80186BD4, a bare return
    COPY_WORD_80186BFC = 0x80186BFC,       // native: CopyWordReturnP_80186BFC (p, src) -> p
    STORE_WORD_801875A4 = 0x801875A4,      // native: StoreWord (p, value)
    READ_WORD_80188EE4 = 0x80188EE4,       // native: ReadWord_80188EE4 (p) -> word at p
    READ_WORD_80189484 = 0x80189484,       // native: ReadWord_80189484 (p) -> word at p
    READ_WORD_80189C4C = 0x80189C4C,       // native: ReadWord_80189C4C (p) -> word at p
};

// The original's prologue: the back chain at sp - size, the return address at sp + 4,
// r1 lowered to the frame. Returns the caller's sp.
static uint32_t enter_frame(uint32_t size) {
    uint32_t sp = g_gpr(1);
    g_write32(sp - size, sp);
    g_write32(sp + 4, g_lr());
    g_set_gpr(1, sp - size);
    return sp;
}

// Calls reader (r3 as it comes) and returns its result + offset. Time: 4 before the
// call, 6 after. Frame 0x10 bytes, no saved register.
static void read_and_add(uint32_t reader, uint32_t offset) {
    g_charge(4);
    uint32_t sp = enter_frame(0x10);
    g_call(reader);
    g_set_gpr(1, sp);
    g_charge(6);
    G_RETURN(g_gpr(3) + offset);
}

// Calls StoreWord (p, the word at q) and returns p. Time: 7 before the call, 7 after.
// Frame 0x10 bytes: r31 saved at +0xC and = p during the call.
static void store_word_from(void) {
    uint32_t p = G_ARG(0), saved31 = g_gpr(31);
    g_charge(7);
    uint32_t sp = enter_frame(0x10);
    g_write32(sp - 0x10 + 0xC, saved31);
    g_set_gpr(31, p);
    g_set_gpr(4, g_read32(G_ARG(1)));
    g_call(STORE_WORD_801875A4);
    g_set_gpr(31, saved31);
    g_set_gpr(1, sp);
    g_charge(7);
    G_RETURN(p);
}

// 80186AE4 (p) -> (the word at p) + 8, the word read by ReadWord_80186988. Callers:
// 80186AB0 (in 80186990), 80186ECC (in 80186E68), 80187208, 80187240, 80187254 (in
// 80187130). Time: 4 + 6.
void ReadWordPlus8_80186AE4(void) { read_and_add(READ_WORD_80186988, 8); }

// 80186BB0 (unused, q) -> q: calls Nothing_80186BD4 with r3 = q (it does nothing) and
// returns what it leaves in r3, which is q. Callers: 80186B74 (in 80186B28), 80186C8C
// (in 80186C30). Time: 5 before the call, 5 after. Frame 0x10 bytes, no saved register.
void ReturnSecond_80186BB0(void) {
    g_charge(5);
    uint32_t sp = enter_frame(0x10);
    g_set_gpr(3, G_ARG(1));
    g_call(NOTHING_80186BD4);
    g_set_gpr(1, sp);
    g_charge(5);
}

// 801874FC (p) -> (the word at p) + 4, the word read by ReadWord_80186988. Caller:
// 8018748C (in 80187474, the only one). Time: 4 + 6.
void ReadWordPlus4_801874FC(void) { read_and_add(READ_WORD_80186988, 4); }

// 80187950 (p, q) -> p: CopyWordReturnP_80186BFC (p, q) copies the word at q to p, then
// the byte at q + 4 is copied to p + 4: a record of a word and a byte. Caller: 801877CC
// (in 801877A8, the only one). Time: 8 before the call, 10 after.
// Frame 0x10 bytes: r31 saved at +0xC, r30 at +8; r31 = q, r30 = p during the call.
void CopyWordAndByte_80187950(void) {
    uint32_t p = G_ARG(0), q = G_ARG(1);
    uint32_t saved31 = g_gpr(31), saved30 = g_gpr(30);
    g_charge(8);
    uint32_t sp = enter_frame(0x10);
    g_write32(sp - 0x10 + 0xC, saved31);
    g_set_gpr(31, q);
    g_write32(sp - 0x10 + 8, saved30);
    g_set_gpr(30, p);
    g_call(COPY_WORD_80186BFC);
    g_set_gpr(31, saved31);
    g_set_gpr(30, saved30);
    g_set_gpr(1, sp);
    g_charge(10);
    g_write8(p + 4, g_read8(q + 4));
    G_RETURN(p);
}

// 80187994 (dst, a, b): the word at dst = the word at a, then the word at dst + 4 = the
// word at b. r3 is left as it came. Caller: 8018648C (in 801863FC, the only one).
// Time: 5.
void SetPairFromTwo_80187994(void) {
    uint32_t dst = G_ARG(0), a = G_ARG(1), b = G_ARG(2);
    g_charge(5);
    g_write32(dst, g_read32(a));
    g_write32(dst + 4, g_read32(b));
}

// 801879A8 (dst, src): copies two words from src to dst, the first written before the
// second is read. r3 is left as it came. Caller: 801872F0 (in 801872B8, the only one).
// Time: 5.
void CopyPair_801879A8(void) {
    uint32_t dst = G_ARG(0), src = G_ARG(1);
    g_charge(5);
    g_write32(dst, g_read32(src));
    g_write32(dst + 4, g_read32(src + 4));
}

// 80189134 (p) -> (the word at p) + 4, the word read by ReadWord_80188EE4. Callers:
// 80188FB4 (in 80188EEC), 801C9614 (in 801C9550). Time: 4 + 6.
void ReadWordPlus4_80189134(void) { read_and_add(READ_WORD_80188EE4, 4); }

// 80189158 (p, q) -> p: StoreWord (p, the word at q), a word copy. Callers: 80188FA8 (in
// 80188EEC), 80189200 (in 8018918C), 8018924C, 80189260 (in 8018922C), 801C9608 (in
// 801C9550). Time: 7 + 7.
void CopyWordReturnP_80189158(void) { store_word_from(); }

// 801895E0 (p) -> (the word at p) + 8, the word read by ReadWord_80189484. Callers:
// 801895AC (in 8018948C), 801899C8 (in 80189964), 801C94EC (in 801C93D0). Time: 4 + 6.
void ReadWordPlus8_801895E0(void) { read_and_add(READ_WORD_80189484, 8); }

// 801896D4 (p) -> (the word at p) + 4, the word read by ReadWord_80189484. Callers:
// 80189554 (in 8018948C), 801C9494 (in 801C93D0). Time: 4 + 6.
void ReadWordPlus4_801896D4(void) { read_and_add(READ_WORD_80189484, 4); }

// 801896F8 (p, q) -> p: StoreWord (p, the word at q), a word copy. Callers: 80189548 (in
// 8018948C), 801897A0 (in 8018972C), 801897EC, 80189800 (in 801897CC), 801C9488 (in
// 801C93D0). Time: 7 + 7.
void CopyWordReturnP_801896F8(void) { store_word_from(); }

// 80189F10 (p) -> (the word at p) + 4, the word read by ReadWord_80189C4C. Callers:
// 80189D1C (in 80189C54), 80193C8C (in 80193C6C), 80193F28 (in 80193E5C). Time: 4 + 6.
void ReadWordPlus4_80189F10(void) { read_and_add(READ_WORD_80189C4C, 4); }
