// Round 11 batch a: functions of 80010C00-8003D56C that call other game functions, some
// native (AsciiToUpperInPlace, SetFlagByKind_800320A8, the list helpers of the 80090000s,
// StrICmp_800270F0, ...) and some not native yet. What the records and fields are is not
// known unless a comment says so.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them; the block with a call is charged
// before it, the callee passes its own time; `mtlr` counts 2, `lmw`/`stmw` 11. Callers
// named are every direct `bl` site in the binary (tools/blocks.py --callers).
//
// Stack frames (since round 11): each function builds the original's frame on every
// path, as StoreWordBehindViaHelpers_80195C48 in calls_r10k.c does: the back chain at
// sp - size, the return address g_lr() at sp + 4, each register the original saves in
// its slot, r1 at the frame during the calls, and every callee-saved register the
// original changes holding, during each call, what the original has in it; r1 and those
// registers are put back before returning. The frame of each is given in its comment.
// The words below the caller's sp and the return-address slot are not compared by the
// test; the whole-run comparison sees them.
//
// Each callee gets the argument registers the original sets before the call; the others
// are left as the previous callee left them, as in the original.
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    // Callees.
    CURRENT_THREAD_800C464C = 0x800C464C,    // () -> the word at 800000E4 (the OS's
                                             // current thread, by its address)
    INIT_SEMAPHORE_800C42E0 = 0x800C42E0,    // OSInitSemaphore (sem, count)
    CALL_8002C8C0 = 0x8002C8C0,              // (p) not native
    CALL_8002F9E0 = 0x8002F9E0,              // (p) not native
    STRCPY_800186E8 = 0x800186E8,            // strcpy (dst, src)
    ASCII_TO_UPPER_800270B4 = 0x800270B4,    // AsciiToUpperInPlace (s), native
    CALL_800A2010 = 0x800A2010,              // () not native
    SET_FLAG_BY_KIND_800320A8 = 0x800320A8,  // SetFlagByKind_800320A8, native
    CALL_801375EC = 0x801375EC,              // (p, v) not native
    KIND2_IS_SET_80043EC4 = 0x80043EC4,      // Kind2_Field4_Field10_IsSet, native
    WORD_BY_KIND_80049DF4 = 0x80049DF4,      // Field4_14_WordByKind_80049DF4, native
    TABLE_CLEAR_8002CB34 = 0x8002CB34,       // Table803DBF7C_Clear_8002CB34, native
    GET_FIELD0_8004E07C = 0x8004E07C,        // GetField0_8004E07C, native
    CALL_80035434 = 0x80035434,              // (b, r, c, d) not native
    CALL_80096A9C = 0x80096A9C,              // (p, q, byte) not native
    FIELD14_OR_NULL_8009681C = 0x8009681C,   // Field14OrNull_8009681C, native: the next
                                             // record of a chain, or 0
    GET_WORD_803E8210_8003CE2C = 0x8003CE2C, // GetWord803E8210, native
    GET_FIELD04_8003CE24 = 0x8003CE24,       // GetField04, native
    LIST_TAIL_80090240 = 0x80090240,         // List_Tail_80090240, native
    BYTE195_IS_ONE_80092490 = 0x80092490,    // Byte195IsOneNot194_80092490, native
    CALL_80037B54 = 0x80037B54,              // (p, flag) not native
    WORD4_FIELD188_80090248 = 0x80090248,    // Word4Field188_80090248, native: the
                                             // record before, in that list
    GLOBAL_803E8204_80030F5C = 0x80030F5C,   // Global803E8204_80030F5C, native
    GET_WORD0C_80030EC0 = 0x80030EC0,        // GetWord0C_80030EC0, native
    CHAIN_FIRST_MARKED_80030F6C = 0x80030F6C, // Chain_FirstMarked10_80030F6C, native
    TABLE_GET_800961B0 = 0x800961B0,         // Table80436B34_Get_800961B0, native
    CALL_80038500 = 0x80038500,              // (0, message) not native
    STRICMP_800270F0 = 0x800270F0,           // StrICmp_800270F0, native
    CALL_800392B4 = 0x800392B4,              // (a, 0, b) not native
    GET_WORD_805D8B38_8009C2D0 = 0x8009C2D0, // GetWord805D8B38_8009C2D0, native
    CLEAR_FLAG_80074650 = 0x80074650,        // CallClearFlag805D89B0_80074650, native
    SET_FLAG_80074630 = 0x80074630,          // CallSetFlag805D89B0_80074630, native
    CHAIN1C_FIND_KIND2_8003CEF4 = 0x8003CEF4, // Chain1C_FindKind2, native
    CALL_8004CFF0 = 0x8004CFF0,              // (p) not native
    GET_FIELD00_8004AC4C = 0x8004AC4C,       // GetField00, native
    GET_WORD0_8006CC84 = 0x8006CC84,         // GetWord0_8006CC84, native

    // Data.
    GLOBALS_803E7C0C = 0x803E7C0C,           // a large structure of globals
    WORD_805D8464 = 0x805D8464,              // r13 - 0x6B1C
    SEMAPHORE_803D13F4 = 0x803D13F4,         // five semaphores of 12 bytes each
    SEMAPHORE_803D1400 = 0x803D1400,
    SEMAPHORE_803D140C = 0x803D140C,
    SEMAPHORE_803D1418 = 0x803D1418,
    SEMAPHORE_803D1424 = 0x803D1424,
    NAME_803DCC50 = 0x803DCC50,              // a string buffer
    BYTE_805D8580 = 0x805D8580,              // r13 - 0x6A00
    WORD_805D7000 = 0x805D7000,              // r13 - 0x7F80
    COUNT_805D7004 = 0x805D7004,             // r13 - 0x7F7C
    SINGLE_805D8530 = 0x805D8530,            // r13 - 0x6A50
    SINGLE_805D8534 = 0x805D8534,            // r13 - 0x6A4C
    WORD_805D859C = 0x805D859C,              // r13 - 0x69E4
    WORD_805D8594 = 0x805D8594,              // r13 - 0x69EC
    TABLE_801FA418 = 0x801FA418,             // .data: count, ..., records, ..., slots
    MESSAGE_801FA454 = 0x801FA454,           // .data (passed to 80038500)
    HALF_805D8AB0 = 0x805D8AB0,              // r13 - 0x64D0: a signed count
    RECORD_803E9764 = 0x803E9764,
    WORD_805D71C8 = 0x805D71C8,              // r13 - 0x7DB8
};

