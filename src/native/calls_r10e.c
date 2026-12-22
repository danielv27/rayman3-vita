// Functions of 8007A1E8-80096BBC that call other game functions: two resets that fetch
// a counter first, walks of a tree of objects (first child at +8, next sibling at
// +0x14), a walk of a table of 0x554-byte records, a stack of 0x54-byte entries at
// 80437E38, and wrappers that pass their arguments on. What the records are is not
// known unless a comment says so; the names say what is read, written and called.
// Callers named are all the direct callers (tools/blocks.py --callers).
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them; the block with the call is charged
// before it, and the callee passes its own time. Each function builds the original's
// stack frame (back chain, return address, saved registers in their slots and holding
// during each call what the original has in them, and the halfword temporary of
// 80095938, whose address goes to a callee). Each callee gets the argument registers
// the original sets and the
// others as they stand; r3 is left as the last callee leaves it unless a comment says
// otherwise.
#include "guest/guest.h"
#include "native.h"

enum {
    BYTE_805D7418 = 0x805D7418,     // r13 - 0x7B68: 0xFF until set from the counter
    BYTE_805D7420 = 0x805D7420,     // r13 - 0x7B60: likewise
    WORD_805D8AC0 = 0x805D8AC0,     // r13 - 0x64C0: an index into TABLE_80436CB4 (from 1)
    WORD_805D8AC4 = 0x805D8AC4,     // r13 - 0x64BC: entries in use of STACK_80437E38
    WORD_805D8AB8 = 0x805D8AB8,     // r13 - 0x64C8: address of the top entry
    WORD_805D8B10 = 0x805D8B10,     // r13 - 0x6470
    WORD_805D9270 = 0x805D9270,     // r13 - 0x5D10: records in use of TABLE_80502578
    RECORD_80436924 = 0x80436924,
    RECORD_80436A00 = 0x80436A00,
    TABLE_80436CB4 = 0x80436CB4,    // words, indexed from 1 by WORD_805D8AC0
    STACK_80437E38 = 0x80437E38,    // 0x54-byte entries, at most 0x32
    TABLE_80502578 = 0x80502578,    // 0x554-byte records
    COUNT_UP_800306E8 = 0x800306E8,           // CountUp805D84E0ClearFirst
    GET_FIELD04_04_20_8004ED7C = 0x8004ED7C,  // GetField04_04_20
    GET_BYTE_805D877C_8005E9D0 = 0x8005E9D0,  // GetByte805D877C
    GET_WORD4_8006C4CC = 0x8006C4CC,          // (p) -> the word at p + 4
    GET_WORD0_8006C4D4 = 0x8006C4D4,          // (p) -> the word at p
    COPY_80075F08 = 0x80075F08,               // (out, a, b), three pointers; not native yet
    VEC4_SCALE_VEC3_W1_80077BB8 = 0x80077BB8, // Vec4_ScaleVec3W1
    CALLEE_8007A230 = 0x8007A230,             // not native yet
    HALF2_SET_TO_99_80085634 = 0x80085634,    // SetHalf2ETo99
    HALF2_HAS_ALL_BITS_80085600 = 0x80085600, // Half2HasAllBits
    HALF2E_NOT_99_80085664 = 0x80085664,      // Half2EIsNot99
    CALLEE_80085640 = 0x80085640,             // Callee80088AA4Plus4_80085640 (this file)
    CALLEE_80088A40 = 0x80088A40,             // not native yet
    CALLEE_80088AA4 = 0x80088AA4,             // not native yet
    CLEAR_WORDS_805D8A68_8009026C = 0x8009026C,
    CALLEE_80092AAC = 0x80092AAC,             // not native yet
    CALLEE_80093C44 = 0x80093C44,             // SetWord28TreeExcept2_80093C44 (this file)
    CALLEE_80093CA0 = 0x80093CA0,             // not native yet
    PTR_STACK_PUSH_BASE_800950CC = 0x800950CC,
    PTR_STACK_POP_80095118 = 0x80095118,
    PTR_STACK_PUSH_80095158 = 0x80095158,
    PUSH_ENTRY_80095208 = 0x80095208,         // StackPushEntry_80095208 (this file)
    CALLEE_8009536C = 0x8009536C,             // not native yet
    STAMP28_SET_BEHIND_80096974 = 0x80096974,
    CALLEE_80096BBC = 0x80096BBC,             // Stamp28TreeBehind_80096BBC (this file)
    STAMP28_SET_80096C6C = 0x80096C6C,
    FIELD28_IS_CURRENT_80096C78 = 0x80096C78,
};

