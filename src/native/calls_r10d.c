// Round 10 batch d: functions of 8006BDEC-80076F00 that call other game functions and use
// no float register. Several set a byte once from CountUp805D84E0ClearFirst_800306E8, two
// walk the records behind the cursor at 805D8A04 (as cursor_step_test.c), others pass
// their arguments on with a fixed one added, or call one function for each record of a
// table. What the records and globals are is not known unless a comment says so; the
// names say what is read, written and called.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them; the block with a call is charged
// before it, the callee passes its own time; the `mtlr` counts 2. Callers named are every
// direct `bl` site in the binary (tools/blocks.py --callers); "no direct caller" means
// reached through a pointer. Each function builds the original's stack frame around its
// calls (back chain, return address, saved registers in their slots, the callee-saved
// registers holding during each call what the original has in them; docs/NATIVE.md, "The
// stack frame"); each comment says which frame. In 8006DDEC a callee writes a temporary
// in that frame, at the original's address.
// Registers the original leaves set for a callee (r4, r5 still holding the caller's own
// arguments, or what an earlier callee left) are left alone, so the callee sees them as
// in the original. An INT function whose last act is a call leaves r3 as the callee
// leaves it, as the original does.
#include "guest/guest.h"
#include "native.h"

// The prologue's stwu and saved return address: the back chain at sp - size, g_lr() at
// sp + 4, r1 lowered to the frame. Returns the caller's sp, which the epilogue puts back
// in r1.
static uint32_t enter_frame(uint32_t size) {
    uint32_t sp = g_gpr(1);
    g_write32(sp - size, sp);
    g_write32(sp + 4, g_lr());
    g_set_gpr(1, sp - size);
    return sp;
}

// stw rN to its slot / lwz rN back from it.
static void save_reg(int n, uint32_t slot) { g_write32(slot, g_gpr(n)); }
static void load_reg(int n, uint32_t slot) { g_set_gpr(n, g_read32(slot)); }

enum {
    COUNT_UP_805D84E0_800306E8 = 0x800306E8,     // () -> a new number, as a byte
    CALL_SET_WORD_805D9330_8013EE58 = 0x8013EE58,
    GET_WORD4_8006CC8C = 0x8006CC8C,
    HALF2_HAS_ALL_MASK_BITS_8006CEA4 = 0x8006CEA4,
    COPY_TABLE_ENTRY16_8008BF80 = 0x8008BF80,    // (index, kind, out): two words to out
    CALL_80010BC0 = 0x80010BC0,                  // not native yet
    CALL_800C6C3C = 0x800C6C3C,                  // not native yet
    BYTE_805D89C8_IS_SET_8006F708 = 0x8006F708,
    RECORD_LISTED_8006F944 = 0x8006F944,
    RECORD_TEST_80071CC4 = 0x80071CC4,           // not native yet: (record) -> 1 or other
    RESET_ENTRIES_AND_RECORDS_80073BFC = 0x80073BFC,
    SET_FLAG30_AND_MINUS2_80073D48 = 0x80073D48,
    STORE_RECORD_SLOT_WORDS4_8006ED18 = 0x8006ED18,
    SET_FLAG_805D89B0_8006ED6C = 0x8006ED6C,
    CLEAR_FLAG_805D89B0_8006ED78 = 0x8006ED78,
    CALL_8006EADC = 0x8006EADC,                  // not native yet
    MATRIX4X4_FROM_3X3_8007839C = 0x8007839C,
    VEC4_FROM_VEC3_W1_800782CC = 0x800782CC,
    CALL_80076800 = 0x80076800,                  // not native yet

    BYTE_805D7370 = 0x805D7370,   // .sdata, r13 - 0x7C10: 0xFF until set
    BYTE_805D7378 = 0x805D7378,   // .sdata, r13 - 0x7C08: 0xFF until set
    BYTE_805D7380 = 0x805D7380,   // .sdata, r13 - 0x7C00
    BYTE_805D73A8 = 0x805D73A8,   // .sdata, r13 - 0x7BD8: 0xFF until set
    BYTE_805D73CC = 0x805D73CC,   // .sdata, r13 - 0x7BB4
    CURSOR_805D8A04 = 0x805D8A04, // .sbss, r13 - 0x657C (cursor_step_test.c)
    WORDS_8042E9FC = 0x8042E9FC,  // made with lis/addi (.bss)
    TABLE_8042F620 = 0x8042F620,  // records of 0xFC bytes (.bss)
};

