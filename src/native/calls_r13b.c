// Round 13 batch b: short functions of 80034758-8004D3BC, nearly all of which call other
// game functions, some of them through chains that can make the thread sleep or give
// way to another (docs/NATIVE.md, "A callee that makes the thread sleep"). Many work
// on one block of globals at 803E7C0C (the words at +0x68, +0x6C, +0xB8-+0xD0, +0x59C-
// +0x5AC and records of 0x70 bytes from +0x3AC are read or written here); what
// the block is is not known. Several end in a pair of calls 80030788 (0) and 800308B8
// (0x30, the byte at 805D7058, 0, CODE, -1, 0xFF, 0xFF, 0), CODE 0xE, 0xF, 0x15 or
// 0x39, made when a pointer or a word is 0: by the shape a report of a fault with a
// number, a guess.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them; the block that ends in a call is
// charged before the call, the callee passes its own time; `mtlr`/`mtctr` count 2,
// `mulli` 3, `mulhwu` 5, `divwu` 40. Callers named are every direct `bl` site in the
// binary (tools/blocks.py --callers).
//
// Stack frames: every function that calls others builds its original's frame around
// its calls, on every path: the back chain at sp - size, the return address g_lr() at
// sp + 4, each register the original saves written to its slot with its value on entry,
// r1 at the frame during the calls, each callee-saved register holding during a call
// what the original has in it there, temporaries in the frame at the original's
// address; at the end the saved registers are loaded back from their slots and r1 is
// put back. Each callee gets the argument registers the original sets; registers it
// does not set are left as they are. Functions whose r3 at the end is what the last
// callee leaves, or a pointer they computed, are declared INT and leave it so.
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    MEMSET_80003100 = 0x80003100,       // (to, byte, size), not native (fills memory, by
                                        // its arguments here)
    SPRINTF_80014FEC = 0x80014FEC,      // sprintf (buffer, format, ...), by its symbol
    REPORT_PREPARE_80030788 = 0x80030788,   // (0), not native; see the file's head
    REPORT_800308B8 = 0x800308B8,       // (0x30, byte, 0, code, -1, 0xFF, 0xFF, 0), not native
    CALL_800311A0 = 0x800311A0,
    CALL_800311F8 = 0x800311F8,         // (object, flag) -> byte
    CALL_80031A88 = 0x80031A88,
    CALL_80032D50 = 0x80032D50,
    CALL_800375AC = 0x800375AC,
    CALL_80037A74 = 0x80037A74,
    CALL_8003803C = 0x8003803C,
    CALL_80038280 = 0x80038280,
    CALL_80038300 = 0x80038300,
    CALL_80038840 = 0x80038840,         // (word) -> byte
    CALL_800389D0 = 0x800389D0,
    CALL_80038B48 = 0x80038B48,         // () -> record or 0
    CALL_80038BE0 = 0x80038BE0,
    CALL_80038F30 = 0x80038F30,
    CALL_80039558_R13B = 0x80039558,    // in this batch
    CALL_8003DDF4_R13B = 0x8003DDF4,    // in this batch
    CALL_8003E7EC = 0x8003E7EC,         // (index 0-4, ...)
    CALL_8003EB38 = 0x8003EB38,
    CALL_8003F6A8 = 0x8003F6A8,
    CALL_8003F72C = 0x8003F72C,         // (object, 4)
    CALL_8003FE70_R13B = 0x8003FE70,    // in this batch
    CALL_8004039C = 0x8004039C,         // (1, word)
    CALL_80041FA8 = 0x80041FA8,         // () -> size
    CALL_8004A518 = 0x8004A518,
    CALL_8004AC4C = 0x8004AC4C,         // (p) -> record or 0
    CALL_8004AC54 = 0x8004AC54,         // (p, 0)
    CALL_8004AC64 = 0x8004AC64,         // (a, b)
    CALL_8004D3BC_R13B = 0x8004D3BC,    // in this batch
    CALL_8005E9E0 = 0x8005E9E0,         // (0)
    CALL_8005E9E8 = 0x8005E9E8,         // () -> byte
    CALL_8005E9F0 = 0x8005E9F0,         // (p) -> byte
    CALL_8005F1B0 = 0x8005F1B0,
    ALLOC_8006D044 = 0x8006D044,        // (size, flag) -> block or 0: allocates, by the
                                        // way its result is used here (a guess)
    FREE_8006D160 = 0x8006D160,         // (&pointer, 1): frees, the counterpart (a guess)
    CALL_8006D750 = 0x8006D750,
    CALL_8006ED18 = 0x8006ED18,         // (word)
    CALL_8007DA2C = 0x8007DA2C,         // (word)
    CALL_8008E8B0 = 0x8008E8B0,         // (803F2B2C) -> word
    CALL_8008F30C = 0x8008F30C,         // (p, n)
    CALL_8008F348 = 0x8008F348,         // (p, n)
    CALL_8008F444 = 0x8008F444,         // (p, n)
    CALL_8008F56C = 0x8008F56C,         // (p, a, b)
    CALL_80095070 = 0x80095070,
    CALL_8009E834 = 0x8009E834,         // (1) -> half
    CALL_8009E9D0 = 0x8009E9D0,         // (half)
    CALL_8009EB34 = 0x8009EB34,         // (half, &pair)
    CALL_8009EC24 = 0x8009EC24,         // (half, &pair out)
    CALL_8009F0B8 = 0x8009F0B8,
    CALL_8009F19C = 0x8009F19C,         // (1) -> word
    CALL_800C8038 = 0x800C8038,
    CALL_800EE3AC = 0x800EE3AC,
    CALL_800EE758 = 0x800EE758,         // () -> word
    CALL_8013B3A0 = 0x8013B3A0,         // (string)
    CALL_8013B3A4 = 0x8013B3A4,
    CALL_8013DCF0 = 0x8013DCF0,         // (word, f1, f2)
    CALL_8013DD70 = 0x8013DD70,         // (word, f1, f2)
    CALL_8013DE6C = 0x8013DE6C,         // (&word out, 0x67)
    CALL_80137C40 = 0x80137C40,         // (word)

    STATE = 0x803E7C0C,                 // the block of globals of the file's head
    BLOCK_803F2B2C = 0x803F2B2C,
    TABLE_801FA2F8 = 0x801FA2F8,        // words 1-6 expected at +0x108-+0x11C
    FORMAT_801FA610 = 0x801FA610,       // sprintf's third argument (a string, by its use)
    FORMAT_805D707C = 0x805D707C,       // sprintf's format (r13 - 0x7F04)
    REPORT_BYTE_805D7058 = 0x805D7058,  // (r13 - 0x7F28)
    WORD_805D851C = 0x805D851C,         // r13 - 0x6A64, copied to 805D8524
    WORD_805D8520 = 0x805D8520,         // r13 - 0x6A60, copied to 805D8528
    WORD_805D8524 = 0x805D8524,
    WORD_805D8528 = 0x805D8528,
    WORD_805D858C = 0x805D858C,         // r13 - 0x69F4
    WORD_805D859C = 0x805D859C,         // r13 - 0x69E4
    FLAG_805D85F0 = 0x805D85F0,         // r13 - 0x6990
    FLAG_805D85F1 = 0x805D85F1,         // r13 - 0x698F, a signed byte
    HALF_805D8640 = 0x805D8640,         // r13 - 0x6940
    SINGLE_1_5 = 0x805DA0EC,            // .sdata2 (r2 - 0x78F4): 1.5
    SINGLE_0_75 = 0x805DA0F0,           // r2 - 0x78F0: 0.75
    SINGLE_0_1 = 0x805DA0F4,            // r2 - 0x78EC: 0.1
    SINGLE_1000 = 0x805DA0F8,           // r2 - 0x78E8: 1000.0
};