// stwu r1, -size(r1) and the return address at sp + 4; returns the caller's r1.
static uint32_t enter_frame(uint32_t size) {
    uint32_t sp = g_gpr(1);
    g_write32(sp - size, sp);
    g_write32(sp + 4, g_lr());
    g_set_gpr(1, sp - size);
    return sp;
}

// The prologue's two words alone, for a path that calls nothing (r1 is not lowered).
static void write_frame_words(uint32_t size) {
    uint32_t sp = g_gpr(1);
    g_write32(sp - size, sp);
    g_write32(sp + 4, g_lr());
}

// stw rN to its slot / lwz rN from it, as the epilogue does.
static void save_reg(int n, uint32_t slot) { g_write32(slot, g_gpr(n)); }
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

// 8007A1E8 (a, b): Callee8007A230 (b), with r4 = b as it came, then
// Vec4_ScaleVec3W1_80077BB8 (a, b). Callers: 80078B68, 80078B74, 80078C10, 80078C1C
// (in 80078AC8). Time: 9 before the first call, 3 before the second, 7. Frame: 0x10
// bytes, r31 at + 0xC (b during the calls), r30 at + 8 (a).
void CallsOn8007A230ThenScale_8007A1E8(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    save_reg(30, frame + 8);
    g_set_gpr(31, b);
    g_set_gpr(30, a);
    g_charge(9);
    g_set_gpr(3, b);
    g_call(CALLEE_8007A230);
    g_charge(3);
    g_set_gpr(3, a);
    g_set_gpr(4, b);
    g_call(VEC4_SCALE_VEC3_W1_80077BB8);
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 8);
    g_set_gpr(1, sp);
    g_charge(7);
}

// 80085640 (a, b): Callee80088AA4 (a, b + 4), r3 as it comes. 24 direct callers, the
// first 800808D4 (in 8008053C). Time: 5 before the call, 5. Frame: 0x10 bytes, no
// saved register.
void Callee80088AA4Plus4_80085640(void) {
    uint32_t sp = enter_frame(0x10);
    g_charge(5);
    g_set_gpr(4, G_ARG(1) + 4);
    g_call(CALLEE_80088AA4);
    g_set_gpr(1, sp);
    g_charge(5);
}

// 800856C8 (a, b): Callee80088A40 (a, b + 4), r3 as it comes. 14 direct callers, the
// first 800829BC (in 80082550). Time: 5 before the call, 5. Frame: 0x10 bytes, no
// saved register.
void Callee80088A40Plus4_800856C8(void) {
    uint32_t sp = enter_frame(0x10);
    g_charge(5);
    g_set_gpr(4, G_ARG(1) + 4);
    g_call(CALLEE_80088A40);
    g_set_gpr(1, sp);
    g_charge(5);
}