// 8006BDEC () -> r3 as CallSetWord805D9330_8013EE58 leaves it. When the byte at 805D7370
// is 0xFF, it is set to the low byte of CountUp805D84E0ClearFirst_800306E8 () (called
// with the registers as they came); then CallSetWord805D9330_8013EE58 (0xFF). So the
// byte is a number handed out once, on first use. Caller: 8003C108 (in 8003C0D0, the only
// direct one; it does not read r3). Frame: 0x10 bytes, no saved register. Time: 6; 1,
// call, 1 when the byte is 0xFF; 2, call, 5.
void InitByte805D7370AndCall8013EE58_8006BDEC(void) {
    g_charge(6);
    uint32_t sp = enter_frame(0x10);
    if (g_read8(BYTE_805D7370) == 0xFF) {
        g_charge(1);
        g_call(COUNT_UP_805D84E0_800306E8);
        g_charge(1);
        g_write8(BYTE_805D7370, (uint8_t)g_gpr(3));
    }
    g_charge(2);
    g_set_gpr(3, 0xFF);
    g_call(CALL_SET_WORD_805D9330_8013EE58);
    g_set_gpr(1, sp);
    g_charge(5);
}

// 8006CCDC (a, mask) -> 1 when mask & 0xFFFF is 0; else with w = GetWord4_8006CC8C (a,
// mask) (r3 and r4 as they came): 0 when w is 0 or 0xFFFFFFFF, otherwise
// Half2HasAllMaskBits_8006CEA4 (w, mask) as it returns. So w is a record found from a,
// with 0 and -1 for none; what the mask selects is not known. Callers: 80044798, 800447DC,
// 80044834 (in 80044720), 800454A0, 80045590, 800456C0 (in 800453B4). Frame (on every
// path): 0x10 bytes, r31 at +0xC, r31 = mask during the calls. Time: 7 + 2 + 6
// for mask 0; 7 + 1, call, 2 + 2 + 6 for w 0; 7 + 1, call, 2 + 3 + 2 + 6 for w -1;
// 7 + 1, call, 2 + 3 + 2, call, 6.
void HasMaskBits_8006CCDC(void) {
    uint32_t mask = G_ARG(1);
    g_charge(7);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, mask);
    if ((mask & 0xFFFF) == 0) {
        g_charge(2 + 6);
        G_RETURN(1);
        goto out;
    }
    g_charge(1);
    g_call(GET_WORD4_8006CC8C);
    g_charge(2);
    uint32_t w = g_gpr(3);
    if (w == 0) {
        g_charge(2 + 6);
        G_RETURN(0);
        goto out;
    }
    g_charge(3);
    if (w + 0x10000u == 0xFFFFu) {
        g_charge(2 + 6);
        G_RETURN(0);
        goto out;
    }
    g_charge(2);
    g_set_gpr(4, mask);
    g_call(HALF2_HAS_ALL_MASK_BITS_8006CEA4);
    g_charge(6);
out:
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
}

// 8006CD3C () -> r3 as below. When the byte at 805D7378 is 0xFF, it is set to the low
// byte of CountUp805D84E0ClearFirst_800306E8 () and r3 is left as that returns;
// otherwise r3 is left as it came. Caller: 8006CD9C (in 8006CD6C, the only direct one).
// Frame (on both paths): 0x10 bytes, no saved register.
// Time: 6 + 5; 6 + 1, call, 1 + 5 when the byte is 0xFF.
void InitByte805D7378_8006CD3C(void) {
    g_charge(6);
    uint32_t sp = enter_frame(0x10);
    if (g_read8(BYTE_805D7378) == 0xFF) {
        g_charge(1);
        g_call(COUNT_UP_805D84E0_800306E8);
        g_charge(1);
        g_write8(BYTE_805D7378, (uint8_t)g_gpr(3));
    }
    g_charge(5);
    g_set_gpr(1, sp);
}

