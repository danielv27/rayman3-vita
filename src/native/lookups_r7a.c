// Searches of small arrays for a value, and two readers that call one native function
// first.
//
// Time: the original's blocks, as the generated code charges them, pass by pass; for
// the two that call, the block with the call is charged before it and the callee passes
// its own time. They build the original's stack frames (since round 12; docs/NATIVE.md,
// "The stack frame"): see their comments.
#include "guest/guest.h"
#include "native.h"

enum {
    GET_WORD_BY_KIND_80049EA8 = 0x80049EA8,  // (kind, p) -> a word of p, or 0
    SUM_ENTRY_WORDS_8005F51C = 0x8005F51C,   // () -> sum of the table's second words
    PAIRS_8042CE78 = 0x8042CE78,             // a table of 8-byte entries (.bss)
    WORDS_8042CF08 = 0x8042CF08,             // an array of words (.bss)
    COUNT_805D88B0 = 0x805D88B0,             // its length (small data, r13 - 0x66D0)
};

// The original's stack frame (docs/NATIVE.md, "The stack frame"), as open_frame and
// close_frame in calls_r11k.c.
typedef struct {
    uint32_t sp;        // the caller's r1
    uint32_t frame;     // sp - size
    int first;          // first saved register (r14-r31), 32 when none
    uint32_t saved[18]; // their values on entry
} Frame;

// stwu r1, -size(r1); the return address at sp + 4; registers first..31 saved at
// frame + at, upwards; r1 = the frame.
static void open_frame(Frame *f, uint32_t size, int first, uint32_t at) {
    f->sp = g_gpr(1);
    f->frame = f->sp - size;
    f->first = first;
    g_write32(f->frame, f->sp);
    g_write32(f->sp + 4, g_lr());
    for (int r = first; r < 32; r++) {
        f->saved[r - first] = g_gpr(r);
        g_write32(f->frame + at + 4 * (uint32_t)(r - first), f->saved[r - first]);
    }
    g_set_gpr(1, f->frame);
}

// The saved registers and r1 back as they came.
static void close_frame(const Frame *f) {
    for (int r = f->first; r < 32; r++) g_set_gpr(r, f->saved[r - f->first]);
    g_set_gpr(1, f->sp);
}

// 80040FA0 (count, array, value) -> 1 if one of the first count words of array equals
// value, else 0. The count is compared signed (0 or less: no word is read). The search
// stops after the first match. Callers (all direct): 8012FB28, 8012FB6C, 8012FBB0,
// 8012FC30, 8012FDEC, 8012FE30, 8012FE74, 8012FEF4. Time: 3; per word looked at 2 + 2
// for the tests, 3 + 2 for the body, 1 more on the match; when the search ends, 2 for
// the found test (and 2 more for the count test when nothing was found), then 2.
void ArrayContainsWord_80040FA0(void) {
    int32_t count = (int32_t)G_ARG(0);
    uint32_t array = G_ARG(1), value = G_ARG(2);
    uint32_t found = 0;
    int32_t i = 0;
    g_charge(3);
    for (;;) {
        g_charge(2);
        if (found != 0)
            break;
        g_charge(2);
        if (!(i < count))
            break;
        g_charge(3);
        if (g_read32(array) == value) {
            g_charge(1);
            found = 1;
        }
        g_charge(2);
        array += 4;
        i++;
    }
    g_charge(2);
    G_RETURN(found);
}

// 80049E60 (kind, q) -> GetWordByKind_80049EA8 (kind, p) as it comes, where p is the word
// at (the word at q + 4) + 0x14; 0 when q is null or p is null (no call then). Callers
// (all direct, all in 80044934): 800449A0, 800449FC, 80044A58, 80044AB4. Time: 11 before
// the call and 6 after it; 14 for a null q, 16 for a null p.
// Frame 0x10 on every path: back chain and return address.
void WordByKindOfField14_80049E60(void) {
    uint32_t q = G_ARG(1);
    uint32_t p;
    Frame f;
    open_frame(&f, 0x10, 32, 0);
    g_charge(5);
    if (q != 0) {
        g_charge(3);
        p = g_read32(g_read32(q + 4) + 0x14);
    } else {
        g_charge(1);
        p = 0;
    }
    g_charge(2);
    if (p != 0) {
        g_charge(1);
        g_set_gpr(4, p);
        g_call(GET_WORD_BY_KIND_80049EA8);
        close_frame(&f);
        g_charge(1);
    } else {
        close_frame(&f);
        g_charge(1);
        g_set_gpr(4, 0);
        G_RETURN(0);
    }
    g_charge(5);
}

// 8005F66C (i) -> after SumEntryWords_8005F51C (called with r3 = i, which it does not
// read), the second word of entry i of the table of 8-byte entries at 8042CE78 when i is
// below 10 (unsigned), else 0. 13 direct callers, the first 8005F6F8. Time: 6 before the
// call; after it 14 for i below 10, 9 otherwise.
// Frame 0x10: r31 saved at +0xC, r31 = i during the call.
void SummedEntryWord_8005F66C(void) {
    uint32_t i = G_ARG(0);
    Frame f;
    g_charge(6);
    open_frame(&f, 0x10, 31, 0xC);
    g_set_gpr(31, i);
    g_call(SUM_ENTRY_WORDS_8005F51C);
    close_frame(&f);
    g_charge(2);
    uint32_t result;
    if (i < 10) {
        g_charge(6);
        result = g_read32(PAIRS_8042CE78 + i * 8 + 4);
    } else {
        g_charge(1);
        result = 0;
    }
    g_charge(6);
    G_RETURN(result);
}

// 8005FF68 (value) -> 1 if one of the first n words at 8042CF08 equals value, where n is
// the word at 805D88B0 (signed; 0 or less: no word is read), else 0. Caller (only):
// 80151DDC. Time: 7; 2 when n is 0 or less; per word looked at 3, then 2 on the match
// or 2 to go on; 2 when no word matched.
void GlobalArrayContains_8005FF68(void) {
    uint32_t value = G_ARG(0);
    int32_t n = (int32_t)g_read32(COUNT_805D88B0);
    g_charge(7);
    if (n <= 0) {
        g_charge(2);
        G_RETURN(0);
        return;
    }
    uint32_t addr = WORDS_8042CF08;
    for (uint32_t left = (uint32_t)n; left != 0; left--) {
        g_charge(3);
        if (g_read32(addr) == value) {
            g_charge(2);
            G_RETURN(1);
            return;
        }
        g_charge(2);
        addr += 4;
    }
    g_charge(2);
    G_RETURN(0);
}
