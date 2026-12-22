// Functions of 8004A3FC-8008559C that call other game functions (all of them native
// already): a two-bit field of a word picked by kind, a slot entry's halfword, two
// users of the summed table at 8042CE78, a mask test, a callee run for four numbers,
// an object's transforms reset from another record, and a test of two halfwords.
// What the records are is not known unless a comment says so.
//
// Callers named are all the direct `bl` sites in the binary (tools/blocks.py
// --callers). Each builds the original's stack frame around its calls (since round 12;
// docs/NATIVE.md, "The stack frame"): the back chain, the return address, the saved
// registers in their slots and holding the original's values during the calls. Arguments
// a callee gets "as they come" are left in their registers untouched. Time: the function's own blocks as the
// generated code charges them, the block with the `bl` before the call; the callee
// passes its own.
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    GET_WORD30_BY_KIND_8004A288 = 0x8004A288,    // native: GetWord30ByKind_8004A288 (kind, p) -> word
    SLOT_ENTRY_8005E988 = 0x8005E988,            // native: Slot_Entry_8005E988 (slot) -> entry address
    SET_ENTRY_WORD4_AND_SUM_8005F5A0 = 0x8005F5A0,  // native: SetEntryWord4AndSum_8005F5A0 (i, value)
    SUM_ENTRY_WORDS_8005F51C = 0x8005F51C,       // native: SumEntryWords_8005F51C ()
    SUMMED_ENTRY_WORD_8005F66C = 0x8005F66C,     // native: SummedEntryWord_8005F66C (i) -> word
    GET_HALF2_8006CE34 = 0x8006CE34,             // native: GetHalf2_8006CE34 (p) -> halfword at p + 2
    STORE_RECORD_SLOT_WORDS_8006EC88 = 0x8006EC88,  // native: StoreRecordSlotWords_8006EC88 (r3, r4)
    FIELD4_8_WORD0_OR_ZERO_8004AC74 = 0x8004AC74,   // native: Field4_8_Word0OrZero_8004AC74 (p) -> word
    GET_FIELD24_8007D8E8 = 0x8007D8E8,           // native: GetField24_8007D8E8 (p) -> word at p + 0x24
    RECORD84_COPY_800787DC = 0x800787DC,         // native: Record84_Copy (dst, src), 84 bytes
    HALF2_HAS_ALL_BITS_80085600 = 0x80085600,    // native: Half2HasAllBits_80085600 (p, mask) -> 0/1
    PAIRS_8042CE78 = 0x8042CE78,                 // 10 entries of 8 bytes; entry 0's second word is the sum
    FLAG_805D8850 = 0x805D8850,                  // a word (.sbss, r13 - 0x6730)
    WORD_805D8858 = 0x805D8858,                  // a word (.sbss, r13 - 0x6728)
    TOTAL_805D8860 = 0x805D8860,                 // .sbss, r13 - 0x6720: SumEntryWords_8005F51C stores its total here
    ZERO_805DA81C = 0x805DA81C,                  // the single 0.0 (.sdata2, r2 - 0x71C4)
};

// What lfs leaves in a register for these 32 bits: the single widened to double
// exactly; a NaN keeps its payload. As load_single in float_fields_r2e.c, from the bits.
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

// The original's prologue: the back chain at sp - size, the return address at sp + 4,
// r1 lowered to the frame. Returns the caller's sp.
static uint32_t enter_frame(uint32_t size) {
    uint32_t sp = g_gpr(1);
    g_write32(sp - size, sp);
    g_write32(sp + 4, g_lr());
    g_set_gpr(1, sp - size);
    return sp;
}

// slw and srw: the amount is the low 6 bits; 32 and up gives 0.
static uint32_t shift_left(uint32_t value, uint32_t amount) {
    amount &= 0x3F;
    return amount & 0x20 ? 0 : value << amount;
}
static uint32_t shift_right(uint32_t value, uint32_t amount) {
    amount &= 0x3F;
    return amount & 0x20 ? 0 : value >> amount;
}