// 8006DDEC (out_a, out_b) -> r3 as CopyTableEntry16_8008BF80 leaves it. That function
// (the byte at 805D7380, 1, temp) writes two words to a temporary in this function's
// frame (0x20 bytes; the temporary at +8), which are then copied to out_a and out_b, in
// that order. Frame: 0x20 bytes, the temporary at +8, r31 at +0x1C and r30 at +0x18;
// r31 = out_b and r30 = out_a during the call. Caller: 8018F87C (in 8018F864, the only
// direct one). Time: 11, call, 11.
void TableEntry16ToTwoWords_8006DDEC(void) {
    uint32_t out_a = G_ARG(0), out_b = G_ARG(1);
    g_charge(11);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20, temp = frame + 8;
    g_set_gpr(5, temp);
    save_reg(31, frame + 0x1C);
    g_set_gpr(31, out_b);
    g_set_gpr(4, 1);
    save_reg(30, frame + 0x18);
    g_set_gpr(30, out_a);
    g_set_gpr(3, g_read8(BYTE_805D7380));
    g_call(COPY_TABLE_ENTRY16_8008BF80);
    g_charge(11);
    g_write32(out_a, g_read32(temp + 0));
    g_write32(out_b, g_read32(temp + 4));
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    g_set_gpr(1, sp);
}

// 8006DEB4 () -> r3 as 80010BC0 leaves it: 80010BC0 (8042E9FC), other registers as they
// came. 37 direct callers, from 8006CF7C (in 8006CEF4) to 8006DDD8 (in 8006DDB0). Frame:
// 0x10 bytes, no saved register. Time: 6, call, 5. 80010BC0 can switch threads
// (tools/g_call_check.py).
void Call80010BC0With8042E9FC_8006DEB4(void) {
    g_charge(6);
    uint32_t sp = enter_frame(0x10);
    g_set_gpr(3, WORDS_8042E9FC);
    g_call(CALL_80010BC0);
    g_set_gpr(1, sp);
    g_charge(5);
}

// 8006DEDC (n, id, level) -> r3 as 800C6C3C leaves it: 800C6C3C (id as a signed
// halfword, 1 or 2), r5 still holding level. With l = level & 0xFF, the kind is 1 when
// l is 1 to 0x54 and n (unsigned) is a multiple of 3, or l is 0x55 to 0x7F and n is
// even, or l is 0x80 or more; else 2. So level picks how often n gives kind 1: every
// third, every second or always (0 never). 800C6C3C is SDK code (it disables interrupts
// and asks SIGetType about the channel id): by the look of it the pad motor control, with
// 1 to start the motor and 2 to stop it, and this a rumble whose strength is the share
// of frames n it runs; a guess. In the recorded runs, the calls with l not 0 reach the
// serial interface and the test does not compare them (the l 0 path is compared). Caller: 8006EBF8 (in 8006EADC, the only direct one). Time
// before the call: l 0: 5 + 3 + 3 + 3; l 1-0x54: 5 + 2 + 13, then 3 for a multiple of 3,
// else 3 + 3 + 3; l 0x55-0x7F: 5 + 2 + 3 + 2 + 2, then 3 for n even, else 3 + 3; l 0x80
// or more: 5 + 2 + 3 + 2 + 3 + 3. After the call 1 + 5 for kind 1, 5 for kind 2. (The
// `mulhwu` counts 5 and the `mulli` 3 in the 13.) Frame: 0x10 bytes, no saved register;
// kind 2 is the second bl (8006DF54).
void CallWithKindByLevel_8006DEDC(void) {
    uint32_t n = G_ARG(0), id = G_ARG(1);
    uint32_t l = G_ARG(2) & 0xFF;
    int kind1 = 0;
    g_charge(5);
    uint32_t sp = enter_frame(0x10);
    if (l != 0) {
        g_charge(2);
        if (l < 0x55) {
            g_charge(13);
            if (n % 3u == 0)
                kind1 = 1;
        }
    }
    if (!kind1) {
        g_charge(3);
        if (l >= 0x55) {
            g_charge(2);
            if (l < 0x80) {
                g_charge(2);
                if ((n & 1) == 0)
                    kind1 = 1;
            }
        }
    }
    if (!kind1) {
        g_charge(3);
        if (l >= 0x80)
            kind1 = 1;
    }
    g_charge(3);
    g_set_gpr(3, (uint32_t)(int32_t)(int16_t)id);
    g_set_gpr(4, kind1 ? 1 : 2);
    if (kind1)
        g_call(CALL_800C6C3C);
    else
        g_call_from(CALL_800C6C3C, 0x8006DF54);
    g_set_gpr(1, sp);
    g_charge(kind1 ? 1 + 5 : 5);
}

