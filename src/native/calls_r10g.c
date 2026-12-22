// Functions of 80116F0C-80136610 that call other game functions. Most have the shape
// (context, next, out) of the handlers that DispatchByKind_80136234 (not native yet)
// picks by the word at next + 4 from the table at 8022CDB0: "next" points 0xC bytes past
// the handler's own 0xC-byte entry, whose first word (at next - 0xC) is the handler's id,
// and "out" is a 0x10-byte result (a value at +0, more at +4 and +8, a kind at +0xC).
// That these are the nodes of a script or AI interpreter is a guess from the shape; the
// kinds seen (8, 0x14, 0x15) are not known beyond what the code does with them. The
// handlers here have no direct caller (tools/blocks.py --callers); they are reached
// through that table, it seems. Callers named are all the direct callers.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them; the block with a call is charged
// before it, and the callee passes its own time. Each function builds the original's
// stack frame (since round 12): the back chain, the return address at the caller's
// sp + 4, the registers the original saves in their slots, r1 at the frame and the
// saved registers holding what the original has in them during each call, all put back
// before the return (open_frame/close_frame); a temporary whose address goes to a
// callee is at the original's address in that frame. Each callee gets the argument
// registers the original sets and the others as they stand.
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    SET_WORD_A4_OF_FIELD148_8003B584 = 0x8003B584,  // (p, value) -> r
    GET_WORD4_8006C4CC = 0x8006C4CC,                // (p) -> the word at p + 4
    SET_FIELD30_80093788 = 0x80093788,              // (p, value)
    GET_FIELD30_80093790 = 0x80093790,              // (p) -> the word at p + 0x30
    CHAIN_WORD148_800F0A20 = 0x800F0A20,            // (p) -> a record or 0
    CALL_800F0AA4 = 0x800F0AA4,                     // (p), not native: fills p, it seems
    READ_WORD0_800FF5F8 = 0x800FF5F8,               // (p) -> the word at p
    TABLE8022A248_BYTE4_80106B74 = 0x80106B74,      // (id) -> a byte
    SET_FLOAT805D9214_80111F9C = 0x80111F9C,        // (f1)
    SET_FLOAT805D9218_80111FA4 = 0x80111FA4,        // (f1)
    ENTRY_AFTER_SUBTREE_CACHED_80116DF8 = 0x80116DF8,  // (entry) -> next
    PENDING805D9258_TAKE_8011C920 = 0x8011C920,     // (flag, value, out)
    ENTRY_AFTER_BLOCK_CACHED_801206D4 = 0x801206D4,    // (entry) -> next
    INIT_RECORD554_80131C8C = 0x80131C8C,           // (index, ...)
    TABLE_SEARCH_BYTE65_80133A1C = 0x80133A1C,      // (q, 0) -> an index
    RECORD68_SELECT_ENTRY_80133E68 = 0x80133E68,    // (q, index) -> an entry
    CALL_80134E14 = 0x80134E14,                     // not native
    LOOKUP_80134E78 = 0x80134E78,                   // in this file
    CALL_80135358 = 0x80135358,                     // not native
    CALL_8013567C = 0x8013567C,                     // not native
    DISPATCH_BY_KIND_80136234 = 0x80136234,         // (context, next, out) -> next
    CALL_8013626C = 0x8013626C,                     // not native
    CALL_80136318 = 0x80136318,                     // not native
    CALL_8013666C = 0x8013666C,                     // not native

    FLAG_805D7791 = 0x805D7791,     // .sbss bytes and words, r13-relative
    COUNT_805D9270 = 0x805D9270,
    INDEX_805D927C = 0x805D927C,
    FLAG_805D9290 = 0x805D9290,
    FLAGS_805D9291 = 0x805D9291,
    FLAG_805D9298 = 0x805D9298,
    FLAG_805D92A2 = 0x805D92A2,
    CURRENT_805D92A4 = 0x805D92A4,
    STACK_80506130 = 0x80506130,    // three word tables indexed by the word at 805D927C
    STACK_805061F8 = 0x805061F8,
    STACK_805062C0 = 0x805062C0,
    RECORDS554_80502578 = 0x80502578,  // records of 0x554 bytes
};

// lfs: a single widened to double exactly; a NaN keeps its payload (a signalling one
// stays signalling). As load_single in small_fields_r8f.c, from bits already read.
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

static double load_single(uint32_t addr) { return widen_single(g_read32(addr)); }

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

// slw: the low six bits of the amount count; 32 and up give 0.
static uint32_t slw(uint32_t value, uint32_t amount) {
    amount &= 0x3F;
    return amount >= 32 ? 0 : value << amount;
}

