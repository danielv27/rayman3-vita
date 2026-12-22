// Wrappers of 80186xxx-80193xxx around helpers that are already native: calls of empty
// functions that return their argument, a find in an ordered tree, a lower bound, and
// one-word accessors of 80192xxx. Like word_wrappers_r5c.c and word_wrappers_r5d.c (with
// which several belong); what the one-word objects are (iterators into a tree or list is
// the likeliest reading) is a guess from the shape, not known.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each wrapper's own
// blocks only, as the generated code charges them; the block with a call is charged
// before it. The callees pass their own time. Callers listed are every direct `bl` site
// in the binary. Each function builds the original's stack frame around its calls
// (since round 12; docs/NATIVE.md, "The stack frame"): the back chain, the return
// address at sp + 4, the saved registers in their slots and holding during the calls
// what the original has in them, temporaries at the original's address, r1 at the
// frame; r1 and the registers are put back before returning.
#include "guest/guest.h"
#include "native.h"

enum {
    NOTHING_80186180 = 0x80186180,
    CHAIN_STEP_801875AC = 0x801875AC,                // (p): moves the node at *p along
    WORDS_EQUAL_80187678 = 0x80187678,               // (a, b) -> *a == *b
    NOTHING_8018776C = 0x8018776C,
    SIGNED_WORD_LESS_801879BC = 0x801879BC,          // (unused, a, b) -> *a < *b
    COPY_VIA_STORE_80188AC4 = 0x80188AC4,            // (p, src) -> p, *p = *src
    READ_WORD_80188B90 = 0x80188B90,                 // (p) -> *p
    COPY_WORD_VIA_HELPERS_80188C20 = 0x80188C20,     // (p, q) -> p, *p = *q
    ADDRESS_PLUS_10_8018A36C = 0x8018A36C,           // (p) -> p + 0x10
    STORE_LOWER_BOUND_8018A398 = 0x8018A398,         // (p, obj, key) -> p, *p = node
    DECREMENT_FIELD38_8018ADC0 = 0x8018ADC0,         // (p): the word at p + 0x38 - 1
    READ_WORD_8018D2D8 = 0x8018D2D8,                 // (p) -> *p
    ADDRESS_PLUS_10_8018D9E4 = 0x8018D9E4,           // (p) -> p + 0x10
    READ_WORD_PLUS_4_8018DAD8 = 0x8018DAD8,          // (p) -> *p + 4
    DLIST_INSERT_AFTER_80190540 = 0x80190540,        // (node, after)
    RETURN_SECOND_ARG_80192668 = 0x80192668,         // (unused, value) -> value
    COPY_WORD_RETURN_P_80192738 = 0x80192738,        // (p, src) -> p, *p = *src
    STORE_WORD_RETURN_P_801929C4 = 0x801929C4,       // (p, value) -> p, *p = value
    READ_WORD_80192C7C = 0x80192C7C,                 // (p) -> *p