// 8008A9CC (n, entries, c): for each of n entries of 0x68 bytes from entries (n
// compared signed; none for n <= 0): when Half2EIsNot99_80085664 (entry) and then
// Callee80085640 (c, entry) and then Half2HasAllBits_80085600 (the word at entry + 0x1C,
// 0x10) give a non-zero low byte, SetHalf2ETo99_80085634 (entry). r3 is left at n when
// n <= 0, else as the last call leaves it. Caller: 800857D4 (in 800856F8). Time: 12,
// 2 for each test of the count; per entry 2 before the first call and 2 after; for a
// non-zero result 3 before the second call and 2, then 3 before the third and 2, then
// 2 before the last; 2 to step on; 9 at the end. Frame: 0x20 bytes, r31 at + 0x1C (the
// entry during the calls), r30 at + 0x18 (its index), r29 at + 0x14 (c), r28 at + 0x10
// (n).
void SetHalf2ETo99Where_8008A9CC(void) {
    int32_t n = (int32_t)G_ARG(0);
    uint32_t entry = G_ARG(1), c = G_ARG(2);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    save_reg(30, frame + 0x18);
    save_reg(29, frame + 0x14);
    save_reg(28, frame + 0x10);
    g_set_gpr(29, c);
    g_set_gpr(28, (uint32_t)n);
    g_charge(12);
    for (int32_t i = 0;; i++) {
        g_charge(2);
        if (!(i < n))
            break;
        g_set_gpr(31, entry);
        g_set_gpr(30, (uint32_t)i);
        g_charge(2);
        g_set_gpr(3, entry);
        g_call(HALF2E_NOT_99_80085664);
        g_charge(2);
        if ((g_gpr(3) & 0xFF) != 0) {
            g_charge(3);
            g_set_gpr(3, c);
            g_set_gpr(4, entry);
            g_call(CALLEE_80085640);
            g_charge(2);
            if ((g_gpr(3) & 0xFF) != 0) {
                g_charge(3);
                g_set_gpr(3, g_read32(entry + 0x1C));
                g_set_gpr(4, 0x10);
                g_call(HALF2_HAS_ALL_BITS_80085600);
                g_charge(2);
                if ((g_gpr(3) & 0xFF) != 0) {
                    g_charge(2);
                    g_set_gpr(3, entry);
                    g_call(HALF2_SET_TO_99_80085634);
                }
            }
        }
        g_charge(2);
        entry += 0x68;
    }
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    load_reg(29, frame + 0x14);
    load_reg(28, frame + 0x10);
    g_set_gpr(1, sp);
    g_charge(9);
}

// 8008E870 () -> 80436924: when the byte at 805D7418 is 0xFF, it is set to the low byte
// of CountUp805D84E0ClearFirst_800306E8 (), called with r3 as it came; then the word at
// 80436924 + 0xCC is set to 0. r3 is left at 80436924, which the next call made by the
// only caller, 8008EB10, may pass on. Caller: 8003C110 (in 8003C0D0). Time: 6, then 1
// before the call and 1 after when the byte is 0xFF, then 9. Frame: 0x10 bytes, no saved
// register (written on both paths).
void ResetRecord80436924_8008E870(void) {
    uint32_t sp = enter_frame(0x10);
    g_charge(6);
    if (g_read8(BYTE_805D7418) == 0xFF) {
        g_charge(1);
        g_call(COUNT_UP_800306E8);
        g_charge(1);
        g_write8(BYTE_805D7418, (uint8_t)g_gpr(3));
    }
    g_set_gpr(1, sp);
    g_charge(9);
    g_write32(RECORD_80436924 + 0xCC, 0);
    G_RETURN(RECORD_80436924);
}

// 8008EB10 () -> 80436A00: when the byte at 805D7420 is 0xFF, it is set to the low byte
// of CountUp805D84E0ClearFirst_800306E8 (), called with r3 as it came; then the words at
// 80436A00 + 4 and + 8 are set to 0. r3 is left at 80436A00. Caller: 8003C114 (in
// 8003C0D0). Time: 6, then 1 before the call and 1 after when the byte is 0xFF, then 10.
// Frame: 0x10 bytes, no saved register (written on both paths).
void ResetRecord80436A00_8008EB10(void) {
    uint32_t sp = enter_frame(0x10);
    g_charge(6);
    if (g_read8(BYTE_805D7420) == 0xFF) {
        g_charge(1);
        g_call(COUNT_UP_800306E8);
        g_charge(1);
        g_write8(BYTE_805D7420, (uint8_t)g_gpr(3));
    }
    g_set_gpr(1, sp);
    g_charge(10);
    g_write32(RECORD_80436A00 + 4, 0);
    g_write32(RECORD_80436A00 + 8, 0);
    G_RETURN(RECORD_80436A00);
}