// 80116F0C (context, next, out) -> next: when the id is 0xF and the signed byte at
// 805D7791 is not 0, next = EntryAfterSubtreeCached_80116DF8 (next - 0xC) (r3 and r4
// both that entry). Then the word at out = 0 and the word at out + 0xC = 0x14. Time: 8;
// 11 when the id is not 0xF; else 3, and 11 when the byte is 0; else 3 before the call,
// 1 and 11 after it. Frame: 0x10 bytes, r31 at +0xC holding out (on every path).
void Handler_SkipWhenFlag_80116F0C(void) {
    uint32_t next = G_ARG(1), out = G_ARG(2);
    Frame f;
    g_charge(8);
    open_frame(&f, 0x10, 31, 0xC);
    g_set_gpr(31, out);
    if ((int32_t)g_read32(next - 0xC) == 0xF) {
        g_charge(3);
        if ((int8_t)g_read8(FLAG_805D7791) != 0) {
            g_charge(3);
            g_set_gpr(3, next - 0xC);
            g_set_gpr(4, next - 0xC);
            g_call(ENTRY_AFTER_SUBTREE_CACHED_80116DF8);
            g_charge(1);
            next = g_gpr(3);
        }
    }
    g_charge(11);
    g_write32(out, 0);
    g_write32(out + 0xC, 0x14);
    G_RETURN(next);
    close_frame(&f);
}

// The shape of 8011BCFC and 8011BD60: (a, b, p, d) -> callee (a, b, v, d), v being
// ReadWord0_800FF5F8 (the word at GetWord4_8006C4CC (p) + 0xC). GetWord4 gets r3 = p and
// the other registers as they came. Time: 11 before the first call, 2 before the second,
// 5 before the third, 8 after it. Frame: 0x20 bytes, r29-r31 at +0x14, +0x18, +0x1C
// holding a, b and d during the calls. The third callee calls through a pointer
// (tools/g_call_check.py).
static void call_with_word_of_p(uint32_t callee) {
    uint32_t a = G_ARG(0), b = G_ARG(1), p = G_ARG(2), d = G_ARG(3);
    Frame f;
    g_charge(11);
    open_frame(&f, 0x20, 29, 0x14);
    g_set_gpr(31, d);
    g_set_gpr(30, b);
    g_set_gpr(29, a);
    g_set_gpr(3, p);
    g_call(GET_WORD4_8006C4CC);
    g_charge(2);
    g_set_gpr(3, g_read32(g_gpr(3) + 0xC));
    g_call(READ_WORD0_800FF5F8);
    g_charge(5);
    g_set_gpr(5, g_gpr(3));
    g_set_gpr(3, a);
    g_set_gpr(4, b);
    g_set_gpr(6, d);
    g_call(callee);
    close_frame(&f);
    g_charge(8);
}

// 8011BCFC (a, b, p, d) -> Lookup_80134E78 (a, b, v, d) as it comes, v as above.
// Callers: 8011BE38, 8011BEAC, 8011BFE8.
void LookupWithWordOfP_8011BCFC(void) { call_with_word_of_p(LOOKUP_80134E78); }

// 8011BD60 (a, b, p, d) -> 80135358 (a, b, v, d) as it comes, v as above. Callers:
// 8011C040, 8011C368.
void Call80135358WithWordOfP_8011BD60(void) { call_with_word_of_p(CALL_80135358); }

// 8011BF1C (context, next, out) -> DispatchByKind_80136234 (context, next, out), with the
// registers as they came. Then, when the kind at out + 0xC is 0x15 (three singles at
// out + 0, +4, +8, it seems): id 0xE makes the kind 8; id 0xF copies the single at
// out + 4 to out + 0 and makes the kind 8; id 0x10 does so with the single at out + 8
// (the parts of a vector, X, Y, Z, taken as one float: a guess). The id is read before
// the call. Float registers: f0 = the single copied (both halves, as lfs leaves them)
// for ids 0xF and 0x10, unchanged otherwise. Time: 8 before the call, 4 after; 1 and 7
// when the kind is not 0x15; else 2, then id 0xF: 5 and 7; below 0xF: 1 and 2, then
// for 0xE 3 and 7, else 1, 1 and 7; above: 1 and 2, then for 0x10 1, 5 and 7, else 1
// and 7. r3 is left as the dispatch leaves it. Frame: 0x10 bytes, r31 at +0xC holding
// the id and r30 at +8 holding out during the call. The dispatch calls through a
// pointer (tools/g_call_check.py).
void Handler_VectorPart_8011BF1C(void) {
    uint32_t next = G_ARG(1), out = G_ARG(2);
    Frame f;
    g_charge(8);
    open_frame(&f, 0x10, 30, 8);
    g_set_gpr(30, out);
    int32_t id = (int32_t)g_read32(next - 0xC);
    g_set_gpr(31, (uint32_t)id);
    g_call(DISPATCH_BY_KIND_80136234);
    g_charge(4);
    close_frame(&f);
    if ((int32_t)g_read32(out + 0xC) != 0x15) {
        g_charge(1 + 7);
        return;
    }
    g_charge(2);
    uint32_t from;
    if (id == 0xF) {
        from = out + 4;
    } else if (id < 0xF) {
        g_charge(1 + 2);
        if (id >= 0xE) {
            g_charge(3 + 7);
            g_write32(out + 0xC, 8);
        } else {
            g_charge(1 + 1 + 7);
        }
        return;
    } else {
        g_charge(1 + 2);
        if (id >= 0x11) {
            g_charge(1 + 7);
            return;
        }
        g_charge(1);
        from = out + 8;
    }
    g_charge(5 + 7);
    uint32_t bits = g_read32(from);  // lfs then stfs: a 32-bit copy
    g_write32(out, bits);
    g_write32(out + 0xC, 8);
    g_set_fpr_single(0, widen_single(bits));
}