// ---------------------------------------------------------------------------------
// Frames and floats

// The prologue's stwu and saved return address: the back chain at sp - size, g_lr() at
// sp + 4, r1 lowered to the frame. Returns the caller's sp.
static uint32_t enter_frame(uint32_t size) {
    uint32_t sp = g_gpr(1);
    g_write32(sp - size, sp);
    g_write32(sp + 4, g_lr());
    g_set_gpr(1, sp - size);
    return sp;
}

// stw rN to its slot / lwz rN back from it, as the epilogue does.
static void save_reg(int n, uint32_t slot) { g_write32(slot, g_gpr(n)); }
static void load_reg(int n, uint32_t slot) { g_set_gpr(n, g_read32(slot)); }

// lfs: a single widened to double exactly; a NaN keeps its payload (a signalling one
// stays signalling). As load_single in small_fields_r8f.c.
static double single_from_bits(uint32_t bits) {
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

static double load_single(uint32_t addr) { return single_from_bits(g_read32(addr)); }

// lha
static uint32_t read_half_signed(uint32_t addr) { return (uint32_t)(int32_t)(int16_t)g_read16(addr); }

// The pair 80030788 (0), 800308B8 (0x30, the byte at 805D7058, 0, code, -1, 0xFF,
// 0xFF, 0), from the bl sites given. Time: 2 before the first call, 9 before the second.
static void report(uint32_t code, uint32_t site_prepare, uint32_t site_report) {
    g_charge(2);
    g_set_gpr(3, 0);
    g_call_from(REPORT_PREPARE_80030788, site_prepare);
    g_charge(9);
    g_set_gpr(4, g_read8(REPORT_BYTE_805D7058));
    g_set_gpr(3, 0x30);
    g_set_gpr(5, 0);
    g_set_gpr(6, code);
    g_set_gpr(7, 0xFFFFFFFFu);
    g_set_gpr(8, 0xFF);
    g_set_gpr(9, 0xFF);
    g_set_gpr(10, 0);
    g_call_from(REPORT_800308B8, site_report);
}

// ---------------------------------------------------------------------------------
// The block at 803E7C0C

// 80034758 (): 8009F0B8 (); the half at 803E7C0C + 0x68 = 8009E834 (1); the word at
// +0xD0 = 8009F19C (1) / 1000 (unsigned, by multiplying by 0x10624DD3 and shifting).
// r3 is left 803E7C0C, as the original's last address computation leaves it. Frame 0x10,
// no saved register. Caller: 8003BF14 (in 8003BDE4). Time: 4, 2, 5, 16.
void SetHalf68AndWordD0_80034758(void) {
    uint32_t sp;
    g_charge(4);
    sp = enter_frame(0x10);
    g_call(CALL_8009F0B8);
    g_charge(2);
    g_set_gpr(3, 1);
    g_call(CALL_8009E834);
    g_charge(5);
    g_write16(STATE + 0x68, (uint16_t)g_gpr(3));
    g_set_gpr(4, STATE);
    g_set_gpr(3, 1);
    g_call(CALL_8009F19C);
    g_charge(16);
    uint32_t value = g_gpr(3);
    uint32_t q = (uint32_t)(((uint64_t)0x10624DD3u * value) >> 32) >> 6;
    g_write32(STATE + 0xD0, q);
    g_set_gpr(1, sp);
    G_RETURN(STATE);
}

// 80034ED8 () -> the word at 803E7C0C + 0x6C: 8009EC24 (the signed half at +0x68,
// frame + 8) fills a pair of words in this function's frame (frame + 8, + 0xC). The
// difference d is pair[0] - the word at +0xC0 (the same subtraction on all three paths
// of the original: pair[1] equal to the word at +0xC4 or not, pair[0] below +0xC0 or
// not); then +0xC8 = pair[0], +0xCC = pair[1], +0xB8 = +0x6C + d / (the word at +0xD0)
// (unsigned; 0 when that word is 0, as the reference divides). By the names of the
// words a timer measured against a start, a guess. Frame 0x10, no saved register.
// Callers: 6 (80032EAC, 800359E0, 8003BC1C, 8003CA2C, 80063820, 8011D41C).
// Time: 8, 6, then 4 (pair[1] equal) or 4 + 1 (below) or 4 + 2 (not below), then 55.
void UpdateWordB8FromPair_80034ED8(void) {
    uint32_t sp, frame;
    g_charge(8);
    sp = enter_frame(0x10);
    frame = sp - 0x10;
    g_set_gpr(3, read_half_signed(STATE + 0x68));
    g_set_gpr(4, frame + 8);
    g_call(CALL_8009EC24);
    g_charge(6);
    uint32_t second = g_read32(frame + 0xC);
    uint32_t mark = g_read32(STATE + 0xC4);
    uint32_t d;
    if (second == mark) {
        g_charge(4);
        uint32_t start = g_read32(STATE + 0xC0);
        uint32_t first = g_read32(frame + 8);
        d = first - start;
    } else {
        g_charge(4);
        uint32_t first = g_read32(frame + 8);
        uint32_t start = g_read32(STATE + 0xC0);
        g_charge(first < start ? 1 : 2);
        d = first - start;
    }
    g_charge(55);
    uint32_t first = g_read32(frame + 8);
    uint32_t second2 = g_read32(frame + 0xC);
    uint32_t divisor = g_read32(STATE + 0xD0);
    uint32_t base = g_read32(STATE + 0x6C);
    uint32_t q = divisor == 0 ? 0u : d / divisor;
    g_write32(STATE + 0xC8, first);
    g_write32(STATE + 0xCC, second2);
    g_write32(STATE + 0xB8, base + q);
    g_set_gpr(1, sp);
    G_RETURN(base);
}

// 80034F78 (): 803E7C0C + 0xC0 = +0xC8, +0xC4 = +0xCC, +0x6C = +0xB8 (read in that
// order: +0xB8, +0xC8, +0xCC); 8009EB34 (the signed half at +0x68, 803E7C0C + 0xC0,
// r5 = the word from +0xCC); the words at 805D851C, 805D8520 copied to 805D8524,
// 805D8528; 8009E9D0 (the half at +0x68). r3 as 8009E9D0 leaves it. The counterpart of
// 80034ED8 (it starts again from the pair that one stored), a guess. Frame 0x10, r31
// saved at + 0xC and = 803E7C0C during both calls. Callers: 80032EE8, 8003CA30,
// 8005FE64, 8011D438. Time: 15, 6, 6.
void RestartFromPair_80034F78(void) {
    uint32_t sp, frame;
    g_charge(15);
    sp = enter_frame(0x10);
    frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, STATE);
    uint32_t b8 = g_read32(STATE + 0xB8);
    uint32_t c8 = g_read32(STATE + 0xC8);
    uint32_t cc = g_read32(STATE + 0xCC);
    g_write32(STATE + 0xC0, c8);
    uint32_t half = read_half_signed(STATE + 0x68);
    g_write32(STATE + 0xC4, cc);
    g_write32(STATE + 0x6C, b8);
    g_set_gpr(3, half);
    g_set_gpr(4, STATE + 0xC0);
    g_set_gpr(5, cc);
    g_call(CALL_8009EB34);
    g_charge(6);
    uint32_t a = g_read32(WORD_805D851C);
    uint32_t b = g_read32(WORD_805D8520);
    g_write32(WORD_805D8524, a);
    half = read_half_signed(STATE + 0x68);
    g_write32(WORD_805D8528, b);
    g_set_gpr(3, half);
    g_call(CALL_8009E9D0);
    g_charge(6);
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
}