// lfs: a single widened to double exactly; a NaN keeps its payload (a signalling one
// stays signalling). As load_single in small_fields_r8f.c.
static double load_single(uint32_t addr) {
    uint32_t bits = g_read32(addr);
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

// The original's prologue: back chain at sp - size, the return address at sp + 4, r1
// lowered to the frame. Returns the caller's sp.
static uint32_t open_frame(uint32_t size) {
    uint32_t sp = g_gpr(1);
    g_write32(sp - size, sp);
    g_write32(sp + 4, g_lr());
    g_set_gpr(1, sp - size);
    return sp;
}

// Saves callee-saved register n in its frame slot; returns its value.
static uint32_t save_reg(int n, uint32_t slot) {
    uint32_t v = g_gpr(n);
    g_write32(slot, v);
    return v;
}

// A 0x10-byte frame with nothing saved, one call, r3 as the callee leaves it.
static void wrap(uint32_t callee, uint32_t before, uint32_t after) {
    uint32_t sp = open_frame(0x10);
    g_charge(before);
    g_call(callee);
    g_set_gpr(1, sp);
    g_charge(after);
}

// 80010C00 () -> t: t = 800C464C (), the word at 800000E4 (the OS's current thread, by
// its address), stored at 805D8464 and returned. Frame 0x10. Caller: 80010218 (in
// 800101F4), at start-up. Time: 4 before the call, 6 after.
void StoreCurrentThread_80010C00(void) {
    uint32_t sp = open_frame(0x10);
    g_charge(4);
    g_call(CURRENT_THREAD_800C464C);
    g_charge(6);
    g_write32(WORD_805D8464, g_gpr(3));
    g_set_gpr(1, sp);
}

// OSInitSemaphore (sem, 0) with r3 and r4 as the original sets them.
static void init_semaphore(uint32_t sem) {
    g_set_gpr(3, sem);
    g_set_gpr(4, 0);
    g_call(INIT_SEMAPHORE_800C42E0);
}

// 80010D78 (): OSInitSemaphore (803D13F4, 0) and (803D1400, 0). r3 as the second call
// leaves it. Frame 0x10. Caller: 80010228 (in 800101F4), at start-up. Time: 7 before the
// first call, 4 before the second, 5 after.
void InitSemaphores803D13F4_80010D78(void) {
    uint32_t sp = open_frame(0x10);
    g_charge(7);
    init_semaphore(SEMAPHORE_803D13F4);
    g_charge(4);
    init_semaphore(SEMAPHORE_803D1400);
    g_set_gpr(1, sp);
    g_charge(5);
}

// 80010E54 (): OSInitSemaphore (803D140C, 0). r3 as the call leaves it. Frame 0x10.
// Caller: 8001021C (in 800101F4), at start-up. Time: 7 before the call, 5 after.
void InitSemaphore803D140C_80010E54(void) {
    uint32_t sp = open_frame(0x10);
    g_charge(7);
    init_semaphore(SEMAPHORE_803D140C);
    g_set_gpr(1, sp);
    g_charge(5);
}

// 80010ED0 (): OSInitSemaphore (803D1418, 0) and (803D1424, 0). r3 as the second call
// leaves it. Frame 0x10. Caller: 80010220 (in 800101F4), at start-up. Time: 7 before the
// first call, 4 before the second, 5 after.
void InitSemaphores803D1418_80010ED0(void) {
    uint32_t sp = open_frame(0x10);
    g_charge(7);
    init_semaphore(SEMAPHORE_803D1418);
    g_charge(4);
    init_semaphore(SEMAPHORE_803D1424);
    g_set_gpr(1, sp);
    g_charge(5);
}

// 8002C9B8 (p) -> r3: 8002C8C0 (p) first. Then, when the word at p + 0x58 has a bit of
// 01FFE000 set, for each i from 0 while i (as a signed half) < the signed half at
// rec + 2, rec = the word at p + 0x6C (read again each pass): when the signed half
// (the word at rec + 0xC)[i] is 7 and the word at p + 0x58 (read again) has a bit of
// 001E0000 set, the word at p + 0x220 = (the word at rec + 0x10)[i], and when the
// signed half at (that word) + 4 is not 0, 8002F9E0 (p) with r4 = rec. r3 is left as
// the original leaves it: 8002C8C0's result when the bits are clear, else the count i
// at which the loop ended (sign-extended half) (declared INT). Frame 0x20: r28-r31
// saved at sp - 0x10..sp - 4 (r28 lowest); during the calls r28 = p and, in the loop,
// r29 = i, r30 = 4i, r31 = 2i. Caller: 8002CB10 (in 8002CA7C). Time: 9 before the first
// call, 3, then 9 at the end when the bits are clear; else 4, and per pass 5 for the
// test, 4, then 1 + 3 when the half is not 7, 3 + 3 when the second bits are clear,
// 7 + 3 when the half at +4 is 0, 7 + 2 before the call and 3 after; 5 + 9 at the end.
void ForKind7Entries_Call8002F9E0_8002C9B8(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp = open_frame(0x20), frame = sp - 0x20;
    uint32_t s31 = save_reg(31, frame + 0x1C);
    uint32_t s30 = save_reg(30, frame + 0x18);
    uint32_t s29 = save_reg(29, frame + 0x14);
    uint32_t s28 = save_reg(28, frame + 0x10);
    g_set_gpr(28, p);
    g_charge(9);
    g_set_gpr(3, p);
    g_call(CALL_8002C8C0);
    g_charge(3);
    if ((g_read32(p + 0x58) & 0x01FFE000u) != 0) {
        g_charge(4);
        uint32_t i = 0;
        int32_t ended;
        for (;;) {
            g_charge(5);
            uint32_t rec = g_read32(p + 0x6C);
            int32_t n = (int16_t)g_read16(rec + 2);
            if ((int32_t)(int16_t)i >= n) {
                ended = (int16_t)i;
                break;
            }
            g_charge(4);
            uint32_t kinds = g_read32(rec + 0xC);
            if ((int16_t)g_read16(kinds + 2 * i) == 7) {
                g_charge(3);
                if ((g_read32(p + 0x58) & 0x001E0000u) != 0) {
                    g_charge(7);
                    uint32_t entries = g_read32(rec + 0x10);
                    g_write32(p + 0x220, g_read32(entries + 4 * i));
                    uint32_t e = g_read32(p + 0x220);
                    if ((int16_t)g_read16(e + 4) != 0) {
                        g_charge(2);
                        g_set_gpr(29, i);
                        g_set_gpr(30, 4 * i);
                        g_set_gpr(31, 2 * i);
                        g_set_gpr(3, p);
                        g_set_gpr(4, rec);
                        g_call(CALL_8002F9E0);
                    }
                }
            } else {
                g_charge(1);
            }
            g_charge(3);
            i++;
        }
        G_RETURN((uint32_t)ended);
    }
    g_set_gpr(28, s28);
    g_set_gpr(29, s29);
    g_set_gpr(30, s30);
    g_set_gpr(31, s31);
    g_set_gpr(1, sp);
    g_charge(9);
}

// 8003069C (s): strcpy (803DCC50, s), then AsciiToUpperInPlace (803DCC50): the string
// copied to the buffer at 803DCC50 and made upper case. r5 = 803E0000 at the first call,
// as the original leaves it. r3 as the second call leaves it. Frame 0x10. Callers:
// 8001020C (in 800101F4), 80122A38 (in 801229FC). Time: 7 before the first call, 3
// before the second, 5 after.
void CopyUpperTo803DCC50_8003069C(void) {
    uint32_t s = G_ARG(0);
    uint32_t sp = open_frame(0x10);
    g_charge(7);
    g_set_gpr(5, 0x803E0000u);
    g_set_gpr(4, s);
    g_set_gpr(3, NAME_803DCC50);
    g_call(STRCPY_800186E8);
    g_charge(3);
    g_set_gpr(3, NAME_803DCC50);
    g_call(ASCII_TO_UPPER_800270B4);
    g_set_gpr(1, sp);
    g_charge(5);
}

// 80031EC0 (): 800A2010 () with the registers as they came; r3 as it leaves it. Frame
// 0x10. Caller: 8003C12C (in 8003C0D0). Time: 4 before the call, 5 after.
void Call800A2010_80031EC0(void) { wrap(CALL_800A2010, 4, 5); }

// 80032000 (s): strcpy (803E7C2B, s): the string copied to 0x1F bytes into the globals
// at 803E7C0C. r5 = 803E7C0C at the call, as the original leaves it. r3 as strcpy leaves
// it. Frame 0x10. Callers: 800322B0, 800322E8 (in 80032234), 800327E8, 80032820 (in
// 80032688). Time: 8 before the call, 5 after.
void CopyStringToGlobals1F_80032000(void) {
    uint32_t s = G_ARG(0);
    uint32_t sp = open_frame(0x10);
    g_charge(8);
    g_set_gpr(5, GLOBALS_803E7C0C);
    g_set_gpr(4, s);
    g_set_gpr(3, GLOBALS_803E7C0C + 0x1F);
    g_call(STRCPY_800186E8);
    g_set_gpr(1, sp);
    g_charge(5);
}

// 80032074 (a, b): SetFlagByKind_800320A8 (803E7C6C, a, b), r6 = 803E7C0C as the
// original leaves it. r3 as the callee leaves it. Frame 0x10. Caller: 8003C248 (in
// 8003C160). Time: 9 before the call, 5 after.
void SetGlobalFlagByKind_80032074(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1);
    uint32_t sp = open_frame(0x10);
    g_charge(9);
    g_set_gpr(6, GLOBALS_803E7C0C);
    g_set_gpr(5, b);
    g_set_gpr(4, a);
    g_set_gpr(3, GLOBALS_803E7C0C + 0x60);
    g_call(SET_FLAG_BY_KIND_800320A8);
    g_set_gpr(1, sp);
    g_charge(5);
}