// 80120760 (context, next) -> r3: with i the word at 805D927C, the word at
// 80506130 + 4 i = next - 0xC (this handler's entry); DispatchByKind_80136234 (context,
// next, t) fills t, a temporary at +8 in the original's 0x20-byte frame (r6 = 80506130 at
// the call, as the original leaves it). Then i is read again: the word at 805061F8 + 4 i
// = t (written, then read back); when it is 0, the result is EntryAfterBlockCached_801206D4
// (the entry; r4 = 805061F8, r5 = i, r6 = 4 i); else the word at 805D927C = i + 1, the
// word at 805062C0 + 4 i = the dispatch's result, which is returned. Three parallel
// stacks indexed by 805D927C, of entries, values and next pointers (a guess: a loop or
// block construct of the interpreter). Time: 12 before the dispatch, 9 after; for t = 0
// 2 before the second call, 1 and 6 after; else 5 and 6. Frame: 0x20 bytes, r31 at
// +0x1C holding the entry during the calls, t at +8. The dispatch calls through a
// pointer (tools/g_call_check.py).
void Handler_PushBlock_80120760(void) {
    uint32_t next = G_ARG(1);
    Frame f;
    uint32_t entry = next - 0xC;
    g_charge(12);
    open_frame(&f, 0x20, 31, 0x1C);
    uint32_t t = f.frame + 8;
    g_set_gpr(31, entry);
    uint32_t i = g_read32(INDEX_805D927C);
    g_write32(STACK_80506130 + (i << 2), entry);
    g_set_gpr(5, t);
    g_set_gpr(6, STACK_80506130);
    g_call(DISPATCH_BY_KIND_80136234);
    g_charge(9);
    uint32_t result = g_gpr(3);
    i = g_read32(INDEX_805D927C);
    uint32_t value = g_read32(t);
    g_write32(STACK_805061F8 + (i << 2), value);
    if (g_read32(STACK_805061F8 + (i << 2)) == 0) {
        g_charge(2);
        g_set_gpr(3, entry);
        g_set_gpr(4, STACK_805061F8);
        g_set_gpr(5, i);
        g_set_gpr(6, i << 2);
        g_call(ENTRY_AFTER_BLOCK_CACHED_801206D4);
        g_charge(1 + 6);
    } else {
        g_charge(5 + 6);
        g_write32(INDEX_805D927C, i + 1);
        g_write32(STACK_805062C0 + (i << 2), result);
    }
    close_frame(&f);
}