// 8004A3FC (kind, p, index) -> 0 to 3: w = GetWord30ByKind_8004A288 (kind, p), called
// with r3 and r4 as they come; 0 when w is 0. Else the two bits of w at bit 2 * index
// (index the low 16 bits of r5, signed; 2 * index cut to a signed halfword, and used as
// slw/srw use an amount, so 32 and up gives 0): (w & 3 << s) >> s, its low byte, which
// the original then maps through a chain of signed compares (0, 1, 2, and 3 for 3 and
// up). Callers: 800464FC (in 800464E0), 8011072C, 80110758, 80110784, 801107B0 (in
// 80110698). A state per index packed two bits each, by the look of it (a guess).
// Time: 6 before the call; after it 10 for w = 0, else 23 for field 0, 20 for 1, 24 for
// 2, 22 for 3.
// Frame 0x10 bytes: r31 saved at +0xC, r31 = index during the call.
void Word30ByKind_TwoBitField_8004A3FC(void) {
    uint32_t index = G_ARG(2);
    uint32_t saved31 = g_gpr(31);
    g_charge(6);
    uint32_t sp = enter_frame(0x10);
    g_write32(sp - 0x10 + 0xC, saved31);
    g_set_gpr(31, index);
    g_call(GET_WORD30_BY_KIND_8004A288);
    g_set_gpr(31, saved31);
    g_set_gpr(1, sp);
    uint32_t word = g_gpr(3);
    if (word == 0) {
        g_charge(10);
        G_RETURN(0);
        return;
    }
    uint32_t amount = (uint32_t)(int32_t)(int16_t)(uint16_t)(index << 1);
    uint32_t field = shift_right(word & shift_left(3, amount), amount) & 0xFF;
    uint32_t result;
    if (field == 1) {
        g_charge(20);
        result = 1;
    } else if (field >= 3) {
        g_charge(22);
        result = 3;
    } else if (field == 2) {
        g_charge(24);
        result = 2;
    } else {
        g_charge(23);
        result = 0;
    }
    G_RETURN(result);
}

// 8005D3D4 (p) -> the halfword (zero-extended) at e + 6, where e = Slot_Entry_8005E988
// (the halfword at p + 0x5C, zero-extended). Caller: 80056248 (in 80055D88). Time: 5
// before the call, 6 after. Frame 0x10 bytes, no saved register.
void SlotEntryHalf6_8005D3D4(void) {
    uint32_t p = G_ARG(0);
    g_charge(5);
    uint32_t sp = enter_frame(0x10);
    g_set_gpr(3, g_read16(p + 0x5C));
    g_call(SLOT_ENTRY_8005E988);
    g_set_gpr(1, sp);
    g_charge(6);
    G_RETURN(g_read16(g_gpr(3) + 6));
}