// 800925C8 (p): for each child c of p (the list at the word at p + 8, linked through
// the word at c + 0x14), q = GetWord4_8006C4CC (c), and at q: the byte at + 0x194 =
// 0xFF, the byte at + 0x196 = 0, the words at + 0x184 and + 0x188 = 0; then
// ClearWords805D8A68_8009026C, with r3 the last q (p when there are no children).
// Callers: 8003B838 (in 8003B750), 8003BC34 (in 8003BA34). Time: 10, 2 for each test
// of the child; per child 2 before the call and 5 after; 1 before the last call, 8.
// Frame: 0x20 bytes, r31 at + 0x1C (0 during the calls), r30 at + 0x18 (-1), r29 at
// + 0x14 (the child; 0 for the last call).
void ResetChildrenRecords_800925C8(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    save_reg(30, frame + 0x18);
    save_reg(29, frame + 0x14);
    g_set_gpr(31, 0);
    g_set_gpr(30, 0xFFFFFFFFu);
    g_charge(10);
    uint32_t child = g_read32(p + 8);
    for (;;) {
        g_charge(2);
        if (child == 0)
            break;
        g_charge(2);
        g_set_gpr(3, child);
        g_set_gpr(29, child);
        g_call(GET_WORD4_8006C4CC);
        g_charge(5);
        uint32_t q = g_gpr(3);
        g_write8(q + 0x194, 0xFF);
        g_write8(q + 0x196, 0);
        g_write32(q + 0x184, 0);
        g_write32(q + 0x188, 0);
        child = g_read32(child + 0x14);
    }
    g_charge(1);
    g_set_gpr(29, 0);
    g_call(CLEAR_WORDS_805D8A68_8009026C);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    load_reg(29, frame + 0x14);
    g_set_gpr(1, sp);
    g_charge(8);
}

// 80092A40 (a, b, c, d): f = GetField04_04_20_8004ED7C (b) (r4 to r6 as they came),
// then GetByte805D877C_8005E9D0 (), called with r3 = f; when bit 0x100 of f is set and
// that byte is 0, Callee80092AAC (a, b, c, d). r3 is left at the byte when there is no
// third call. Caller: 8008FE44 (in 8008FCA4). Time: 20 before the first call, 2 before
// the second, 3; 16 for the bit clear; else 2, then 16 for a non-zero byte, or 5
// before the third call and 16. Frame: 0x20 bytes, r27-r31 at + 0xC (stmw): during
// the calls r27 = a, r28 = b, r29 = c, r30 = d, and r31 = f from the second call on.
// 80092AAC can switch threads (tools/g_call_check.py).
void CallIfBit100AndByteZero_80092A40(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1), c = G_ARG(2), d = G_ARG(3);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_regs_from(27, frame + 0xC);
    g_set_gpr(27, a);
    g_set_gpr(28, b);
    g_set_gpr(29, c);
    g_set_gpr(30, d);
    g_charge(20);
    g_set_gpr(3, b);
    g_call(GET_FIELD04_04_20_8004ED7C);
    g_charge(2);
    uint32_t f = g_gpr(3);
    g_set_gpr(31, f);
    g_call(GET_BYTE_805D877C_8005E9D0);
    g_charge(3);
    uint32_t byte = g_gpr(3) & 0xFF;
    G_RETURN(byte);
    if ((f & 0x100) != 0) {
        g_charge(2);
        if (byte == 0) {
            g_charge(5);
            g_set_gpr(3, a);
            g_set_gpr(4, b);
            g_set_gpr(5, c);
            g_set_gpr(6, d);
            g_call(CALLEE_80092AAC);
        }
    }
    load_regs_from(27, frame + 0xC);
    g_set_gpr(1, sp);
    g_charge(16);
}