// 80129884 (context, next) -> r3: three arguments a, s, on are taken in turn with
// DispatchByKind_80136234 (context, next, t), each call's result being the next "next";
// t is a temporary at +8 in the original's 0x30-byte frame. For id 0x156, for each record
// r of the list that starts at the word at a + 8 and goes on through the word at r + 0x14,
// bit s of the word at r + 0x30 is set (on not 0) or cleared (on 0), through
// GetField30_80093790 and SetField30_80093788; then, for ids 0x155 and 0x156, the same
// bit of a's own word at +0x30. A bit number of 32 to 63 makes the mask 0. The third
// dispatch's result is returned. Time: 18 before the first call, 5 before each of the
// other two, 4 after the third; id above 0x156: 1 and 17; below 0x155: 1, 2, 1 and 17;
// 0x156: 4, then for each record 2 for the test, 2 before GetField30, 3 after it and 1
// more for on not 0, 2 before SetField30 and 1 after it; 2 for the last test; then (and
// for 0x155 after 1 and 2) 2 before GetField30, 5 after it and 1 more for on not 0, 2
// before SetField30 and 17 after it. Frame: 0x30 bytes, r26-r31 at +0x18 up (stmw),
// t at +8; during the calls r26 holds context and then on, r27 s, r28 the id and then
// the record of the list, r29 a, r30 the result, r31 the mask in the list's loop, as
// the original has them. The dispatch calls through a pointer (tools/g_call_check.py).
void Handler_SetBitOfList30_80129884(void) {
    uint32_t context = G_ARG(0), next = G_ARG(1);
    Frame f;
    g_charge(18);
    open_frame(&f, 0x30, 26, 0x18);
    uint32_t t = f.frame + 8;
    g_set_gpr(26, context);
    int32_t id = (int32_t)g_read32(next - 0xC);
    g_set_gpr(28, (uint32_t)id);
    g_set_gpr(5, t);
    g_call(DISPATCH_BY_KIND_80136234);
    g_charge(5);
    uint32_t a = g_read32(t);
    g_set_gpr(29, a);
    g_set_gpr(4, g_gpr(3));
    g_set_gpr(3, context);
    g_set_gpr(5, t);
    g_call(DISPATCH_BY_KIND_80136234);
    g_charge(5);
    uint32_t s = g_read32(t);
    g_set_gpr(27, s);
    g_set_gpr(4, g_gpr(3));
    g_set_gpr(3, context);
    g_set_gpr(5, t);
    g_call(DISPATCH_BY_KIND_80136234);
    g_charge(4);
    uint32_t on = g_read32(t);
    uint32_t result = g_gpr(3);
    g_set_gpr(26, on);
    g_set_gpr(30, result);
    int own = 0;
    if (id == 0x156) {
        g_charge(4);
        uint32_t r = g_read32(a + 8);
        uint32_t mask = slw(1, s);
        g_set_gpr(28, r);
        g_set_gpr(31, mask);
        for (;;) {
            g_charge(2);
            if (r == 0)
                break;
            g_charge(2);
            g_set_gpr(3, r);
            g_call_from(GET_FIELD30_80093790, 0x80129900);
            g_charge(3);
            uint32_t v = g_gpr(3);
            uint32_t w = v & ~mask;
            if (on != 0) {
                g_charge(1);
                w = v | mask;
            }
            g_charge(2);
            g_set_gpr(4, w);
            g_set_gpr(3, r);
            g_call_from(SET_FIELD30_80093788, 0x80129918);
            g_charge(1);
            r = g_read32(r + 0x14);
            g_set_gpr(28, r);
        }
        own = 1;
    } else if (id > 0x156) {
        g_charge(1);
    } else {
        g_charge(1 + 2);
        if (id >= 0x155)
            own = 1;
        else
            g_charge(1);
    }
    if (own) {
        g_charge(2);
        g_set_gpr(3, a);
        g_call_from(GET_FIELD30_80093790, 0x8012992C);
        g_charge(5);
        uint32_t v = g_gpr(3);
        uint32_t mask = slw(1, s);
        uint32_t w = v & ~mask;
        if (on != 0) {
            g_charge(1);
            w = v | mask;
        }
        g_charge(2);
        g_set_gpr(4, w);
        g_set_gpr(3, a);
        g_call_from(SET_FIELD30_80093788, 0x8012994C);
    }
    g_charge(17);
    G_RETURN(result);
    close_frame(&f);
}

// 80129DD8 (context, next) -> next: with id the word at next - 0xC,
// Pending805D9258_Take_8011C920 (Table8022A248_Byte4_80106B74 (id), context, t) fills
// t, a temporary at +8 in the original's 0x20-byte frame (or, when it writes nothing,
// leaves what that stack word held). Then for id 0x105: the word at r + 4 = 0 for r =
// ChainWord148_800F0A20 (t) when not 0; for id 0x104: when the word at
// GetWord4_8006C4CC (t) + 4 is not 0, SetWordA4OfField148_8003B584 (t, 0) (t read again).
// Other ids do nothing more. Time: 11 before the first call, 3 before the second, 2
// after it; id above 0x105: 1 and 9; 0x105: 2 before the call, 2 after, 2 when r is not
// 0, 9; below 0x105: 1 and 2, then 1 and 9 below 0x104; 0x104: 2 before the call, 3
// after; 9 for a word 0; else 3 before the last call, 1 and 9 after. Frame: 0x20
// bytes, r29-r31 at +0x14, +0x18, +0x1C holding context, next and the id during the
// calls, t at +8.
void Handler_ClearByIdChain_80129DD8(void) {
    uint32_t context = G_ARG(0), next = G_ARG(1);
    Frame f;
    g_charge(11);
    open_frame(&f, 0x20, 29, 0x14);
    uint32_t t = f.frame + 8;
    g_set_gpr(30, next);
    g_set_gpr(29, context);
    int32_t id = (int32_t)g_read32(next - 0xC);
    g_set_gpr(31, (uint32_t)id);
    g_set_gpr(3, (uint32_t)id);
    g_call(TABLE8022A248_BYTE4_80106B74);
    g_charge(3);
    g_set_gpr(4, context);
    g_set_gpr(5, t);
    g_call(PENDING805D9258_TAKE_8011C920);
    g_charge(2);
    if (id == 0x105) {
        g_charge(2);
        g_set_gpr(3, g_read32(t));
        g_call(CHAIN_WORD148_800F0A20);
        g_charge(2);
        uint32_t r = g_gpr(3);
        if (r != 0) {
            g_charge(2);
            g_write32(r + 4, 0);
        }
    } else if (id > 0x105) {
        g_charge(1);
    } else {
        g_charge(1 + 2);
        if (id >= 0x104) {
            g_charge(2);
            g_set_gpr(3, g_read32(t));
            g_call(GET_WORD4_8006C4CC);
            g_charge(3);
            if (g_read32(g_gpr(3) + 4) != 0) {
                g_charge(3);
                g_set_gpr(3, g_read32(t));
                g_set_gpr(4, 0);
                g_call(SET_WORD_A4_OF_FIELD148_8003B584);
                g_charge(1);
            }
        } else {
            g_charge(1);
        }
    }
    g_charge(9);
    G_RETURN(next);
    close_frame(&f);
}

