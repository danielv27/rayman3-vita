// Functions of 800EF3B4-8010B914 reached through pointers only (no direct caller), of
// one shape: (context, node, out) -> the node to go on from. They look like the
// handlers of a script interpreter: the signed word at node - 0xC selects a variant (a
// "kind"), 80136234 (context, node, out) evaluates the next argument into out and
// returns the node after it, and a handler leaves its result at out + 0 with a type
// word at out + 0xC (6 seen with integers, 0x15 with three words, 8 read as a float).
// All of that is a guess from how the code uses the words; none of it is known.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them; the block with the call is charged
// before it, and the callee passes its own time. Each function builds the original's
// stack frame (since round 12): the back chain, the return address at the caller's
// sp + 4, the registers the original saves in their slots, r1 at the frame and the
// saved registers holding what the original has in them during each call, all put back
// before the return (open_frame/close_frame); a temporary in the frame is at the
// original's address. Each callee gets the argument registers the original sets and
// the others as they stand.
#include <math.h>
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    EVAL_ARG_80136234 = 0x80136234,          // (context, node, out) -> next node; a guess
    TEST_8018F81C = 0x8018F81C,              // (v) -> 0 or 1; not known
    HANDLER_TABLE_A_BYTE4_80106A80 = 0x80106A80,
    PENDING_805D9258_TAKE_8011C920 = 0x8011C920,
    GET_WORD_803E8210_8003CE2C = 0x8003CE2C,
    GET_FIELD04_8003CE24 = 0x8003CE24,
    GET_WORD4_8006C4CC = 0x8006C4CC,
    FIELD20_GET_80097394 = 0x80097394,
    BYTE29_BIT7_80105754 = 0x80105754,
    RECORD252_GET_WORD2F4_80074AC4 = 0x80074AC4,
    POINT_THROUGH_TRANSFORM_OR_COPY_801394FC = 0x801394FC,
    RANDOM_IN_RANGE_8008E9EC = 0x8008E9EC,
    KIND2_FIELD4_20_WORD0_OR_ZERO_8004E08C = 0x8004E08C,

    WORD_805D70B8 = 0x805D70B8,
    WORD_805D70C0 = 0x805D70C0,
    RECORD_803E7C0C = 0x803E7C0C,  // a large global record; two of its words are read
    BYTE_805D9260 = 0x805D9260,
    ZERO_805DB558 = 0x805DB558,    // the single 0.0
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

// fctiwz as the reference does it (DolRecomp's ppc_fctiw): toward zero; a NaN and
// values below the range give 0x80000000, values of 2^31 and above 0x7FFFFFFF. What the
// register holds afterwards: that word under 0xFFF80000, and bit 32 set for a result of
// 0 from a negative value. As fctiwz_bits in floats_r9d.c.
static uint64_t fctiwz_bits(double value) {
    uint32_t result;
    double t = trunc(value);
    if (isnan(value))
        result = 0x80000000u;
    else if (t >= 2147483648.0)
        result = 0x7FFFFFFFu;
    else if (t < -2147483648.0)
        result = 0x80000000u;
    else
        result = (uint32_t)(int32_t)t;
    return 0xFFF8000000000000ull | result | ((result == 0 && signbit(value)) ? 0x100000000ull : 0);
}

static double double_from_bits(uint64_t bits) {
    double d;
    memcpy(&d, &bits, sizeof d);
    return d;
}

// lfs f0 from addr, then fctiwz f0, f0: f0 is left with the loaded single in its second
// half (lfs sets both, fctiwz rewrites only the first) and the conversion in its first.
// stfd f0 to the 8-byte temporary at temp (big-endian: the high word first); returns
// the integer, the word the original reads back from temp + 4.
static uint32_t truncate_single_in_f0(uint32_t addr, uint32_t temp) {
    double value = load_single(addr);
    uint64_t bits = fctiwz_bits(value);
    g_set_fpr_single(0, value);
    g_set_fpr(0, double_from_bits(bits));
    g_write32(temp, (uint32_t)(bits >> 32));
    g_write32(temp + 4, (uint32_t)bits);
    return g_read32(temp + 4);
}