// 80033DB4 (p, v): unless the word at p + 8 equals v, 801375EC (p, v) (which, by its
// first instructions, moves that word to p + 0xC and stores v at p + 8). r3 is p when
// nothing is called, else as the callee leaves it. Frame 0x10. Callers: 80033D48,
// 80033D7C (in 80033AE4). Time: 6, then 1 before the call; 5 at the end.
void SetWord8UnlessEqual_80033DB4(void) {
    uint32_t p = G_ARG(0), v = G_ARG(1);
    uint32_t sp = open_frame(0x10);
    g_charge(6);
    if (g_read32(p + 8) != v) {
        g_charge(1);
        g_call(CALL_801375EC);
    }
    g_set_gpr(1, sp);
    g_charge(5);
}

// 8003501C (a, b, c, d) -> n: when the byte at 805D8580 is not 0 and
// Kind2_Field4_Field10_IsSet (b) gives a low byte not 0: the word at a + 0x28 = 0 and 0
// is returned. Otherwise, when the word at (the word at b + 4) + 0x14 is 0, or
// Field4_14_WordByKind_80049DF4 (1, b) gives 0, 0 is returned. Otherwise: the word at
// 805D7000 = a, the count at 805D7004 = 0; Table803DBF7C_Clear_8002CB34 (); 80035434 (b,
// GetField0_8004E07C (the word at (the word at b + 4) + 0x20), c, d), which may set the
// count. Then for each of the count's records of 0x68 bytes from a: the word at +0x28 = 2
// when its bit 1 was set, else 1, then | 4 when its bit 2 was set (re-read and stored
// again); the singles at +0x58, +0x5C = the singles at 805D8530, 805D8534 (bits). Returns
// the count of records done (the last index as a signed half, + 1), or 0. Float
// registers: f0 = the single at 805D8534 (both halves) when a record was done, else
// unchanged. Frame 0x20: r27-r31 saved at sp - 0x14..sp - 4 (stmw); during the calls
// r27 = a, r28 = b, r29 = c, r30 = d, r31 = 0. Callers: 8007C334 (in 8007C2E4), 80085750
// (in 800856F8). Time: 22 (with the stmw), then 2 + 2 + 4 + 16 when the first test
// returns; 4, 3, 2, then 4, 3, 5 before the three calls, 3, per pass 4 + 4 + (3 or 2) +
// 2 + (3 when bit 2) + 7; 1 + 16 at the end.
void ResetRecordsAfterCall80035434_8003501C(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1), c = G_ARG(2), d = G_ARG(3);
    uint32_t sp = open_frame(0x20), frame = sp - 0x20;
    uint32_t s27 = save_reg(27, frame + 0xC);
    uint32_t s28 = save_reg(28, frame + 0x10);
    uint32_t s29 = save_reg(29, frame + 0x14);
    uint32_t s30 = save_reg(30, frame + 0x18);
    uint32_t s31 = save_reg(31, frame + 0x1C);
    g_set_gpr(27, a);
    g_set_gpr(28, b);
    g_set_gpr(29, c);
    g_set_gpr(30, d);
    g_set_gpr(31, 0);
    g_charge(22);
    uint32_t result = 0;
    bool done = false;
    if (g_read8(BYTE_805D8580) != 0) {
        g_charge(2);
        g_set_gpr(3, b);
        g_call(KIND2_IS_SET_80043EC4);
        g_charge(2);
        if ((g_gpr(3) & 0xFF) != 0) {
            g_charge(4);
            g_write32(a + 0x28, 0);
            done = true;
        }
    }
    if (!done) {
        g_charge(4);
        if (g_read32(g_read32(b + 4) + 0x14) != 0) {
            g_charge(3);
            g_set_gpr(4, b);
            g_set_gpr(3, 1);
            g_call(WORD_BY_KIND_80049DF4);
            g_charge(2);
            if (g_gpr(3) != 0) {
                g_charge(4);
                g_write32(WORD_805D7000, a);
                g_write32(COUNT_805D7004, 0);
                g_call(TABLE_CLEAR_8002CB34);
                g_charge(3);
                g_set_gpr(3, g_read32(g_read32(b + 4) + 0x20));
                g_call(GET_FIELD0_8004E07C);
                g_charge(5);
                g_set_gpr(4, g_gpr(3));
                g_set_gpr(3, b);
                g_set_gpr(5, c);
                g_set_gpr(6, d);
                g_call(CALL_80035434);
                g_charge(3);
                uint32_t rec = a;
                bool any = false;
                for (uint32_t i = 0;; i++) {
                    g_charge(4);
                    int32_t idx = (int16_t)i;
                    if (idx >= (int32_t)g_read32(COUNT_805D7004)) break;
                    g_charge(4);
                    uint32_t old = g_read32(rec + 0x28);
                    if ((old & 1) == 1) {
                        g_charge(3);
                        g_write32(rec + 0x28, 2);
                    } else {
                        g_charge(2);
                        g_write32(rec + 0x28, 1);
                    }
                    g_charge(2);
                    if ((old & 2) != 0) {
                        g_charge(3);
                        g_write32(rec + 0x28, g_read32(rec + 0x28) | 4);
                    }
                    g_charge(7);
                    result = (uint32_t)(idx + 1);
                    g_write32(rec + 0x58, g_read32(SINGLE_805D8530));
                    g_write32(rec + 0x5C, g_read32(SINGLE_805D8534));
                    any = true;
                    rec += 0x68;
                }
                if (any) g_set_fpr_single(0, load_single(SINGLE_805D8534));
            }
        }
        g_charge(1);
    }
    G_RETURN(result);
    g_set_gpr(27, s27);
    g_set_gpr(28, s28);
    g_set_gpr(29, s29);
    g_set_gpr(30, s30);
    g_set_gpr(31, s31);
    g_set_gpr(1, sp);
    g_charge(16);
}

