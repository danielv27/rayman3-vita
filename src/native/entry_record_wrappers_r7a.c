// Five one-line wrappers of the entry-record readers in chain_reads_r6a.c: each calls
// its reader with its own first argument and, as the second, the word at 805D8560 (a
// pointer kept in small data, r13 - 0x6A20; what it points to is not known), and returns
// the reader's result as it comes. r3 is passed on unchanged.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): 5 before the call and
// 5 after it (`mtlr` counting 2), the callee passing its own time. The stack frame is
// not reproduced. One path each.
#include "guest/guest.h"
#include "native.h"

enum {
    CURRENT_805D8560 = 0x805D8560,
};

static void call_with_current(uint32_t reader) {
    g_charge(5);
    g_set_gpr(4, g_read32(CURRENT_805D8560));
    g_call(reader);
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
