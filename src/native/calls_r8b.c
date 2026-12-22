// Four functions of round 8 batch b that call one other function each: a rescale by a
// percentage, two guarded reads through a getter, and the sixth wrapper of the
// entry-record readers.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them; the block with the call is charged
// before it, and the callee passes its own time. Each builds the original's stack frame
// (docs/NATIVE.md, "The stack frame"), on every path, also one that makes no call.
#include "guest/guest.h"
#include "native.h"

enum {
    GET_BYTE89_80041FD8 = 0x80041FD8,          // (p) -> the byte at p + 0x89
    GET_FIELD00_8004AC4C = 0x8004AC4C,         // (p) -> the word at p + 0
    GET_FIELD0_8004E07C = 0x8004E07C,          // (p) -> the word at p + 0
    ENTRY_RECORD_BYTE6_8005A71C = 0x8005A71C,  // (a, b) -> a byte of an entry's record
    WORD_803E7C78 = 0x803E7C78,                // a word (.bss), +0x6C of 803E7C0C
    CURRENT_805D8560 = 0x805D8560,             // a word (.sbss, r13 - 0x6A20)
};

// stwu r1, -size(r1) and the return address at sp + 4, as the prologue writes them;
// r1 = the frame. Returns the caller's sp.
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

// 80047214 (p, n): the sibling of RescaleByByteF0_800471A0 (stores_r7a.c) with the new
// rate given as a percentage. b = GetByte89_80041FD8 (the word at p + 4), called with
// r4 still holding n; d = the low byte of (n * b, as 32 bits, b's low byte sign-
// extended) / 100, the division unsigned (done as the high word of a multiply by
// 0x51EB851F, shifted right by 5). When d is above 1, the word w at p + 0xC8 is
// rescaled against the word g at 803E7C78: w = g - (old byte at p + 0xF0) * (g - w) / d,
// all 32-bit unsigned, and d goes to the byte at p + 0xF0. When d is 0 or 1 nothing is
// stored. That w is a time stamp kept relative to g with the byte as a rate is a guess.
// r3 is left as the original leaves it, which is not a result: the multiplier
// 0x51EB851F when nothing is stored, else the old byte at p + 0xF0. Caller (the only
// direct one, which sets r3 again at once): 8011CF34. Time: 9 before the call; after it
// 16 (`mullw` and `mulhwu` 5 each), 54 for the rescale (`mullw` 5, `divwu` 40), 7 to
// return (`mtlr` 2).
// Frame 0x10: back chain, return address, r31 at +0xC and r30 at +8 (r31 = n, r30 = p
// during the call).
void RescaleByPercent_80047214(void) {
    uint32_t p = G_ARG(0), n = G_ARG(1);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, n);
    save_reg(30, frame + 8);
    g_set_gpr(30, p);
    g_charge(9);
    g_set_gpr(3, g_read32(p + 4));
    g_call(GET_BYTE89_80041FD8);
    uint32_t b = (uint32_t)(int32_t)(int8_t)g_gpr(3);
    uint32_t product = n * b;
    uint32_t high = (uint32_t)(((uint64_t)0x51EB851Fu * product) >> 32);
    uint32_t d = (high >> 5) & 0xFF;
    g_charge(16);
    if (d > 1) {
        uint32_t w = g_read32(p + 0xC8);
        uint32_t old = g_read8(p + 0xF0);
        uint32_t g = g_read32(WORD_803E7C78);
        uint32_t scaled = old * (g - w);
        g_charge(54);
        g_write32(p + 0xC8, g - scaled / d);
        g_write8(p + 0xF0, (uint8_t)d);
        G_RETURN(old);
    } else {
        G_RETURN(0x51EB851F);
    }
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 8);
    g_set_gpr(1, sp);
    g_charge(7);
}

// 8004AC74 (p) -> GetField00 (8004AC4C) of r, as it comes, where r is the word at
// (the word at p + 4) + 8; 0 when the word at p + 4 is null or r is null (no call
// then). Callers (all direct): 8007FE50, 80085C60, 8008824C. Time: 13 for a null word
// at p + 4, 16 for a null r; else 11 before the call and 7 after it.
// Frame 0x10: back chain and return address, on every path.
void Field4_8_Word0OrZero_8004AC74(void) {
    uint32_t sp = enter_frame(0x10);
    uint32_t q = g_read32(G_ARG(0) + 4);
    if (q == 0) {
        g_charge(13);
        G_RETURN(0);
        g_set_gpr(1, sp);
        return;
    }
    uint32_t r = g_read32(q + 8);
    if (r == 0) {
        g_charge(16);
        G_RETURN(0);
        g_set_gpr(1, sp);
        return;
    }
    g_charge(11);
    g_set_gpr(3, r);
    g_call(GET_FIELD00_8004AC4C);
    g_set_gpr(1, sp);
    g_charge(7);
}

// 8004E08C (p) -> GetField0_8004E07C of r, as it comes, where r is the word at (the
// word at p + 4) + 0x20; 0 when the word at p + 0 is not 2 (nothing else is read then)
// or r is null (no call then). The 2 looks like a kind of p, as in the "Kind2"
// functions of earlier rounds; a guess. 12 direct callers, the first 80031588.
// Time: 13 when the word at p is not 2, 16 for a null r; else 11 before the call and 6
// after it.
// Frame 0x10: back chain and return address, on every path.
void Kind2Field4_20_Word0OrZero_8004E08C(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp = enter_frame(0x10);
    if (g_read32(p) != 2) {
        g_charge(13);
        G_RETURN(0);
        g_set_gpr(1, sp);
        return;
    }
    uint32_t r = g_read32(g_read32(p + 4) + 0x20);
    if (r == 0) {
        g_charge(16);
        G_RETURN(0);
        g_set_gpr(1, sp);
        return;
    }
    g_charge(11);
    g_set_gpr(3, r);
    g_call(GET_FIELD0_8004E07C);
    g_set_gpr(1, sp);
    g_charge(6);
}

// 8005A814 (a) -> EntryRecordByte6_8005A71C (a, current), as it comes, where current is
// the word at 805D8560; r3 is passed on unchanged. The one of the six wrappers that
// entry_record_wrappers_r7a.c does not have; it belongs there. 8 direct callers, the
// first 800562F4. Time: 5 before the call, 5 after it (`mtlr` 2).
// Frame 0x10: back chain and return address.
void CurrentEntryRecordByte6_8005A814(void) {
    uint32_t sp = enter_frame(0x10);
    g_charge(5);
    g_set_gpr(4, g_read32(CURRENT_805D8560));
    g_call(ENTRY_RECORD_BYTE6_8005A71C);
    g_set_gpr(1, sp);
    g_charge(5);
}