// 800374A8 (p): 80096A9C (p, the word at 805D859C, the byte at (the word at (the word at
// p + 4) + 4) + 0x28). r3 as the callee leaves it. Frame 0x10. Callers: 800319C4 (in
// 800318AC), 8003B97C (in 8003B750), 80088510 (in 800884E4), 800905BC (in 80090588),
// 8011D4D4 (in 8011D340), 80129C3C (in 80129B00). Time: 8 before the call, 5 after.
void Call80096A9CWithByte28_800374A8(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp = open_frame(0x10);
    g_charge(8);
    uint32_t r5 = g_read32(p + 4);
    uint32_t r4 = g_read32(WORD_805D859C);
    r5 = g_read32(r5 + 4);
    g_set_gpr(4, r4);
    g_set_gpr(5, g_read8(r5 + 0x28));
    g_call(CALL_80096A9C);
    g_set_gpr(1, sp);
    g_charge(5);
}

// 800374D8 (q) -> r3: walks the chain from the word at q + 8 (next record:
// Field14OrNull_8009681C, called for each record before it is looked at). For each
// record whose word 0 is 2: when the byte at (the word at (the word at rec + 4) + 4) +
// 0x28 is 0 the function returns at once; else it walks the chain from the word at
// rec + 8 the same way and calls 80096A9C (r, q, 0) for each record r there whose word 0
// is 2. r3 is left as the original leaves it (declared INT): the record pointer read
// when it returns early, else the last result of Field14OrNull_8009681C. Frame 0x20:
// r28-r31 saved at sp - 0x10..sp - 4; during the calls r28 = q, r31 = the record being
// looked at, r30 = the next outer record, r29 = the next inner one; each of the four
// calls of Field14OrNull_8009681C names its own bl (g_call_from). Callers: 8003761C,
// 80037624 (in 800375AC). Time: 11 before the first call, 2; per outer pass 2 for the
// test, 3, then 3 + 1 around the next call when word 0 is not 2, else 5 (and 9 at the end
// when the byte is 0), 3 before the inner chain's first call, 2, per inner pass 2, 3, (4
// before 80096A9C), 3 + 1 around the next call; 2 at the end of the inner chain, then 3 +
// 1; at the end 2 + 9.
void WalkChainCall80096A9C_800374D8(void) {
    uint32_t q = G_ARG(0);
    uint32_t sp = open_frame(0x20), frame = sp - 0x20;
    uint32_t s31 = save_reg(31, frame + 0x1C);
    uint32_t s30 = save_reg(30, frame + 0x18);
    uint32_t s29 = save_reg(29, frame + 0x14);
    uint32_t s28 = save_reg(28, frame + 0x10);
    g_set_gpr(28, q);
    g_charge(11);
    uint32_t r31 = g_read32(q + 8);
    g_set_gpr(31, r31);
    g_set_gpr(3, r31);
    g_call_from(FIELD14_OR_NULL_8009681C, 0x80037500);
    uint32_t r30 = g_gpr(3);
    g_set_gpr(30, r30);
    g_charge(2);
    for (;;) {
        g_charge(2);
        if (r31 == 0) break;
        g_charge(3);
        if (g_read32(r31) == 2) {
            g_charge(5);
            uint32_t r3 = g_read32(g_read32(r31 + 4) + 4);
            if (g_read8(r3 + 0x28) == 0) {
                g_set_gpr(3, r3);
                g_charge(9);
                goto out;
            }
            g_charge(3);
            r31 = g_read32(r31 + 8);
            g_set_gpr(31, r31);
            g_set_gpr(3, r31);
            g_call_from(FIELD14_OR_NULL_8009681C, 0x80037534);
            uint32_t r29 = g_gpr(3);
            g_set_gpr(29, r29);
            g_charge(2);
            for (;;) {
                g_charge(2);
                if (r31 == 0) break;
                g_charge(3);
                if (g_read32(r31) == 2) {
                    g_charge(4);
                    g_set_gpr(3, r31);
                    g_set_gpr(4, q);
                    g_set_gpr(5, 0);
                    g_call(CALL_80096A9C);
                }
                g_charge(3);
                r31 = r29;
                g_set_gpr(31, r31);
                g_set_gpr(3, r29);
                g_call_from(FIELD14_OR_NULL_8009681C, 0x80037564);
                g_charge(1);
                r29 = g_gpr(3);
                g_set_gpr(29, r29);
            }
        }
        g_charge(3);
        r31 = r30;
        g_set_gpr(31, r31);
        g_set_gpr(3, r30);
        g_call_from(FIELD14_OR_NULL_8009681C, 0x8003757C);
        g_charge(1);
        r30 = g_gpr(3);
        g_set_gpr(30, r30);
    }
    g_charge(9);
out:
    g_set_gpr(28, s28);
    g_set_gpr(29, s29);
    g_set_gpr(30, s30);
    g_set_gpr(31, s31);
    g_set_gpr(1, sp);
}