// 8005F5DC (i, value) -> what SumEntryWords_8005F51C returns. For i of 10 and up
// (unsigned) only that call, with r3 = i and r4 = value as they come. Else, when the
// word at 805D8850 is 0: SetEntryWord4AndSum_8005F5A0 (i, value), as they come, then
// SumEntryWords_8005F51C with r3 as that left it. When it is not 0: value is stored at
// 805D8860 for i = 0 and at 805D8858 otherwise, and becomes the second word of entry i
// of the table at 8042CE78 when it is above that word (unsigned); then
// SumEntryWords_8005F51C with r3 = that word's address and r5 = 80430000, as the
// original leaves them. (For i = 0 both stores are overwritten by the sums.) So the
// flag chooses between setting entry i and raising it to value; what the entries count
// is not known. Caller: 8011CAEC (in 8011CAE8).
// Time: 5, then for i of 10 and up 1 before the call; with the flag 0, 3 + 1 before the
// first call and 1 before the second; with it not 0, 3 + 12, 2 more for a store into
// the entry, 1 before the call; 5 after the last call on every path.
// Frame 0x10 bytes, no saved register.
void SetEntryWord4Max_8005F5DC(void) {
    uint32_t i = G_ARG(0), value = G_ARG(1);
    g_charge(5);
    uint32_t sp = enter_frame(0x10);
    if (i < 10) {
        g_charge(3);
        if ((int32_t)g_read32(FLAG_805D8850) == 0) {
            g_charge(1);
            g_call(SET_ENTRY_WORD4_AND_SUM_8005F5A0);
        } else {
            g_charge(12);
            if (i == 0)
                g_write32(TOTAL_805D8860, value);
            if (i != 0)
                g_write32(WORD_805D8858, value);
            uint32_t word = PAIRS_8042CE78 + (i << 3) + 4;
            if (value > g_read32(word)) {
                g_charge(2);
                g_write32(word, value);
            }
            g_set_gpr(3, word);
            g_set_gpr(5, 0x80430000u);
        }
    }
    g_charge(1);
    g_call(SUM_ENTRY_WORDS_8005F51C);
    g_set_gpr(1, sp);
    g_charge(5);
}

// 8005F6BC (i) -> after SumEntryWords_8005F51C (called with r3 = i, which it does not
// read): when the word at 805D8850 is 0, SummedEntryWord_8005F66C (i); else the word at
// 805D8858, or for i = 0 the word at 805D8860 (805D8858 is read first either way).
// Caller: 8010766C (in 8010760C). Time: 6 before the first call; after it 3, then with
// the flag 0, 2 before the second call and 6 after it; else 12 for i not 0, 14 for 0.
// Frame 0x10 bytes: r31 saved at +0xC, r31 = i during the calls.
void EntryWordOrTotal_8005F6BC(void) {
    uint32_t i = G_ARG(0);
    uint32_t saved31 = g_gpr(31);
    g_charge(6);
    uint32_t sp = enter_frame(0x10);
    g_write32(sp - 0x10 + 0xC, saved31);
    g_set_gpr(31, i);
    g_call(SUM_ENTRY_WORDS_8005F51C);
    g_charge(3);
    if ((int32_t)g_read32(FLAG_805D8850) == 0) {
        g_charge(2);
        g_set_gpr(3, i);
        g_call(SUMMED_ENTRY_WORD_8005F66C);
        g_set_gpr(31, saved31);
        g_set_gpr(1, sp);
        g_charge(6);
        return;
    }
    g_set_gpr(31, saved31);
    g_set_gpr(1, sp);
    g_charge(9);
    uint32_t result = g_read32(WORD_805D8858);
    if (i == 0) {
        g_charge(2);
        result = g_read32(TOTAL_805D8860);
    }
    G_RETURN(result);
}

// 8006CEA4 (p, mask) -> 1 when every bit of the low 16 bits of mask is set in the
// halfword GetHalf2_8006CE34 (p) returns (r3 and r4 go to it as they come), else 0.
// Caller: 8006CD24 (in 8006CCDC). Time: 6 before the call, 12 after.
// Frame 0x10 bytes: r31 saved at +0xC, r31 = mask during the call.
void Half2HasAllMaskBits_8006CEA4(void) {
    uint32_t mask = G_ARG(1);
    uint32_t saved31 = g_gpr(31);
    g_charge(6);
    uint32_t sp = enter_frame(0x10);
    g_write32(sp - 0x10 + 0xC, saved31);
    g_set_gpr(31, mask);
    g_call(GET_HALF2_8006CE34);
    g_set_gpr(31, saved31);
    g_set_gpr(1, sp);
    uint32_t half = g_gpr(3);
    g_charge(12);
    uint32_t wanted = mask & 0xFFFF;
    G_RETURN(((half & mask) & 0xFFFF) == wanted ? 1 : 0);
}

