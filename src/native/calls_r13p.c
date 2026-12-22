// Round 13 batch p: functions of 801C7A68-801DC5D4 that call other game functions,
// most of them small: constructors and destructors of objects with a table address in
// their first word (the destructor shape: (p, flag) -> p, the table stored, and the
// memory freed with 801968E4 when the low half of flag, signed, is above 0; a guess
// from the shape, the C++ "deleting destructor"), objects built once behind a guard
// byte and registered with 8001DF18 (__register_global_object, by its symbol), two
// lists of nodes linked by +0 and +4 under a lock taken with 801DC32C and given back
// with 801DC300, and a list of memory blocks (805D9994) that 801DB424 carves and
// 801DB330 merges. What the objects are is not known unless a comment says so.
//
// Callees named by what they do are guesses from their code: 80196878 and 80196798
// allocate (size in r3), 801968E4 frees (by 80010688), 801967E0 calls 8006D374 on a
// local copy of its argument (native), 801DC32C / 801DC300 call 80196AB4 / 80196B00 on
// the word their argument points to when it is not 0 (a lock and its release, a
// guess), 800B1270 / 800B1564 / 800B16A0 are DVDConvertPathToEntrynum, a DVD open by
// entry number, and DVDClose (the first and last by their symbols).
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them; the block that ends in a call is
// charged before the call, the callee passes its own time; `mtlr`/`mtctr` count 2 and
// `mulli` 3. Callers named are every direct `bl` site in the binary
// (tools/blocks.py --callers).
//
// Frames: every function here builds its original's frame around its calls, on every
// path: the back chain at sp - size, the return address g_lr() at sp + 4, each
// register the original saves written to its slot, r1 at the frame during the calls,
// each callee-saved register holding during a call what the original has in it at that
// point, temporaries written into the frame where the original writes them; at the end
// the saved registers are loaded back from their slots, as the original does, and r1 is
// put back. Each callee gets the argument registers the original sets; registers the
// original does not set before a call are left as the previous callee left them.
// Every function is declared INT and leaves r3 as the original does.
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    REGISTER_OBJECT_8001DF18 = 0x8001DF18,  // __register_global_object (object, fn, record)
    CALL_80010508 = 0x80010508,       // (p): frees p, a guess (not native)
    STRLEN_800187A0 = 0x800187A0,     // strlen (s), by its symbol
    DVD_PATH_TO_ENTRY_800B1270 = 0x800B1270,  // DVDConvertPathToEntrynum (path)
    DVD_OPEN_ENTRY_800B1564 = 0x800B1564,     // (entrynum, file info) -> 0 on failure
    DVD_CLOSE_800B16A0 = 0x800B16A0,          // DVDClose (file info)
    OSREPORT_800C0F48 = 0x800C0F48,           // OSReport (format, ...)
    ALLOC_80196798 = 0x80196798,      // (size) -> memory, a guess
    CALL_801967E0 = 0x801967E0,       // Call8006D374OnLocalCopy_801967E0 (native)
    ALLOC_80196878 = 0x80196878,      // (size) -> memory, a guess
    FREE_801968E4 = 0x801968E4,       // (p): frees p, a guess
    COPY_8019699C = 0x8019699C,       // MemmoveVia800031EC_8019699C (to, from, size) (native)
    CALL_80196A20 = 0x80196A20,       // () -> a lock object (by its use here, a guess)
    CALL_80196A94 = 0x80196A94,
    CALL_80196AB4 = 0x80196AB4,
    CALL_80196B00 = 0x80196B00,
    CALL_8019917C = 0x8019917C,
    CALL_801AC4F8 = 0x801AC4F8,
    CALL_801AC744 = 0x801AC744,
    INIT_802388EC_801C871C = 0x801C871C,  // in this batch
    CALL_801C93D0 = 0x801C93D0,
    CALL_801C9550 = 0x801C9550,
    CALL_801CBB0C = 0x801CBB0C,
    INIT_802389EC_801CE854 = 0x801CE854,  // Init802389EC_801CE854 (native)
    STATIC_803B616C_801CEC64 = 0x801CEC64,  // in this batch
    CALL_801CF4B4 = 0x801CF4B4,
    DESTROY_80238B28_801CFDCC = 0x801CFDCC,  // in this batch
    CALL_801D9C1C = 0x801D9C1C,
    CALL_801DAC38 = 0x801DAC38,
    UNLOCK_801DC300 = 0x801DC300,     // (&lock), a guess
    LOCK_801DC32C = 0x801DC32C,       // (&lock), a guess
    INIT_LOCK_801DC3B4 = 0x801DC3B4,  // (&lock): the word at it = 80196A20 ()

    EMPTY_805D83A8 = 0x805D83A8,      // a word stored in place of an empty string's copy
    HI_80240000 = 0x80240000,         // the `lis` half of a table address, left in r5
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

// stw rN to its slot.
static void save_reg(int n, uint32_t slot) { g_write32(slot, g_gpr(n)); }

// lwz rN from its slot, as the epilogue does.
static void load_reg(int n, uint32_t slot) { g_set_gpr(n, g_read32(slot)); }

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

// ---------------------------------------------------------------------------------
// Calls passed on