// 800375AC () -> r3: walks the chain from the word at GetField04 (GetWord803E8210 ()) +
// 8 (next record: Field14OrNull_8009681C, called for each record before it is looked
// at), calling 80096A9C (rec, the word at 805D859C, the byte at (the word at (the word at
// rec + 4) + 4) + 0x28) for each record whose word 0 is 2; then
// WalkChainCall80096A9C_800374D8 (the word at 805D859C) and (the word at 805D8594). r3 as
// the last call leaves it (declared INT). Frame 0x10: r31 at sp - 4, r30 at sp - 8;
// during the calls r31 = the record being looked at, r30 = the next one. Callers:
// 8003BA18 (in 8003B9FC), 8003BAA0 (in 8003BA34). Time: 6, 1, 3 before the first three
// calls, 2; per pass 2 for the test, 3, (6 before 80096A9C), 3 + 1 around the next call;
// at the end 2, 2 and 2 before the last two calls, 7 after.
void WalkGlobalChainCall80096A9C_800375AC(void) {
    uint32_t sp = open_frame(0x10), frame = sp - 0x10;
    uint32_t s31 = save_reg(31, frame + 0xC);
    uint32_t s30 = save_reg(30, frame + 8);
    g_charge(6);
    g_call(GET_WORD_803E8210_8003CE2C);
    g_charge(1);
    g_call(GET_FIELD04_8003CE24);
    g_charge(3);
    uint32_t r31 = g_read32(g_gpr(3) + 8);
    g_set_gpr(31, r31);
    g_set_gpr(3, r31);
    g_call(FIELD14_OR_NULL_8009681C);
    uint32_t r30 = g_gpr(3);
    g_set_gpr(30, r30);
    g_charge(2);
    for (;;) {
        g_charge(2);
        if (r31 == 0) break;
        g_charge(3);
        if (g_read32(r31) == 2) {
            g_charge(6);
            uint32_t r5 = g_read32(r31 + 4);
            g_set_gpr(3, r31);
            g_set_gpr(4, g_read32(WORD_805D859C));
            r5 = g_read32(r5 + 4);
            g_set_gpr(5, g_read8(r5 + 0x28));
            g_call(CALL_80096A9C);
        }
        g_charge(3);
        r31 = r30;
        g_set_gpr(31, r31);
        g_set_gpr(3, r30);
        g_call(FIELD14_OR_NULL_8009681C);
        g_charge(1);
        r30 = g_gpr(3);
        g_set_gpr(30, r30);
    }
    g_charge(2);
    g_set_gpr(3, g_read32(WORD_805D859C));
    g_call(0x800374D8);
    g_charge(2);
    g_set_gpr(3, g_read32(WORD_805D8594));
    g_call(0x800374D8);
    g_set_gpr(30, s30);
    g_set_gpr(31, s31);
    g_set_gpr(1, sp);
    g_charge(7);
}

// 80038280 () -> 0: for each record r from List_Tail_80090240 () back through
// Word4Field188_80090248 (r): when Byte195IsOneNot194_80092490 (r) is not 0, 80037B54
// (the word at e, 1) for each e of the chain from the word at (the word at r + 4) (next
// at e + 4). r3 is 0 at the end, as the original leaves it (declared INT). Frame 0x10:
// r31 at sp - 4, r30 at sp - 8; during the calls r30 = r and r31 = e (or what it was).
// Caller: 80038018 (in 80038000). Time: 6 before the first call, 2; per record 2 for the
// test, 2 before 80092490, 2, (3, then per element 2 + 3 before the call and 1, 2 at the
// end), 2 before 80090248 and 1 after; 2 + 7 at the end.
void ForMarkedRecordsCall80037B54_80038280(void) {
    uint32_t sp = open_frame(0x10), frame = sp - 0x10;
    uint32_t s31 = save_reg(31, frame + 0xC);
    uint32_t s30 = save_reg(30, frame + 8);
    g_charge(6);
    g_call(LIST_TAIL_80090240);
    uint32_t r = g_gpr(3);
    g_set_gpr(30, r);
    g_charge(2);
    for (;;) {
        g_charge(2);
        if (r == 0) break;
        g_charge(2);
        g_set_gpr(3, r);
        g_call(BYTE195_IS_ONE_80092490);
        g_charge(2);
        if (g_gpr(3) != 0) {
            g_charge(3);
            uint32_t e = g_read32(g_read32(r + 4));
            g_set_gpr(31, e);
            for (;;) {
                g_charge(2);
                if (e == 0) break;
                g_charge(3);
                g_set_gpr(3, g_read32(e));
                g_set_gpr(4, 1);
                g_call(CALL_80037B54);
                g_charge(1);
                e = g_read32(e + 4);
                g_set_gpr(31, e);
            }
        }
        g_charge(2);
        g_set_gpr(3, r);
        g_call(WORD4_FIELD188_80090248);
        g_charge(1);
        r = g_gpr(3);
        g_set_gpr(30, r);
    }
    g_set_gpr(30, s30);
    g_set_gpr(31, s31);
    g_set_gpr(1, sp);
    g_charge(7);
}