// 8006F9C4 (record) -> 1 or 0. 0 when Byte805D89C8IsSet_8006F708 (record) returns 0 in
// its low halfword, or else RecordListed_8006F944 (record) does (r4 for each as the
// previous code left it); otherwise bit 2 of the byte at the word at record + 8 is set
// and 1 returned. Caller: 80073ECC (in 80073E88, the only direct one). Frame: 0x10
// bytes, r31 at +0xC, r31 = record during the calls. Time: 6, call, 2, then 1 + 6 for
// 0; 2, call, 2, then 1 + 6 for 0, 6 + 6 for 1.
void MarkRecordIfListed_8006F9C4(void) {
    uint32_t record = G_ARG(0);
    g_charge(6);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, record);
    g_call(BYTE_805D89C8_IS_SET_8006F708);
    g_charge(2);
    if ((int16_t)g_gpr(3) == 0) {
        g_charge(1 + 6);
        G_RETURN(0);
        goto out;
    }
    g_charge(2);
    g_set_gpr(3, record);
    g_call(RECORD_LISTED_8006F944);
    g_charge(2);
    if ((int16_t)g_gpr(3) == 0) {
        g_charge(1 + 6);
        G_RETURN(0);
        goto out;
    }
    g_charge(6 + 6);
    uint32_t flags = g_read32(record + 8);
    g_write8(flags, g_read8(flags) | 2);
    G_RETURN(1);
out:
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
}

// (p): the cursor at 805D8A04 is set to p + 0x18 and 80071CC4 (p + 0x18) called; then
// 80071CC4 (the cursor, read again: the callee moves it on) is called. A record passes
// when the call's low byte is 1; both calls are made either way. Returns the two
// results (1 or 0) as first + 2 * second. The second call is the second bl (`site`).
// Frame: 0x10 bytes, r31 at +0xC; r31 as it came during the first call and = the first
// result during the second. Time: 7, call, 6, call, 14 (the caller's part included).
// 80071CC4 calls through a pointer, so a thread switch cannot be ruled out
// (tools/g_call_check.py).
static uint32_t test_two_records(uint32_t site) {
    uint32_t at = G_ARG(0) + 0x18;
    g_charge(7);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_write32(CURSOR_805D8A04, at);
    g_set_gpr(3, at);
    g_call(RECORD_TEST_80071CC4);
    g_charge(6);
    uint32_t first = (g_gpr(3) & 0xFF) == 1;
    g_set_gpr(31, first);
    g_set_gpr(3, g_read32(CURSOR_805D8A04));
    g_call_from(RECORD_TEST_80071CC4, site);
    g_charge(14);
    uint32_t second = (g_gpr(3) & 0xFF) == 1;
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
    return first | second << 1;
}

// 80071D48 (p) -> 1 when the records p + 0x18 and the one after both pass, else 0
// (above). No direct caller.
void Cursor805D8A04_BothPass_80071D48(void) { G_RETURN(test_two_records(0x80071D78) == 3); }

// 80071DB0 (p) -> 1 when either of the two records passes, else 0 (above). No direct
// caller.
void Cursor805D8A04_EitherPasses_80071DB0(void) {
    G_RETURN(test_two_records(0x80071DE0) != 0);
}