// 8012E964 (context, next) -> r3: two float arguments are taken in turn with
// DispatchByKind_80136234 (context, next, t), t a temporary at +8 in the original's
// 0x20-byte frame; the first goes to SetFloat805D9214_80111F9C and the second to
// SetFloat805D9218_80111FA4 (f1 = the single at t, as lfs leaves it; r3 = that
// dispatch's result). The second dispatch's result is returned. Float registers: f1 =
// the second single (both halves), as the callee leaves it. Time: 8 before the first
// call, 3 before the second, 4 before the third, 3 before the fourth, 8 after it.
void Handler_SetTwoFloats_8012E964(void) {
    uint32_t context = G_ARG(0);
    Frame f;
    g_charge(8);
    open_frame(&f, 0x20, 30, 0x18);
    uint32_t t = f.frame + 8;
    g_set_gpr(30, context);
    g_set_gpr(5, t);
    g_call(DISPATCH_BY_KIND_80136234);
    g_charge(3);
    uint32_t result = g_gpr(3);
    g_set_fpr_single(1, load_single(t));
    g_set_gpr(31, result);
    g_call(SET_FLOAT805D9214_80111F9C);
    g_charge(4);
    g_set_gpr(3, context);
    g_set_gpr(4, result);
    g_set_gpr(5, t);
    g_call(DISPATCH_BY_KIND_80136234);
    g_charge(3);
    result = g_gpr(3);
    g_set_fpr_single(1, load_single(t));
    g_set_gpr(31, result);
    g_call(SET_FLOAT805D9218_80111FA4);
    g_charge(8);
    G_RETURN(result);
    close_frame(&f);
}

// 80131CF0 (a, b) -> index or -1: when the count at 805D9270 is below 10 (unsigned), the
// index is the count and the count goes up by one, and InitRecord554_80131C8C (index, a)
// is called (r5 = b, r6 = index, r7 = a, as the original leaves them); else the index
// is -1 and nothing is called. Callers: 80051FDC, 80132200. Time: 9; 3 when below 10,
// else 1; 3; 3 before the call when the index is not negative; 7. Frame: 0x10 bytes,
// r31 at +0xC holding the index during the call (on every path).
void TakeRecord554_80131CF0(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1);
    Frame f;
    g_charge(9);
    open_frame(&f, 0x10, 31, 0xC);
    uint32_t index = g_read32(COUNT_805D9270);
    if (index < 10) {
        g_charge(3);
        g_write32(COUNT_805D9270, index + 1);
    } else {
        g_charge(1);
        index = 0xFFFFFFFFu;
    }
    g_charge(3);
    g_set_gpr(31, index);
    if ((int32_t)index >= 0) {
        g_charge(3);
        g_set_gpr(3, index);
        g_set_gpr(4, a);
        g_set_gpr(5, b);
        g_set_gpr(6, index);
        g_set_gpr(7, a);
        g_call(INIT_RECORD554_80131C8C);
    }
    g_charge(7);
    G_RETURN(index);
    close_frame(&f);
}