    LIST_HEAD_805D6D50 = 0x805D6D50,  // a list node in .data (what list is not known)
    TREE_END_80238FC8 = 0x80238FC8,   // the tree's end node (as ChainStep_801875AC)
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

// (p) -> p after callee (p). Time: 6 before the call, 7 after. Frame 0x10: r31 saved at
// +0xC, r31 = p during the call.
static void call_return_self(uint32_t callee) {
    uint32_t p = G_ARG(0);
    Frame f;
    g_charge(6);
    open_frame(&f, 0x10, 31, 0xC);
    g_set_gpr(31, p);
    g_call(callee);
    close_frame(&f);
    g_charge(7);
    G_RETURN(p);
}

// 80186150: through Nothing_80186180. Caller: 80185DA4.
void NothingReturnSelf_80186150(void) { call_return_self(NOTHING_80186180); }
// 80187520: through Nothing_8018776C. Callers: 801864F8, 80186648, 80190DC0.
void NothingReturnSelf_80187520(void) { call_return_self(NOTHING_8018776C); }
// 8018A484: through Nothing_8018776C. Callers: 801881D0, 801883D8, 80188598, 8018F4FC,
// 8019008C, 801937DC.
void NothingReturnSelf_8018A484(void) { call_return_self(NOTHING_8018776C); }
// 8018C3B4: through Nothing_8018776C. Callers: 8018B944, 8018BAD0, 8018BBF4.
void NothingReturnSelf_8018C3B4(void) { call_return_self(NOTHING_8018776C); }
// 8018D8E4: through Nothing_8018776C. Callers: 8018CD64, 8018CE1C, 8018CED4, 8018D028,
// 8018D0C0.
void NothingReturnSelf_8018D8E4(void) { call_return_self(NOTHING_8018776C); }
// 80193264: through ChainStep_801875AC, which moves the node held at p along. Caller:
// 8019323C.
void ChainStepReturnSelf_80193264(void) { call_return_self(CHAIN_STEP_801875AC); }

// 80188EBC (p): DecrementField38_8018ADC0 (p + 0xC, with r5 = 1), so the word at
// p + 0x44 minus 1. Leaves p + 0xC in r3, as the original does (declared INT so that the
// test compares it); its callers (80188E64, 801890DC, 801891F4) set or do not read r3. r5 = 1 is set as in the original (the callee does not read
// it). Time: 6 before the call, 5 after. Frame 0x10: back chain and return address.
void DecrementVia8018ADC0_80188EBC(void) {
    uint32_t p = G_ARG(0);
    Frame f;
    g_charge(6);
    open_frame(&f, 0x10, 32, 0);
    g_set_gpr(5, 1);
    g_set_gpr(3, p + 0xC);
    g_call(DECREMENT_FIELD38_8018ADC0);
    close_frame(&f);
    g_charge(5);
}

// 8018A29C (out, obj, key) -> out: a find in the ordered tree at obj; key points to the
// key (a signed word). It takes it = lower bound of key (StoreLowerBound_8018A398) and
// end (the word at obj, through CopyWordViaHelpers_80188C20); if it equals end, or the
// key is less than the word at it's node + 0x10 (SignedWordLess_801879BC (obj + 0xD,
// key, node + 0x10)), the result
// is end (fetched again from obj), otherwise it. The result is copied to out
// (CopyViaStoreWordReturnSelf_80188AC4), whose result, out, is returned as it comes.
// The temporaries are in the original's 0x30-byte frame: the lower bound at +0x10, its
// copy at +0x14, end at +0xC, the second end at +8. Calls pass r4/r5 as the original
// leaves them (r5 still holding key for the first, as the previous callee leaves it
// for the end fetches). Caller: 8018AB54.
// Time: 12 + 3 + 4 + 3 + 2 before the branch; then when it equals end 1 + 2 + 3, 2, 2
// and 9 (43 in all); when key is less 2, 1, 4, 2, 1, then 2 + 3, 2, 2 and 9 (52); when
// it is found 2, 1, 4, 2, then 2 + 1, 2 and 9 (47).
// Frame 0x30: r28-r31 saved at +0x20 to +0x2C; r28 = out, r29 = obj, r30 = key during
// the calls, r31 as it came for the first two, then 0, and 1 from where the original
// sets it (equal to end, or key less) on; 80188C20 and 80188AC4 are each called from two
// sites, named.
void TreeFind_8018A29C(void) {
    uint32_t out = G_ARG(0), obj = G_ARG(1), key = G_ARG(2);
    Frame f;
    open_frame(&f, 0x30, 28, 0x20);
    uint32_t frame = f.frame;
    g_set_gpr(30, key);
    g_set_gpr(29, obj);
    g_set_gpr(28, out);
    g_charge(12);
    g_set_gpr(3, frame + 0x10);
    g_call(STORE_LOWER_BOUND_8018A398);
    g_charge(3);
    g_set_gpr(3, frame + 0x14);
    g_set_gpr(4, frame + 0x10);
    g_call_from(COPY_VIA_STORE_80188AC4, 0x8018A2D4);
    g_charge(4);
    g_set_gpr(4, obj);
    g_set_gpr(3, frame + 0xC);
    g_set_gpr(31, 0);
    g_call_from(COPY_WORD_VIA_HELPERS_80188C20, 0x8018A2E4);
    g_charge(3);
    g_set_gpr(3, frame + 0x14);
    g_set_gpr(4, frame + 0xC);
    g_call(WORDS_EQUAL_80187678);
    g_charge(2);
    bool use_end;
    if ((g_gpr(3) & 0xFF) != 0) {
        g_charge(1);
        use_end = true;
        g_set_gpr(31, 1);
    } else {
        g_charge(2);
        g_set_gpr(3, frame + 0x14);
        g_call(READ_WORD_80188B90);
        g_charge(1);
        g_call(ADDRESS_PLUS_10_8018A36C);
        g_charge(4);
        g_set_gpr(5, g_gpr(3));
        g_set_gpr(4, key);
        g_set_gpr(3, obj + 0xD);
        g_call(SIGNED_WORD_LESS_801879BC);
        g_charge(2);
        use_end = (g_gpr(3) & 0xFF) != 0;
        if (use_end) {
            g_charge(1);
            g_set_gpr(31, 1);
        }
    }
    g_charge(2);
    uint32_t source;
    if (use_end) {
        g_charge(3);
        g_set_gpr(4, obj);
        g_set_gpr(3, frame + 8);
        g_call_from(COPY_WORD_VIA_HELPERS_80188C20, 0x8018A334);
        g_charge(2);
        source = frame + 8;
    } else {
        g_charge(1);
        source = frame + 0x14;
    }
    g_charge(2);
    g_set_gpr(4, source);
    g_set_gpr(3, out);
    g_call_from(COPY_VIA_STORE_80188AC4, 0x8018A348);
    close_frame(&f);
    g_charge(9);
}

// 8018DA50 (obj, key) -> node: a lower bound in the ordered tree at obj whose end node
// is 80238FC8; key points to the key (a signed word). result = the word at obj
// (ReadWord_8018D2D8 (obj)); n = the word at the address ReadWordPlus4_8018DAD8 (obj)
// returns (the root). While n is not the end node:
// if the word at n + 0x10 is less than the key (SignedWordLess_801879BC (obj + 0xD,
// AddressPlus10Via8018E024_8018D9E4 (n), key)), n = the word at n + 8; otherwise
// result = n and n = the word at n. Returns result. The first call has r4 = key and r5
// as the caller left it; later calls have r4 and r5 as the previous callee leaves them
// where the original does not set them. Caller: 8018DA2C.
// Time: 17 before the first call (the saving of five registers counts 11), 3 before the
// second, 4; per node 2 (the test), 2, 4, 2 and 2 on either branch; at the end 2 (the
// test) and 17.
// Frame 0x20: r27-r31 saved at +0xC to +0x1C (stmw); during the calls r27 = obj,
// r28 = key, then r30 = n from the second call on, r29 = result and r31 = 80238FC8 in
// the loop.
void TreeLowerBound_8018DA50(void) {
    uint32_t obj = G_ARG(0), key = G_ARG(1);
    Frame f;
    open_frame(&f, 0x20, 27, 0xC);
    g_set_gpr(27, obj);
    g_set_gpr(28, key);
    g_charge(17);
    g_call(READ_WORD_PLUS_4_8018DAD8);
    uint32_t n = g_read32(g_gpr(3));
    g_set_gpr(30, n);
    g_charge(3);
    g_set_gpr(3, obj);
    g_call(READ_WORD_8018D2D8);
    uint32_t result = g_gpr(3);
    g_set_gpr(29, result);
    g_set_gpr(31, TREE_END_80238FC8);
    g_charge(4);
    for (;;) {
        g_charge(2);
        if (n == TREE_END_80238FC8)
            break;
        g_charge(2);
        g_set_gpr(3, n);
        g_call(ADDRESS_PLUS_10_8018D9E4);
        g_charge(4);
        g_set_gpr(4, g_gpr(3));
        g_set_gpr(5, key);
        g_set_gpr(3, obj + 0xD);
        g_call(SIGNED_WORD_LESS_801879BC);
        g_charge(2);
        g_charge(2);
        if ((g_gpr(3) & 0xFF) != 0) {
            n = g_read32(n + 8);
        } else {
            result = n;
            n = g_read32(n);
        }
        g_set_gpr(29, result);
        g_set_gpr(30, n);
    }
    close_frame(&f);
    g_charge(17);
    G_RETURN(result);
}

// 801905E4 (node): DList_InsertAfter_80190540 (node, 805D6D50), putting node into the
// list after the node at 805D6D50; r3 is returned as the callee leaves it (the original
// callee leaves node). Callers: 801904E0 (whose own result is this one's, called
// through a pointer), 80190648. Time: 6 before the call, 5 after. Frame 0x10: back
// chain and return address.
void InsertAfter805D6D50_801905E4(void) {
    Frame f;
    g_charge(6);
    open_frame(&f, 0x10, 32, 0);
    g_set_gpr(4, LIST_HEAD_805D6D50);
    g_call(DLIST_INSERT_AFTER_80190540);
    close_frame(&f);
    g_charge(5);
}

// 801926F4 (p, src, flag) -> p: CopyWordReturnP_80192738 (p, src) copies the word at src
// to p, then the byte at flag is stored at p + 4 (a word and a byte: an iterator and
// a flag is a guess). Callers: 80192650, 8019282C, 80192898, 80192900, 80192914.
// Time: 8 before the call, 10 after. Frame 0x10: r31 saved at +0xC and r30 at +8,
// r31 = flag and r30 = p during the call.
void CopyWordAndByte_801926F4(void) {
    uint32_t p = G_ARG(0), flag = G_ARG(2);
    Frame f;
    g_charge(8);
    open_frame(&f, 0x10, 30, 8);
    g_set_gpr(31, flag);
    g_set_gpr(30, p);
    g_call(COPY_WORD_RETURN_P_80192738);
    close_frame(&f);
    g_write8(p + 4, g_read8(flag));
    g_charge(10);
    G_RETURN(p);
}

// (p) -> the word at p (ReadWord_80192C7C) plus `plus`. Time: 4 before the call, 6
// after. Frame 0x10: back chain and return address.
static void read_word_plus(uint32_t plus) {
    Frame f;
    g_charge(4);
    open_frame(&f, 0x10, 32, 0);
    g_call(READ_WORD_80192C7C);
    close_frame(&f);
    g_charge(6);
    G_RETURN(g_gpr(3) + plus);
}
// 80192B54: + 8. Callers: 80192ACC, 80192B04, 80192B18, 80193090, 8019413C.
void ReadWordPlus8_80192B54(void) { read_word_plus(8); }
// 80192C84: + 4. Callers: 8019278C, 80192AC0, 80193038.
void ReadWordPlus4_80192C84(void) { read_word_plus(4); }
// 80192E7C: + 4. Caller: 80192E0C.
void ReadWordPlus4_80192E7C(void) { read_word_plus(4); }

// 80192C50 (p) -> p + 0x10, through ReturnSecondArg_80192668 (frame + 8, p + 0x10),
// whose first argument (a slot in the original's 0x10-byte frame) it does not read.
// Callers: 801927B8, 801928C0, 80192A7C, 80192D4C, 80192E30. Time: 7 before the call,
// 5 after. Frame 0x10: back chain and return address (+8 is only passed on).
void AddressPlus10Via80192668_80192C50(void) {
    uint32_t p = G_ARG(0);
    Frame f;
    open_frame(&f, 0x10, 32, 0);
    uint32_t frame = f.frame;
    g_charge(7);
    g_set_gpr(3, frame + 8);
    g_set_gpr(4, p + 0x10);
    g_call(RETURN_SECOND_ARG_80192668);
    close_frame(&f);
    g_charge(5);
}

// 80192CA8 (p, q) -> p: StoreWordReturnP_801929C4 (p, ReadWord_80192C7C (q)), so the
// word at q is stored at p; the second callee's result, p, is returned as it comes.
// Callers: 80192684, 80192D2C, 80192D7C, 80192EC8, 80192FD4. Time: 7 before the first
// call, 3 before the second, 6 after. Frame 0x10: r31 saved at +0xC, r31 = p during
// the calls.
void CopyWordVia80192C7C_80192CA8(void) {
    uint32_t p = G_ARG(0);
    Frame f;
    g_charge(7);
    open_frame(&f, 0x10, 31, 0xC);
    g_set_gpr(31, p);
    g_set_gpr(3, G_ARG(1));
    g_call(READ_WORD_80192C7C);
    g_charge(3);
    g_set_gpr(4, g_gpr(3));
    g_set_gpr(3, p);
    g_call(STORE_WORD_RETURN_P_801929C4);
    close_frame(&f);
    g_charge(6);
}