// 801C9274 (r3, x): 801967E0 (x), r3 as it leaves it. Frame 0x10, no saved register.
// Callers: 801C9188 (in 801C90D8), 801CBFE4 (in 801CBEEC). Time: 5, 5.
void Call801967E0OnR4_801C9274(void) {
    g_charge(5);
    uint32_t sp = enter_frame(0x10);
    g_set_gpr(3, g_gpr(4));
    g_call(CALL_801967E0);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 801CDD80 (r3, x): 801967E0 (x), as 801C9274. Callers: 801CDCA0 (in 801CDC00),
// 801CEA64 (in 801CEA04), 801CEC0C (in 801CEAB0). Time: 5, 5.
void Call801967E0OnR4_801CDD80(void) {
    g_charge(5);
    uint32_t sp = enter_frame(0x10);
    g_set_gpr(3, g_gpr(4));
    g_call(CALL_801967E0);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 801C93AC (p): 801C93D0 (p + 0x50), r3 as it leaves it. Frame 0x10. Callers: 8018818C
// (in 80188044), 8018AD04 (in 8018ACD0), 80195534 (in 80195504), 80195880 (in 8019577C).
// Time: 5, 5.
void Call801C93D0OnPlus50_801C93AC(void) {
    g_charge(5);
    uint32_t sp = enter_frame(0x10);
    g_set_gpr(3, g_gpr(3) + 0x50);
    g_call(CALL_801C93D0);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 801C9518 (p): 801C9550 (p + 4), then 801CBB0C (p + 0x10); r3 as the second leaves it.
// Frame 0x10, r31 saved at +0xC and = p during both calls. Callers: 80188184 (in
// 80188044), 8018ACFC (in 8018ACD0), 8019553C (in 80195504), 80195888 (in 8019577C).
// Time: 7, 2, 6.
void Call801C9550And801CBB0C_801C9518(void) {
    uint32_t p = G_ARG(0);
    g_charge(7);
    uint32_t sp = enter_frame(0x10);
    save_reg(31, sp - 4);
    g_set_gpr(31, p);
    g_set_gpr(3, p + 4);
    g_call(CALL_801C9550);
    g_charge(2);
    g_set_gpr(3, p + 0x10);
    g_call(CALL_801CBB0C);
    g_charge(6);
    load_reg(31, sp - 4);
    g_set_gpr(1, sp);
}

// 801CC400 (r3, n): 80196798 (n * 4), r3 as it leaves it (memory for n words, by the
// guess on 80196798). Frame 0x10. Caller: 801CBF6C (in 801CBEEC). Time: 5, 5.
void AllocWords_801CC400(void) {
    g_charge(5);
    uint32_t sp = enter_frame(0x10);
    g_set_gpr(3, g_gpr(4) << 2);
    g_call(ALLOC_80196798);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 801CF1D0 (): 801CEC64 (), r3 as it leaves it (803B616C). Frame 0x10. No direct caller.
// Time: 4, 5.
void Call801CEC64_801CF1D0(void) {
    g_charge(4);
    uint32_t sp = enter_frame(0x10);
    g_call(STATIC_803B616C_801CEC64);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 801CFBDC (...): 801CF4B4 with the registers as they came, r3 as it leaves it.
// Frame 0x10. No direct caller. Time: 4, 5.
void Call801CF4B4_801CFBDC(void) {
    g_charge(4);
    uint32_t sp = enter_frame(0x10);
    g_call(CALL_801CF4B4);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 801D0B40 (...): 801DAC38 with the registers as they came, r3 as it leaves it.
// Frame 0x10. Caller: 8019588C (in 8019577C). Time: 4, 5.
void Call801DAC38_801D0B40(void) {
    g_charge(4);
    uint32_t sp = enter_frame(0x10);
    g_call(CALL_801DAC38);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 801D34F0 (p): 801968E4 (p), r3 as it leaves it. Frame 0x10. Callers: 801D34CC (in
// 801D335C), 801D359C (in 801D3510), 801D3AA0 (in 801D391C). Time: 4, 5.
void Free_801D34F0(void) {
    g_charge(4);
    uint32_t sp = enter_frame(0x10);
    g_call(FREE_801968E4);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 801D53BC (p): 801968E4 (p), as 801D34F0. Callers: 801D5278, 801D5338 (in 801D51AC),
// 801D5F74 (in 801D54A0). Time: 4, 5.
void Free_801D53BC(void) {
    g_charge(4);
    uint32_t sp = enter_frame(0x10);
    g_call(FREE_801968E4);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 801CC21C (r3, from, to): for each word slot from `from` up to `to` (4 bytes apart,
// until the address equals `to`): when the slot's address is not 0 and its word is not
// the word at 805D83A8, 801967E0 (the word). r3 is left as the last load or call leaves
// it. Frame 0x10, r31 saved at +0xC and = to, r30 at +8 and = the slot during the calls.
// Caller: 801CBFC0 (in 801CBEEC). Time: 8; per slot 2 (the test) + 2, then 1 (address
// 0), or 4 + 1 (the word at 805D83A8), or 4 + 1, the call, 1; at the end 2 + 7.
void CallEachWord_801CC21C(void) {
    uint32_t cur = G_ARG(1), end = G_ARG(2);
    g_charge(8);
    uint32_t sp = enter_frame(0x10);
    save_reg(31, sp - 4);
    g_set_gpr(31, end);
    save_reg(30, sp - 8);
    for (;;) {
        g_set_gpr(30, cur);
        g_charge(2);
        if (cur == end)
            break;
        g_charge(2);
        if (cur != 0) {
            g_charge(4);
            uint32_t word = g_read32(cur);
            g_set_gpr(3, word);
            if (word != g_read32(EMPTY_805D83A8)) {
                g_charge(1);
                g_call_from(CALL_801967E0, 0x801CC254);
            }
        }
        g_charge(1);
        cur += 4;
    }
    g_charge(7);
    load_reg(31, sp - 4);
    load_reg(30, sp - 8);
    g_set_gpr(1, sp);
}

// ---------------------------------------------------------------------------------
// Constructors

// 801C7A68 (to, from, &s) -> to: the word at to = the word at from; then a copy of the
// string s: its length n = strlen (s) cut to 16 bits (0 when s is 0); when n is 0 the
// word at to + 4 = the word at 805D83A8, else to + 4 = 80196798 (n + 1) and the n + 1
// bytes of s are copied there (MemmoveVia800031EC_8019699C). Frame 0x20, r29-r31 saved
// at +0x14, +0x18, +0x1C: r29 = to and r30 = &s during strlen (r31 as it came), r29 =
// to, r30 = s, r31 = n during the others. Callers: 801C59A4, 801C5C70 (in 801C56A4),
// 801C821C (in 801C7EFC). Time: 13; + 1, the call, 2 when s is not 0, else + 1; 3;
// then 3 (n is 0) or 2, the call, 5, the call; 9.
void CopyWordAndString_801C7A68(void) {
    uint32_t to = G_ARG(0), from = G_ARG(1), sp_ptr = G_ARG(2);
    g_charge(13);
    uint32_t sp = enter_frame(0x20);
    save_reg(31, sp - 4);
    save_reg(30, sp - 8);
    g_set_gpr(30, sp_ptr);
    save_reg(29, sp - 0xC);
    g_set_gpr(29, to);
    g_write32(to, g_read32(from));
    uint32_t s = g_read32(sp_ptr);
    g_set_gpr(3, s);
    uint32_t n;
    if (s != 0) {
        g_charge(1);
        g_call(STRLEN_800187A0);
        g_charge(2);
        n = g_gpr(3) & 0xFFFF;
    } else {
        g_charge(1);
        n = 0;
    }
    g_charge(3);
    g_set_gpr(31, n);
    uint32_t string = g_read32(sp_ptr);
    g_set_gpr(30, string);
    if (n == 0) {
        g_charge(3);
        g_write32(to + 4, g_read32(EMPTY_805D83A8));
    } else {
        g_charge(2);
        g_set_gpr(3, n + 1);
        g_call(ALLOC_80196798);
        g_charge(5);
        g_write32(to + 4, g_gpr(3));
        g_set_gpr(4, string);
        g_set_gpr(5, n + 1);
        g_set_gpr(3, g_read32(to + 4));
        g_call(COPY_8019699C);
    }
    g_charge(9);
    load_reg(31, sp - 4);
    load_reg(30, sp - 8);
    load_reg(29, sp - 0xC);
    g_set_gpr(1, sp);
    G_RETURN(to);
}

// 801C871C (p) -> p: 8019917C (p), then the word at p = 802388EC, the single at
// p + 0x10 = the one at 805DC180 (0.0), the words at +0x14, +0x18, +0x1C = 0, the byte
// at +0x2C = 0 and then 1 (two stores, as the original). Leaves f0 = that single (lfs).
// Frame 0x10, r31 saved at +0xC and = p during the call. Callers: 801C7D04 (in
// 801C7CEC), 801C7DA0 (in 801C7D74). Time: 6, 19.
void Init802388EC_801C871C(void) {
    uint32_t p = G_ARG(0);
    g_charge(6);
    uint32_t sp = enter_frame(0x10);
    save_reg(31, sp - 4);
    g_set_gpr(31, p);
    g_call(CALL_8019917C);
    g_charge(19);
    g_write32(p, 0x802388EC);
    g_write32(p + 0x10, g_read32(0x805DC180));
    g_write32(p + 0x14, 0);
    g_write32(p + 0x18, 0);
    g_write32(p + 0x1C, 0);
    g_write8(p + 0x2C, 0);
    g_write8(p + 0x2C, 1);
    g_set_fpr_single(0, load_single(0x805DC180));
    load_reg(31, sp - 4);
    g_set_gpr(1, sp);
    G_RETURN(p);
}

// 801C7D74 () -> object or 0: 80196878 (0x38); when that gives memory,
// Init802388EC_801C871C (it), then its word +0 = 80238858, +0x30 = 0, +0x34 = 0, and
// +0x34 = 80196878 (0x1C), made with Init802389EC_801CE854 when that is not 0. Frame
// 0x20, r29-r31 saved at +0x14, +0x18, +0x1C: during the first call as they came; then
// r29 = r31 = the object, r30 = the second memory (for 801CE854). No direct caller.
// Time: 8, the call, 2; 2, the call, 8, the call, 2; + 1, the call, when the second is
// not 0; 1; 9.
void New80238858_801C7D74(void) {
    g_charge(8);
    uint32_t sp = enter_frame(0x20);
    save_reg(31, sp - 4);
    save_reg(30, sp - 8);
    save_reg(29, sp - 0xC);
    g_set_gpr(3, 0x38);
    g_call_from(ALLOC_80196878, 0x801C7D90);
    uint32_t object = g_gpr(3);
    g_set_gpr(31, object);
    g_charge(2);
    if (object != 0) {
        g_charge(2);
        g_set_gpr(29, object);
        g_call(INIT_802388EC_801C871C);
        g_charge(8);
        g_set_gpr(4, 0x80238858);
        g_set_gpr(3, 0x1C);
        g_write32(object, 0x80238858);
        g_write32(object + 0x30, 0);
        g_write32(object + 0x34, 0);
        g_call_from(ALLOC_80196878, 0x801C7DC0);
        uint32_t second = g_gpr(3);
        g_set_gpr(30, second);
        g_charge(2);
        if (second != 0) {
            g_charge(1);
            g_call(INIT_802389EC_801CE854);
        }
        g_charge(1);
        g_write32(object + 0x34, second);
    }
    g_charge(9);
    load_reg(31, sp - 4);
    load_reg(30, sp - 8);
    load_reg(29, sp - 0xC);
    g_set_gpr(1, sp);
    G_RETURN(object);
}

// 801CBB78 (&out, n): a 0x10-byte record from 80196878 (0x10), when not 0: its word +0 =
// the word at &out, +4 = n * 0x34, +8 = 80196878 (that size, read back from +4), +0xC =
// the word at +8 (read back). The word at &out = the record (or 0) on both paths. r3 is
// left as the original: 0 when the first allocation failed, else the second one's
// result. Frame 0x20, r29-r31 saved at +0x14, +0x18, +0x1C: r29 = &out, r30 = n, r31 as
// it came during the first call, = the record during the second. Caller: 801CAE4C (in
// 801CAC88). Time: 10, the call, 2; + 8, the call, 3 when not 0; 9.
void NewArray34_801CBB78(void) {
    uint32_t out = G_ARG(0), n = G_ARG(1);
    g_charge(10);
    uint32_t sp = enter_frame(0x20);
    save_reg(31, sp - 4);
    save_reg(30, sp - 8);
    g_set_gpr(30, n);
    save_reg(29, sp - 0xC);
    g_set_gpr(29, out);
    g_set_gpr(3, 0x10);
    g_call_from(ALLOC_80196878, 0x801CBB9C);
    uint32_t record = g_gpr(3);
    g_set_gpr(31, record);
    g_charge(2);
    if (record != 0) {
        g_charge(8);
        uint32_t first = g_read32(out);
        g_write32(record, first);
        g_write32(record + 4, n * 0x34);
        g_set_gpr(3, g_read32(record + 4));
        g_call_from(ALLOC_80196878, 0x801CBBBC);
        g_charge(3);
        g_write32(record + 8, g_gpr(3));
        g_write32(record + 0xC, g_read32(record + 8));
    }
    g_charge(9);
    g_write32(out, record);
    load_reg(31, sp - 4);
    load_reg(30, sp - 8);
    load_reg(29, sp - 0xC);
    g_set_gpr(1, sp);
}

// 801CF3FC () -> object or 0: 80196878 (0x28); when not 0, 801AC4F8 (it), then its word
// +0 = 80238A68, the single at +0x20 = the one at 805DC1A8 (0.0), +0x24 = 0; f0 is then
// that single (lfs). Frame 0x10, r31 saved at +0xC and = the object during the second
// call. No direct caller. Time: 6, the call, 2; + 1, the call, 7 when not 0; 7.
void New80238A68_801CF3FC(void) {
    g_charge(6);
    uint32_t sp = enter_frame(0x10);
    save_reg(31, sp - 4);
    g_set_gpr(3, 0x28);
    g_call(ALLOC_80196878);
    uint32_t object = g_gpr(3);
    g_set_gpr(31, object);
    g_charge(2);
    if (object != 0) {
        g_charge(1);
        g_call(CALL_801AC4F8);
        g_charge(7);
        g_write32(object, 0x80238A68);
        g_write32(object + 0x20, g_read32(0x805DC1A8));
        g_write32(object + 0x24, 0);
        g_set_fpr_single(0, load_single(0x805DC1A8));
    }
    g_charge(7);
    load_reg(31, sp - 4);
    g_set_gpr(1, sp);
    G_RETURN(object);
}

// 801CFD10 () -> object or 0: 80196878 (0x2C); when not 0, 801AC4F8 (it), then its word
// +0 = 80238AF8, +0x20 = 0, the single at +0x24 = the one at 805DC1B8 (0.0), +0x28 = 0;
// f0 is then that single (lfs). Frame 0x10, r31 saved at +0xC and = the object during
// the second call. No direct caller. Time: 6, the call, 2; + 1, the call, 8 when not 0;
// 7.
void New80238AF8_801CFD10(void) {
    g_charge(6);
    uint32_t sp = enter_frame(0x10);
    save_reg(31, sp - 4);
    g_set_gpr(3, 0x2C);
    g_call(ALLOC_80196878);
    uint32_t object = g_gpr(3);
    g_set_gpr(31, object);
    g_charge(2);
    if (object != 0) {
        g_charge(1);
        g_call(CALL_801AC4F8);
        g_charge(8);
        g_write32(object, 0x80238AF8);
        g_write32(object + 0x20, 0);
        g_write32(object + 0x24, g_read32(0x805DC1B8));
        g_write32(object + 0x28, 0);
        g_set_fpr_single(0, load_single(0x805DC1B8));
    }
    g_charge(7);
    load_reg(31, sp - 4);
    g_set_gpr(1, sp);
    G_RETURN(object);
}

// ---------------------------------------------------------------------------------
// Destructors: (p, flag) -> p; nothing when p is 0

// 801CFDCC (p, flag): the word at p = 80238B28, then 801968E4 (p) when (int16) flag > 0.
// r5 is left 80240000 as the original. Frame 0x10, r31 saved at +0xC and = p. Caller:
// 801CE824 (in 801CE7D8). Time: 6; + 5 when p is not 0, + 1, the call; 7.
void Destroy80238B28_801CFDCC(void) {
    uint32_t p = G_ARG(0), flag = G_ARG(1);
    g_charge(6);
    uint32_t sp = enter_frame(0x10);
    save_reg(31, sp - 4);
    g_set_gpr(31, p);
    if (p != 0) {
        g_charge(5);
        g_set_gpr(5, HI_80240000);
        g_write32(p, 0x80238B28);
        if ((int16_t)flag > 0) {
            g_charge(1);
            g_set_gpr(3, p);
            g_call(FREE_801968E4);
        }
    }
    g_charge(7);
    load_reg(31, sp - 4);
    g_set_gpr(1, sp);
    G_RETURN(p);
}

// 801D1290 (p, flag): the word at p = 80238BE0, then 80010508 (p) when (int16) flag > 0.
// As 801CFDCC otherwise. Callers: 13, in 801C56A4-801D14A4. Time: 6; + 5, + 1, the
// call; 7.
void Destroy80238BE0_801D1290(void) {
    uint32_t p = G_ARG(0), flag = G_ARG(1);
    g_charge(6);
    uint32_t sp = enter_frame(0x10);
    save_reg(31, sp - 4);
    g_set_gpr(31, p);
    if (p != 0) {
        g_charge(5);
        g_set_gpr(5, HI_80240000);
        g_write32(p, 0x80238BE0);
        if ((int16_t)flag > 0) {
            g_charge(1);
            g_set_gpr(3, p);
            g_call(CALL_80010508);
        }
    }
    g_charge(7);
    load_reg(31, sp - 4);
    g_set_gpr(1, sp);
    G_RETURN(p);
}

// 801DABAC (p, flag): the word at p = 80238FAC, then 801968E4 (p) when (int16) flag > 0.
// As 801CFDCC otherwise. Caller: 801D70EC (in 801D709C). Time: 6; + 5, + 1, the call; 7.
void Destroy80238FAC_801DABAC(void) {
    uint32_t p = G_ARG(0), flag = G_ARG(1);
    g_charge(6);
    uint32_t sp = enter_frame(0x10);
    save_reg(31, sp - 4);
    g_set_gpr(31, p);
    if (p != 0) {
        g_charge(5);
        g_set_gpr(5, HI_80240000);
        g_write32(p, 0x80238FAC);
        if ((int16_t)flag > 0) {
            g_charge(1);
            g_set_gpr(3, p);
            g_call(FREE_801968E4);
        }
    }
    g_charge(7);
    load_reg(31, sp - 4);
    g_set_gpr(1, sp);
    G_RETURN(p);
}

// 801DC1E0 (p, flag): the word at p = 80238FF8 and then 80239018 (two stores, as the
// original: the test between them is on p, which is not 0 there), then 801968E4 (p)
// when (int16) flag > 0. r3 is 80240000 between. Frame 0x10, r31 saved at +0xC and = p.
// Callers: 801C5D98, 801C5FE8, 801C60D8 (in 801C56A4). Time: 6; + 4, 3, 2, + 2 and the
// call when flag > 0; 7.
void Destroy80239018_801DC1E0(void) {
    uint32_t p = G_ARG(0), flag = G_ARG(1);
    g_charge(6);
    uint32_t sp = enter_frame(0x10);
    save_reg(31, sp - 4);
    g_set_gpr(31, p);
    if (p != 0) {
        g_charge(4 + 3 + 2);
        g_write32(p, 0x80238FF8);
        g_write32(p, 0x80239018);
        g_set_gpr(3, HI_80240000);
        if ((int16_t)flag > 0) {
            g_charge(2);
            g_set_gpr(3, p);
            g_call(FREE_801968E4);
        }
    }
    g_charge(7);
    load_reg(31, sp - 4);
    g_set_gpr(1, sp);
    G_RETURN(p);
}

// 801CE7D8 (p, flag): the word at p = 802389EC; 801968E4 (the word at p + 0x10) when it
// is not 0; the word at +0x10 = 0; Destroy80238B28_801CFDCC (p, 0); 801968E4 (p) when
// (int16) flag > 0. Frame 0x10, r31 saved at +0xC and = flag, r30 at +8 and = p. No
// direct caller. Time: 8; when p is not 0: 6, + 1 and the call when the word is not 0,
// 5, the call, 2, + 2 and the call when flag > 0; 8.
void Destroy802389EC_801CE7D8(void) {
    uint32_t p = G_ARG(0), flag = G_ARG(1);
    g_charge(8);
    uint32_t sp = enter_frame(0x10);
    save_reg(31, sp - 4);
    g_set_gpr(31, flag);
    save_reg(30, sp - 8);
    g_set_gpr(30, p);
    if (p != 0) {
        g_charge(6);
        g_write32(p, 0x802389EC);
        uint32_t inner = g_read32(p + 0x10);
        g_set_gpr(3, inner);
        if (inner != 0) {
            g_charge(1);
            g_call_from(FREE_801968E4, 0x801CE810);
        }
        g_charge(5);
        g_set_gpr(3, p);
        g_write32(p + 0x10, 0);
        g_set_gpr(4, 0);
        g_call(DESTROY_80238B28_801CFDCC);
        g_charge(2);
        if ((int16_t)flag > 0) {
            g_charge(2);
            g_set_gpr(3, p);
            g_call_from(FREE_801968E4, 0x801CE834);
        }
    }
    g_charge(8);
    load_reg(31, sp - 4);
    load_reg(30, sp - 8);
    g_set_gpr(1, sp);
    G_RETURN(p);
}

// 801D9334 (p, flag): 801968E4 (the word at p + 0x10) when it is not 0, then
// 801968E4 (p) when (int16) flag > 0. Frame 0x10, r31 saved at +0xC and = flag, r30 at
// +8 and = p. Callers: 801D4734, 801D4748 (in 801D4698), 801D7100, 801D7114 (in
// 801D709C). Time: 8; when p is not 0: 3, + 1 and the call, 2, + 2 and the call; 8.
void FreeWord10AndSelf_801D9334(void) {
    uint32_t p = G_ARG(0), flag = G_ARG(1);
    g_charge(8);
    uint32_t sp = enter_frame(0x10);
    save_reg(31, sp - 4);
    g_set_gpr(31, flag);
    save_reg(30, sp - 8);
    g_set_gpr(30, p);
    if (p != 0) {
        g_charge(3);
        uint32_t inner = g_read32(p + 0x10);
        g_set_gpr(3, inner);
        if (inner != 0) {
            g_charge(1);
            g_call_from(FREE_801968E4, 0x801D9360);
        }
        g_charge(2);
        if ((int16_t)flag > 0) {
            g_charge(2);
            g_set_gpr(3, p);
            g_call_from(FREE_801968E4, 0x801D9370);
        }
    }
    g_charge(8);
    load_reg(31, sp - 4);
    load_reg(30, sp - 8);
    g_set_gpr(1, sp);
    G_RETURN(p);
}

// 801DC358 (p, flag): 80196A94 (the word at p) when it is not 0, then 801968E4 (p) when
// (int16) flag > 0. Frame 0x10, r31 saved at +0xC and = flag, r30 at +8 and = p.
// Callers: 9, in 801AAC24-801D9B7C. Time: 8; when p is not 0: 3, + 1 and the call, 2,
// + 2 and the call; 8.
void Destroy_801DC358(void) {
    uint32_t p = G_ARG(0), flag = G_ARG(1);
    g_charge(8);
    uint32_t sp = enter_frame(0x10);
    save_reg(31, sp - 4);
    g_set_gpr(31, flag);
    save_reg(30, sp - 8);
    g_set_gpr(30, p);
    if (p != 0) {
        g_charge(3);
        uint32_t inner = g_read32(p);
        g_set_gpr(3, inner);
        if (inner != 0) {
            g_charge(1);
            g_call(CALL_80196A94);
        }
        g_charge(2);
        if ((int16_t)flag > 0) {
            g_charge(2);
            g_set_gpr(3, p);
            g_call(FREE_801968E4);
        }
    }
    g_charge(8);
    load_reg(31, sp - 4);
    load_reg(30, sp - 8);
    g_set_gpr(1, sp);
    G_RETURN(p);
}

// 801DB69C (p, flag): the word at 805D99A8 made by 80196A20 () when it is 0, then
// 80196B00 (that word), then 80010508 (p) when (int16) flag > 0. Frame 0x10, r31 saved
// at +0xC and = flag, r30 at +8 and = p. Caller: 801DBDF0 (in 801DB7E4). Time: 8; when
// p is not 0: 3, + 1, the call, 1 when the word is 0, 2, the call, 2, + 2 and the call;
// 8.
void Destroy_801DB69C(void) {
    enum { WORD = 0x805D99A8 };
    uint32_t p = G_ARG(0), flag = G_ARG(1);
    g_charge(8);
    uint32_t sp = enter_frame(0x10);
    save_reg(31, sp - 4);
    g_set_gpr(31, flag);
    save_reg(30, sp - 8);
    g_set_gpr(30, p);
    if (p != 0) {
        g_charge(3);
        if (g_read32(WORD) == 0) {
            g_charge(1);
            g_call(CALL_80196A20);
            g_charge(1);
            g_write32(WORD, g_gpr(3));
        }
        g_charge(2);
        g_set_gpr(3, g_read32(WORD));
        g_call(CALL_80196B00);
        g_charge(2);
        if ((int16_t)flag > 0) {
            g_charge(2);
            g_set_gpr(3, p);
            g_call(CALL_80010508);
        }
    }
    g_charge(8);
    load_reg(31, sp - 4);
    load_reg(30, sp - 8);
    g_set_gpr(1, sp);
    G_RETURN(p);
}

// 801DB704 (p) -> p: the word at 805D99A8 made by 80196A20 (r3 = p as it came) when it
// is 0, then 80196AB4 (that word). Frame 0x10, r31 saved at +0xC and = p. Caller:
// 801DB85C (in 801DB7E4). Time: 8, + 1, the call, 1 when the word is 0; 2, the call; 7.
void Call80196AB4_801DB704(void) {
    enum { WORD = 0x805D99A8 };
    uint32_t p = G_ARG(0);
    g_charge(8);
    uint32_t sp = enter_frame(0x10);
    save_reg(31, sp - 4);
    g_set_gpr(31, p);
    if (g_read32(WORD) == 0) {
        g_charge(1);
        g_call(CALL_80196A20);
        g_charge(1);
        g_write32(WORD, g_gpr(3));
    }
    g_charge(2);
    g_set_gpr(3, g_read32(WORD));
    g_call(CALL_80196AB4);
    g_charge(7);
    load_reg(31, sp - 4);
    g_set_gpr(1, sp);
    G_RETURN(p);
}

// ---------------------------------------------------------------------------------
// Objects built once

// 801CEC64 () -> 803B616C: on the first call (the byte at 805D9920, signed, is 0)
// 801AC744 (803B616C, 801F7210, 805DC198 (r2 - 0x5848)), then registered with 8001DF18
// (803B616C, 801CECD0, 803B6160) and the guard = 1. Frame 0x10 on every path. Callers:
// 8018EC2C (in 8018EBE0), 801CF1DC (in 801CF1D0). Time: 6; the first time 6, the call,
// 7, the call, 2; 7.
void Static803B616C_801CEC64(void) {
    enum { GUARD = 0x805D9920, OBJECT = 0x803B616C };
    g_charge(6);
    uint32_t sp = enter_frame(0x10);
    if ((int8_t)g_read8(GUARD) == 0) {
        g_charge(6);
        g_set_gpr(3, OBJECT);
        g_set_gpr(5, 0x805DC198);
        g_set_gpr(4, 0x801F7210);
        g_call(CALL_801AC744);
        g_charge(7);
        g_set_gpr(3, OBJECT);
        g_set_gpr(4, 0x801CECD0);
        g_set_gpr(5, 0x803B6160);
        g_call(REGISTER_OBJECT_8001DF18);
        g_charge(2);
        g_write8(GUARD, 1);
    }
    g_charge(7);
    g_set_gpr(1, sp);
    G_RETURN(OBJECT);
}

// 801D9AE4 () -> 803B6F9C: on the first call (the byte at 805D996C, signed, is 0)
// 801DC3B4 (803B6F9C), the word at 803B6FA0 = 0 and the byte at 803B6FA4 = 0, registered
// with 8001DF18 (803B6F9C, 801D9B7C, 803B6F90), the guard = 1. Then when the word at
// 805D9968 is neither 803B6F9C nor 0, OSReport (the string at 805DC238, that word); the
// word at 805D9968 = 803B6F9C. That 803B6F9C is a lock object (its first word from
// 80196A20, its byte +8 a count, as the two lists below use them) is a guess.
// Not done: the original clears cr1's eq bit before OSReport (it passes no float
// argument); native code cannot set the condition register, and OSReport saves f1-f8 in
// its frame when that bit is set. No sampled call has reached the OSReport.
// Frame 0x10 on every path. Callers: 8, in 801C1A6C-801DC7CC. Time: 6; the first time 3,
// the call, 10, the call, 2; 5; + 2 when the word is not 803B6F9C, + 3 and the call
// when it is not 0 either; 8.
void Static803B6F9C_801D9AE4(void) {
    enum { GUARD = 0x805D996C, OBJECT = 0x803B6F9C, CURRENT = 0x805D9968 };
    g_charge(6);
    uint32_t sp = enter_frame(0x10);
    if ((int8_t)g_read8(GUARD) == 0) {
        g_charge(3);
        g_set_gpr(3, OBJECT);
        g_call(INIT_LOCK_801DC3B4);
        g_charge(10);
        g_set_gpr(3, OBJECT);
        g_set_gpr(4, 0x801D9B7C);
        g_set_gpr(5, 0x803B6F90);
        g_write32(OBJECT + 4, 0);
        g_write8(OBJECT + 8, 0);
        g_call(REGISTER_OBJECT_8001DF18);
        g_charge(2);
        g_write8(GUARD, 1);
    }
    g_charge(5);
    uint32_t current = g_read32(CURRENT);
    g_set_gpr(4, current);
    if (current != OBJECT) {
        g_charge(2);
        if (current != 0) {
            g_charge(3);
            g_set_gpr(3, 0x805DC238);
            g_set_cr_bit(6, false);  // crclr 6 at 801D9B58: no float arguments
            g_call(OSREPORT_800C0F48);
        }
    }
    g_charge(8);
    g_write32(CURRENT, OBJECT);
    g_set_gpr(1, sp);
    G_RETURN(OBJECT);
}

// ---------------------------------------------------------------------------------
// Tables cleared under the lock

// 801D8208 (key) and 801D8424 (key): the lock word at 805D9944 is kept in a temporary at
// frame + 8 and passed to 801DC32C; then the first entry of a table whose word +4 is key
// has its words cleared, and 801DC300 (the temporary, read back) is called. Frame 0x20,
// r31 saved at +0x1C and = key during the calls. Time: 9, the call; 8; per entry 3, then
// 3 to the next; a match: `found`, the call, 1; no match: 2, the call; 6 at the end.

// 801D8208: the table of 805D993C's count of 0x24-byte entries at 803B6690; a match
// clears +4, +8, +0x20 (r4 = the entry, r5 = 0, r6 = its offset at the call). Callers:
// 801D5224, 801D5258, 801D52E4, 801D5318 (in 801D51AC), 801D5F20, 801D5F54 (in 801D54A0).
// Time of a match: 12 (mulli counts 3).
void ClearEntry803B6690_801D8208(void) {
    enum { LOCK = 0x805D9944, COUNT = 0x805D993C, TABLE = 0x803B6690 };
    uint32_t key = G_ARG(0);
    g_charge(9);
    uint32_t sp = enter_frame(0x20);
    uint32_t temporary = sp - 0x20 + 8;
    save_reg(31, sp - 4);
    g_set_gpr(31, key);
    uint32_t lock = g_read32(LOCK);
    g_write32(temporary, lock);
    g_set_gpr(3, lock);
    g_call(LOCK_801DC32C);
    g_charge(8);
    uint32_t count = g_read32(COUNT);
    uint32_t i = 0;
    int found = 0;
    for (uint32_t entry = TABLE; i < count; i++, entry += 0x24) {
        g_charge(3);
        if (g_read32(entry + 4) == key) {
            g_charge(12);
            uint32_t offset = i * 0x24;
            uint32_t at = TABLE + offset;
            g_set_gpr(6, offset);
            g_set_gpr(5, 0);
            g_set_gpr(3, g_read32(temporary));
            g_set_gpr(4, at);
            g_write32(at + 4, 0);
            g_write32(at + 8, 0);
            g_write32(at + 0x20, 0);
            g_call_from(UNLOCK_801DC300, 0x801D8278);
            g_charge(1);
            found = 1;
            break;
        }
        g_charge(3);
    }
    if (!found) {
        g_charge(2);
        g_set_gpr(4, i);
        g_set_gpr(3, g_read32(temporary));
        g_call_from(UNLOCK_801DC300, 0x801D8290);
    }
    g_charge(6);
    load_reg(31, sp - 4);
    g_set_gpr(1, sp);
}

// 801D8424: the table of 805D9938's count of 0x10-byte entries at 803B6290; a match
// clears +4, +8, +0xC (r4 = the entry, r5 = 0 at the call). Callers: 24, in
// 801D2D80-801D7B84. Time of a match: 10.
void ClearEntry803B6290_801D8424(void) {
    enum { LOCK = 0x805D9944, COUNT = 0x805D9938, TABLE = 0x803B6290 };
    uint32_t key = G_ARG(0);
    g_charge(9);
    uint32_t sp = enter_frame(0x20);
    uint32_t temporary = sp - 0x20 + 8;
    save_reg(31, sp - 4);
    g_set_gpr(31, key);
    uint32_t lock = g_read32(LOCK);
    g_write32(temporary, lock);
    g_set_gpr(3, lock);
    g_call(LOCK_801DC32C);
    g_charge(8);
    uint32_t count = g_read32(COUNT);
    uint32_t i = 0;
    int found = 0;
    for (uint32_t entry = TABLE; i < count; i++, entry += 0x10) {
        g_charge(3);
        if (g_read32(entry + 4) == key) {
            g_charge(10);
            uint32_t at = TABLE + (i << 4);
            g_set_gpr(5, 0);
            g_set_gpr(4, at);
            g_set_gpr(3, g_read32(temporary));
            g_write32(at + 4, 0);
            g_write32(at + 8, 0);
            g_write32(at + 0xC, 0);
            g_call_from(UNLOCK_801DC300, 0x801D8494);
            g_charge(1);
            found = 1;
            break;
        }
        g_charge(3);
    }
    if (!found) {
        g_charge(2);
        g_set_gpr(4, i);
        g_set_gpr(3, g_read32(temporary));
        g_call_from(UNLOCK_801DC300, 0x801D84AC);
    }
    g_charge(6);
    load_reg(31, sp - 4);
    g_set_gpr(1, sp);
}

// ---------------------------------------------------------------------------------
// Lists of keys under a lock

// The list: +0 the lock word (801DC32C / 801DC300 take its address), +4 the first node,
// the byte +8 a count of users, raised while the list is worked on. A node: +0 and +4
// links (+4 the next), +8 the key.

// 801D986C (list, key): under the lock, finds the first node whose key is key (none
// found leaves node 0, and the code then reads address 0, as the original), unlinks it
// (the +4 of the node at +0 = its +4, the +0 of the node at +4 = its +0, the list's
// first = its +4 when it was first) and frees it with 801968E4. r3 is left the user
// byte as read before it goes down again. Frame 0x10, r31 saved at +0xC and = key, r30
// at +8 and = list. Callers: 801DA5D0 (in 801DA59C), 801DC538 (in 801DC4D4), 801DC718
// (in 801DC6D8). Time: 8, the call, 5; per node 2 (the test) + 3, + 1 when no match;
// 3, + 2; 3, + 2; 3, + 3 and 2 when first; 1, the call, 2, the call, 10.
void ListRemove_801D986C(void) {
    uint32_t list = G_ARG(0), key = G_ARG(1);
    g_charge(8);
    uint32_t sp = enter_frame(0x10);
    save_reg(31, sp - 4);
    g_set_gpr(31, key);
    save_reg(30, sp - 8);
    g_set_gpr(30, list);
    g_call(LOCK_801DC32C);
    g_charge(5);
    g_write8(list + 8, (uint8_t)(g_read8(list + 8) + 1));
    uint32_t node = g_read32(list + 4);
    for (;;) {
        g_charge(2);
        if (node == 0)
            break;
        g_charge(3);
        if (g_read32(node + 8) == key)
            break;
        g_charge(1);
        node = g_read32(node + 4);
    }
    g_charge(3);
    uint32_t r4 = g_read32(node);
    if (r4 != 0) {
        g_charge(2);
        g_write32(r4 + 4, g_read32(node + 4));
    }
    g_charge(3);
    r4 = g_read32(node + 4);
    if (r4 != 0) {
        g_charge(2);
        g_write32(r4, g_read32(node));
    }
    g_charge(3);
    if (node == g_read32(list + 4)) {
        g_charge(3);
        uint32_t next = g_read32(node + 4);
        g_charge(2);
        g_write32(list + 4, next != 0 ? next : 0);
    }
    g_charge(1);
    g_set_gpr(4, r4);
    g_set_gpr(3, node);
    g_call(FREE_801968E4);
    g_charge(2);
    g_set_gpr(3, list);
    g_call(UNLOCK_801DC300);
    g_charge(10);
    uint8_t users = g_read8(list + 8);
    g_write8(list + 8, (uint8_t)(users - 1));
    load_reg(31, sp - 4);
    load_reg(30, sp - 8);
    g_set_gpr(1, sp);
    G_RETURN(users);
}

// 801D9938 (list, key) -> 1 when added, 0 when a node with that key is there already:
// under the lock, looks for the key; when not found a 0xC-byte node from 80196878 with
// key at +8 goes in after the first node (its +4 = the first's +4, its +0 = the first,
// the +0 of the node after = it, the first's +4 = it), or becomes the first node with
// both links 0 when the list is empty. Frame 0x10, r31 saved at +0xC and = list, r30
// at +8 and = key. Callers: 801DA880 (in 801DA690), 801DC94C (in 801DC7CC). Time: 8,
// the call, 5; per node 2 + 3, + 1 when no match; found: 2, the call, 5; added: 2, the
// call, 4, then 8 (+ 1 when there is a node after) and 3, or 6 (empty list); 2, the
// call, 4; 7 at the end.
void ListAddUnique_801D9938(void) {
    uint32_t list = G_ARG(0), key = G_ARG(1);
    g_charge(8);
    uint32_t sp = enter_frame(0x10);
    save_reg(31, sp - 4);
    g_set_gpr(31, list);
    save_reg(30, sp - 8);
    g_set_gpr(30, key);
    g_call(LOCK_801DC32C);
    g_charge(5);
    g_write8(list + 8, (uint8_t)(g_read8(list + 8) + 1));
    uint32_t node = g_read32(list + 4);
    for (;;) {
        g_charge(2);
        if (node == 0)
            break;
        g_charge(3);
        if (g_read32(node + 8) == key) {
            g_charge(2);
            g_set_gpr(3, list);
            g_call_from(UNLOCK_801DC300, 0x801D997C);
            g_charge(5);
            g_write8(list + 8, (uint8_t)(g_read8(list + 8) - 1));
            g_charge(7);
            load_reg(31, sp - 4);
            load_reg(30, sp - 8);
            g_set_gpr(1, sp);
            G_RETURN(0);
            return;
        }
        g_charge(1);
        node = g_read32(node + 4);
    }
    g_charge(2);
    g_set_gpr(3, 0xC);
    g_call(ALLOC_80196878);
    uint32_t added = g_gpr(3);
    g_charge(4);
    g_write32(added + 8, key);
    uint32_t first = g_read32(list + 4);
    uint32_t r4;
    if (first != 0) {
        g_charge(8);
        g_write32(added + 4, g_read32(first + 4));
        g_write32(added, g_read32(list + 4));
        uint32_t after = g_read32(g_read32(list + 4) + 4);
        if (after != 0) {
            g_charge(1);
            g_write32(after, added);
        }
        g_charge(3);
        r4 = g_read32(list + 4);
        g_write32(r4 + 4, added);
    } else {
        g_charge(6);
        g_write32(list + 4, added);
        g_write32(g_read32(list + 4), 0);
        g_write32(g_read32(list + 4) + 4, 0);
        r4 = first;
    }
    g_charge(2);
    g_set_gpr(4, r4);
    g_set_gpr(3, list);
    g_call_from(UNLOCK_801DC300, 0x801D9A04);
    g_charge(4);
    g_write8(list + 8, (uint8_t)(g_read8(list + 8) - 1));
    g_charge(7);
    load_reg(31, sp - 4);
    load_reg(30, sp - 8);
    g_set_gpr(1, sp);
    G_RETURN(1);
}

// ---------------------------------------------------------------------------------
// Memory blocks (the list at 805D9994): +0 and +4 links (+0 the next one, as 801DB424
// walks them), +8 an address, +0xC a size, +0x10 1 when the block is free.

// 801DB330 (block): marks it free (+0x10 = 1); when the block at its +0 is free too,
// adds that one's size to this one's, unlinks it (the +4 of the one at its +0 = its +4,
// the +0 of the one at its +4 = its +0, its links = 0) and frees its record with
// 801968E4; then when the block at its +4 is free, adds this one's size to that one's,
// unlinks this one alike and frees its record. r3 is left as the original leaves it.
// Frame 0x10, r31 saved at +0xC and = block. Callers: 10, in 801D3B5C-801D8E7C. Time:
// 10; + 3; merge: 7, + 2, 3, + 2, 4, the call; then 3; + 3; merge: 7, + 2, 3, + 2, 5,
// the call; 6.
void BlockFree_801DB330(void) {
    uint32_t block = G_ARG(0);
    g_charge(10);
    uint32_t sp = enter_frame(0x10);
    save_reg(31, sp - 4);
    g_set_gpr(31, block);
    g_write32(block + 0x10, 1);
    uint32_t prev = g_read32(block);
    g_set_gpr(3, prev);
    if (prev != 0) {
        g_charge(3);
        if (g_read32(prev + 0x10) == 1) {
            g_charge(7);
            uint32_t mine = g_read32(block + 0xC);
            uint32_t theirs = g_read32(prev + 0xC);
            g_write32(block + 0xC, mine + theirs);
            uint32_t r4 = g_read32(prev);
            if (r4 != 0) {
                g_charge(2);
                g_write32(r4 + 4, g_read32(prev + 4));
            }
            g_charge(3);
            r4 = g_read32(prev + 4);
            if (r4 != 0) {
                g_charge(2);
                g_write32(r4, g_read32(prev));
            }
            g_charge(4);
            g_write32(prev + 4, 0);
            g_write32(prev, 0);
            g_set_gpr(4, r4);
            g_call_from(FREE_801968E4, 0x801DB3A8);
        }
    }
    g_charge(3);
    uint32_t next = g_read32(block + 4);
    if (next != 0) {
        g_charge(3);
        if (g_read32(next + 0x10) == 1) {
            g_charge(7);
            uint32_t theirs = g_read32(next + 0xC);
            uint32_t mine = g_read32(block + 0xC);
            g_write32(next + 0xC, theirs + mine);
            uint32_t r3 = g_read32(block);
            if (r3 != 0) {
                g_charge(2);
                g_write32(r3 + 4, g_read32(block + 4));
            }
            g_charge(3);
            r3 = g_read32(block + 4);
            if (r3 != 0) {
                g_charge(2);
                g_write32(r3, g_read32(block));
            }
            g_charge(5);
            g_set_gpr(4, next);
            g_set_gpr(3, block);
            g_write32(block + 4, 0);
            g_write32(block, 0);
            g_call_from(FREE_801968E4, 0x801DB40C);
        }
    }
    g_charge(6);
    load_reg(31, sp - 4);
    g_set_gpr(1, sp);
}

// 801DB424 (size) -> block: size rounded up to 0x20; walks the list from the word at
// 805D9994 by +0 to the first free block (+0x10 not 0) whose size (+0xC) is at least
// that (unsigned); when its size is larger, a 0x14-byte record from 80196878 takes the
// front: its +0 = the block's +0, its +4 = the block, the +4 of the block at the
// block's +0 = it (when there is one), the block's +0 = it, the block's size goes down
// by the rounded size, the record's +8 = the block's address + its new size, its +0xC
// = the rounded size; the record is the result. Otherwise the block is. The result's
// +0x10 = 0 (in use). With no block found the code reads address 0xC, as the original.
// Frame 0x10, r31 saved at +0xC and = the block, r30 at +8 and = the rounded size.
// Callers: 8, in 801D3B5C-801D8F8C. Time: 9; per block 2 (the test) + 3, then 1 (not
// free) or 3 (+ 1 when too small); 3; + 1 when it fits exactly; else 2, the call, 6,
// + 1, 10; 9.
void BlockTake_801DB424(void) {
    enum { FIRST = 0x805D9994 };
    uint32_t size = (G_ARG(0) + 0x1F) & 0xFFFFFFE0u;
    g_charge(9);
    uint32_t sp = enter_frame(0x10);
    save_reg(31, sp - 4);
    save_reg(30, sp - 8);
    g_set_gpr(30, size);
    uint32_t block = g_read32(FIRST);
    for (;;) {
        g_charge(2);
        if (block == 0)
            break;
        g_charge(3);
        if (g_read32(block + 0x10) != 0) {
            g_charge(3);
            if (g_read32(block + 0xC) >= size)
                break;
        }
        g_charge(1);
        block = g_read32(block);
    }
    g_set_gpr(31, block);
    g_charge(3);
    uint32_t result;
    if (g_read32(block + 0xC) > size) {
        g_charge(2);
        g_set_gpr(3, 0x14);
        g_call(ALLOC_80196878);
        result = g_gpr(3);
        g_charge(6);
        g_write32(result, g_read32(block));
        g_write32(result + 4, block);
        uint32_t before = g_read32(block);
        g_set_gpr(4, before);
        if (before != 0) {
            g_charge(1);
            g_write32(before + 4, result);
        }
        g_charge(10);
        g_write32(block, result);
        g_write32(block + 0xC, g_read32(block + 0xC) - size);
        uint32_t address = g_read32(block + 8);
        uint32_t left = g_read32(block + 0xC);
        g_set_gpr(4, address);
        g_write32(result + 8, address + left);
        g_write32(result + 0xC, size);
    } else {
        g_charge(1);
        result = block;
    }
    g_charge(9);
    g_write32(result + 0x10, 0);
    load_reg(31, sp - 4);
    load_reg(30, sp - 8);
    g_set_gpr(1, sp);
    G_RETURN(result);
}

// 801DB5F8 (address, size): starts the list: the word at 805D9994 = a 0x14-byte record
// from 80196878, 805D99A0 = address; the record's +4 = 0, +0 = 0, +8 = the word at
// 805D99A0, +0xC = size, +0x10 = 1 (free), each through the word at 805D9994 read
// again; then the word at 805D9988 = the word at 805D9990. r3 is left the record (read
// again), r4 the address. Frame 0x10, r31 saved at +0xC and = size, r30 at +8 and =
// address. Caller: 801D9064 (in 801D8F8C). Time: 9, the call, 23.
void BlockListStart_801DB5F8(void) {
    enum { FIRST = 0x805D9994, ADDRESS = 0x805D99A0 };
    uint32_t address = G_ARG(0), size = G_ARG(1);
    g_charge(9);
    uint32_t sp = enter_frame(0x10);
    save_reg(31, sp - 4);
    g_set_gpr(31, size);
    save_reg(30, sp - 8);
    g_set_gpr(30, address);
    g_set_gpr(3, 0x14);
    g_call(ALLOC_80196878);
    g_charge(23);
    uint32_t record = g_gpr(3);
    g_write32(FIRST, record);
    g_write32(ADDRESS, address);
    g_write32(record + 4, 0);
    g_write32(g_read32(FIRST), 0);
    uint32_t a = g_read32(ADDRESS);
    g_write32(g_read32(FIRST) + 8, a);
    g_write32(g_read32(FIRST) + 0xC, size);
    record = g_read32(FIRST);
    g_write32(record + 0x10, 1);
    g_write32(0x805D9988, g_read32(0x805D9990));
    g_set_gpr(4, a);
    load_reg(31, sp - 4);
    load_reg(30, sp - 8);
    g_set_gpr(1, sp);
    G_RETURN(record);
}

// ---------------------------------------------------------------------------------
// Files on the disc

// 801D9D90 (file, path) -> 1 or 0: the word at file + 0x3C = DVDConvertPathToEntrynum
// (path), read back; 0 when it is -1; else 800B1564 (that number, file), 0 when that
// gives 0; else the word at +0x40 = the word at +0x34, and 1. That file + 0 is the
// DVDFileInfo is a guess from the calls. Frame 0x10, r31 saved at +0xC and = file.
// Caller: 801C4F28 (in 801C4D90). Time: 7, the call, 4; -1: 2; else 2, the call, 2, then
// 2 (0) or 3; 6.
void DvdOpenPath_801D9D90(void) {
    uint32_t file = G_ARG(0), path = G_ARG(1);
    g_charge(7);
    uint32_t sp = enter_frame(0x10);
    save_reg(31, sp - 4);
    g_set_gpr(31, file);
    g_set_gpr(3, path);
    g_call(DVD_PATH_TO_ENTRY_800B1270);
    g_charge(4);
    g_write32(file + 0x3C, g_gpr(3));
    uint32_t entry = g_read32(file + 0x3C);
    uint32_t result;
    if ((int32_t)entry == -1) {
        g_charge(2);
        result = 0;
    } else {
        g_charge(2);
        g_set_gpr(3, entry);
        g_set_gpr(4, file);
        g_call(DVD_OPEN_ENTRY_800B1564);
        g_charge(2);
        if ((int32_t)g_gpr(3) == 0) {
            g_charge(2);
            result = 0;
        } else {
            g_charge(3);
            g_write32(file + 0x40, g_read32(file + 0x34));
            result = 1;
        }
    }
    g_charge(6);
    load_reg(31, sp - 4);
    g_set_gpr(1, sp);
    G_RETURN(result);
}

// 801D9DFC (file, flag) -> file: when its word +0x3C is not -1, +0x3C = -1 and
// DVDClose (file); then 801968E4 (file) when (int16) flag > 0. Nothing when file is 0.
// Frame 0x10, r31 saved at +0xC and = flag, r30 at +8 and = file. Caller: 801C1A94 (in
// 801C1A6C). Time: 8; when file is not 0: 3, + 3 and the call, 2, + 2 and the call; 8.
void DvdCloseAndFree_801D9DFC(void) {
    uint32_t file = G_ARG(0), flag = G_ARG(1);
    g_charge(8);
    uint32_t sp = enter_frame(0x10);
    save_reg(31, sp - 4);
    g_set_gpr(31, flag);
    save_reg(30, sp - 8);
    g_set_gpr(30, file);
    if (file != 0) {
        g_charge(3);
        if ((int32_t)g_read32(file + 0x3C) != -1) {
            g_charge(3);
            g_write32(file + 0x3C, 0xFFFFFFFFu);
            g_set_gpr(3, file);
            g_call(DVD_CLOSE_800B16A0);
        }
        g_charge(2);
        if ((int16_t)flag > 0) {
            g_charge(2);
            g_set_gpr(3, file);
            g_call(FREE_801968E4);
        }
    }
    g_charge(8);
    load_reg(31, sp - 4);
    load_reg(30, sp - 8);
    g_set_gpr(1, sp);
    G_RETURN(file);
}

// 801DC5D4 (p) -> 1 or 0: when the word at p + 0x30 is 0, 801D9C1C (the words at p +
// 0x28, + 0x2C, + 0x20, + 0x38, read in that order); when that gives not 0, +0x30 = 1
// and the result is 1; else 0. Frame 0x10, r31 saved at +0xC and = 0 during the call
// (the result so far), r30 at +8 and = p. No direct caller. Time: 10; + 5, the call, 2,
// + 3 when done; 8.
void OpenOnce_801DC5D4(void) {
    uint32_t p = G_ARG(0);
    g_charge(10);
    uint32_t sp = enter_frame(0x10);
    save_reg(31, sp - 4);
    g_set_gpr(31, 0);
    save_reg(30, sp - 8);
    g_set_gpr(30, p);
    uint32_t result = 0;
    if (g_read32(p + 0x30) == 0) {
        g_charge(5);
        uint32_t a = g_read32(p + 0x28), b = g_read32(p + 0x2C);
        uint32_t c = g_read32(p + 0x20), d = g_read32(p + 0x38);
        g_set_gpr(3, a);
        g_set_gpr(4, b);
        g_set_gpr(5, c);
        g_set_gpr(6, d);
        g_call(CALL_801D9C1C);
        g_charge(2);
        if (g_gpr(3) != 0) {
            g_charge(3);
            result = 1;
            g_write32(p + 0x30, 1);
        }
    }
    g_charge(8);
    load_reg(31, sp - 4);
    load_reg(30, sp - 8);
    g_set_gpr(1, sp);
    G_RETURN(result);
}