// 80132398 (context, next) -> r3: an index k and a single x are taken in turn with
// DispatchByKind_80136234 (context, next, t), t a temporary at +8 in the original's
// 0x30-byte frame; x * x (single precision) goes to the single at +0x51C of record k of
// the 0x554-byte records at 80502578 for id 0x345, and to +0x520 for any other id. The
// second dispatch's result is returned. Float registers: f0 = x * x (both halves), the
// others unchanged. Time: 10 before the first call, 5 before the second, 3 after it; 9
// and 8 for id 0x345, else 8 and 8.
void Handler_SetSquare554_80132398(void) {
    uint32_t context = G_ARG(0), next = G_ARG(1);
    Frame f;
    g_charge(10);
    open_frame(&f, 0x30, 29, 0x24);
    uint32_t t = f.frame + 8;
    g_set_gpr(29, context);
    int32_t id = (int32_t)g_read32(next - 0xC);
    g_set_gpr(31, (uint32_t)id);
    g_set_gpr(5, t);
    g_call(DISPATCH_BY_KIND_80136234);
    g_charge(5);
    uint32_t k = g_read32(t);
    g_set_gpr(30, k);
    g_set_gpr(4, g_gpr(3));
    g_set_gpr(3, context);
    g_set_gpr(5, t);
    g_call(DISPATCH_BY_KIND_80136234);
    g_charge(3);
    double x = load_single(t);
    float square = g_single(x * x);
    uint32_t record = RECORDS554_80502578 + k * 0x554;
    uint32_t bits;
    memcpy(&bits, &square, sizeof bits);
    if (id == 0x345) {
        g_charge(9);
        g_write32(record + 0x51C, bits);
    } else {
        g_charge(8);
        g_write32(record + 0x520, bits);
    }
    g_charge(8);
    g_set_fpr_single(0, square);
    close_frame(&f);
}

// The shape of 80133F20 and 80133F78: (p) -> r3. q = ReadWord0_800FF5F8 (the word at
// GetWord4_8006C4CC (p) + 0xC); the byte at q + 0x14 = flag; when the word w at q + at is
// not 0, the result is 8013666C (p, w) as it comes, else 0. Time: 6 before the first
// call, 2 before the second, 5 after it; then 2 before the last call and 1 after it, or
// 1; 6. Frame: 0x10 bytes, r31 at +0xC holding p during the calls. 8013666C calls
// through a pointer (tools/g_call_check.py).
static void flag14_and_call(uint8_t flag, uint32_t at) {
    uint32_t p = G_ARG(0);
    Frame f;
    g_charge(6);
    open_frame(&f, 0x10, 31, 0xC);
    g_set_gpr(31, p);
    g_call(GET_WORD4_8006C4CC);
    g_charge(2);
    g_set_gpr(3, g_read32(g_gpr(3) + 0xC));
    g_call(READ_WORD0_800FF5F8);
    g_charge(5);
    uint32_t q = g_gpr(3);
    g_write8(q + 0x14, flag);
    uint32_t w = g_read32(q + at);
    if (w != 0) {
        g_charge(2);
        g_set_gpr(3, p);
        g_set_gpr(4, w);
        g_call(CALL_8013666C);
        g_charge(1);
    } else {
        g_charge(1);
        G_RETURN(0);
    }
    close_frame(&f);
    g_charge(6);
}

// 80133F20 (p) -> r3: the byte at q + 0x14 = 1, then 8013666C (p, the word at q + 4) or 0,
// q as above. Caller: 8003B128.
// What 8013666C runs through its pointers is, at times, code that waits with interrupts
// on for something only an interrupt handler does (three instructions at 80026F58, after
// ARQPostRequest, until a byte is cleared). Until interrupts were taken inside the
// calls a native function makes, the game stood still there, and this function and the
// next were kept unlisted (2026-12-20 to 2026-12-22).
void Flag14OnCall4_80133F20(void) { flag14_and_call(1, 4); }

// 80133F78 (p) -> r3: the byte at q + 0x14 = 0, then 8013666C (p, the word at q + 8) or 0,
// q as above. Caller: 8003B0FC.
void Flag14OffCall8_80133F78(void) { flag14_and_call(0, 8); }

// 80134E78 (i, b, p, d) -> 80134E14 (r3, b, r5, d) as it comes (r7 = base): with c the
// word at p + 0xC and base the word at c + 8, e is the word at (the word at (the word at
// c)) + 4; r3 = base + the word at e + 16 (i & 0xFF) and r5 = the word after it. A
// table of 16-byte entries indexed by the low byte of i, of offsets into base (a guess).
// Callers: 8010B4D8, 80110E70, 80110EEC, 8011BD40, 8011D1B0, 80122D7C, 80122DD8,
// 80122F44, 8012C900, 8012FAD8, 8012FD9C, 80132D14, 80132D3C, 80133264, 80133298,
// 801358F4. Time: 14 before the call, 5 after. Frame: 0x10 bytes, no saved register.
// 80134E14 calls through a pointer (tools/g_call_check.py).
void Lookup_80134E78(void) {
    uint32_t i = G_ARG(0), p = G_ARG(2);
    Frame f;
    g_charge(14);
    open_frame(&f, 0x10, 32, 0);
    uint32_t off = (i << 4) & 0xFF0;
    uint32_t c = g_read32(p + 0xC);
    uint32_t first = g_read32(c);
    uint32_t base = g_read32(c + 8);
    uint32_t e = g_read32(g_read32(first) + 4);
    uint32_t word = g_read32(e + off);
    uint32_t after = g_read32(e + off + 4);
    g_set_gpr(3, base + word);
    g_set_gpr(5, after);
    g_set_gpr(7, base);
    g_call(CALL_80134E14);
    close_frame(&f);
    g_charge(5);
}