// 80038300 (flag) -> r3: three passes of 80037B54 (x, f):
// 1. for each element e of the chain Global803E8204_80030F5C (803E7C0C), next
//    Chain_FirstMarked10_80030F6C (e, 1): x = GetWord0C_80030EC0 (e), f = flag;
// 2. for each record x of 0x80 bytes from the word at 801FA428, as many as the word at
//    801FA418 (slots of 4 bytes counted from the word at 801FA430), whose word at
//    (the word at x + 4) + 4 is not 0: f = 1 when the low byte of flag is not 0, or
//    when the word at (the word at x + 4) + 0x20 is not 0, GetField0_8004E07C (it) is
//    not 0 and the signed byte at (the word at (GetField0_8004E07C (it, read again)) +
//    4) + 0x7E differs from the signed low byte of the word at 803E7C70; else f = 0;
// 3. for i from 0 while i (as a signed half) < the signed half at 805D8AB0: x =
//    Table80436B34_Get_800961B0 (i), f = flag.
// r3 is left as the original leaves it (declared INT). Frame 0x30: r24-r31 at
// sp - 0x20..sp - 4 (stmw); during the calls r30 = flag, r31 = the signed byte, and in
// the passes r24 = e; r24 = the end of the slots, r25 = the slot, r26 = x, r27, r28 and
// r29 as the original's tests leave them; r24 = i, r27 = the count. Caller: 80038020 (in
// 80038000). Time: 20 (with the stmw) before the first call, then by block as the
// generated code charges; 16 at the end (with the lmw).
void ThreePassesOf80037B54_80038300(void) {
    uint32_t flag = G_ARG(0);
    uint32_t sp = open_frame(0x30), frame = sp - 0x30;
    uint32_t saved[8];
    for (int n = 24; n <= 31; n++) saved[n - 24] = save_reg(n, frame + 0x10 + 4 * (n - 24));
    // The callee-saved registers as the original has them, set before every call.
    uint32_t r24 = saved[0], r25 = saved[1], r26 = saved[2], r27 = saved[3];
    uint32_t r28 = saved[4], r29 = saved[5], r30 = flag;
    uint32_t r31 = (uint32_t)(int32_t)(int8_t)g_read32(GLOBALS_803E7C0C + 0x64);
#define SYNC()                  \
    do {                        \
        g_set_gpr(24, r24);     \
        g_set_gpr(25, r25);     \
        g_set_gpr(26, r26);     \
        g_set_gpr(27, r27);     \
        g_set_gpr(28, r28);     \
        g_set_gpr(29, r29);     \
        g_set_gpr(30, r30);     \
        g_set_gpr(31, r31);     \
    } while (0)
    g_charge(20);
    SYNC();
    g_set_gpr(4, 0x803E0000u);
    g_set_gpr(3, GLOBALS_803E7C0C);
    g_call(GLOBAL_803E8204_80030F5C);
    r24 = g_gpr(3);
    g_charge(2);
    for (;;) {
        g_charge(2);
        if (r24 == 0) break;
        g_charge(2);
        SYNC();
        g_set_gpr(3, r24);
        g_call(GET_WORD0C_80030EC0);
        g_charge(2);
        g_set_gpr(4, r30);
        g_call(CALL_80037B54);
        g_charge(3);
        g_set_gpr(3, r24);
        g_set_gpr(4, 1);
        g_call(CHAIN_FIRST_MARKED_80030F6C);
        g_charge(1);
        r24 = g_gpr(3);
    }
    uint32_t r3 = r24;  // 0 here
    g_charge(7);
    uint32_t count = g_read32(TABLE_801FA418);
    r3 = TABLE_801FA418;
    r25 = g_read32(TABLE_801FA418 + 0x18);
    r26 = g_read32(TABLE_801FA418 + 0x10);
    r24 = r25 + (count << 2);
    for (;;) {
        g_charge(2);
        if (!(r25 < r24)) break;
        g_charge(4);
        r3 = g_read32(r26 + 4);
        if (g_read32(r3 + 4) != 0) {
            g_charge(3);
            r28 = 1;
            if ((flag & 0xFF) == 0) {
                g_charge(5);
                r3 = g_read32(r3 + 0x20);
                r27 = 0;
                r29 = 0;
                if (r3 != 0) {
                    g_charge(1);
                    SYNC();
                    g_set_gpr(3, r3);
                    g_call(GET_FIELD0_8004E07C);
                    r3 = g_gpr(3);
                    g_charge(2);
                    if (r3 != 0) {
                        g_charge(1);
                        r29 = 1;
                    }
                }
                g_charge(2);
                if (r29 != 0) {
                    g_charge(3);
                    SYNC();
                    g_set_gpr(3, g_read32(g_read32(r26 + 4) + 0x20));
                    g_call(GET_FIELD0_8004E07C);
                    g_charge(5);
                    r3 = g_read32(g_gpr(3) + 4);
                    int32_t kind = (int8_t)g_read8(r3 + 0x7E);
                    if ((int32_t)r31 != kind) {
                        g_charge(1);
                        r27 = 1;
                    }
                }
                g_charge(2);
                if (r27 == 0) {
                    g_charge(1);
                    r28 = 0;
                }
            }
            g_charge(3);
            SYNC();
            g_set_gpr(3, r26);
            g_set_gpr(4, r28 & 0xFF);
            g_call(CALL_80037B54);
            r3 = g_gpr(3);
        }
        g_charge(2);
        r26 += 0x80;
        r25 += 4;
    }
    g_charge(3);
    r27 = (uint32_t)(int32_t)(int16_t)g_read16(HALF_805D8AB0);
    r24 = 0;
    for (;;) {
        g_charge(3);
        if (!((int32_t)(int16_t)r24 < (int32_t)r27)) break;
        g_charge(2);
        SYNC();
        g_set_gpr(3, r24);
        g_call(TABLE_GET_800961B0);
        g_charge(2);
        g_set_gpr(4, r30);
        g_call(CALL_80037B54);
        r3 = g_gpr(3);
        g_charge(1);
        r24++;
    }
#undef SYNC
    G_RETURN(r3);
    for (int n = 24; n <= 31; n++) g_set_gpr(n, saved[n - 24]);
    g_set_gpr(1, sp);
    g_charge(16);
}