// 80073980 () -> r3 as below. When the byte at 805D73A8 is 0xFF, it is set to the low
// byte of CountUp805D84E0ClearFirst_800306E8 () and r3 is left as that returns;
// otherwise r3 is left as it came. As 8006CD3C with another byte. Caller: 8003C10C (in
// 8003C0D0, the only direct one). Frame (on both paths): 0x10 bytes, no saved register.
// Time: 6 + 5; 6 + 1, call, 1 + 5 when the byte is 0xFF.
void InitByte805D73A8_80073980(void) {
    g_charge(6);
    uint32_t sp = enter_frame(0x10);
    if (g_read8(BYTE_805D73A8) == 0xFF) {
        g_charge(1);
        g_call(COUNT_UP_805D84E0_800306E8);
        g_charge(1);
        g_write8(BYTE_805D73A8, (uint8_t)g_gpr(3));
    }
    g_charge(5);
    g_set_gpr(1, sp);
}

// 80073C94 (value) -> value & 0xFF, or r3 as ResetEntriesAndRecords_80073BFC leaves it.
// When value & 0xFF differs from the byte at 805D73CC, that byte is set to it, and when
// it is 0, ResetEntriesAndRecords_80073BFC (0) is called first. So the byte is a mode or
// level number and 0 resets what 80073BFC resets; a guess. Callers: 80035C5C, 80035C7C
// (in 80035BD4), 80053ABC, 80053B5C (in 80053A84); none reads r3 after the call that
// resets. Frame (on every path): 0x10 bytes, r31 at +0xC, r31 = value during the call.
// Time: 9 + 6 when the byte is unchanged; 9 + 2 + 1 + 6 for another value not 0;
// 9 + 2 + 1, call, 1 + 6 for 0.
void SetByte805D73CC_ResetOnZero_80073C94(void) {
    uint32_t value = G_ARG(0);
    uint32_t low = value & 0xFF;
    g_charge(9);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, value);
    G_RETURN(low);
    if (low == g_read8(BYTE_805D73CC)) {
        g_charge(6);
        goto out;
    }
    g_charge(2);
    if (low == 0) {
        g_charge(1);
        g_call(RESET_ENTRIES_AND_RECORDS_80073BFC);
    }
    g_charge(1 + 6);
    g_write8(BYTE_805D73CC, (uint8_t)value);
out:
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
}

// 80073CE4 () -> r3 as below. SetFlag30AndMinus2_80073D48 is called for each of the
// 0x34-byte entries at the word at 8042F620 + 0x12E4, as many as the word at 8042F620 +
// 0x12E0 (read again before each call, compared unsigned). r3 is left as the last call
// leaves it, or 0x80430000 (the `lis` half the table's address is made from) when there
// is none.
// Callers: 8003B880 (in 8003B750), 8003BBC8 (in 8003BA34), 8003C468 (in 8003C160); none
// reads r3. Frame: 0x20 bytes, r31 at +0x1C, r30 at +0x18, r29 at +0x14; r31 =
// 8042F620, r30 = the entry and r29 = the count done during each call. Time: 11, 3
// before each entry and once more at the end, 2, call, 2 for each entry, 8 at the end.
void ResetAllEntries34_80073CE4(void) {
    g_charge(11);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    g_set_gpr(31, TABLE_8042F620);
    save_reg(30, frame + 0x18);
    save_reg(29, frame + 0x14);
    uint32_t done = 0;
    uint32_t entry = g_read32(TABLE_8042F620 + 0x12E4);
    G_RETURN(0x80430000u);
    for (;;) {
        g_charge(3);
        if (!(done < g_read32(TABLE_8042F620 + 0x12E0)))
            break;
        g_charge(2);
        g_set_gpr(30, entry);
        g_set_gpr(29, done);
        g_set_gpr(3, entry);
        g_call(SET_FLAG30_AND_MINUS2_80073D48);
        g_charge(2);
        done++;
        entry += 0x34;
    }
    g_charge(8);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    load_reg(29, frame + 0x14);
    g_set_gpr(1, sp);
}

// 800745D8 (...) -> r3 as StoreRecordSlotWords4_8006ED18 leaves it: a call of it with the
// registers as they came. Caller: 801232D8 (in 801232D4, the only direct one). Frame:
// 0x10 bytes, no saved register. Time: 4, call, 5.
void CallStoreRecordSlotWords4_800745D8(void) {
    g_charge(4);
    uint32_t sp = enter_frame(0x10);
    g_call(STORE_RECORD_SLOT_WORDS4_8006ED18);
    g_set_gpr(1, sp);
    g_charge(5);
}

