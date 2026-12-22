// Five one-line wrappers of the entry-record readers in chain_reads_r6a.c: each calls
// its reader with its own first argument and, as the second, the word at 805D8560 (a
// pointer kept in small data, r13 - 0x6A20; what it points to is not known), and returns
// the reader's result as it comes. r3 is passed on unchanged.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): 5 before the call and
// 5 after it (`mtlr` counting 2), the callee passing its own time. One path each.
// Frame (since round 12; docs/NATIVE.md, "The stack frame"): the original's 0x10 bytes,
// the back chain and the return address at sp + 4, r1 at the frame during the call.
#include "guest/guest.h"
#include "native.h"

enum {
    CURRENT_805D8560 = 0x805D8560,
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

static void call_with_current(uint32_t reader) {
    Frame f;
    g_charge(5);
    open_frame(&f, 0x10, 32, 0);
    g_set_gpr(4, g_read32(CURRENT_805D8560));
    g_call(reader);
    close_frame(&f);
    g_charge(5);
}

// 8005A7CC (a) -> EntryRecordByte4_8005A6C4 (a, current). Callers (all direct):
// 800562E4, 8005A49C.
void CurrentEntryRecordByte4_8005A7CC(void) { call_with_current(0x8005A6C4); }

// 8005A7F0 (a) -> EntryRecordWord0_8005A6F0 (a, current). Callers (all direct):
// 8005A004, 8005A010, 8005A518, 8005A5E4, 8005A5FC.
void CurrentEntryRecordWord0_8005A7F0(void) { call_with_current(0x8005A6F0); }

// 8005A838 (a) -> EntryRecordByte7_8005A748 (a, current). Callers (all direct):
// 8005A1E0, 8005A278, 8005A39C, 8005A424, 8005AB30, 8005AC30.
void CurrentEntryRecordByte7_8005A838(void) { call_with_current(0x8005A748); }

// 8005A85C (a) -> EntryRecordByte5_8005A774 (a, current). Caller (only): 8005A524.
void CurrentEntryRecordByte5_8005A85C(void) { call_with_current(0x8005A774); }

// 8005A880 (a) -> EntryRecordWord8_8005A7A0 (a, current). Caller (only): 8005A57C.
void CurrentEntryRecordWord8_8005A880(void) { call_with_current(0x8005A7A0); }