// 80038840 (k) -> class: 1 for k 1, 2, 3; 2 for 4, 5; 3 for 6, 7; 4 for 8; 5 for 0x15;
// 6 for 9 and 0x24; otherwise 80038500 (0, 801FA454) (a message, by its arguments: a
// guess) and 0. Frame 0x10: r31 at sp - 4 (0 during the call). Callers: 80038920 (in
// 80038900), 800395C8 (in 800395A8), 80039628 (in 80039608), 80122D84 (in 80122CF8).
// Time: one test pair of 2 per case tried, as the generated code charges: 8 for the
// first test, 2 per further block passed, 2 for the taken case's block, 7 at the end;
// 4 before the call.
void KindClass_80038840(void) {
    int32_t k = (int32_t)G_ARG(0);
    uint32_t sp = open_frame(0x10), frame = sp - 0x10;
    uint32_t s31 = save_reg(31, frame + 0xC);
    uint32_t result;
    g_charge(8);
    if ((uint32_t)k - 1u <= 1u) {
        result = 1;
    } else if ((g_charge(2), k == 3)) {
        result = 1;
    } else if ((g_charge(2), k == 4)) {
        result = 2;
    } else if ((g_charge(2), k == 5)) {
        result = 2;
    } else if ((g_charge(2), k == 6)) {
        result = 3;
    } else if ((g_charge(2), k == 7)) {
        result = 3;
    } else if ((g_charge(2), k == 8)) {
        result = 4;
    } else if ((g_charge(2), k == 0x15)) {
        result = 5;
    } else if ((g_charge(2), k == 9)) {
        result = 6;
    } else if ((g_charge(2), k == 0x24)) {
        result = 6;
    } else {
        result = 0;
        g_charge(4);
        g_set_gpr(31, 0);
        g_set_gpr(3, 0);
        g_set_gpr(4, MESSAGE_801FA454);
        g_call(CALL_80038500);
    }
    if (result != 0) g_charge(2);
    G_RETURN(result);
    g_set_gpr(31, s31);
    g_set_gpr(1, sp);
    g_charge(7);
}

// 80038900 (a, k) -> 1 when KindClass_80038840 (k) equals a (signed compare of words),
// else 0. Frame 0x10: r31 at sp - 4 (0 during the call), r30 at sp - 8 (a during the
// call). Caller: 80038F70 (in 80038F30). Time: 9 before the call, 2, (1 when equal), 8.
void KindClassIs_80038900(void) {
    uint32_t a = G_ARG(0), k = G_ARG(1);
    uint32_t sp = open_frame(0x10), frame = sp - 0x10;
    uint32_t s31 = save_reg(31, frame + 0xC);
    uint32_t s30 = save_reg(30, frame + 8);
    g_set_gpr(31, 0);
    g_set_gpr(30, a);
    g_charge(9);
    g_set_gpr(3, k);
    g_call(0x80038840);
    g_charge(2);
    uint32_t result = 0;
    if ((int32_t)a == (int32_t)g_gpr(3)) {
        g_charge(1);
        result = 1;
    }
    G_RETURN(result);
    g_set_gpr(30, s30);
    g_set_gpr(31, s31);
    g_set_gpr(1, sp);
    g_charge(8);
}

// 80038B48 (name) -> the first record of the chain from the word at 803E9864 (next at
// +0) whose word at +0xC names a string StrICmp_800270F0 finds equal to name (result
// 0), or 0. Frame 0x10: r31 at sp - 4 (the record during the calls), r30 at sp - 8
// (name). Callers: 80038BC0 (in 80038BB4), 80038C04 (in 80038BE0), 80038D3C (in
// 80038D30), 80038DD8 (in 80038DCC), 80038F58 (in 80038F30), 800392DC (in 800392B4),
// 8003A448 (in 8003A280). Time: 10; per record 2 for the test, 3 before the call, 2,
// then 2 when found or 1; 1 when none; 7 at the end.
void FindByNameNoCase_80038B48(void) {
    uint32_t name = G_ARG(0);
    uint32_t sp = open_frame(0x10), frame = sp - 0x10;
    uint32_t s31 = save_reg(31, frame + 0xC);
    uint32_t s30 = save_reg(30, frame + 8);
    g_set_gpr(30, name);
    g_charge(10);
    uint32_t rec = g_read32(RECORD_803E9764 + 0x100);
    uint32_t result = 0;
    for (;;) {
        g_charge(2);
        if (rec == 0) {
            g_charge(1);
            break;
        }
        g_charge(3);
        g_set_gpr(31, rec);
        g_set_gpr(3, g_read32(rec + 0xC));
        g_set_gpr(4, name);
        g_call(STRICMP_800270F0);
        g_charge(2);
        if (g_gpr(3) == 0) {
            g_charge(2);
            result = rec;
            break;
        }
        g_charge(1);
        rec = g_read32(rec);
    }
    G_RETURN(result);
    g_set_gpr(30, s30);
    g_set_gpr(31, s31);
    g_set_gpr(1, sp);
    g_charge(7);
}

// 80039580 (a, b): 800392B4 (a, 0, b); r3 as it leaves it. Frame 0x10. Callers:
// 8010B834 (in 8010B7C4), 80122E44 (in 80122E28). Time: 6 before the call, 5 after.
void Call800392B4Zero_80039580(void) {
    uint32_t b = G_ARG(1);
    uint32_t sp = open_frame(0x10);
    g_charge(6);
    g_set_gpr(5, b);
    g_set_gpr(4, 0);
    g_call(CALL_800392B4);
    g_set_gpr(1, sp);
    g_charge(5);
}

// 80039668 () -> GetWord805D8B38_8009C2D0 (), registers as they came. Frame 0x10.
// Callers: 8003969C (in 80039688), 8003A210 (in 8003A1F4). Time: 4 before the call, 5
// after.
void GetWord805D8B38Via_80039668(void) { wrap(GET_WORD_805D8B38_8009C2D0, 4, 5); }