// The original's stack frame: stwu r1, -size (the back chain at sp - size), the return
// address at sp + 4, and rFIRST..r31 stored from frame + at up (first 32: none saved).
typedef struct {
    uint32_t sp, frame, at;
    int first;
} Frame;

static void open_frame(Frame *f, uint32_t size, int first, uint32_t at) {
    f->sp = g_gpr(1);
    f->frame = f->sp - size;
    f->at = at;
    f->first = first;
    g_write32(f->frame, f->sp);
    g_write32(f->sp + 4, g_lr());
    for (int r = first; r < 32; r++)
        g_write32(f->frame + at + 4 * (uint32_t)(r - first), g_gpr(r));
    g_set_gpr(1, f->frame);
}

// The epilogue: the saved registers loaded back from their slots, r1 put back.
static void close_frame(const Frame *f) {
    for (int r = f->first; r < 32; r++)
        g_set_gpr(r, g_read32(f->frame + f->at + 4 * (uint32_t)(r - f->first)));
    g_set_gpr(1, f->sp);
}

// 800EF3B4 (context, node, out) -> node: with kind = the signed word at node - 0xC,
// v = the word at 805D70B8 for kind 0xB0, the word at 805D70C0 for kind 0xAF, and 0 for
// any other; the word at out = 8018F81C (v) (r4 = node and r5 = out as they came), a
// 0 or 1. The type word at out + 0xC is not written. Callers: none direct. Time: 11;
// kind 0xB0: 1; others: 1, and for kinds below 0xB0 2, then 2 for 0xAF or 1 below it;
// then 1 before the call; 9 after. Frame: 0x10 bytes, r31 at +0xC and r30 at +8
// holding out and node during the call. 8018F81C can switch threads
// (tools/g_call_check.py).
void HandlerTestWordByKind_800EF3B4(void) {
    uint32_t node = G_ARG(1), out = G_ARG(2);
    Frame f;
    g_charge(11);
    open_frame(&f, 0x10, 30, 8);
    g_set_gpr(31, out);
    g_set_gpr(30, node);
    int32_t kind = (int32_t)g_read32(node - 0xC);
    uint32_t v = 0;
    if (kind == 0xB0) {
        g_charge(1);
        v = g_read32(WORD_805D70B8);
    } else {
        g_charge(1);
        if (kind < 0xB0) {
            g_charge(2);
            if (kind >= 0xAF) {
                g_charge(2);
                v = g_read32(WORD_805D70C0);
            } else {
                g_charge(1);
            }
        }
    }
    g_charge(1);
    g_set_gpr(3, v);
    g_call(TEST_8018F81C);
    g_charge(9);
    g_write32(out, g_gpr(3));
    G_RETURN(node);
    close_frame(&f);
}

// 8010484C (context, node, out) -> the node after two arguments: m = the word at
// 803E7C0C + 0x6C (read first); the first argument is evaluated (80136234) into a
// temporary in this function's frame (r1 - 0x30 + 8; r6 = 0x803E0000 as the original
// leaves it), x = its first word; the second likewise (from the node the first call
// returned), y = its first word. The word at out = 1 when |m - x| (the difference
// taken unsigned, either way round) >= y unsigned, else 0, by the original's
// branch-free sum ((d | ~y) - ((d - y) >> 1)) >> 31. That m is a time or counter and
// this asks "has y passed since x" is a guess. The type word at out + 0xC is not
// written. r3 is left at the second call's result. Callers: none direct. Time: 14
// before the first call, 5 before the second; 5, and 1 more when m >= x unsigned; 15.
// Frame: 0x30 bytes, r28-r31 at +0x20 up holding context, out, x (from the second call
// on) and m during the calls, the temporary at +8. 80136234 calls through a pointer
// (tools/g_call_check.py).
void HandlerElapsedAtLeast_8010484C(void) {
    uint32_t context = G_ARG(0), out = G_ARG(2);
    Frame f;
    g_charge(14);
    open_frame(&f, 0x30, 28, 0x20);
    uint32_t temp = f.frame + 8;
    g_set_gpr(29, out);
    g_set_gpr(28, context);
    uint32_t m = g_read32(RECORD_803E7C0C + 0x6C);
    g_set_gpr(31, m);
    g_set_gpr(5, temp);
    g_set_gpr(6, 0x803E0000u);
    g_call(EVAL_ARG_80136234);
    g_charge(5);
    uint32_t x = g_read32(temp);
    g_set_gpr(30, x);
    g_set_gpr(4, g_gpr(3));
    g_set_gpr(3, context);
    g_set_gpr(5, temp);
    g_call(EVAL_ARG_80136234);
    g_charge(5);
    uint32_t diff = m - x;
    uint32_t d = 0u - diff;
    uint32_t y = g_read32(temp);
    if (!(m < x)) {
        g_charge(1);
        d = diff;
    }
    g_charge(15);
    uint32_t bit = ((d | ~y) - ((d - y) >> 1)) >> 31;
    g_write32(out, bit);
    close_frame(&f);
}