// 80038000 (p): 8003803C (p), 80038280 (), 80038300 (p), 80037A74 (). r3 as the last
// callee leaves it. Frame 0x10, r31 saved at + 0xC and = p during the calls.
// Caller: 80037EEC (in 80037D60). Time: 6, 1, 2, 1, 6.
void CallFour_80038000(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp, frame;
    g_charge(6);
    sp = enter_frame(0x10);
    frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, p);
    g_call(CALL_8003803C);
    g_charge(1);
    g_call(CALL_80038280);
    g_charge(2);
    g_set_gpr(3, p);
    g_call(CALL_80038300);
    g_charge(1);
    g_call(CALL_80037A74);
    g_charge(6);
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
}

// 80038DCC (...): r = 80038B48 (with the argument registers as they come); when r is
// not 0 and bit 0x10 of its byte +0x10 is clear, 800389D0 (r). r3 is what the last
// call leaves. Frame 0x10, no saved register. Callers: 80038D94, 8010B83C, 80122E4C,
// 80122F7C. Time: 4, 2, then 5 (r is 0), 3 + 5 (bit set), 3 + 1, the call, 5.
void CallIfRecordBit10Clear_80038DCC(void) {
    uint32_t sp;
    g_charge(4);
    sp = enter_frame(0x10);
    g_call(CALL_80038B48);
    g_charge(2);
    uint32_t r = g_gpr(3);
    if (r != 0) {
        g_charge(3);
        if ((g_read8(r + 0x10) & 0x10) == 0) {
            g_charge(1);
            g_call(CALL_800389D0);
        }
    }
    g_charge(5);
    g_set_gpr(1, sp);
}

// 80039558 (a, b): 80038F30 (a, 0, b). r3 as the callee leaves it. Frame 0x10, no saved
// register. Callers: 800395EC (in 800395A8), 8003964C (in 80039608), 80122C64.
// Time: 6, 5.
void CallWithZeroBetween_80039558(void) {
    uint32_t sp;
    g_charge(6);
    sp = enter_frame(0x10);
    g_set_gpr(5, g_gpr(4));
    g_set_gpr(4, 0);
    g_call(CALL_80038F30);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 80039608 (a, b): c = 80038840 (the word at b + 0xC); 80038BE0 (a, c as a byte, 1, 1,
// 1); 80039558 (a, b). r3 as the last callee leaves it. Frame 0x10, r31 saved at + 0xC
// and = b, r30 at + 8 and = a during the calls. Caller: 80122E1C (in 80122E00).
// Time: 9, 6, 3, 7.
void CallThreeWithWordC_80039608(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1);
    uint32_t sp, frame;
    g_charge(9);
    sp = enter_frame(0x10);
    frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, b);
    save_reg(30, frame + 8);
    g_set_gpr(30, a);
    g_set_gpr(3, g_read32(b + 0xC));
    g_call(CALL_80038840);
    g_charge(6);
    g_set_gpr(4, g_gpr(3) & 0xFF);
    g_set_gpr(3, a);
    g_set_gpr(5, 1);
    g_set_gpr(6, 1);
    g_set_gpr(7, 1);
    g_call(CALL_80038BE0);
    g_charge(3);
    g_set_gpr(3, a);
    g_set_gpr(4, b);
    g_call(CALL_80039558_R13B);
    g_charge(7);
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 8);
    g_set_gpr(1, sp);
}