// The shape of 801350B4, 80135144 and 8013521C: (dst, b, src) -> 1: 800F0AA4 (src), with
// the other registers as they came, then the word at src (read after the call) goes to
// dst, as a byte or as a word. Time: 9 before the call, 10 after. Frame: 0x10 bytes,
// r31 at +0xC holding src and r30 at +8 holding dst during the call.
static void call_then_store(int as_word) {
    uint32_t dst = G_ARG(0), src = G_ARG(2);
    Frame f;
    g_charge(9);
    open_frame(&f, 0x10, 30, 8);
    g_set_gpr(31, src);
    g_set_gpr(30, dst);
    g_set_gpr(3, src);
    g_call(CALL_800F0AA4);
    g_charge(10);
    uint32_t value = g_read32(src);
    if (as_word)
        g_write32(dst, value);
    else
        g_write8(dst, (uint8_t)value);
    G_RETURN(1);
    close_frame(&f);
}

// 801350B4 (dst, b, src) -> 1: 800F0AA4 (src), then the byte at dst = the low byte of the
// word at src.
void CallThenStoreByte_801350B4(void) { call_then_store(0); }

// 80135144 (dst, b, src) -> 1: the same code as 801350B4.
void CallThenStoreByte_80135144(void) { call_then_store(0); }

// 8013521C (dst, b, src) -> 1: 800F0AA4 (src), then the word at dst = the word at src.
void CallThenStoreWord_8013521C(void) { call_then_store(1); }

// 80135810 (a, q, c) -> 8013567C (a, q, c, the word at q) as it comes. Time: 5 before
// the call, 5 after. Frame: 0x10 bytes, no saved register. 8013567C calls through a
// pointer (tools/g_call_check.py).
// Like 80133F20 above, it was kept unlisted until interrupts were taken inside calls.
void CallWithWord0_80135810(void) {
    Frame f;
    g_charge(5);
    open_frame(&f, 0x10, 32, 0);
    g_set_gpr(6, g_read32(G_ARG(1)));
    g_call(CALL_8013567C);
    close_frame(&f);
    g_charge(5);
}

// 801358B0 (a, q, d) -> q + 0xC: with i the low byte of the word at q (read first),
// Lookup_80134E78 (i, 0, v, d), v being ReadWord0_800FF5F8 (the word at
// GetWord4_8006C4CC (a) + 0xC); GetWord4 gets the registers as they came. Time: 11
// before the first call, 2 before the second, 5 before the third, 9 after it. Frame:
// 0x20 bytes, r29-r31 at +0x14, +0x18, +0x1C holding q, d and i during the calls.
// Lookup_80134E78 calls through a pointer (tools/g_call_check.py).
void LookupByteOfQ_801358B0(void) {
    uint32_t q = G_ARG(1), d = G_ARG(2);
    Frame f;
    g_charge(11);
    open_frame(&f, 0x20, 29, 0x14);
    g_set_gpr(30, d);
    g_set_gpr(29, q);
    uint32_t i = g_read32(q) & 0xFF;
    g_set_gpr(31, i);
    g_call(GET_WORD4_8006C4CC);
    g_charge(2);
    g_set_gpr(3, g_read32(g_gpr(3) + 0xC));
    g_call(READ_WORD0_800FF5F8);
    g_charge(5);
    g_set_gpr(5, g_gpr(3));
    g_set_gpr(3, i);
    g_set_gpr(6, d);
    g_set_gpr(4, 0);
    g_call(LOOKUP_80134E78);
    g_charge(9);
    G_RETURN(q + 0xC);
    close_frame(&f);
}