// 801066B0 (context, node, out) -> node: h = HandlerTableA_Byte4_80106A80 (the word at
// node - 0xC) (r4 = node, r5 = out as they came); Pending805D9258_Take_8011C920 (h,
// context, temp), temp being a word in this function's frame (r1 - 0x20 + 8); then
// GetWord803E8210_8003CE2C and GetField04_8003CE24 on what each leaves (registers as
// they stand), giving g. t = the word at temp. r1 is the original's frame for every
// call. When t == g: the word at out = 0. Else
// o = GetWord4_8006C4CC (t) and r = the word at o + 4; when r is 0 nothing is written;
// else when Field20_Get_80097394 (r) has any of the bits 0x004C0000, the word at out =
// the low byte of Byte29Bit7_80105754 (r), otherwise 0. The type word at out + 0xC is
// not written. The original saves r29-r31 in its frame. Callers: none direct. Time:
// 11 before the first call, 3 before the second, 1 before each of the next two; 3;
// equal: 3; else 2 before 8006C4CC, 3; r 0: done; else 2 before 80097394, 2; bits set:
// 2 before 80105754, 3; not set: 2; then 9 on every path. Frame: 0x20 bytes, r29-r31
// at +0x14, +0x18, +0x1C holding node, out and context during the calls (r31 holds r
// once it is read), the temporary at +8.
void HandlerFlagOfPending_801066B0(void) {
    uint32_t context = G_ARG(0), node = G_ARG(1), out = G_ARG(2);
    Frame f;
    g_charge(11);
    open_frame(&f, 0x20, 29, 0x14);
    uint32_t temp = f.frame + 8;
    g_set_gpr(31, context);
    g_set_gpr(30, out);
    g_set_gpr(29, node);
    g_set_gpr(3, g_read32(node - 0xC));
    g_call(HANDLER_TABLE_A_BYTE4_80106A80);
    g_charge(3);
    g_set_gpr(4, context);
    g_set_gpr(5, temp);
    g_call(PENDING_805D9258_TAKE_8011C920);
    g_charge(1);
    g_call(GET_WORD_803E8210_8003CE2C);
    g_charge(1);
    g_call(GET_FIELD04_8003CE24);
    g_charge(3);
    uint32_t t = g_read32(temp);
    if (t == g_gpr(3)) {
        g_charge(3);
        g_write32(out, 0);
    } else {
        g_charge(2);
        g_set_gpr(3, t);
        g_call(GET_WORD4_8006C4CC);
        g_charge(3);
        uint32_t r = g_read32(g_gpr(3) + 4);
        g_set_gpr(31, r);
        if (r != 0) {
            g_charge(2);
            g_set_gpr(3, r);
            g_call(FIELD20_GET_80097394);
            g_charge(2);
            if (g_gpr(3) & 0x004C0000u) {
                g_charge(2);
                g_set_gpr(3, r);
                g_call(BYTE29_BIT7_80105754);
                g_charge(3);
                g_write32(out, g_gpr(3) & 0xFF);
            } else {
                g_charge(2);
                g_write32(out, 0);
            }
        }
    }
    close_frame(&f);
    g_charge(9);
    G_RETURN(node);
}