// 80093C44 (p): the word at p + 0x28 = (the word at 805D8B10) - 1; then for each child
// c of p (the list at the word at p + 8, linked through the word at c + 0x14) for which
// GetWord0_8006C4D4 (c) is not 2 (unsigned), the same for c (a recursive call). r3 is
// left at p when there are no children. Callers: 80093C7C (itself), 80093D70, 80093E38
// (in 80093CA0). Time: 9, 2 for each test of the child; per child 2 before the call and
// 2 after, then 1 for a 2 or 2 before the recursive call and 1. Frame: 0x10 bytes, r31
// at + 0xC (the child during the calls).
void SetWord28TreeExcept2_80093C44(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_charge(9);
    uint32_t stamp = g_read32(WORD_805D8B10);
    g_set_gpr(4, stamp);
    g_write32(p + 0x28, stamp - 1);
    uint32_t child = g_read32(p + 8);
    for (;;) {
        g_charge(2);
        if (child == 0)
            break;
        g_charge(2);
        g_set_gpr(3, child);
        g_set_gpr(31, child);
        g_call(GET_WORD0_8006C4D4);
        g_charge(2);
        if (g_gpr(3) != 2) {
            g_charge(2);
            g_set_gpr(3, child);
            g_call(CALLEE_80093C44);
        }
        g_charge(1);
        child = g_read32(child + 0x14);
    }
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
    g_charge(6);
}

// 80093E58 (a, key, flags): for each of the first n records of 0x554 bytes at 80502578
// (n the word at 805D9270, read again before each step, compared unsigned), calls
// Callee80093CA0 (a, record) when the word at record + 0x504 is not 0, the word at
// record + 0 equals key, and either bit 0x02000000 of flags is set or the word at
// record + 0x524 is 0. r6 is set to 80500000 as the original leaves it for the first
// call. r3 is left at a when there is no call. Caller: 80093F4C (in 80093EE4). Time:
// 21, 3 for each test of the count; per record 3, then 2 to step on when + 0x504 is 0;
// else 3, then 2 on a key that differs; else 2, then for the bit clear 3 (and 2 for a
// non-zero + 0x524); then 3 before the call and 2; 16 at the end. Frame: 0x20 bytes,
// r27-r31 at + 0xC (stmw): during a call r27 = a, r28 = key, r29 = the index, r30 = the
// flag bit, r31 = the record. 80093CA0 can switch threads (tools/g_call_check.py).
// NOT LISTED in natives.def: in every recorded run each call finds the count at 805D9270
// 0 and does nothing but build its frame (60,052 calls compared in pause_menu_quit, all
// 40 instructions; docs/NATIVE.md, "Known limits"). It passes --stack on those calls.
void CallForRecordsWithKey_80093E58(void) {
    uint32_t a = G_ARG(0), key = G_ARG(1);
    uint32_t flag = G_ARG(2) & 0x02000000u;
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_regs_from(27, frame + 0xC);
    g_set_gpr(27, a);
    g_set_gpr(28, key);
    g_set_gpr(30, flag);
    g_charge(21);
    g_set_gpr(6, 0x80500000u);
    uint32_t record = TABLE_80502578;
    for (uint32_t i = 0;; i++) {
        g_charge(3);
        if (!(i < g_read32(WORD_805D9270)))
            break;
        g_charge(3);
        if (g_read32(record + 0x504) != 0) {
            g_charge(3);
            if (g_read32(record + 0) == key) {
                g_charge(2);
                bool call = true;
                if (flag == 0) {
                    g_charge(3);
                    call = g_read32(record + 0x524) == 0;
                }
                if (call) {
                    g_charge(3);
                    g_set_gpr(3, a);
                    g_set_gpr(4, record);
                    g_set_gpr(29, i);
                    g_set_gpr(31, record);
                    g_call(CALLEE_80093CA0);
                }
            }
        }
        g_charge(2);
        record += 0x554;
    }
    load_regs_from(27, frame + 0xC);
    g_set_gpr(1, sp);
    g_charge(16);
}