// 80136284 (p, b, c) -> r: r starts as the low byte of the word at p. When bit 0x20 of
// the byte at 805D9291 is set, r is returned as it is. Else, when the byte at 805D9290
// is not 0, it is cleared and r returned. Else, unless bit 4 of r is set and
// 8013626C (b, c) gives a low byte not 0, r = (r & 0x1C) | the byte at 805D9291; then
// the byte at 805D9291 = 0x20 and the byte at 805D9290 = 1. Caller: 8013635C. Time: 10;
// 7 when bit 0x20 is set; else 3, then 2 and 7 for 805D9290 not 0; else 3; for bit 4
// set 3 before the call, 2 after, then 5 and 7 for a byte not 0, or 3, 5 and 7; for bit
// 4 clear 3, 5 and 7. Frame: 0x10 bytes, r31 at +0xC holding r (on every path).
void Flags805D9291_Merge_80136284(void) {
    uint32_t p = G_ARG(0), b = G_ARG(1), c = G_ARG(2);
    Frame f;
    g_charge(10);
    open_frame(&f, 0x10, 31, 0xC);
    uint8_t flags = g_read8(FLAGS_805D9291);
    uint32_t r = g_read32(p) & 0xFF;
    g_set_gpr(31, r);
    if ((flags & 0x20) == 0x20) {
        g_charge(7);
        G_RETURN(r);
        close_frame(&f);
        return;
    }
    g_charge(3);
    if (g_read8(FLAG_805D9290) != 0) {
        g_charge(2 + 7);
        g_write8(FLAG_805D9290, 0);
        G_RETURN(r);
        close_frame(&f);
        return;
    }
    g_charge(3);
    int merge = 1;
    if ((r & 4) == 4) {
        g_charge(3);
        g_set_gpr(3, b);
        g_set_gpr(4, c);
        g_call(CALL_8013626C);
        g_charge(2);
        if ((g_gpr(3) & 0xFF) != 0)
            merge = 0;
    }
    if (merge) {
        g_charge(3);
        r = (r & 0x1C) | g_read8(FLAGS_805D9291);
    }
    g_charge(5 + 7);
    g_write8(FLAGS_805D9291, 0x20);
    g_write8(FLAG_805D9290, 1);
    G_RETURN(r);
    close_frame(&f);
}

// 8013652C (p, q) -> a byte, or 0x10: the word at 805D92A4 = q and the byte at 805D9298
// = 1. With e the word at q + 4: 0x10 when e is 0. Else the byte at 805D92A2 = 0; n =
// TableSearchByte65_80133A1C (q, 0); when its low byte is below the byte at (the word at
// q + 0x10) + 4, e = Record68_SelectEntry_80133E68 (q, n) (r5 = that word). When the word
// at e + 4 is 8, e = the word at (the word at (the word at q + 8) + 0x104). Then r =
// 80136318 (p, e, t), t a temporary at +8 in the original's 0x30-byte frame; the low
// byte of t is returned, and unless bit 8 or bit 2 of t is set the word at q + 4 = r.
// Caller: 801366E8. Time: 14; 2 and 8 for e 0; else 5 before the call, 6 after; 2
// before the second call and 1 after it when below; 3; 3 for a word 8; 4 before the
// last call, 5 after; 1 and 8 when bit 8 is set; else 3, then 1 and 8 when bit 2 is
// set, else 1, 1 and 8. Frame: 0x30 bytes, r29-r31 at +0x24, +0x28, +0x2C holding p,
// q and e during the calls (on every path), t at +8. 80136318 calls through a pointer
// (tools/g_call_check.py).
void SelectAndRun_8013652C(void) {
    uint32_t p = G_ARG(0), q = G_ARG(1);
    Frame f;
    g_charge(14);
    open_frame(&f, 0x30, 29, 0x24);
    uint32_t t = f.frame + 8;
    g_set_gpr(30, q);
    g_set_gpr(29, p);
    g_write32(CURRENT_805D92A4, q);
    g_write8(FLAG_805D9298, 1);
    uint32_t e = g_read32(q + 4);
    g_set_gpr(31, e);
    if (e == 0) {
        g_charge(2 + 8);
        G_RETURN(0x10);
        close_frame(&f);
        return;
    }
    g_charge(5);
    g_write8(FLAG_805D92A2, 0);
    g_set_gpr(3, q);
    g_set_gpr(4, 0);
    g_call(TABLE_SEARCH_BYTE65_80133A1C);
    g_charge(6);
    uint32_t n = g_gpr(3);
    uint32_t table = g_read32(q + 0x10);
    if ((n & 0xFF) < g_read8(table + 4)) {
        g_charge(2);
        g_set_gpr(3, q);
        g_set_gpr(4, n);
        g_set_gpr(5, table);
        g_call(RECORD68_SELECT_ENTRY_80133E68);
        g_charge(1);
        e = g_gpr(3);
        g_set_gpr(31, e);
    }
    g_charge(3);
    if ((int32_t)g_read32(e + 4) == 8) {
        g_charge(3);
        e = g_read32(g_read32(g_read32(q + 8) + 0x104));
        g_set_gpr(31, e);
    }
    g_charge(4);
    g_set_gpr(3, p);
    g_set_gpr(4, e);
    g_set_gpr(5, t);
    g_call(CALL_80136318);
    g_charge(5);
    uint32_t r = g_gpr(3);
    uint32_t word = g_read32(t);
    if ((word & 8) == 8) {
        g_charge(1);
    } else {
        g_charge(3);
        if ((word & 2) == 2) {
            g_charge(1);
        } else {
            g_charge(1 + 1);
            g_write32(q + 4, r);
        }
    }
    g_charge(8);
    G_RETURN(word & 0xFF);
    close_frame(&f);
}