// 80107404 (context, out) -> 1: the word at out = Record252_GetWord2F4_80074AC4 (the
// byte at 805D9260, zero-extended) (r4 = out as it came), then the word at out + 0xC =
// 6. (Its second argument is out where the others take node; a guess that it is a
// handler of another shape.) Callers: none direct. Time: 7 before the call, 10 after.
// Frame: 0x10 bytes, r31 at +0xC holding out during the call.
void HandlerWord2F4OfByte805D9260_80107404(void) {
    uint32_t out = G_ARG(1);
    Frame f;
    g_charge(7);
    open_frame(&f, 0x10, 31, 0xC);
    g_set_gpr(31, out);
    g_set_gpr(3, g_read8(BYTE_805D9260));
    g_call(RECORD252_GET_WORD2F4_80074AC4);
    g_charge(10);
    g_write32(out, g_gpr(3));
    g_write32(out + 0xC, 6);
    G_RETURN(1);
    close_frame(&f);
}

// 80108C08 (context, node, out) -> the node after the argument: next = 80136234
// (context, node, out); p = the word at out (the argument's value). When p is 0, the
// three words at out = 0.0 (the single at 805DB558, loaded once: f0 is left with it in
// both halves). Else when the word at p + 0x10 is not 0, PointThroughTransformOrCopy_
// 801394FC (p, out) (r5 as the first call left it) writes out; else p's first three
// words are copied to out word by word. On every path the word at out + 0xC = 0x15
// after (three words, a vector: a guess; p a record holding a position). No float
// register is changed but on the 0 path. Callers: none direct. Time: 7 before the
// call; 4; p 0: 6; else 3, then 3 before 801394FC and 3 after, or 9 for the copy; 8.
// Frame: 0x10 bytes, r31 at +0xC holding out during the calls and r30 at +8 holding
// next during the second. 80136234 calls through a pointer (tools/g_call_check.py).
void HandlerVectorOfArg_80108C08(void) {
    uint32_t out = G_ARG(2);
    Frame f;
    g_charge(7);
    open_frame(&f, 0x10, 30, 8);
    g_set_gpr(31, out);
    g_call(EVAL_ARG_80136234);
    g_charge(4);
    uint32_t next = g_gpr(3);
    g_set_gpr(30, next);
    uint32_t p = g_read32(out);
    if (p == 0) {
        g_charge(6);
        uint32_t zero_bits = g_read32(ZERO_805DB558);
        g_set_fpr_single(0, load_single(ZERO_805DB558));
        g_write32(out, zero_bits);
        g_write32(out + 4, zero_bits);
        g_write32(out + 8, zero_bits);
        g_write32(out + 0xC, 0x15);
    } else {
        g_charge(3);
        if (g_read32(p + 0x10) != 0) {
            g_charge(3);
            g_set_gpr(3, p);
            g_set_gpr(4, out);
            g_call(POINT_THROUGH_TRANSFORM_OR_COPY_801394FC);
            g_charge(3);
            g_write32(out + 0xC, 0x15);
        } else {
            g_charge(9);
            g_write32(out, g_read32(p));
            g_write32(out + 4, g_read32(p + 4));
            g_write32(out + 8, g_read32(p + 8));
            g_write32(out + 0xC, 0x15);
        }
    }
    g_charge(8);
    G_RETURN(next);
    close_frame(&f);
}