// 80095208 (n) -> 1 or 0. With k the word at 805D8AC4 (the entries in use of a stack
// of 0x54-byte entries at 80437E38): 0 when k is 0 or 0x32 (full); else
// Copy80075F08 (entry k, entry k - 1, n) (r6 = k * 0x54 as the original leaves it),
// then k is read again and set to k + 1, the word at 805D8AB8 = entry k (the new top),
// and the result is 1. The callee takes three pointers (out, a, b) and combines a and b
// into out (it reads the first word of each as a kind; with kind 1 in one it copies the
// other), so n is a pointer to an entry, not a size. Caller: 80096A40 (in 80096A30). Time: 13
// for k 0, 15 for k 0x32; else 6, 2, 13 before the call, 12 and 5. Frame: 0x10 bytes,
// no saved register (its two words written on every path).
void StackPushEntry_80095208(void) {
    uint32_t n = G_ARG(0);
    g_charge(6);
    uint32_t k = g_read32(WORD_805D8AC4);
    if (k == 0) {
        write_frame_words(0x10);
        g_charge(2 + 5);
        G_RETURN(0);
        return;
    }
    g_charge(2);
    if (k == 0x32) {
        write_frame_words(0x10);
        g_charge(2 + 5);
        G_RETURN(0);
        return;
    }
    uint32_t sp = enter_frame(0x10);
    g_charge(13);
    uint32_t offset = k * 0x54;
    g_set_gpr(3, STACK_80437E38 + offset);
    g_set_gpr(4, STACK_80437E38 + (k - 1) * 0x54);
    g_set_gpr(5, n);
    g_set_gpr(6, offset);
    g_call(COPY_80075F08);
    g_set_gpr(1, sp);
    g_charge(12 + 5);
    uint32_t count = g_read32(WORD_805D8AC4) + 1;
    g_write32(WORD_805D8AC4, count);
    g_write32(WORD_805D8AB8, STACK_80437E38 + (count - 1) * 0x54);
    G_RETURN(1);
}

// 80095938 (a, b, c, d) -> the result of Callee8009536C: PtrStack_PushBase_800950CC (r3
// to r6 as they came), then Callee8009536C (a, b, c, d, t), t the address of a
// halfword temporary set to 0 in the original's stack frame (r1 - 0x20 + 8), then
// PtrStack_Pop_80095118 called with r3 = that result, and the result is returned.
// r1 is lowered by the frame (0x20) for all three calls, as in the original. Callers:
// 800959E0 (in 800959B4), 80095C18 (in 80095C08). Time: 14 before the first call, 6
// before the second, 2 before the third, 10. Frame: 0x20 bytes, r31 at + 0x1C (d, then
// the result for the last call), r30 at + 0x18 (c), r29 at + 0x14 (b), r28 at + 0x10
// (a), the temporary at + 8.
void CallBetweenPushAndPop_80095938(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1), c = G_ARG(2), d = G_ARG(3);
    uint32_t sp = g_gpr(1), frame = sp - 0x20, temp = frame + 8;
    g_charge(14);
    g_write32(frame, sp);
    g_write32(sp + 4, g_lr());
    save_reg(31, frame + 0x1C);
    save_reg(30, frame + 0x18);
    save_reg(29, frame + 0x14);
    save_reg(28, frame + 0x10);
    g_set_gpr(31, d);
    g_set_gpr(30, c);
    g_set_gpr(29, b);
    g_set_gpr(28, a);
    g_write16(temp, 0);
    g_set_gpr(1, frame);  // the callees' frames go below the temporary
    g_call(PTR_STACK_PUSH_BASE_800950CC);
    g_charge(6);
    g_set_gpr(3, a);
    g_set_gpr(4, b);
    g_set_gpr(5, c);
    g_set_gpr(6, d);
    g_set_gpr(7, temp);
    g_call(CALLEE_8009536C);
    g_charge(2);
    uint32_t result = g_gpr(3);
    g_set_gpr(31, result);
    g_call(PTR_STACK_POP_80095118);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    load_reg(29, frame + 0x14);
    load_reg(28, frame + 0x10);
    g_set_gpr(1, sp);
    g_charge(10);
    G_RETURN(result);
}