// 8006ED18 (x): StoreRecordSlotWords_8006EC88 (x, n) for n = 0, 1, 2, 3 in turn, r3 and
// r4 set before each call. r3 is left as the last call leaves it (x, as far as the
// callees go); declared INT so the test compares it (800745E4 in 800745D8 returns
// straight after the call, so a caller further up could read it). Callers: 8003BA14
// (in 8003B9FC), 800745E4 (in 800745D8). Time: 8 + 3, then 3 before each call and 1 + 3
// after it, then 7.
// Frame 0x10 bytes: r31 saved at +0xC, r30 at +8; r31 = n, r30 = x during the calls.
void StoreRecordSlotWords4_8006ED18(void) {
    uint32_t x = G_ARG(0);
    uint32_t saved31 = g_gpr(31), saved30 = g_gpr(30);
    g_charge(8 + 3);
    uint32_t sp = enter_frame(0x10);
    g_write32(sp - 0x10 + 0xC, saved31);
    g_write32(sp - 0x10 + 8, saved30);
    g_set_gpr(30, x);
    for (uint32_t n = 0; n < 4; n++) {
        g_charge(3);
        g_set_gpr(31, n);
        g_set_gpr(3, x);
        g_set_gpr(4, n);
        g_call(STORE_RECORD_SLOT_WORDS_8006EC88);
        g_charge(1 + 3);
    }
    g_set_gpr(31, saved31);
    g_set_gpr(30, saved30);
    g_set_gpr(1, sp);
    g_charge(7);
}

// 8007FE38 (x): obj = Field4_8_Word0OrZero_8004AC74 (x); nothing more when it is 0
// (r3 = 0). Else v = GetField24_8007D8E8 (x), and the 84-byte record at v is copied
// (Record84_Copy) to obj + 0xCC, then to obj + 0x78; the singles at obj + 0x3C, + 0x40
// and + 0x44 = 0.0 (the bits of 805DA81C); bit 0x01000000 is set in the word at
// obj + 0xC (stored twice, as the original does), which is read back, and when its bit
// 4 is set the record is copied to obj + 0x280 and obj + 0x2D4 too. r3 is left as the
// original leaves it: 0; the word at obj + 0xC before the bit was set, when bit 4 is
// clear; as the last copy leaves it otherwise (8003C5FC and 8005F3E0 call on straight
// after, so it is declared INT). Float registers: f0 = 0.0 (both halves) after the
// first two copies, nothing else. 84 bytes is the size of what Transform_Init_80075648
// sets up, so that these are transforms (current ones and copies) is a guess; so is
// what the bits mean.
// Callers: 80032590 (in 80032234), 80032AC8 (in 80032688), 8003C5FC (in 8003C160),
// 8005F3E0 (in 8005F348).
// Time: 7 before the first call; after it 2 + 7 for obj = 0; else 2 + 2 before the
// second call, 5 before the first copy, 3 before the second, 12 after it; then 7 for
// bit 4 clear, else 3 before each of the last two copies and 7 after.
// Frame 0x10 bytes: r31 saved at +0xC, r30 at +8; r30 = x during the first two calls and
// v during the copies, r31 = obj from the second call on.
void ResetObjectTransforms_8007FE38(void) {
    uint32_t x = G_ARG(0);
    uint32_t saved31 = g_gpr(31), saved30 = g_gpr(30);
    g_charge(7);
    uint32_t sp = enter_frame(0x10);
    g_write32(sp - 0x10 + 0xC, saved31);
    g_write32(sp - 0x10 + 8, saved30);
    g_set_gpr(30, x);
    g_call(FIELD4_8_WORD0_OR_ZERO_8004AC74);
    uint32_t obj = g_gpr(3);
    if (obj == 0) {
        g_set_gpr(31, saved31);
        g_set_gpr(30, saved30);
        g_set_gpr(1, sp);
        g_charge(2 + 7);
        return;
    }
    g_set_gpr(31, obj);
    g_charge(2 + 2);
    g_set_gpr(3, x);
    g_call(GET_FIELD24_8007D8E8);
    uint32_t v = g_gpr(3);
    g_set_gpr(30, v);
    g_charge(5);
    g_set_gpr(3, obj + 0xCC);
    g_set_gpr(4, v);
    g_call(RECORD84_COPY_800787DC);
    g_charge(3);
    g_set_gpr(4, v);
    g_set_gpr(3, obj + 0x78);
    g_call(RECORD84_COPY_800787DC);
    g_charge(12);
    uint32_t zero = g_read32(ZERO_805DA81C);
    g_write32(obj + 0x3C, zero);
    g_write32(obj + 0x40, zero);
    g_write32(obj + 0x44, zero);
    uint32_t flags = g_read32(obj + 0xC);
    uint32_t set = flags | 0x01000000u;
    g_write32(obj + 0xC, set);
    g_write32(obj + 0xC, set);
    uint32_t again = g_read32(obj + 0xC);
    g_set_fpr_single(0, widen_single(zero));
    if ((again & 4) == 0) {
        g_set_gpr(3, flags);
        g_set_gpr(31, saved31);
        g_set_gpr(30, saved30);
        g_set_gpr(1, sp);
        g_charge(7);
        return;
    }
    g_charge(3);
    g_set_gpr(4, v);
    g_set_gpr(3, obj + 0x280);
    g_call(RECORD84_COPY_800787DC);
    g_charge(3);
    g_set_gpr(4, v);
    g_set_gpr(3, obj + 0x2D4);
    g_call(RECORD84_COPY_800787DC);
    g_set_gpr(31, saved31);
    g_set_gpr(30, saved30);
    g_set_gpr(1, sp);
    g_charge(7);
}

