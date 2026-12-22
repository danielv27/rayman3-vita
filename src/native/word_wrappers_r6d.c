// Wrappers of 80193294-80198CA4 around one-word helpers that are already native
// (ReadWord_*, CopyWordReturnP_*, StoreWordReturnP_80195CA8, ReturnSecondArg_80195900,
// ChainStep_801875AC, Nothing_80199078, SetWord80236FB0_8019BD78, SetHandleNextSerial_80199030).
// They belong with word_wrappers_r5c.c / word_wrappers_r5d.c and with the helpers'
// files. What the one-word objects are (iterators into lists or trees, by the shape of
// their callers) is a guess, not known.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each wrapper's own
// blocks only, as the generated code charges them; the block with a call is charged
// before it, the callee passes its own time. Every function here has one path. Callers
// named are every direct `bl` site in the binary (tools/blocks.py --callers).
//
// Each function builds the original's 0x10-byte stack frame around its calls (since
// round 12; docs/NATIVE.md, "The stack frame"): the back chain, the return address at
// sp + 4, r31 (and r30) saved in their slots and holding during the calls what the
// original has in them, r1 at the frame; r1 and the registers are put back before
// returning.
#include "guest/guest.h"
#include "native.h"

enum {
    READ_WORD_8019292C = 0x8019292C,            // (p) -> the word at p
    COPY_WORD_RETURN_P_80192738 = 0x80192738,   // (p, q) -> p, word copied from q to p
    COPY_WORD_RETURN_P_80195A1C = 0x80195A1C,   // (p, q) -> p, word copied from q to p
    READ_WORD_80195F94 = 0x80195F94,            // (p) -> the word at p
    RETURN_SECOND_ARG_80195900 = 0x80195900,    // (unused, value) -> value
    STORE_WORD_RETURN_P_80195CA8 = 0x80195CA8,  // (p, value) -> p, value stored at p
    CHAIN_STEP_801875AC = 0x801875AC,           // (p): the node held at p stepped along
    READ_WORD_80195C10 = 0x80195C10,            // (p) -> the word at p
    SET_WORD_80236FB0_8019BD78 = 0x8019BD78,    // (p): 80236FB0 stored at p
    NOTHING_80199078 = 0x80199078,              // returns at once
    SET_HANDLE_NEXT_SERIAL_80199030 = 0x80199030,  // (p): a new serial number at p + 4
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

// (p) -> callee (p) + add, the callee's result plus a constant. Time: 4 before the
// call, 6 after. Frame 0x10: back chain and return address.
static void read_plus(uint32_t callee, uint32_t add) {
    Frame f;
    g_charge(4);
    open_frame(&f, 0x10, 32, 0);
    g_call(callee);
    close_frame(&f);
    g_charge(6);
    G_RETURN(g_gpr(3) + add);
}

// 80193294 (p) -> the word at p (ReadWord_8019292C) + 0x10. Callers: 80192584, 801936B0.
void ReadWordPlus10_80193294(void) { read_plus(READ_WORD_8019292C, 0x10); }

// 80195E38 (p) -> the word at p (ReadWord_80195F94) + 8. Callers: 80195DB0, 80195DE8,
// 80195DFC, 80196134, 80196590.
void ReadWordPlus8_80195E38(void) { read_plus(READ_WORD_80195F94, 8); }

// 80195F9C (p) -> the word at p (ReadWord_80195F94) + 4. Callers: 80195A70, 80195DA4,
// 801960DC.
void ReadWordPlus4_80195F9C(void) { read_plus(READ_WORD_80195F94, 4); }

// 8019639C (p) -> the word at p (ReadWord_80195C10) + 0x10. Caller: 80195814.
void ReadWordPlus10_8019639C(void) { read_plus(READ_WORD_80195C10, 0x10); }

// (p, q, ...) -> p: copy (p, q) with r3, r4 (and r5) as they came, then the byte at
// byte_src stored at p + 4. Time: 8 before the call, 10 after. Frame 0x10: r31 saved at
// +0xC and r30 at +8, r31 = kept (the argument the byte's address comes from) and
// r30 = p during the call.
static void copy_word_and_byte(uint32_t copy, uint32_t byte_src, uint32_t kept) {
    uint32_t p = G_ARG(0);
    Frame f;
    g_charge(8);
    open_frame(&f, 0x10, 30, 8);
    g_set_gpr(31, kept);
    g_set_gpr(30, p);
    g_call(copy);
    close_frame(&f);
    g_charge(10);
    g_write8(p + 4, g_read8(byte_src));
    G_RETURN(p);
}

// 80193318 (p, q) -> p: the word at q copied to p (CopyWordReturnP_80192738), then the
// byte at q + 4 to p + 4. Caller: 80192640.
void CopyWordAndByte_80193318(void) {
    copy_word_and_byte(COPY_WORD_RETURN_P_80192738, G_ARG(1) + 4, G_ARG(1));
}

// 801965B0 (p, q) -> p: the word at q copied to p (CopyWordReturnP_80195A1C), then the
// byte at q + 4 to p + 4. Caller: 801958D8.
void CopyWordAndByte_801965B0(void) {
    copy_word_and_byte(COPY_WORD_RETURN_P_80195A1C, G_ARG(1) + 4, G_ARG(1));
}

// 801959D8 (p, q, b) -> p: the word at q copied to p (CopyWordReturnP_80195A1C, called
// with r5 = b still set), then the byte at b to p + 4. So a word and a byte from two
// places make one 5-byte value. Callers: 801958E8, 80195B10, 80195B7C, 80195BE4,
// 80195BF8.
void CopyWordAndByteFrom_801959D8(void) {
    copy_word_and_byte(COPY_WORD_RETURN_P_80195A1C, G_ARG(2), G_ARG(2));
}

// 80195F68 (p) -> p + 0x10, through ReturnSecondArg_80195900 (frame + 8, p + 0x10),
// whose first argument (a slot in the original's 0x10-byte frame) it does not read.
// Callers: 80195A9C, 80195BA4, 80195D60. Time: 7 before the call, 5 after. Frame 0x10:
// back chain and return address (+8 is only passed on).
void AddressPlus10Via80195900_80195F68(void) {
    uint32_t p = G_ARG(0);
    Frame f;
    open_frame(&f, 0x10, 32, 0);
    uint32_t frame = f.frame;
    g_charge(7);
    g_set_gpr(3, frame + 8);
    g_set_gpr(4, p + 0x10);
    g_call(RETURN_SECOND_ARG_80195900);
    close_frame(&f);
    g_charge(5);
}

// 801962E0 (p, q) -> p: the word at q (ReadWord_80195F94, with r4 = q still set) is
// stored at p (StoreWordReturnP_80195CA8), whose result is returned as it comes.
// Callers: 8019593C, 80195FDC, 80196078, 80196448. Time: 7 before the first call, 3
// before the second, 6 after. Frame 0x10: r31 saved at +0xC, r31 = p during the calls.
void StoreWordReadAt_801962E0(void) {
    uint32_t p = G_ARG(0), q = G_ARG(1);
    Frame f;
    g_charge(7);
    open_frame(&f, 0x10, 31, 0xC);
    g_set_gpr(31, p);
    g_set_gpr(3, q);
    g_call(READ_WORD_80195F94);
    g_charge(3);
    g_set_gpr(4, g_gpr(3));
    g_set_gpr(3, p);
    g_call(STORE_WORD_RETURN_P_80195CA8);
    close_frame(&f);
    g_charge(6);
}

// 8019636C (p) -> p, after ChainStep_801875AC (p) has stepped the node held at p
// (a prefix increment, by the shape). Caller: 80196344. Time: 6 before the call, 7
// after. Frame 0x10: r31 saved at +0xC, r31 = p during the call.
void StepReturnSelf_8019636C(void) {
    uint32_t p = G_ARG(0);
    Frame f;
    g_charge(6);
    open_frame(&f, 0x10, 31, 0xC);
    g_set_gpr(31, p);
    g_call(CHAIN_STEP_801875AC);
    close_frame(&f);
    g_charge(7);
    G_RETURN(p);
}

// 80198CA4 (p) -> p: sets up a record: SetWord80236FB0_8019BD78 (p) stores 80236FB0 at
// p + 0, then 80236F54 is stored at p + 0 over it (a class table of a derived class
// after its base's, a guess), the empty 80199078 is called with p + 4 (and r4 =
// 80230000 as the original leaves it), and SetHandleNextSerial_80199030 (p + 4) gives
// p + 4 a new serial number. Caller: 80199190. Time: 6 before the first call, 5 before
// the second, 2 before the third, 7 after. Frame 0x10: r31 saved at +0xC, r31 = p
// during the calls.
void InitHandle_80198CA4(void) {
    uint32_t p = G_ARG(0);
    Frame f;
    g_charge(6);
    open_frame(&f, 0x10, 31, 0xC);
    g_set_gpr(31, p);
    g_call(SET_WORD_80236FB0_8019BD78);
    g_charge(5);
    g_set_gpr(4, 0x80230000);
    g_write32(p, 0x80236F54);
    g_set_gpr(3, p + 4);
    g_call(NOTHING_80199078);
    g_charge(2);
    g_set_gpr(3, p + 4);
    g_call(SET_HANDLE_NEXT_SERIAL_80199030);
    close_frame(&f);
    g_charge(7);
    G_RETURN(p);
}