// 8003AB74 (): with r3 = the word at 803E7C78, CallClearFlag805D89B0_80074650 when the
// word at 805D71C8 is not 0, else CallSetFlag805D89B0_80074630. r3 as the callee leaves
// it. Frame 0x10. Callers: 800359FC (in 8003598C), 8003AD9C (in 8003ABB4). Time: 9, 1
// before the call, then 1 more after the first one; 5 at the end.
void SetOrClearFlagBy805D71C8_8003AB74(void) {
    uint32_t sp = open_frame(0x10);
    g_charge(9);
    uint32_t w = g_read32(WORD_805D71C8);
    g_set_gpr(3, g_read32(GLOBALS_803E7C0C + 0x6C));
    g_charge(1);
    if (w != 0) {
        g_call(CLEAR_FLAG_80074650);
        g_charge(1);
    } else {
        g_call(SET_FLAG_80074630);
    }
    g_set_gpr(1, sp);
    g_charge(5);
}

// 8003BCA4 (node): the word at node + 0x2C |= EE7FFFFF, then the same for each child,
// from the word at node + 8 (next child at +0x14), depth first (it calls itself). r3 is
// node when it has no child, else as the last call leaves it (declared INT). Frame
// 0x10: r31 at sp - 4 (the child during the calls). Callers: 8003B790 (in 8003B750),
// 8003BAB4 (in 8003BA34), 8003BCD0 (itself). Time: 10; per child 2 for the test, 2
// before the call, 1; 2 + 6 at the end.
void SetFlagsEE7FFFFFTree_8003BCA4(void) {
    uint32_t node = G_ARG(0);
    uint32_t sp = open_frame(0x10), frame = sp - 0x10;
    uint32_t s31 = save_reg(31, frame + 0xC);
    g_charge(10);
    g_write32(node + 0x2C, g_read32(node + 0x2C) | 0xEE7FFFFFu);
    uint32_t child = g_read32(node + 8);
    for (;;) {
        g_charge(2);
        if (child == 0) break;
        g_charge(2);
        g_set_gpr(31, child);
        g_set_gpr(3, child);
        g_call(0x8003BCA4);
        g_charge(1);
        child = g_read32(child + 0x14);
    }
    g_set_gpr(31, s31);
    g_set_gpr(1, sp);
    g_charge(6);
}

// 8003D56C (p, k) -> n: 0 unless k is 1 and all of this holds: Chain1C_FindKind2 (p, k)
// is not 0; with q = 8004CFF0 (the word at (the word at p + 4) + 0x28) when that word and
// the result are not 0, else q = p: the word at (the word at q + 4) + 8 is not 0 and
// GetField00 (it) = r is not 0; the word at r + 0x148 = s is not 0; t = s + 0x30 when
// bit 0 of the word at s + 4 is set, else s + 0xD0 when bit 4, else s + 0x58 when bit 2,
// else none; the word at t + 0x20 is not 0, and GetWord0_8006CC84 (it) = n is not
// negative. (Chain1C_FindKind2 is called for any k but -1.) The calls get r4 as the
// original leaves it: k for the first, the word at s + 4 for the last. Frame 0x20:
// r29-r31 at sp - 0xC..sp - 4; during the calls r31 = p (q after 8004CFF0), r30 = 0, r29
// = k. Called through a pointer only (no direct caller). Time: 11, then by block as the
// generated code charges; 9 at the end.
void Kind1Lookup_8003D56C(void) {
    uint32_t p = G_ARG(0), k = G_ARG(1);
    uint32_t sp = open_frame(0x20), frame = sp - 0x20;
    uint32_t s31 = save_reg(31, frame + 0x1C);
    g_set_gpr(31, p);
    uint32_t s30 = save_reg(30, frame + 0x18);
    g_set_gpr(30, 0);
    uint32_t s29 = save_reg(29, frame + 0x14);
    g_set_gpr(29, k);
    uint32_t result = 0;
    g_charge(11);
    if ((int32_t)k == -1) goto out;
    g_charge(1);
    g_call(CHAIN1C_FIND_KIND2_8003CEF4);
    g_charge(2);
    if (g_gpr(3) == 0) goto out;
    g_charge(4);
    uint32_t q = p;
    uint32_t w = g_read32(g_read32(q + 4) + 0x28);
    if (w != 0) {
        g_charge(1);
        g_set_gpr(3, w);
        g_call(CALL_8004CFF0);
        g_charge(2);
        if (g_gpr(3) != 0) {
            g_charge(1);
            q = g_gpr(3);
            g_set_gpr(31, q);
        }
    }
    g_charge(4);
    w = g_read32(g_read32(q + 4) + 8);
    if (w == 0) goto out;
    g_charge(1);
    g_set_gpr(3, w);
    g_call(GET_FIELD00_8004AC4C);
    g_charge(2);
    uint32_t r = g_gpr(3);
    if (r == 0) goto out;
    g_charge(2);
    if ((int32_t)k != 1) {
        g_charge(1);
        goto out;
    }
    g_charge(3);
    uint32_t s = g_read32(r + 0x148);
    if (s == 0) goto out;
    g_charge(3);
    uint32_t bits = g_read32(s + 4);
    uint32_t t;
    if ((bits & 1) != 0) {
        g_charge(2);
        t = s + 0x30;
    } else if ((g_charge(2), (bits & 0x10) != 0)) {
        g_charge(2);
        t = s + 0xD0;
    } else if ((g_charge(2), (bits & 4) != 0)) {
        g_charge(2);
        t = s + 0x58;
    } else {
        g_charge(1);
        t = 0;
    }
    g_charge(2);
    if (t == 0) goto out;
    g_charge(3);
    w = g_read32(t + 0x20);
    if (w == 0) goto out;
    g_charge(1);
    g_set_gpr(3, w);
    g_set_gpr(4, bits);
    g_call(GET_WORD0_8006CC84);
    g_charge(2);
    if ((int32_t)g_gpr(3) < 0) goto out;
    g_charge(1);
    result = g_gpr(3);
out:
    G_RETURN(result);
    g_set_gpr(29, s29);
    g_set_gpr(30, s30);
    g_set_gpr(31, s31);
    g_set_gpr(1, sp);
    g_charge(9);
}