// 800969BC (p): when Field28_IsCurrentOrMinusOne_80096C78 (p) gives a non-zero low
// byte, PtrStack_Push_80095158 (the word at p + 0x24) alone. Otherwise
// Copy80075F08 (the word at p + 0x24, the word at 80436CB4 + 4 * (i - 1), the word at
// p + 0x20), i being the word at 805D8AC0; then PtrStack_Push_80095158 (the word at
// p + 0x24, read again) and Stamp28_Set_80096C6C (p). 19 direct callers, the first
// 80036C4C (in 80036BD8). Time: 6 before the first call, 2; then 2 before the call, 1
// and 6; or 9 before the copy, 2 before the push, 2 before the stamp and 6. Frame:
// 0x10 bytes, r31 at + 0xC (p during the calls).
void PushOrCopyThenPush_800969BC(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, p);
    g_charge(6);
    g_call(FIELD28_IS_CURRENT_80096C78);
    g_charge(2);
    if ((g_gpr(3) & 0xFF) != 0) {
        g_charge(2);
        g_set_gpr(3, g_read32(p + 0x24));
        g_call(PTR_STACK_PUSH_80095158);
        load_reg(31, frame + 0xC);
        g_set_gpr(1, sp);
        g_charge(1 + 6);
        return;
    }
    g_charge(9);
    uint32_t i = g_read32(WORD_805D8AC0);
    uint32_t dst = g_read32(p + 0x24);
    uint32_t size = g_read32(p + 0x20);
    uint32_t src = g_read32(TABLE_80436CB4 + (i << 2) - 4);
    g_set_gpr(3, dst);
    g_set_gpr(4, src);
    g_set_gpr(5, size);
    g_call(COPY_80075F08);
    g_charge(2);
    g_set_gpr(3, g_read32(p + 0x24));
    g_call_from(PTR_STACK_PUSH_80095158, 0x80096A10);
    g_charge(2);
    g_set_gpr(3, p);
    g_call(STAMP28_SET_80096C6C);
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
    g_charge(6);
}

// 80096A30 (p) -> StackPushEntry_80095208 (the word at p + 0x20) as it comes. Callers:
// 80091588 (in 80090658), 80093828 (in 800937F0), 80093A4C (in 80093A14), 80093B8C (in
// 80093B4C), 80094038, 80094048 (in 80093EE4), 80094AF8 (in 80094AB0). Time: 5 before
// the call, 5. Frame: 0x10 bytes, no saved register.
void StackPushEntryOfWord20_80096A30(void) {
    uint32_t sp = enter_frame(0x10);
    g_charge(5);
    g_set_gpr(3, g_read32(G_ARG(0) + 0x20));
    g_call(PUSH_ENTRY_80095208);
    g_set_gpr(1, sp);
    g_charge(5);
}

// 80096BBC (p): Stamp28_SetBehind_80096974 (p), then the same for each child of p (the
// list at the word at p + 8, linked through the word at c + 0x14; a recursive call), so
// for the whole tree under p. Callers: 8003412C (in 80034050), 80053460 (in 80052F38),
// 80096BE0 (itself), 8011D404 (in 8011D340), 801255D0 (in 80125278), 80125D34 (in
// 80125BF0), 80125E5C (in 80125D60), 80125F74 (in 80125EBC), 80126FC0 (in 80126F58).
// Time: 6 before the first call, 2; per child 2 for the test, 2 before the call and 1;
// 2 for the last test, 6. Frame: 0x10 bytes, r31 at + 0xC (p during the first call,
// then the child).
void Stamp28TreeBehind_80096BBC(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, p);
    g_charge(6);
    g_call(STAMP28_SET_BEHIND_80096974);
    g_charge(2);
    uint32_t child = g_read32(p + 8);
    for (;;) {
        g_charge(2);
        if (child == 0)
            break;
        g_charge(2);
        g_set_gpr(3, child);
        g_set_gpr(31, child);
        g_call(CALLEE_80096BBC);
        g_charge(1);
        child = g_read32(child + 0x14);
    }
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
    g_charge(6);
}