// 80074630 (): SetFlag805D89B0_8006ED6C (), which leaves r3 as it came. Callers: 8003ABA0
// (in 8003AB74), 8005FE94 (in 8005FE10), 80061C00 (in 80061ADC), 801232E4 (in 801232E0).
// Frame: 0x10 bytes, no saved register. Time: 4, call, 5.
void CallSetFlag805D89B0_80074630(void) {
    g_charge(4);
    uint32_t sp = enter_frame(0x10);
    g_call(SET_FLAG_805D89B0_8006ED6C);
    g_set_gpr(1, sp);
    g_charge(5);
}

// 80074650 (): ClearFlag805D89B0_8006ED78 (), which leaves r3 as it came. Callers:
// 8003AB98 (in 8003AB74), 8005FE8C (in 8005FE10), 80061BC8 (in 80061ADC), 801232FC (in
// 801232EC). Frame: 0x10 bytes, no saved register. Time: 4, call, 5.
void CallClearFlag805D89B0_80074650(void) {
    g_charge(4);
    uint32_t sp = enter_frame(0x10);
    g_call(CLEAR_FLAG_805D89B0_8006ED78);
    g_set_gpr(1, sp);
    g_charge(5);
}

// 80074670 (p) -> r3 as the last call leaves it, or 0 for p 0. When p is not 0, 8006EADC
// (p, the word at record + 8) is called for records 1 to 17 of the 0xFC-byte records at
// 8042F620, in order (record 0 is left out). Caller: 800713A4 (in 8007122C, the only
// direct one). Frame (on both paths): 0x20 bytes, r31 at +0x1C, r30 at +0x18, r29 at
// +0x14; r29 = p, r30 = the record's number and r31 = the record during each call.
// Time: 8 + 8 for p 0; else 8 + 4, 3, call, 4 for each record, 8.
void Table8042F620_CallEachWith8_80074670(void) {
    uint32_t p = G_ARG(0);
    g_charge(8);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    save_reg(30, frame + 0x18);
    save_reg(29, frame + 0x14);
    g_set_gpr(29, p);
    if (p != 0) {
        uint32_t record = TABLE_8042F620 + 0xFC;
        g_charge(4);
        for (uint32_t i = 1; i < 0x12; i++) {
            g_charge(3);
            g_set_gpr(30, i);
            g_set_gpr(31, record);
            g_set_gpr(4, g_read32(record + 8));
            g_set_gpr(3, p);
            g_call(CALL_8006EADC);
            g_charge(4);
            record += 0xFC;
        }
    }
    g_charge(8);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    load_reg(29, frame + 0x14);
    g_set_gpr(1, sp);
}

// 80076F00 (t, m, v) -> r3 as 80076800 leaves it. Matrix4x4_From3x3_8007839C (t + 4, m,
// v) (r4 and r5 as they came), Vec4_FromVec3W1_800782CC (t + 0x34, v) (r5 as the first
// call left it), then 80076800 (t) (r4 as the second call left it). So t is a transform
// whose matrix is at +4 and whose point (w = 1) is at +0x34, both set here, and 80076800
// works out the rest; a guess from the callees' names. Caller: 800595FC (in 800594B8,
// the only direct one). Frame: 0x10 bytes, r31 at +0xC and r30 at +8; r31 = v and r30 =
// t during the calls. Time: 9, call, 3, call, 2, call, 7.
void Transform_SetMatrixAndPoint_80076F00(void) {
    uint32_t t = G_ARG(0), v = G_ARG(2);
    g_charge(9);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, v);
    save_reg(30, frame + 8);
    g_set_gpr(30, t);
    g_set_gpr(3, t + 4);
    g_call(MATRIX4X4_FROM_3X3_8007839C);
    g_charge(3);
    g_set_gpr(4, v);
    g_set_gpr(3, t + 0x34);
    g_call(VEC4_FROM_VEC3_W1_800782CC);
    g_charge(2);
    g_set_gpr(3, t);
    g_call(CALL_80076800);
    g_charge(7);
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 8);
    g_set_gpr(1, sp);
}