// 8003B9FC (): 8006ED18 (the word at 803E7C0C + 0x6C), 800375AC (), 80031A88 (),
// 800C8038 (). r3 as the last callee leaves it. Frame 0x10, no saved register.
// Callers: 80035B88 (in 80035B28), 8003C68C (in 8003C624). Time: 7, 1, 1, 1, 5.
void CallFourWithWord6C_8003B9FC(void) {
    uint32_t sp;
    g_charge(7);
    sp = enter_frame(0x10);
    g_set_gpr(3, g_read32(STATE + 0x6C));
    g_call(CALL_8006ED18);
    g_charge(1);
    g_call(CALL_800375AC);
    g_charge(1);
    g_call(CALL_80031A88);
    g_charge(1);
    g_call(CALL_800C8038);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 8003BCF4 (): unless the words at 801FA2F8 + 0x108-0x11C are 1, 2, 3, 4, 5, 6 (compared
// one at a time, unsigned, stopping at the first that differs), the report pair with
// code 0x15. A check that a table is as built, by the look of it (a guess). r3 is
// 801FA2F8 when all match, else as 800308B8 leaves it. Frame 0x10, no saved register.
// Caller: 8003BF18 (in 8003BDE4). Time: 8, then 3 for each further word compared; 5
// when all match; else 2, 9 and 5 with the calls.
void CheckTable801FA2F8_8003BCF4(void) {
    uint32_t sp;
    g_charge(8);
    sp = enter_frame(0x10);
    int all = 1;
    for (uint32_t k = 0; k < 6; k++) {
        if (k > 0) g_charge(3);
        if (g_read32(TABLE_801FA2F8 + 0x108 + 4 * k) != k + 1) {
            all = 0;
            break;
        }
    }
    if (all) {
        g_set_gpr(3, TABLE_801FA2F8);
    } else {
        report(0x15, 0x8003BD54, 0x8003BD78);
    }
    g_charge(5);
    g_set_gpr(1, sp);
}

// 8003BD9C (): 8013B3A4 (); v = 800EE758 (); sprintf (frame + 8, the format at 805D707C,
// v, the string at 801FA610) into a 0x100-byte buffer in this function's frame, then
// 8013B3A0 (that buffer). cr1's eq bit is cleared before sprintf (no float
// arguments), as the original does. r3 as 8013B3A0 leaves it.
// Frame 0x110, no saved register. Callers: 80035A84, 8003C064. Time: 4, 1, 7, 2, 5.
void PrintAndPass_8003BD9C(void) {
    uint32_t sp, frame;
    g_charge(4);
    sp = enter_frame(0x110);
    frame = sp - 0x110;
    g_call(CALL_8013B3A4);
    g_charge(1);
    g_call(CALL_800EE758);
    g_charge(7);
    g_set_gpr(5, g_gpr(3));
    g_set_gpr(6, FORMAT_801FA610);
    g_set_gpr(3, frame + 8);
    g_set_gpr(4, FORMAT_805D707C);
    g_set_cr_bit(6, false);
    g_call(SPRINTF_80014FEC);
    g_charge(2);
    g_set_gpr(3, frame + 8);
    g_call(CALL_8013B3A0);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 8003DDF4 () -> 1: for i = 0..3, the word at 803E7C0C + 0x59C + 4i = 0 and 8003E7EC (i,
// 803E7C0C + 4i); then the word at +0x5AC = 0 and 8003E7EC (4, 803E7C0C). The loop
// counts in a full register and compares its low byte. Frame 0x20, r31 saved at + 0x1C
// and = 803E7C0C, r30 at + 0x18 and = 0, r29 at + 0x14 and = i during the calls.
// Caller: 8003E7D8 (in 8003E7CC). Time: 11; for each i 3 (the test), 5, the call, 1;
// 3 (the last test), 6, the call, 9.
void ClearFiveSlots_8003DDF4(void) {
    uint32_t sp, frame;
    g_charge(11);
    sp = enter_frame(0x20);
    frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    g_set_gpr(31, STATE);
    save_reg(30, frame + 0x18);
    g_set_gpr(30, 0);
    save_reg(29, frame + 0x14);
    uint32_t i = 0;
    g_set_gpr(29, i);
    for (;;) {
        g_charge(3);
        if ((i & 0xFF) >= 4) break;
        g_charge(5);
        uint32_t slot = STATE + ((i << 2) & 0x3FC);
        g_set_gpr(3, i);
        g_set_gpr(4, slot);
        g_write32(slot + 0x59C, 0);
        g_call_from(CALL_8003E7EC, 0x8003DE30);
        g_charge(1);
        i++;
        g_set_gpr(29, i);
    }
    g_charge(6);
    g_set_gpr(4, STATE);
    g_set_gpr(3, 4);
    g_write32(STATE + 0x5AC, 0);
    g_call_from(CALL_8003E7EC, 0x8003DE58);
    g_charge(9);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    load_reg(29, frame + 0x14);
    g_set_gpr(1, sp);
    G_RETURN(1);
}

// 8003E7CC (): 8003DDF4 (). r3 as it leaves it (1). Frame 0x10. Caller: 8003BF2C (in
// 8003BDE4). Time: 4, 5.
void CallClearFiveSlots_8003E7CC(void) {
    uint32_t sp;
    g_charge(4);
    sp = enter_frame(0x10);
    g_call(CALL_8003DDF4_R13B);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 8003EAA8 (i) -> a pointer: 8013DE6C (frame + 8, 0x67) leaves a word w in this
// function's frame; the word at 803E7C0C + 0x59C + 4i = w (i's low byte, times 4);
// 8013DD70 (w, f1 = 1.5, f2 = 0.75); 8013DCF0 (w, f1 = 0.1, f2 = 1000.0); 8003EB38 (w);
// then the word at p = w, p being the word at 803E7C0C + 0x3AC + 0x70 * (i's low byte),
// and p is returned. The float values go to the callees only (loaded as singles, both
// halves of f1 and f2); f1 and f2 are left as the last callee leaves them, no other
// float register is touched. Frame 0x20, r31 saved at + 0x1C, = i during the first
// call and i's low byte after. Caller: 8003E918 (in 8003E7EC). Time: 8, 10, 4, 2, 15.
void SetupSlot_8003EAA8(void) {
    uint32_t i = G_ARG(0);
    uint32_t sp, frame;
    g_charge(8);
    sp = enter_frame(0x20);
    frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    g_set_gpr(31, i);
    g_set_gpr(4, 0x67);
    g_set_gpr(3, frame + 8);
    g_call(CALL_8013DE6C);
    g_charge(10);
    uint32_t slot = STATE + ((i << 2) & 0x3FC);
    uint32_t w = g_read32(frame + 8);
    g_set_fpr_single(1, load_single(SINGLE_1_5));
    g_write32(slot + 0x59C, w);
    uint32_t low = i & 0xFF;
    g_set_gpr(31, low);
    g_set_fpr_single(2, load_single(SINGLE_0_75));
    g_set_gpr(3, w);
    g_set_gpr(4, slot);
    g_call(CALL_8013DD70);
    g_charge(4);
    g_set_gpr(3, g_read32(frame + 8));
    g_set_fpr_single(1, load_single(SINGLE_0_1));
    g_set_fpr_single(2, load_single(SINGLE_1000));
    g_call(CALL_8013DCF0);
    g_charge(2);
    g_set_gpr(3, g_read32(frame + 8));
    g_call(CALL_8003EB38);
    g_charge(15);
    uint32_t record = STATE + low * 0x70;
    uint32_t value = g_read32(frame + 8);
    uint32_t p = g_read32(record + 0x3AC);
    g_write32(p, value);
    load_reg(31, frame + 0x1C);
    g_set_gpr(1, sp);
    G_RETURN(p);
}

// 8003F640 (p) -> p: when the word at p is 2 (signed compare), 8003F6A8 (the word at
// p + 4); otherwise the report pair with code 0x39 (only 800308B8, with r3 = 0x30: no
// 80030788 here). Frame 0x10, r31 saved at + 0xC and = p during the call.
// Callers: 8003F194 (in 8003F0C0), 8003F5B0 (in 8003F464). Time: 9, then 1, the call,
// 1 (word 2) or 9, the call; then 7.
void CallIfKind2_8003F640(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp, frame;
    g_charge(9);
    sp = enter_frame(0x10);
    frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, p);
    uint32_t kind = g_read32(p);
    uint32_t arg = g_read32(p + 4);
    g_set_gpr(3, arg);
    if ((int32_t)kind == 2) {
        g_charge(1);
        g_call(CALL_8003F6A8);
        g_charge(1);
    } else {
        g_charge(9);
        g_set_gpr(4, g_read8(REPORT_BYTE_805D7058));
        g_set_gpr(3, 0x30);
        g_set_gpr(5, 0);
        g_set_gpr(6, 0x39);
        g_set_gpr(7, 0xFFFFFFFFu);
        g_set_gpr(8, 0xFF);
        g_set_gpr(9, 0xFF);
        g_set_gpr(10, 0);
        g_call(REPORT_800308B8);
    }
    g_charge(7);
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
    G_RETURN(p);
}

// 8003FDB4 (): 80095070 (); b = 8005E9E8 (); 8004039C (1, the word at 805D859C when b's
// low byte is 0, else the word at 805D858C); 800311A0 (1). r3 as the last callee leaves
// it. Frame 0x10, no saved register. Callers: 8003B88C (in 8003B750), 8003C380 (in
// 8003C160). Time: 4, 1, 2, then 3, the call, 1 (b 0) or 3, the call; then 2, 5.
void CallWithChosenWord_8003FDB4(void) {
    uint32_t sp;
    g_charge(4);
    sp = enter_frame(0x10);
    g_call(CALL_80095070);
    g_charge(1);
    g_call(CALL_8005E9E8);
    g_charge(2);
    if ((g_gpr(3) & 0xFF) == 0) {
        g_charge(3);
        g_set_gpr(4, g_read32(WORD_805D859C));
        g_set_gpr(3, 1);
        g_call_from(CALL_8004039C, 0x8003FDD8);
        g_charge(1);
    } else {
        g_charge(3);
        g_set_gpr(4, g_read32(WORD_805D858C));
        g_set_gpr(3, 1);
        g_call_from(CALL_8004039C, 0x8003FDE8);
    }
    g_charge(2);
    g_set_gpr(3, 1);
    g_call(CALL_800311A0);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 8003FE70 (p) -> the node it stopped at: walks a list whose head node and count are at
// q + 0 and q + 8, q the word at p + 4 (a node: +0 a record whose word +4 is an object
// o, +4 the next node). For each node while the node is not 0 and the count not used
// up: with x the word at o + 4, when (bit 0 of x's byte +0x29 is set and x's byte +0x11
// is 0 or 1) or (that bit is clear and x's byte +0x10 is 0), b = 800311F8 (o, that bit);
// when b's low byte is 0 and the half at 805D8640 is not 2, 8003F72C (o, 4). Returns
// the node the walk stopped at (0 at the list's end). Frame 0x20, r31 (the next node),
// r30 (o), r29 (the count left) saved at + 0x1C, + 0x18, + 0x14. Callers: 8003FFDC and
// 80040030 (both in 8003FF54). Time: 11, 2; per node 2 + 2 (the tests), 6, then 3 + 2
// or 3 (bit set) or 2 + 3 (clear) up to the call or the skip, 2 + 2 + 3 + 3 for the
// calls as far as they go, 4 (+ 1 when there is a next node); 2 (+ 2) for the last
// tests; 8.
void WalkObjects_8003FE70(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp, frame;
    g_charge(11);
    sp = enter_frame(0x20);
    frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    save_reg(30, frame + 0x18);
    save_reg(29, frame + 0x14);
    uint32_t q = g_read32(p + 4);
    uint32_t node = g_read32(q);
    uint32_t count = g_read32(q + 8);
    uint32_t next;
    g_charge(2);
    next = node != 0 ? g_read32(node + 4) : 0;
    g_set_gpr(29, count);
    g_set_gpr(31, next);
    for (;;) {
        g_charge(2);
        if (node == 0) break;
        g_charge(2);
        if (count == 0) break;
        g_charge(6);
        uint32_t record = g_read32(node);
        uint32_t object = g_read32(record + 4);
        g_set_gpr(30, object);
        uint32_t x = g_read32(object + 4);
        uint32_t flag = g_read8(x + 0x29) & 1;
        int call = 0;
        if (flag != 0) {
            g_charge(3);
            uint32_t b = g_read8(x + 0x11);
            if (b == 0) {
                call = 1;
            } else {
                g_charge(2);
                if (b == 1) call = 1;
            }
        }
        if (!call) {
            g_charge(2);
            if (flag == 0) {
                g_charge(3);
                if (g_read8(x + 0x10) == 0) call = 1;
            }
        }
        if (call) {
            g_charge(2);
            g_set_gpr(3, object);
            g_set_gpr(4, flag);
            g_call(CALL_800311F8);
            g_charge(2);
            if ((g_gpr(3) & 0xFF) == 0) {
                g_charge(3);
                if (g_read16(HALF_805D8640) != 2) {
                    g_charge(3);
                    g_set_gpr(3, object);
                    g_set_gpr(4, 4);
                    g_call(CALL_8003F72C);
                }
            }
        }
        g_charge(4);
        node = next;
        count--;
        g_set_gpr(29, count);
        if (next != 0) {
            g_charge(1);
            next = g_read32(next + 4);
            g_set_gpr(31, next);
        }
    }
    g_charge(8);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    load_reg(29, frame + 0x14);
    g_set_gpr(1, sp);
    G_RETURN(node);
}

// 8003FF54 (a, b, c): with lists of n words at the word +0x3C (nodes: +0 an entry, +4 the
// next) of the records at the words b + 4 and c + 4 (n the word +0x44): for each entry
// e of b's list, 8003FE70 (e) when e is not c and not in c's list; then 8003FE70 (b)
// when b is not in c's list. a is not read. The inner searches look at every node (a
// count loop) and remember a match. r3 is what the last step leaves (8003FE70's
// result, or the node pointer of the last search). Frame 0x20, r31 (entries left), r30
// (b's node), r29 = c, r28 = b, saved at + 0x1C, + 0x18, + 0x14, + 0x10.
// Callers: 80032650 (in 80032234), 80032B88 (in 80032688), 8004E4E8 (in 8004E16C).
// Time: 13; per entry 2 (the test), 4, then 2 (e is c) or 7 and for each node of c's
// list 3 (+ 1 on a match) + 3; 2, 1 + the call when not found; 2; then 2 (the last
// test), 8, per node 3 (+ 1) + 2, 2, 2 + the call when not found, 9.
void WalkOtherList_8003FF54(void) {
    uint32_t b = G_ARG(1), c = G_ARG(2);
    uint32_t sp, frame;
    g_charge(13);
    sp = enter_frame(0x20);
    frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    save_reg(30, frame + 0x18);
    save_reg(29, frame + 0x14);
    g_set_gpr(29, c);
    save_reg(28, frame + 0x10);
    g_set_gpr(28, b);
    uint32_t r3 = g_read32(b + 4);
    g_set_gpr(3, r3);
    uint32_t left = g_read32(r3 + 0x44);
    uint32_t node = g_read32(r3 + 0x3C);
    g_set_gpr(31, left);
    g_set_gpr(30, node);
    for (;;) {
        g_charge(2);
        if ((int32_t)left <= 0) break;
        g_charge(4);
        uint32_t entry = g_read32(node);
        uint32_t found = 0;
        g_set_gpr(3, entry);
        g_set_gpr(6, found);
        if (entry == c) {
            g_charge(2);
            found = 1;
            g_set_gpr(6, found);
        } else {
            g_charge(7);
            uint32_t other = g_read32(c + 4);
            uint32_t n = g_read32(other + 0x44);
            uint32_t at = g_read32(other + 0x3C);
            g_set_gpr(4, at);
            g_set_gpr(5, n);
            if ((int32_t)n > 0) {
                uint32_t ctr = n;
                do {
                    g_charge(3);
                    if (g_read32(at) == entry) {
                        g_charge(1);
                        found = 1;
                        g_set_gpr(6, found);
                    }
                    g_charge(3);
                    at = g_read32(at + 4);
                    n--;
                    g_set_gpr(4, at);
                    g_set_gpr(5, n);
                } while (--ctr != 0);
            }
        }
        g_charge(2);
        if ((found & 0xFF) == 0) {
            g_charge(1);
            g_call_from(CALL_8003FE70_R13B, 0x8003FFDC);
        }
        g_charge(2);
        node = g_read32(node + 4);
        left--;
        g_set_gpr(30, node);
        g_set_gpr(31, left);
    }
    g_charge(8);
    uint32_t other = g_read32(c + 4);
    uint32_t found = 0;
    uint32_t n = g_read32(other + 0x44);
    uint32_t at = g_read32(other + 0x3C);
    g_set_gpr(3, at);
    g_set_gpr(4, found);
    if ((int32_t)n > 0) {
        uint32_t ctr = n;
        do {
            g_charge(3);
            if (g_read32(at) == b) {
                g_charge(1);
                found = 1;
                g_set_gpr(4, found);
            }
            g_charge(2);
            at = g_read32(at + 4);
            g_set_gpr(3, at);
        } while (--ctr != 0);
    }
    g_charge(2);
    if ((found & 0xFF) == 0) {
        g_charge(2);
        g_set_gpr(3, b);
        g_call_from(CALL_8003FE70_R13B, 0x80040030);
    }
    g_charge(9);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    load_reg(29, frame + 0x14);
    load_reg(28, frame + 0x10);
    g_set_gpr(1, sp);
}

// ---------------------------------------------------------------------------------
// Blocks allocated and freed

// 800420B4 () -> a block or 0: p = 8006D044 (80041FA8 (), 1); when p is not 0, the
// first 80041FA8 () bytes of p set to 0 (80003100 (p, 0, size)), then words +0x60-+0x74
// = 0, byte +0x8A = 0, byte +0x89 = 1. Frame 0x10, r31 saved at + 0xC and = p from the
// third call on. Caller: 80059CCC (in 80059AC0). Time: 5, 2, 2, then 2 (p 0) or 1, 4,
// 11 with the calls; 6.
void NewClearedBlock_800420B4(void) {
    uint32_t sp, frame;
    g_charge(5);
    sp = enter_frame(0x10);
    frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_call_from(CALL_80041FA8, 0x800420C4);
    g_charge(2);
    g_set_gpr(4, 1);
    g_call(ALLOC_8006D044);
    g_charge(2);
    uint32_t p = g_gpr(3);
    g_set_gpr(31, p);
    if (p == 0) {
        g_charge(2);
        g_set_gpr(3, 0);
    } else {
        g_charge(1);
        g_call_from(CALL_80041FA8, 0x800420E0);
        g_charge(4);
        g_set_gpr(5, g_gpr(3));
        g_set_gpr(3, p);
        g_set_gpr(4, 0);
        g_call(MEMSET_80003100);
        g_charge(11);
        g_write32(p + 0x60, 0);
        g_write32(p + 0x64, 0);
        g_write32(p + 0x68, 0);
        g_write32(p + 0x6C, 0);
        g_write32(p + 0x70, 0);
        g_write32(p + 0x74, 0);
        g_write8(p + 0x8A, 0);
        g_write8(p + 0x89, 1);
        g_set_gpr(4, 0);
        g_set_gpr(3, p);
    }
    g_charge(6);
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
}

// 80042134 (p): p is stored in this function's frame (frame + 8) and 8006D160 (frame + 8,
// 1) is given its address. r3 as the callee leaves it. Frame 0x10, no saved register.
// Caller: 80056274 (in 80055D88). Time: 7, 5.
void FreeThroughFrame_80042134(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp, frame;
    g_charge(7);
    sp = enter_frame(0x10);
    frame = sp - 0x10;
    g_write32(frame + 8, p);
    g_set_gpr(4, 1);
    g_set_gpr(3, frame + 8);
    g_call(FREE_8006D160);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 800465FC (): 800EE3AC (), 8005E9E0 (0), 8006D750 (). r3 as the last callee leaves it.
// Frame 0x10. Caller: 8003C978 (in 8003C624). Time: 4, 2, 1, 5.
void CallThree_800465FC(void) {
    uint32_t sp;
    g_charge(4);
    sp = enter_frame(0x10);
    g_call(CALL_800EE3AC);
    g_charge(2);
    g_set_gpr(3, 0);
    g_call(CALL_8005E9E0);
    g_charge(1);
    g_call(CALL_8006D750);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 80046628 (): at 803F2B2C the half +8 and the words +0xC, +0x10, +0 set to 0 (in that
// order), then the word +4 = 8008E8B0 (803F2B2C). r3 as the callee leaves it. Frame
// 0x10. Caller: 8003BFCC (in 8003BDE4). Time: 11, 8.
void ResetBlock803F2B2C_80046628(void) {
    uint32_t sp;
    g_charge(11);
    sp = enter_frame(0x10);
    g_write16(BLOCK_803F2B2C + 8, 0);
    g_write32(BLOCK_803F2B2C + 0xC, 0);
    g_write32(BLOCK_803F2B2C + 0x10, 0);
    g_write32(BLOCK_803F2B2C, 0);
    g_set_gpr(3, BLOCK_803F2B2C);
    g_call(CALL_8008E8B0);
    g_charge(8);
    g_write32(BLOCK_803F2B2C + 4, g_gpr(3));
    g_set_gpr(4, BLOCK_803F2B2C);
    g_set_gpr(1, sp);
}

// 800470C8 (p): 8008F56C (p + 0x18, 0x54, 0x32). r3 as the callee leaves it. Frame 0x10.
// Callers: 80046C28 (in 80046ABC), 800EDE78 (in 800ED3D0). Time: 7, 5.
void Call8008F56CAt18_800470C8(void) {
    uint32_t sp;
    g_charge(7);
    sp = enter_frame(0x10);
    g_set_gpr(4, 0x54);
    g_set_gpr(3, g_gpr(3) + 0x18);
    g_set_gpr(5, 0x32);
    g_call(CALL_8008F56C);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 800470F8 (p): 8008F444 (p + 0x18, 0x32). r3 as the callee leaves it. Frame 0x10.
// Caller: 80046998 (in 80046918). Time: 6, 5.
void Call8008F444At18_800470F8(void) {
    uint32_t sp;
    g_charge(6);
    sp = enter_frame(0x10);
    g_set_gpr(4, 0x32);
    g_set_gpr(3, g_gpr(3) + 0x18);
    g_call(CALL_8008F444);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 8004747C (p, n): when n's low half is above the half at p + 0x82 (unsigned), the
// block at p + 0xA0 is freed (8006D160 (p + 0xA0, 1)) when it is not 0, a new one of
// 6 * n bytes taken (8006D044 (6n, 1)) and stored there, and the half at p + 0x82 = n.
// A buffer of 6-byte items that only grows, by the look of it. r3 is n's low half when
// nothing is done, else the new block. Frame 0x10, r31 saved at + 0xC and = n, r30 at
// + 8 and = p during the calls. Callers: 80031838, 8003FBD0, 800561D8, 8005845C.
// Time: 11, then 7 (big enough) or 3, (3 + the call), 6, the call, 2, 7.
void GrowBufferA0_8004747C(void) {
    uint32_t p = G_ARG(0), n = G_ARG(1);
    uint32_t sp, frame;
    g_charge(11);
    sp = enter_frame(0x10);
    frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, n);
    save_reg(30, frame + 8);
    g_set_gpr(30, p);
    uint32_t have = g_read16(p + 0x82);
    uint32_t want = n & 0xFFFF;
    if (want <= have) {
        g_set_gpr(3, want);
    } else {
        g_charge(3);
        if (g_read32(p + 0xA0) != 0) {
            g_charge(3);
            g_set_gpr(3, p + 0xA0);
            g_set_gpr(4, 1);
            g_call(FREE_8006D160);
        }
        g_charge(6);
        g_set_gpr(4, 1);
        g_set_gpr(3, (n & 0xFFFF) * 6);
        g_call(ALLOC_8006D044);
        g_charge(2);
        g_write32(p + 0xA0, g_gpr(3));
        g_write16(p + 0x82, (uint16_t)n);
    }
    g_charge(7);
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 8);
    g_set_gpr(1, sp);
}

// 800474F0 (p): the word at p + 0xA0 is copied into this function's frame (frame + 8,
// on both paths) and, when not 0, freed through it (8006D160 (frame + 8, 1)); then the
// word at p + 0xA0 and the half at p + 0x82 = 0. The counterpart of 8004747C. r3 is p
// when there was nothing to free, else as the callee leaves it. Frame 0x20, r31 saved
// at + 0x1C and = p during the call. Callers: 80057A10 (in 800577B8), 80058474 (in
// 800583A0). Time: 9, (3 + the call), 9.
void FreeBufferA0_800474F0(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp, frame;
    g_charge(9);
    sp = enter_frame(0x20);
    frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    g_set_gpr(31, p);
    uint32_t block = g_read32(p + 0xA0);
    g_write32(frame + 8, block);
    if (block != 0) {
        g_charge(3);
        g_set_gpr(3, frame + 8);
        g_set_gpr(4, 1);
        g_call(FREE_8006D160);
    }
    g_charge(9);
    g_write32(p + 0xA0, 0);
    g_write16(p + 0x82, 0);
    load_reg(31, frame + 0x1C);
    g_set_gpr(1, sp);
}

// ---------------------------------------------------------------------------------
// Checks that report a missing pointer

// The shape of 800481CC, 80048B28, 80049B78, 8004AF5C (p): the report pair with code
// 0xE when p is 0, then the pair with code 0xF when the word at p + `offset` is 0 (with
// p 0 that word is read from low memory, outside RAM, as the original does). r3 is p
// when nothing is reported, else as 800308B8 leaves it. Frame 0x10, r31 saved at + 0xC
// and = p during the calls. None has a direct caller (reached through pointers).
// `at` is the function's address: the bl sites are at + 0x1C, + 0x40, + 0x54, + 0x78.
// Time: 6, (2, 9 with the calls), 3, (2, 9), 6.
static void check_pointer_and_word(uint32_t at, uint32_t offset) {
    uint32_t p = G_ARG(0);
    uint32_t sp, frame;
    g_charge(6);
    sp = enter_frame(0x10);
    frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, p);
    if (p == 0) report(0xE, at + 0x1C, at + 0x40);
    g_charge(3);
    if (g_read32(p + offset) == 0) report(0xF, at + 0x54, at + 0x78);
    g_charge(6);
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
}

// 800481CC (p): checks p and its word +0xC (above).
void CheckPointerWordC_800481CC(void) { check_pointer_and_word(0x800481CC, 0xC); }

// 80048B28 (p): checks p and its word +0x10 (above).
void CheckPointerWord10_80048B28(void) { check_pointer_and_word(0x80048B28, 0x10); }

// 80049B78 (p): checks p and its word +0x14 (above).
void CheckPointerWord14_80049B78(void) { check_pointer_and_word(0x80049B78, 0x14); }

// 8004AF5C (p): checks p and its word +0x24 (above).
void CheckPointerWord24_8004AF5C(void) { check_pointer_and_word(0x8004AF5C, 0x24); }

// 8004A498 (p): 8008F30C (p + 0x42, 0x13), then 8008F30C (p + 0x40, 0x13). r3 as the
// callee leaves it. Frame 0x10, r31 saved at + 0xC and = p. Callers: 8004992C (in
// 800498A4), 80049B00 (in 80049A48). Time: 8, 3, 6.
void Call8008F30CAt42And40_8004A498(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp, frame;
    g_charge(8);
    sp = enter_frame(0x10);
    frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, p);
    g_set_gpr(4, 0x13);
    g_set_gpr(3, p + 0x42);
    g_call_from(CALL_8008F30C, 0x8004A4B4);
    g_charge(3);
    g_set_gpr(3, p + 0x40);
    g_set_gpr(4, 0x13);
    g_call_from(CALL_8008F30C, 0x8004A4C0);
    g_charge(6);
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
}

// 8004A4D8 (p): 8008F444 (p + 0x42, 0x13), then 8008F444 (p + 0x40, 0x13). As 8004A498.
// Caller: 80049A30 (in 800499B0). Time: 8, 3, 6.
void Call8008F444At42And40_8004A4D8(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp, frame;
    g_charge(8);
    sp = enter_frame(0x10);
    frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, p);
    g_set_gpr(4, 0x13);
    g_set_gpr(3, p + 0x42);
    g_call_from(CALL_8008F444, 0x8004A4F4);
    g_charge(3);
    g_set_gpr(3, p + 0x40);
    g_set_gpr(4, 0x13);
    g_call_from(CALL_8008F444, 0x8004A500);
    g_charge(6);
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
}

// 8004A5D4 (...) -> a: 8004A518 (with the argument registers as they come); a =
// 8006D044 (its result, 0); b = 8006D044 (0x1C, 0); 8004AC64 (a, b); a is returned.
// Frame 0x10, r31 saved at + 0xC and = a during the last two calls. Caller: 8004A59C
// (in 8004A520). Time: 5, 2, 5, 3, 7.
void AllocPair_8004A5D4(void) {
    uint32_t sp, frame;
    g_charge(5);
    sp = enter_frame(0x10);
    frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_call(CALL_8004A518);
    g_charge(2);
    g_set_gpr(4, 0);
    g_call_from(ALLOC_8006D044, 0x8004A5EC);
    g_charge(5);
    uint32_t a = g_gpr(3);
    g_set_gpr(3, 0x1C);
    g_set_gpr(31, a);
    g_set_gpr(4, 0);
    g_call_from(ALLOC_8006D044, 0x8004A600);
    g_charge(3);
    g_set_gpr(4, g_gpr(3));
    g_set_gpr(3, a);
    g_call(CALL_8004AC64);
    g_charge(7);
    g_set_gpr(3, a);
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
}

// 8004A86C (p): r = 8004AC4C (p), kept in this function's frame (frame + 8, on every
// path); when r is not 0: if bit 0x40000 of r's word +0xC is set, the block at r +
// 0x148 is freed (8006D160 (r + 0x148, 1)) when bit 0x4000 is also set, and r itself
// (8006D160 (frame + 8, 1)); then 8004AC54 (p, 0) and the frame word = 0. r3 is 0 when
// r is 0, else as 8004AC54 leaves it. Frame 0x20, r31 saved at + 0x1C and = p during
// the calls. Callers: 80031980, 8004A964, 8004AAB0, 8004ABB0. Time: 6, 3, then 6 (r 0)
// or 3, (2, (3 + the call), 3 + the call), 3 + the call, 2, 6.
void ReleaseRecord_8004A86C(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp, frame;
    g_charge(6);
    sp = enter_frame(0x20);
    frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    g_set_gpr(31, p);
    g_call(CALL_8004AC4C);
    g_charge(3);
    uint32_t r = g_gpr(3);
    g_write32(frame + 8, r);
    if (r != 0) {
        g_charge(3);
        uint32_t w = g_read32(r + 0xC);
        g_set_gpr(4, w);
        if ((w >> 18) & 1) {
            g_charge(2);
            if (w & 0x4000) {
                g_charge(3);
                g_set_gpr(3, r + 0x148);
                g_set_gpr(4, 1);
                g_call_from(FREE_8006D160, 0x8004A8AC);
            }
            g_charge(3);
            g_set_gpr(3, frame + 8);
            g_set_gpr(4, 1);
            g_call_from(FREE_8006D160, 0x8004A8B8);
        }
        g_charge(3);
        g_set_gpr(3, p);
        g_set_gpr(4, 0);
        g_call(CALL_8004AC54);
        g_charge(2);
        g_write32(frame + 8, 0);
    }
    g_charge(6);
    load_reg(31, frame + 0x1C);
    g_set_gpr(1, sp);
}

// 8004A97C (p, n): 8005F1B0 (p, n); when 0 <= n < 5 (signed) and the signed byte at
// 805D85F1 is 0: 8007DA2C (the word at q), 80003100 (the word at q + 4, 0, 0x1C), q
// being the word at p + 8 (read again for the second); then 80032D50 () on every path.
// r3 as the last callee leaves it. Frame 0x10, r31 saved at + 0xC and = n, r30 at + 8
// and = p during the calls. Caller: 800405F4 (in 8004039C). Time: 8, 2, then (n 5) 1;
// (n above 5) 1, 1; (n below 0) 1, 2, 1, 1; else 1, 2, 3, then 1 (byte set) or 3, the
// call, 5, the call, 1; the call, 7.
void CallAndClearForSmallIndex_8004A97C(void) {
    uint32_t p = G_ARG(0), n = G_ARG(1);
    uint32_t sp, frame;
    g_charge(8);
    sp = enter_frame(0x10);
    frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, n);
    save_reg(30, frame + 8);
    g_set_gpr(30, p);
    g_call(CALL_8005F1B0);
    g_charge(2);
    int32_t k = (int32_t)n;
    if (k != 5) {
        g_charge(1);
        if (k < 5) {
            g_charge(2);
            if (k < 0) {
                g_charge(1);
            } else {
                g_charge(3);
                if ((int8_t)g_read8(FLAG_805D85F1) == 0) {
                    g_charge(3);
                    g_set_gpr(3, g_read32(g_read32(p + 8)));
                    g_call(CALL_8007DA2C);
                    g_charge(5);
                    uint32_t q = g_read32(p + 8);
                    g_set_gpr(4, 0);
                    g_set_gpr(5, 0x1C);
                    g_set_gpr(3, g_read32(q + 4));
                    g_call(MEMSET_80003100);
                }
            }
        }
    }
    g_charge(1);
    g_call(CALL_80032D50);
    g_charge(7);
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 8);
    g_set_gpr(1, sp);
}

// 8004D000 (p): 8008F348 (p, 0x32), 8008F348 (p + 4, 0x32), 8008F30C (p + 8, 0x32). r3
// as the last callee leaves it. Frame 0x10, r31 saved at + 0xC and = p. Callers:
// 8004CD38 (in 8004CCB0), 8004CEC8 (in 8004CE2C). Time: 7, 3, 3, 6.
void CallThreeAt0_4_8_8004D000(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp, frame;
    g_charge(7);
    sp = enter_frame(0x10);
    frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, p);
    g_set_gpr(4, 0x32);
    g_call_from(CALL_8008F348, 0x8004D018);
    g_charge(3);
    g_set_gpr(3, p + 4);
    g_set_gpr(4, 0x32);
    g_call_from(CALL_8008F348, 0x8004D024);
    g_charge(3);
    g_set_gpr(3, p + 8);
    g_set_gpr(4, 0x32);
    g_call(CALL_8008F30C);
    g_charge(6);
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
}

// 8004D04C (p): 8008F444 (p, 0x32), (p + 4, 0x32), (p + 8, 0x32). As 8004D000.
// Caller: 8004CE14 (in 8004CD94). Time: 7, 3, 3, 6.
void Call8008F444At0_4_8_8004D04C(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp, frame;
    g_charge(7);
    sp = enter_frame(0x10);
    frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, p);
    g_set_gpr(4, 0x32);
    g_call_from(CALL_8008F444, 0x8004D064);
    g_charge(3);
    g_set_gpr(3, p + 4);
    g_set_gpr(4, 0x32);
    g_call_from(CALL_8008F444, 0x8004D070);
    g_charge(3);
    g_set_gpr(3, p + 8);
    g_set_gpr(4, 0x32);
    g_call_from(CALL_8008F444, 0x8004D07C);
    g_charge(6);
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
}

// 8004D39C (p): 8004D3BC (p). r3 as it leaves it (0). Frame 0x10. Callers: 8004D154,
// 8004D290, 8004D380. Time: 4, 5.
void CallResetHandle_8004D39C(void) {
    uint32_t sp;
    g_charge(4);
    sp = enter_frame(0x10);
    g_call(CALL_8004D3BC_R13B);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 8004D3BC (p) -> 0: when p is not 0: unless the byte at 805D85F0 is 0 and 8005E9F0 (p)
// returns 0 in its low byte, 80137C40 (the word at p) when that word is not 0; then
// the word at p = 0, the word at p + 4 = -1, the byte at p + 8 = 0. A handle released
// and reset, by the look of it (a guess). Frame 0x10, r31 saved at + 0xC and = p
// during the calls. Callers: 8 (8004D1F0, 8004D32C, 8004D364, 8004D3A8, 80114128,
// 801141C0, 80114254, 801142F4). Time: 6, then 6 (p 0) or 3, (1 + the call, 2), 3,
// (1 + the call), 5, 6.
void ResetHandle_8004D3BC(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp, frame;
    g_charge(6);
    sp = enter_frame(0x10);
    frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, p);
    if (p != 0) {
        g_charge(3);
        int release = 1;
        if (g_read8(FLAG_805D85F0) == 0) {
            g_charge(1);
            g_call(CALL_8005E9F0);
            g_charge(2);
            if ((g_gpr(3) & 0xFF) == 0) release = 0;
        }
        if (release) {
            g_charge(3);
            uint32_t h = g_read32(p);
            g_set_gpr(3, h);
            if (h != 0) {
                g_charge(1);
                g_call(CALL_80137C40);
            }
        }
        g_charge(5);
        g_write32(p, 0);
        g_write32(p + 4, 0xFFFFFFFFu);
        g_write8(p + 8, 0);
        g_set_gpr(3, 0);
    }
    g_charge(6);
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
}