// 8008559C (p) -> 1 when Half2HasAllBits_80085600 (the word at p + 0x20, 0x4000) and
// then Half2HasAllBits_80085600 (the word at p + 0x1C, 0x4000) both give a low byte not
// 0, else 0 (the second is not called when the first gives 0). What bit 0x4000 means is
// not known. Callers: 80080920, 80080A14 (in 8008053C), 80084BF4, 80084FF0, 80085360
// (in 80084998), 80086360, 80086420 (in 800862F4), 8008A730 (in 8008A6E4).
// Time: 10 before the first call; after it 2 + 8 for 0; else 2 + 3 before the second,
// and after that 2 + 8 for 0, 2 + 1 + 8 for 1.
// Frame 0x10 bytes: r31 saved at +0xC, r30 at +8; r31 = 0, r30 = p during the calls.
void BothHalf2Have4000_8008559C(void) {
    uint32_t p = G_ARG(0);
    uint32_t saved31 = g_gpr(31), saved30 = g_gpr(30);
    g_charge(10);
    uint32_t sp = enter_frame(0x10);
    g_write32(sp - 0x10 + 0xC, saved31);
    g_write32(sp - 0x10 + 8, saved30);
    g_set_gpr(31, 0);
    g_set_gpr(30, p);
    g_set_gpr(4, 0x4000);
    g_set_gpr(3, g_read32(p + 0x20));
    g_call(HALF2_HAS_ALL_BITS_80085600);
    uint32_t result = 0;
    g_charge(2);
    if ((g_gpr(3) & 0xFF) != 0) {
        g_charge(3);
        g_set_gpr(3, g_read32(p + 0x1C));
        g_set_gpr(4, 0x4000);
        g_call(HALF2_HAS_ALL_BITS_80085600);
        g_charge(2);
        if ((g_gpr(3) & 0xFF) != 0) {
            g_charge(1);
            result = 1;
        }
    }
    g_set_gpr(31, saved31);
    g_set_gpr(30, saved30);
    g_set_gpr(1, sp);
    g_charge(8);
    G_RETURN(result);
}