// 8010918C (context, node, v) -> the node after its arguments. kind = the signed word
// at node - 0xC (read before the call); next = 80136234 (context, node, v), and x = the
// argument as an integer: when the type word at v + 0xC is 8, the single at v truncated
// (fctiwz), else the word at v. Kind 0x17: next = 80136234 (context, next, v) and y =
// the second argument likewise; the word at v = Random_InRange_8008E9EC (0, x, y). Any
// other kind (0x16 and the rest take different blocks to the same end): the word at
// v = x. Then the word at v + 0xC = 6. That 0x16 makes an integer of a value and 0x17
// a random integer between two is a guess from the callee's name. Float registers: f0
// is left by the last truncation, if any, as truncate_single_in_f0 says (set when it
// happens: a later call may change it again); no other. Callers: none direct. Time: 18
// before the first call (stmw 11), 4; 5 for a float or 1; 3; kind 0x17: 4 before the
// call, 6, 5 for a float or 1, 1 before 8008E9EC and 1 after, 4; above 0x17: 1 and 5;
// 0x16: 1, 2 and 4; below 0x16: 1, 2, 1 and 5; then 16 (lmw 11). Frame: 0x30 bytes,
// r27-r31 at +0x1C up (stmw) holding context, next, v, kind and x during the calls (r28
// and r31 as they came during the first), each conversion's 8 bytes at +8 (stfd).
// 80136234 calls through a pointer (tools/g_call_check.py).
void HandlerIntOrRandom_8010918C(void) {
    uint32_t context = G_ARG(0), node = G_ARG(1), v = G_ARG(2);
    Frame f;
    g_charge(18);
    open_frame(&f, 0x30, 27, 0x1C);
    uint32_t temp = f.frame + 8;
    g_set_gpr(27, context);
    g_set_gpr(29, v);
    int32_t kind = (int32_t)g_read32(node - 0xC);
    g_set_gpr(30, (uint32_t)kind);
    g_call(EVAL_ARG_80136234);
    g_charge(4);
    uint32_t next = g_gpr(3);
    g_set_gpr(28, next);
    uint32_t x;
    if ((int32_t)g_read32(v + 0xC) == 8) {
        g_charge(5);
        x = truncate_single_in_f0(v, temp);
    } else {
        g_charge(1);
        x = g_read32(v);
    }
    g_set_gpr(31, x);
    g_charge(3);
    g_set_gpr(3, x);
    if (kind == 0x17) {
        g_charge(4);
        g_set_gpr(3, context);
        g_set_gpr(4, next);
        g_set_gpr(5, v);
        g_call(EVAL_ARG_80136234);
        g_charge(6);
        next = g_gpr(3);
        g_set_gpr(28, next);
        uint32_t y;
        if ((int32_t)g_read32(v + 0xC) == 8) {
            g_charge(5);
            y = truncate_single_in_f0(v, temp);
        } else {
            g_charge(1);
            y = g_read32(v);
        }
        g_charge(1);
        g_set_gpr(3, 0);
        g_set_gpr(4, x);
        g_set_gpr(5, y);
        g_call(RANDOM_IN_RANGE_8008E9EC);
        g_charge(1 + 4);
        g_write32(v, g_gpr(3));
        g_write32(v + 0xC, 6);
    } else if (kind > 0x17) {
        g_charge(1 + 5);
        g_write32(v, x);
        g_write32(v + 0xC, 6);
    } else if (kind >= 0x16) {
        g_charge(1 + 2 + 4);
        g_write32(v, x);
        g_write32(v + 0xC, 6);
    } else {
        g_charge(1 + 2 + 1 + 5);
        g_write32(v, x);
        g_write32(v + 0xC, 6);
    }
    g_charge(16);
    G_RETURN(next);
    close_frame(&f);
}

// 8010B8B8 (context, node, out) -> node: k = Kind2Field4_20_Word0OrZero_8004E08C (the
// word at 803E7C0C + 0x610) (r4 = node and r5 = out as they came); o = GetWord4_
// 8006C4CC (k); the word at out = the word at o + 0x198, then the word at out + 0xC =
// 6. (r4 is left at that word, as in the original; a scratch register.) Callers: none
// direct. Time: 11 before the first call, 1 before the second, 12 after. Frame: 0x10
// bytes, r31 at +0xC and r30 at +8 holding out and node during the calls.
void HandlerWord198_8010B8B8(void) {
    uint32_t node = G_ARG(1), out = G_ARG(2);
    Frame f;
    g_charge(11);
    open_frame(&f, 0x10, 30, 8);
    g_set_gpr(31, out);
    g_set_gpr(30, node);
    g_set_gpr(3, g_read32(RECORD_803E7C0C + 0x610));
    g_call(KIND2_FIELD4_20_WORD0_OR_ZERO_8004E08C);
    g_charge(1);
    g_call(GET_WORD4_8006C4CC);
    g_charge(12);
    uint32_t w = g_read32(g_gpr(3) + 0x198);
    g_write32(out, w);
    g_write32(out + 0xC, 6);
    g_set_gpr(4, w);
    G_RETURN(node);
    close_frame(&f);
}
