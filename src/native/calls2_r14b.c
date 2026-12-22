// Round 14 batch b, second file: functions of 80038448-8003FC84 that call other game
// functions. 80038504 allocates zeroed memory, 8003894C and 80038BE0 build named
// records with it and keep them in a list at 803E9864; 8003B054 and 8003B248 run an
// object's step; 8003C9F4 and 8003CB48 run a step of input handling;
// 8003F0C0, 8003F220 and 8003FC84 walk and update lists of objects. What the records
// are is not known unless a comment says so.
//
// Time and stack frames: as in calls_r14b.c (each function's own blocks, the block with
// a call charged before it; the original's frame built around the calls, callee-saved
// registers as the original has them during each call, argument registers set as the
// original sets them, r3 left as the original leaves it; all are declared INT). Where a
// callee is called from more than one place, every call names its site. `mullw` counts
// 5, `mtlr` 2, `lmw`/`stmw` 11.
#include <stdint.h>

#include "guest/guest.h"
#include "native.h"

enum {
    CALL_800306E8 = 0x800306E8,             // () -> byte: not native
    CALL_8008BEE8 = 0x8008BEE8,             // (byte, 1, 100000): not native
    CALL_8008B254 = 0x8008B254,             // (): not native
    CALL_8008B368 = 0x8008B368,             // (0, 0x20000, word, 0x20000, 100000, 4, 0xC)
    CALL_8008BDB8 = 0x8008BDB8,             // (byte, 0, 0): not native
    CALL_8008BBE0 = 0x8008BBE0,             // (size, 0) -> address or 0: not native
    CALL_80038500 = 0x80038500,             // (0, 801FA438): not native (an error report?)
    FILL_80003100 = 0x80003100,             // (to, byte, size): not native
    ALLOC_ZEROED_80038504 = 0x80038504,     // AllocZeroed_80038504 (in this file)
    STRLEN_800187A0 = 0x800187A0,           // strlen, by its symbol
    STRCPY_800186E8 = 0x800186E8,           // strcpy, by its symbol
    CALL_8003881C = 0x8003881C,             // (record, a, b, c): not native
    CALL_80038B48 = 0x80038B48,             // (a, ...) -> address or 0: not native
    CALL_800389D0 = 0x800389D0,             // (address): not native
    NEW_NAMED_RECORD_8003894C = 0x8003894C, // NewNamedRecord_8003894C (in this file)
    CALL_800472D8 = 0x800472D8,             // (object): not native
    CALL_8004731C = 0x8004731C,             // (object) -> byte: not native
    BYTE_805D877C_8005E9D0 = 0x8005E9D0,    // GetByte805D877C (native)
    CALL_80139470 = 0x80139470,             // (): not native
    CALL_80111F8C = 0x80111F8C,             // (): not native
    CALL_80113018 = 0x80113018,             // (): not native
    FLAG14_OFF_CALL8_80133F78 = 0x80133F78, // Flag14OffCall8_80133F78 (native)
    FLAG14_ON_CALL4_80133F20 = 0x80133F20,  // Flag14OnCall4_80133F20 (native)
    CALL_80058C64 = 0x80058C64,             // (object, record) -> word: not native
    CALL_8003FD3C = 0x8003FD3C,             // (word): not native
    STEP_8003B054 = 0x8003B054,             // ObjectStep_8003B054 (in this file)
    CALL_8004988C = 0x8004988C,             // (word) -> byte: not native
    CALL_8003B140 = 0x8003B140,             // (object): not native
    CALL_800713CC = 0x800713CC,             // (word) -> byte: not native
    CALL_80034ED8 = 0x80034ED8,
    CALL_80034F78 = 0x80034F78,
    CALL_80044134 = 0x80044134,             // (byte) -> word: not native
    CALL_80043CF4 = 0x80043CF4,             // (byte, word): not native
    CALL_80053A84 = 0x80053A84,             // (): not native
    CALL_8007122C = 0x8007122C,             // (word): not native
    UPDATE_SEQUENCE_8003C9F4 = 0x8003C9F4,  // in this file
    FIELD14_OR_NULL_8009681C = 0x8009681C,  // Field14OrNull_8009681C (native)
    SELF_8003F0C0 = 0x8003F0C0,
    CALL_80096628 = 0x80096628,             // (node): not native
    CALL_800311F8 = 0x800311F8,             // (object or 0) -> byte: not native
    CALL_8004DB58 = 0x8004DB58,             // (object or 0) -> byte: not native
    CALL_8003F834 = 0x8003F834,             // (object or 0, 1): not native
    CALL_8003F640 = 0x8003F640,             // (node): not native
    SETTLE_8003FC84 = 0x8003FC84,           // in this file
    GET_FIELD0C_OR_ZERO_8004ED44 = 0x8004ED44,  // GetField0COrZero (native)
    CALL_800577B8 = 0x800577B8,             // (word, node): not native
    CALL_8003F72C = 0x8003F72C,             // (node, 4): not native
    CALL_80190170 = 0x80190170,             // (word, word): not native

    STATE_803E7C0C = 0x803E7C0C,            // a large block of game state
    STATE_803E7AF0 = 0x803E7AF0,
    RECORDS_803E9764 = 0x803E9764,          // +0x100: a list of records (first, last,
                                            // count at +0x100, +0x104, +0x108)
    BYTE_805D7060 = 0x805D7060,             // r13 - 0x7F20
    WORD_805D70B4 = 0x805D70B4,             // r13 - 0x7ECC
    BYTES_805D85B8 = 0x805D85B8,            // r13 - 0x69C8: a byte table
    BYTE_805D85C0 = 0x805D85C0,             // r13 - 0x69C0
    BYTE_805D85E0 = 0x805D85E0,             // r13 - 0x69A0
    BYTE_805D85E1 = 0x805D85E1,             // r13 - 0x699F
    WORD_805D87A0 = 0x805D87A0,             // r13 - 0x67E0
    TABLE_80431860 = 0x80431860,            // words, indexed by the byte at 805D7060
};

#define R8 g_read8
#define R16 g_read16
#define R32 g_read32
#define W8 g_write8
#define W16 g_write16
#define W32 g_write32

// ---------------------------------------------------------------------------------
// Frames (as in calls_r14b.c)

static uint32_t enter_frame(uint32_t size) {
    uint32_t sp = g_gpr(1);
    W32(sp - size, sp);
    W32(sp + 4, g_lr());
    g_set_gpr(1, sp - size);
    return sp;
}
static void save_reg(int n, uint32_t slot) { W32(slot, g_gpr(n)); }
static void load_reg(int n, uint32_t slot) { g_set_gpr(n, R32(slot)); }
static void save_regs_from(int first, uint32_t slot) {
    for (int n = first; n <= 31; n++) W32(slot + 4 * (uint32_t)(n - first), g_gpr(n));
}
static void load_regs_from(int first, uint32_t slot) {
    for (int n = first; n <= 31; n++) g_set_gpr(n, R32(slot + 4 * (uint32_t)(n - first)));
}
static void set_r3(uint32_t v) { g_set_gpr(3, v); }

// Takes `node` out of its list: next node at node + off, previous at + off + 4, the
// list at + off + 8; the list's first node at +0, last at +4 and count at +8. Time: 3,
// 2 with a next node, 3, 2 with a previous one, 3; with a list 7, 2 when the node is
// its first, 4, 2 when it is its last.
static void unlink_node(uint32_t node, uint32_t off) {
    g_charge(3);
    uint32_t next = R32(node + off);
    if (next != 0) {
        g_charge(2);
        W32(next + off + 4, R32(node + off + 4));
    }
    g_charge(3);
    uint32_t prev = R32(node + off + 4);
    if (prev != 0) {
        g_charge(2);
        W32(prev + off, R32(node + off));
    }
    g_charge(3);
    uint32_t list = R32(node + off + 8);
    if (list != 0) {
        g_charge(7);
        W32(list + 8, R32(list + 8) - 1);
        uint32_t l = R32(node + off + 8);
        if (R32(l) == node) {
            g_charge(2);
            W32(l, R32(node + off));
        }
        g_charge(4);
        l = R32(node + off + 8);
        if (R32(l + 4) == node) {
            g_charge(2);
            W32(l + 4, R32(node + off + 4));
        }
    }
}

// ---------------------------------------------------------------------------------

// 80038448 (): when the byte at 805D7060 is 0xFF, it becomes 800306E8 (); then
// 8008BEE8 (that byte, 1, 100000), 8008B254 (), 8008B368 (0, 0x20000, the word of the
// table at 80431860 for that byte, 0x20000, 100000, 4, 0xC); then the words 803E9864,
// 803E9868, 803E986C (the record list of 80038BE0: first, last, count) = 0 and the
// bytes 805D85B9 = 1, 805D85BA = 2, 805D85BB to 805D85BE = 4. By the arguments, a
// memory heap of 0x20000 bytes set up for the records; a guess. Caller: 8003C128 (in
// 8003C0D0), once at start-up. Frame 0x10, nothing saved. r3 = 2 at the end. Time: 6,
// 1 and 1 when the byte is 0xFF, 5, 1, 12, 21.
void InitRecordHeap_80038448(void) {
    g_charge(6);
    uint32_t sp = enter_frame(0x10);
    if (R8(BYTE_805D7060) == 0xFF) {
        g_charge(1);
        g_call(CALL_800306E8);
        g_charge(1);
        W8(BYTE_805D7060, (uint8_t)g_gpr(3));
    }
    g_charge(5);
    set_r3(R8(BYTE_805D7060));
    g_set_gpr(5, 0x186A0);
    g_set_gpr(4, 1);
    g_call(CALL_8008BEE8);
    g_charge(1);
    g_call(CALL_8008B254);
    g_charge(12);
    uint32_t b = R8(BYTE_805D7060);
    g_set_gpr(4, b);
    set_r3(0);
    g_set_gpr(5, R32(TABLE_80431860 + ((b << 2) & 0x3FC)));
    g_set_gpr(7, 0x186A0);
    g_set_gpr(6, 0x20000);
    g_set_gpr(8, 4);
    g_set_gpr(9, 0xC);
    g_call(CALL_8008B368);
    g_charge(21);
    const uint32_t r6 = RECORDS_803E9764;
    W32(r6 + 0x100, 0);
    W32(r6 + 0x104, 0);
    W32(r6 + 0x108, 0);
    W8(BYTES_805D85B8 + 1, 1);
    W8(BYTES_805D85B8 + 2, 2);
    W8(BYTES_805D85B8 + 3, 4);
    W8(BYTES_805D85B8 + 4, 4);
    W8(BYTES_805D85B8 + 5, 4);
    W8(BYTES_805D85B8 + 6, 4);
    set_r3(2);
    g_set_gpr(4, BYTES_805D85B8);
    g_set_gpr(5, 1);
    g_set_gpr(6, r6);
    g_set_gpr(7, 0);
    g_set_gpr(1, sp);
}

// 80038504 (size) -> address: 8008BDB8 (the byte at 805D7060, 0, 0), then p = 8008BBE0
// (size, 0); when p is 0, 80038500 (0, 801FA438), else 80003100 (p, 0, size), which
// fills p with zeros. Returns p. An allocation from the heap 80038448 set up; a guess
// from the calls. Callers: 80038970, 80038988 (in 8003894C), 80038C44 (in 80038BE0),
// 80039010, 80039064, 80039178, 800391DC (in 80038F30), 8003A59C, 8003A624, 8003A7DC,
// 8003A8A8 (in 8003A280). Frame 0x10: r31 at +0xC (= p after the allocation), r30 at
// +8 (= size). Time: 10, 3, 2, then 4 and 1 or 3, then 8.
void AllocZeroed_80038504(void) {
    uint32_t size = G_ARG(0);
    g_charge(10);
    uint32_t sp = enter_frame(0x10);
    uint32_t f = sp - 0x10;
    g_set_gpr(4, 0);
    g_set_gpr(5, 0);
    save_reg(31, f + 0xC);
    save_reg(30, f + 8);
    g_set_gpr(30, size);
    set_r3(R8(BYTE_805D7060));
    g_call(CALL_8008BDB8);
    g_charge(3);
    set_r3(size);
    g_set_gpr(4, 0);
    g_call(CALL_8008BBE0);
    g_charge(2);
    uint32_t p = g_gpr(3);
    g_set_gpr(31, p);
    if (p == 0) {
        g_charge(4);
        g_set_gpr(4, 0x801FA438);
        set_r3(0);
        g_call(CALL_80038500);
        g_charge(1);
    } else {
        g_charge(3);
        g_set_gpr(5, size);
        g_set_gpr(4, 0);
        g_call(FILL_80003100);
    }
    g_charge(8);
    set_r3(p);
    load_reg(31, f + 0xC);
    load_reg(30, f + 8);
    g_set_gpr(1, sp);
}

// 8003894C (name, a, b, c) -> record: record = AllocZeroed (0x18); its word +0xC =
// AllocZeroed (strlen (name) + 1), into which the name is copied (strcpy); word +0x14 =
// 0; then 8003881C (record, a, b, c). Returns the record. Caller: 80038C24 (in
// 80038BE0). Frame 0x20: r27-r31 by stmw at +0xC, = name, a, b, c, and the record from
// the second call on. Time: 20, 4, 2, 4, 7, 17.
void NewNamedRecord_8003894C(void) {
    uint32_t name = G_ARG(0), a = G_ARG(1), b = G_ARG(2), c = G_ARG(3);
    g_charge(20);
    uint32_t sp = enter_frame(0x20);
    uint32_t f = sp - 0x20;
    save_regs_from(27, f + 0xC);
    g_set_gpr(27, name);
    g_set_gpr(28, a);
    g_set_gpr(29, b);
    g_set_gpr(30, c);
    set_r3(0x18);
    g_call_from(ALLOC_ZEROED_80038504, 0x80038970);
    g_charge(4);
    uint32_t rec = g_gpr(3);
    set_r3(name);
    g_set_gpr(31, rec);
    g_call(STRLEN_800187A0);
    g_charge(2);
    set_r3(g_gpr(3) + 1);
    g_call_from(ALLOC_ZEROED_80038504, 0x80038988);
    g_charge(4);
    W32(rec + 0xC, g_gpr(3));
    g_set_gpr(4, name);
    set_r3(R32(rec + 0xC));
    g_call(STRCPY_800186E8);
    g_charge(7);
    W32(rec + 0x14, 0);
    set_r3(rec);
    g_set_gpr(4, a);
    g_set_gpr(5, b);
    g_set_gpr(6, c);
    g_call(CALL_8003881C);
    g_charge(17);
    set_r3(rec);
    load_regs_from(27, f + 0xC);
    g_set_gpr(1, sp);
}

// 80038BE0 (name, kind, n, d, e): when 80038B48 (name, ...) finds something, 800389D0
// (it), which by the shape removes the record of that name first (a guess); then
// record = NewNamedRecord (name, d, e, kind); its byte +0x11 = n; when n is not 1, its
// word +0x14 = AllocZeroed (the byte of the table at 805D85B8 for kind, times n: room
// for n elements of that size). Then the record (links: next +0, previous +4, list +8)
// is taken out of its list and put at the tail of the list at 803E9864 (first +0, last
// +4, count +8). Callers: 800395E0 (in 800395A8), 80039640 (in 80039608), 8003A440 (in
// 8003A280), 80122C14 (in 80122B8C), 80122DA4, 80122DBC (in 80122CF8). Frame 0x20:
// r27-r31 by stmw at +0xC: name, kind, n, d, e, then r31 = the record. r3 = the list's
// count before. Time: 20, 2, 1 when found, 5, 4, 8 (mullw 5) and 1 when n is not 1;
// the unlink (3, 2, 3, 2, 3, 7, 2, 4, 2); 14, 2, 22.
void AddNamedRecord_80038BE0(void) {
    uint32_t name = G_ARG(0), kind = G_ARG(1), n = G_ARG(2), d = G_ARG(3), e = G_ARG(4);
    g_charge(20);
    uint32_t sp = enter_frame(0x20);
    uint32_t f = sp - 0x20;
    save_regs_from(27, f + 0xC);
    g_set_gpr(27, name);
    g_set_gpr(28, kind);
    g_set_gpr(29, n);
    g_set_gpr(30, d);
    g_set_gpr(31, e);
    g_call(CALL_80038B48);
    g_charge(2);
    if (g_gpr(3) != 0) {
        g_charge(1);
        g_call(CALL_800389D0);
    }
    g_charge(5);
    set_r3(name);
    g_set_gpr(4, d);
    g_set_gpr(5, e);
    g_set_gpr(6, kind);
    g_call(NEW_NAMED_RECORD_8003894C);
    g_charge(4);
    uint32_t rec = g_gpr(3);
    W8(rec + 0x11, (uint8_t)n);
    g_set_gpr(31, rec);
    if (n != 1) {
        g_charge(8);
        uint32_t size = R8(BYTES_805D85B8 + kind);
        set_r3(size * n);
        g_call_from(ALLOC_ZEROED_80038504, 0x80038C44);
        g_charge(1);
        W32(rec + 0x14, g_gpr(3));
    }
    unlink_node(rec, 0);
    g_charge(14);
    const uint32_t base = RECORDS_803E9764, list = RECORDS_803E9764 + 0x100;
    W32(rec + 0, 0);
    W32(rec + 4, 0);
    W32(rec + 8, 0);
    W32(rec + 0, 0);
    W32(rec + 4, R32(base + 0x104));
    W32(rec + 8, list);
    g_charge(2);
    if (R32(base + 0x100) == 0)
        W32(list, rec);
    else
        W32(R32(base + 0x104), rec);
    g_charge(22);
    W32(base + 0x104, rec);
    uint32_t count = R32(base + 0x108);
    W32(base + 0x108, count + 1);
    set_r3(count);
    g_set_gpr(4, base);
    load_regs_from(27, f + 0xC);
    g_set_gpr(1, sp);
}

// 8003B054 (object): 800472D8 (object); when 8004731C (object) gives a byte not 0 and
// the word at (the word at object + 4) + 0xC is a record r whose word +0 is not 0, and
// r's byte +9 is set or GetByte805D877C is 0: with h the word at object + 4, the half-
// word +0x158 of the word at h + 0 (when that is not 0) goes up by one, and the byte at
// 805D85C0 = that half-word (0 when the word is 0); then 80139470, 80111F8C, 80113018;
// then when Flag14OffCall8 (object) gives a byte 0 and r (read again) and its word +0
// are not 0, Flag14OnCall4 (object). One step of an object; the rest is not known.
// Caller: 8003B2D8 (in 8003B248). Frame 0x10: r31 at +0xC (= object). r3 as the
// original leaves it. Time: 6, 2, 2, 4, 3, 3, then 1 and 2 when the byte +9 is 0; 4, 3
// when there is a word; 4, then 2 or 1; 2, 1, 1, 2, 2, 4, 3, 2; 6 at the end.
void ObjectStep_8003B054(void) {
    uint32_t obj = G_ARG(0);
    g_charge(6);
    uint32_t sp = enter_frame(0x10);
    uint32_t f = sp - 0x10;
    save_reg(31, f + 0xC);
    g_set_gpr(31, obj);
    g_call(CALL_800472D8);
    g_charge(2);
    set_r3(obj);
    g_call(CALL_8004731C);
    g_charge(2);
    if ((g_gpr(3) & 0xFF) != 0) {
        g_charge(4);
        uint32_t r = R32(R32(obj + 4) + 0xC);
        set_r3(r);
        if (r != 0) {
            g_charge(3);
            if (R32(r) != 0) {
                g_charge(3);
                int go = 1;
                if (R8(r + 9) == 0) {
                    g_charge(1);
                    g_call(BYTE_805D877C_8005E9D0);
                    g_charge(2);
                    if ((g_gpr(3) & 0xFF) != 0) go = 0;
                }
                if (go) {
                    g_charge(4);
                    uint32_t h = R32(obj + 4);
                    set_r3(h);
                    uint32_t w = R32(h);
                    g_set_gpr(4, w);
                    if (w != 0) {
                        g_charge(3);
                        uint16_t v = R16(w + 0x158);
                        set_r3(v);
                        W16(w + 0x158, (uint16_t)(v + 1));
                    }
                    g_charge(4);
                    uint32_t w2 = R32(R32(obj + 4));
                    set_r3(w2);
                    uint8_t count;
                    if (w2 != 0) {
                        g_charge(2);
                        count = (uint8_t)R16(w2 + 0x158);
                    } else {
                        g_charge(1);
                        count = 0;
                    }
                    g_charge(2);
                    W8(BYTE_805D85C0, count);
                    g_call(CALL_80139470);
                    g_charge(1);
                    g_call(CALL_80111F8C);
                    g_charge(1);
                    g_call(CALL_80113018);
                    g_charge(2);
                    set_r3(obj);
                    g_call(FLAG14_OFF_CALL8_80133F78);
                    g_charge(2);
                    if ((g_gpr(3) & 0xFF) == 0) {
                        g_charge(4);
                        uint32_t r2 = R32(R32(obj + 4) + 0xC);
                        set_r3(r2);
                        if (r2 != 0) {
                            g_charge(3);
                            if (R32(r2) != 0) {
                                g_charge(2);
                                set_r3(obj);
                                g_call(FLAG14_ON_CALL4_80133F20);
                            }
                        }
                    }
                }
            }
        }
    }
    g_charge(6);
    load_reg(31, f + 0xC);
    g_set_gpr(1, sp);
}

// 8003B248 (object): with r = the word at (the word at object + 4) + 4 and w = r's
// word +0x20: nothing when the word at 805D87A0 is not 0 or r's word +0 is -1. When w
// has bit 0x20000 and 80058C64 (object, r) is not 0: 8003FD3C (the word at object + 4),
// done. Nothing either when w & 0x1800 is 0x1800. When w has neither 0x10000 nor (0x80000
// with bit 7 of r's byte +0x29 clear... that is: 0x80000 clear, or bit 7 clear) :
// ObjectStep_8003B054 (object), then r and w read again (w only when r is not 0). Then,
// when r is not 0, w has no 0x8000, (w has no 0x400000 or bit 7 of r's byte +0x29 is
// clear), and GetByte805D877C is 0: 8003B140 (object), unless the word at (the word at
// object + 4) + 0x10 is not 0 and 8004988C (it) gives a byte not 0. The per-frame step
// of an object; the flag bits' meanings are not known. Caller: 80036938 (in 800366F0).
// Frame 0x20: r31 at +0x1C (= object), r30 at +0x18 (= w), r29 at +0x14 (= r). r3 as
// the original leaves it. Time: 13, 3, 3, 1, 2, 2, 1; 3, 2, 2, 3, 2, 4, 1; 2, 2, 2, 3,
// 1, 2, 4, then 1, 2, 2, 1 or 2; 8 at the end.
void ObjectFrame_8003B248(void) {
    uint32_t obj = G_ARG(0);
    g_charge(13);
    uint32_t sp = enter_frame(0x20);
    uint32_t f = sp - 0x20;
    save_reg(31, f + 0x1C);
    g_set_gpr(31, obj);
    save_reg(30, f + 0x18);
    save_reg(29, f + 0x14);
    uint32_t g = R32(WORD_805D87A0);
    uint32_t r = R32(R32(obj + 4) + 4);
    g_set_gpr(4, r);
    g_set_gpr(29, r);
    if (g != 0) goto end;
    g_charge(3);
    if (R32(r) == 0xFFFFFFFFu) goto end;
    g_charge(3);
    uint32_t w = R32(r + 0x20);
    g_set_gpr(30, w);
    if (w & 0x20000) {
        g_charge(1);
        g_call(CALL_80058C64);
        g_charge(2);
        if (g_gpr(3) != 0) {
            g_charge(2);
            set_r3(R32(obj + 4));
            g_call(CALL_8003FD3C);
            g_charge(1);
            goto end;
        }
    }
    g_charge(3);
    if ((w & 0x1800) == 0x1800) goto end;
    g_charge(2);
    if ((w & 0x10000) == 0) {
        g_charge(2);
        int step = 1;
        if (w & 0x80000) {
            g_charge(3);
            if (R8(r + 0x29) & 0x80) step = 0;
        }
        if (step) {
            g_charge(2);
            set_r3(obj);
            g_call(STEP_8003B054);
            g_charge(4);
            uint32_t h = R32(obj + 4);
            set_r3(h);
            r = R32(h + 4);
            g_set_gpr(29, r);
            if (r != 0) {
                g_charge(1);
                w = R32(r + 0x20);
                g_set_gpr(30, w);
            }
        }
    }
    g_charge(2);
    if (r == 0) goto end;
    g_charge(2);
    if (w & 0x8000) goto end;
    g_charge(2);
    if (w & 0x400000) {
        g_charge(3);
        if (R8(r + 0x29) & 0x80) goto end;
    }
    g_charge(1);
    g_call(BYTE_805D877C_8005E9D0);
    g_charge(2);
    if ((g_gpr(3) & 0xFF) != 0) goto end;
    g_charge(4);
    {
        uint32_t x = R32(R32(obj + 4) + 0x10);
        set_r3(x);
        if (x != 0) {
            g_charge(1);
            g_call(CALL_8004988C);
            g_charge(2);
            if ((g_gpr(3) & 0xFF) != 0) goto end;
            g_charge(2);
            set_r3(obj);
            g_call_from(CALL_8003B140, 0x8003B340);
            g_charge(1);
        } else {
            g_charge(2);
            set_r3(obj);
            g_call_from(CALL_8003B140, 0x8003B34C);
        }
    }
end:
    g_charge(8);
    load_reg(31, f + 0x1C);
    load_reg(30, f + 0x18);
    load_reg(29, f + 0x14);
    g_set_gpr(1, sp);
}

// 8003C9F4 (): when 800713CC (the word at 803E7AF0) gives byte 1, 80034ED8 () and
// 80034F78 (). Then, when 800713CC (the word at 803E7BC0) gives byte 1 and w = the word
// at 803E7C0C + 0x614 is not 0: with i the byte at 805D85E0 and the flag byte 805D85E1:
// when i is not 0 and the flag is 0, s + 0x610 = w and the flag = 1. Otherwise i goes up
// by one (stored as a byte); when it is below (signed) the word at s + 0x5E4: the flag
// = 0, and with x = 80044134 (i): when x is 0, i = 0; else 80043CF4 (0, x), and when i
// is 1, 80043CF4 (1, the word at s + 0x610) and s + 0x614 = s + 0x610; then s + 0x610 =
// 80044134 (i). When it is not below: s + 0x610 = w, 80043CF4 (0, w), i = 0. By its
// caller (IPT_ReadControllers) something stepped through with input; a guess. Caller:
// 8003CB74 (in 8003CB48). Frame 0x10: r31 at +0xC (= 803E7C0C from the second
// 80043CF4 call on), r30 at +8 (= 803E7C0C from the first test of w on). r3 as the
// original leaves it. Time: 9, 5, 1, 1; 4, 3, 5, 3, 3, 4; 9, 3, 2, 3, 3, 5, 2, 2, 4;
// 3; 3, 2; 7 at the end.
// NOT LISTED in natives.def: in the recorded runs both 800713CC tests fail on every
// call, so nothing but the frame is written and no other callee runs (round 14; every
// path read against the original by the writer and a reviewer).
void UpdateSequence_8003C9F4(void) {
    const uint32_t s = STATE_803E7C0C;
    g_charge(9);
    uint32_t sp = enter_frame(0x10);
    uint32_t f = sp - 0x10;
    save_reg(31, f + 0xC);
    save_reg(30, f + 8);
    set_r3(R32(STATE_803E7AF0));
    g_call_from(CALL_800713CC, 0x8003CA14);
    g_charge(5);
    if ((g_gpr(3) & 0xFF) == 1) {
        g_charge(1);
        g_call(CALL_80034ED8);
        g_charge(1);
        g_call(CALL_80034F78);
    }
    g_charge(4);
    set_r3(R32(STATE_803E7AF0 + 0xD0));
    g_call_from(CALL_800713CC, 0x8003CA40);
    g_charge(3);
    if ((g_gpr(3) & 0xFF) != 1) goto end;
    g_charge(5);
    set_r3(0x803E0000);
    g_set_gpr(30, s);
    uint32_t w = R32(s + 0x614);
    g_set_gpr(4, w);
    if (w == 0) goto end;
    g_charge(3);
    if (R8(BYTE_805D85E0) != 0) {
        g_charge(3);
        if (R8(BYTE_805D85E1) == 0) {
            g_charge(4);
            W32(s + 0x610, w);
            W8(BYTE_805D85E1, 1);
            goto end;
        }
    }
    g_charge(9);
    uint32_t r6 = (uint32_t)R8(BYTE_805D85E0) + 1;
    uint8_t i = (uint8_t)r6;
    g_set_gpr(6, r6);
    g_set_gpr(5, s);
    int32_t limit = (int32_t)R32(s + 0x5E4);
    set_r3(i);
    W8(BYTE_805D85E0, i);
    if ((int32_t)i < limit) {
        g_charge(3);
        W8(BYTE_805D85E1, 0);
        g_call_from(CALL_80044134, 0x8003CAB8);
        g_charge(2);
        uint32_t x = g_gpr(3);
        if (x == 0) {
            g_charge(3);
            W8(BYTE_805D85E0, 0);
            goto end;
        }
        g_charge(3);
        g_set_gpr(4, x);
        set_r3(0);
        g_call_from(CALL_80043CF4, 0x8003CACC);
        g_charge(3);
        if (R8(BYTE_805D85E0) == 1) {
            g_charge(5);
            set_r3(1);
            g_set_gpr(31, s);
            g_set_gpr(4, R32(s + 0x610));
            g_call_from(CALL_80043CF4, 0x8003CAEC);
            g_charge(2);
            W32(s + 0x614, R32(s + 0x610));
        }
        g_charge(2);
        set_r3(R8(BYTE_805D85E0));
        g_call_from(CALL_80044134, 0x8003CAFC);
        g_charge(4);
        g_set_gpr(4, s);
        W32(s + 0x610, g_gpr(3));
    } else {
        g_charge(3);
        W32(s + 0x610, w);
        set_r3(0);
        g_call_from(CALL_80043CF4, 0x8003CB24);
        g_charge(2);
        W8(BYTE_805D85E0, 0);
    }
end:
    g_charge(7);
    load_reg(31, f + 0xC);
    load_reg(30, f + 8);
    g_set_gpr(1, sp);
}

// 8003CB48 IPT_ReadControllers (): 80053A84 (); then, when the byte at 803E7C0C + 0x5B
// is 0, 8007122C (the word at 803E7C0C + 0x6C) and UpdateSequence_8003C9F4 (). The name
// is the binary's symbol. No direct caller (reached through a pointer). Frame 0x10,
// nothing saved. r3 as the original leaves it (803E7C0C when the byte is set). Time: 4,
// 5, then 2 and 1 when the byte is 0; 5.
void IPT_ReadControllers(void) {
    const uint32_t s = STATE_803E7C0C;
    g_charge(4);
    uint32_t sp = enter_frame(0x10);
    g_call(CALL_80053A84);
    g_charge(5);
    set_r3(s);
    if (R8(s + 0x5B) == 0) {
        g_charge(2);
        set_r3(R32(s + 0x6C));
        g_call(CALL_8007122C);
        g_charge(1);
        g_call(UPDATE_SEQUENCE_8003C9F4);
    }
    g_charge(5);
    g_set_gpr(1, sp);
}

// The object a node holds: the word at node + 4 when node's word +0 is 2, else 0, with
// the time of the original's test (3, then 1 or 2).
static uint32_t node_object(uint32_t node) {
    g_charge(3);
    if (R32(node) == 2) {
        g_charge(1);
        return R32(node + 4);
    }
    g_charge(2);
    return 0;
}

// 8003F0C0 (node): first itself for each child of node (first at node + 8, next taken
// with Field14OrNull before the child is handled), then 80096628 (node). Then, when
// node is of kind 2 (o = its word +4): when 800311F8 (o) gives byte 0: 8003F834 (o, 1)
// when 8004DB58 (o) gives a byte not 0, else 8003F640 (node). Then, node (read again)
// being of kind 2, when 800311F8 (o) gives 0 and 8004DB58 (o) not 0, 8003F834 (o, 1).
// Each test of the kind reads node's word +0 again (o, else 0). Callers: 8003C6BC (in
// 8003C624), and itself. Frame 0x20: r31 at +0x1C (= the child), r30 at +0x18 (= the
// next child), r29 at +0x14 (= node). r3 as the original leaves it. Time: 10, 2; per
// child 2 (the test), 2, 3, 1; 2, 2, 3, then 1 when not kind 2, else 2, 1, 1, 2, then
// 3, 1 or 2, 1, 2, then 3 and 1 or 2, 2, 1, or 2; then 3, 1, 1, 1, 2, 3, 1 or 2, 1, 2,
// 3, 1 or 2, 2; 8 at the end.
void UpdateNodeTree_8003F0C0(void) {
    uint32_t node = G_ARG(0);
    g_charge(10);
    uint32_t sp = enter_frame(0x20);
    uint32_t f = sp - 0x20;
    save_reg(31, f + 0x1C);
    save_reg(30, f + 0x18);
    save_reg(29, f + 0x14);
    g_set_gpr(29, node);
    uint32_t child = R32(node + 8);
    set_r3(child);
    g_set_gpr(31, child);
    g_call_from(FIELD14_OR_NULL_8009681C, 0x8003F0E4);
    g_charge(2);
    uint32_t next = g_gpr(3);
    g_set_gpr(30, next);
    for (;;) {
        g_charge(2);
        if (child == 0) break;
        g_charge(2);
        set_r3(child);
        g_call_from(SELF_8003F0C0, 0x8003F0F4);
        g_charge(3);
        child = next;
        g_set_gpr(31, child);
        set_r3(next);
        g_call_from(FIELD14_OR_NULL_8009681C, 0x8003F100);
        g_charge(1);
        next = g_gpr(3);
        g_set_gpr(30, next);
    }
    g_charge(2);
    set_r3(node);
    g_call(CALL_80096628);
    g_charge(3);
    if (R32(node) != 2) {
        g_charge(1);
    } else {
        // The first test of the kind is the one above; the block after it tests it once
        // more (2), then the object is loaded (1).
        g_charge(2);
        g_charge(1);
        set_r3(R32(node + 4));
        g_charge(1);
        g_call_from(CALL_800311F8, 0x8003F13C);
        g_charge(2);
        if ((g_gpr(3) & 0xFF) == 0) {
            set_r3(node_object(node));
            g_charge(1);
            g_call_from(CALL_8004DB58, 0x8003F160);
            g_charge(2);
            if ((g_gpr(3) & 0xFF) != 0) {
                set_r3(node_object(node));
                g_charge(2);
                g_set_gpr(4, 1);
                g_call_from(CALL_8003F834, 0x8003F188);
                g_charge(1);
            } else {
                g_charge(2);
                set_r3(node);
                g_call(CALL_8003F640);
            }
        }
    }
    g_charge(3);
    if (R32(node) == 2) {
        g_charge(1);
        g_charge(1);
        set_r3(R32(node + 4));
        g_charge(1);
        g_call_from(CALL_800311F8, 0x8003F1B4);
        g_charge(2);
        if ((g_gpr(3) & 0xFF) == 0) {
            set_r3(node_object(node));
            g_charge(1);
            g_call_from(CALL_8004DB58, 0x8003F1D8);
            g_charge(2);
            if ((g_gpr(3) & 0xFF) != 0) {
                set_r3(node_object(node));
                g_charge(2);
                g_set_gpr(4, 1);
                g_call_from(CALL_8003F834, 0x8003F200);
            }
        }
    }
    g_charge(8);
    load_reg(31, f + 0x1C);
    load_reg(30, f + 0x18);
    load_reg(29, f + 0x14);
    g_set_gpr(1, sp);
}

// 8003F220 (object): walks the list whose first link is the word at (the word at
// object + 4) + 0 (link: +0 the node, +4 the next link, + 8 the previous, + 0xC the
// list: first +0, last +4, count +8). For each link l: the link kept from the step
// before (if any) is taken out of its list and its three words zeroed; then for l's node
// n (o = its word +4 when of kind 2, else 0): when 8004DB58 (o) gives a byte not 0,
// nothing is kept; else SettleObject_8003FC84 (o, read again) and l is kept. After the
// walk the kept link is taken out the same way. So every link whose node is not
// flagged by 8004DB58 is handled and removed; what the lists are is not known. Caller:
// 8003C734 (in 8003C624). Frame 0x20: r31 at +0x1C (= l), r30 at +0x18 (= the kept
// link, 0 at first), r29 at +0x14 (= n). r3 as the original leaves it. Time: 10; per
// link 2 (the test), 2, the unlink and 4 when one is kept, 5, 1 or 2, 1, 2, then 2, or
// 3, 1 or 2, 1; 1; 2, 2, the unlink and 4; 8 at the end.
void SettleListedObjects_8003F220(void) {
    uint32_t obj = G_ARG(0);
    g_charge(10);
    uint32_t sp = enter_frame(0x20);
    uint32_t f = sp - 0x20;
    save_reg(31, f + 0x1C);
    save_reg(30, f + 0x18);
    uint32_t kept = 0;
    g_set_gpr(30, 0);
    save_reg(29, f + 0x14);
    uint32_t h = R32(obj + 4);
    set_r3(h);
    uint32_t l = R32(h);
    g_set_gpr(31, l);
    for (;;) {
        g_charge(2);
        if (l == 0) break;
        g_charge(2);
        if (kept != 0) {
            unlink_node(kept, 4);
            g_charge(4);
            W32(kept + 4, 0);
            W32(kept + 8, 0);
            W32(kept + 0xC, 0);
        }
        g_charge(5);
        uint32_t n = R32(l);
        g_set_gpr(29, n);
        kept = l;
        g_set_gpr(30, l);
        if (R32(n) == 2) {
            g_charge(1);
            set_r3(R32(n + 4));
        } else {
            g_charge(2);
            set_r3(0);
        }
        g_charge(1);
        g_call(CALL_8004DB58);
        g_charge(2);
        if ((g_gpr(3) & 0xFF) != 0) {
            g_charge(2);
            kept = 0;
            g_set_gpr(30, 0);
        } else {
            set_r3(node_object(n));
            g_charge(1);
            g_call(SETTLE_8003FC84);
        }
        g_charge(1);
        l = R32(l + 4);
        g_set_gpr(31, l);
    }
    g_charge(2);
    if (kept != 0) {
        unlink_node(kept, 4);
        g_charge(4);
        // The original's unlink leaves in r3 the link's list word, or its previous link
        // when it is in no list (8003F38C, 8003F348), and nothing sets r3 after it.
        uint32_t in_list = R32(kept + 0xC);
        set_r3(in_list != 0 ? in_list : R32(kept + 8));
        W32(kept + 4, 0);
        W32(kept + 8, 0);
        W32(kept + 0xC, 0);
    }
    g_charge(8);
    load_reg(31, f + 0x1C);
    load_reg(30, f + 0x18);
    load_reg(29, f + 0x14);
    g_set_gpr(1, sp);
}

// 8003FC84 (object): 800577B8 (GetField0COrZero (the word at object + 4), object); then,
// with r = the word at object + 4, when bit 0 of r's byte +0x29 is clear: it is set;
// bit 1 cleared when r's byte +0x11 is 5, else set; then (r read again) 8003F72C
// (object, 4) when that byte is 1, else bit 2 cleared. In every case then 80190170
// (GetField0COrZero (the word at object + 4), the word at 805D70B4). Callers: 8003F31C
// (in 8003F220), 8003FD74 (in 8003FD3C). Frame 0x10: r31 at +0xC (= object). r3 as
// 80190170 leaves it. Time: 7, 2, 4, then 6, 4 or 3, 4, 3 and 1 or 3; 2, 2, 6.
void SettleObject_8003FC84(void) {
    uint32_t obj = G_ARG(0);
    g_charge(7);
    uint32_t sp = enter_frame(0x10);
    uint32_t f = sp - 0x10;
    save_reg(31, f + 0xC);
    g_set_gpr(31, obj);
    set_r3(R32(obj + 4));
    g_call_from(GET_FIELD0C_OR_ZERO_8004ED44, 0x8003FC9C);
    g_charge(2);
    g_set_gpr(4, obj);
    g_call(CALL_800577B8);
    g_charge(4);
    uint32_t r = R32(obj + 4);
    g_set_gpr(4, r);
    uint8_t b = R8(r + 0x29);
    set_r3(b);
    if ((b & 1) == 0) {
        g_charge(6);
        W8(r + 0x29, (uint8_t)(b | 1));
        uint32_t r2 = R32(obj + 4);
        set_r3(r2);
        if (R8(r2 + 0x11) == 5) {
            g_charge(4);
            W8(r2 + 0x29, R8(r2 + 0x29) & 0xFD);
        } else {
            g_charge(3);
            W8(r2 + 0x29, R8(r2 + 0x29) | 2);
        }
        g_charge(4);
        uint32_t r3 = R32(obj + 4);
        set_r3(r3);
        if (R8(r3 + 0x11) == 1) {
            g_charge(3);
            set_r3(obj);
            g_set_gpr(4, 4);
            g_call(CALL_8003F72C);
            g_charge(1);
        } else {
            g_charge(3);
            W8(r3 + 0x29, R8(r3 + 0x29) & 0xFB);
        }
    }
    g_charge(2);
    set_r3(R32(obj + 4));
    g_call_from(GET_FIELD0C_OR_ZERO_8004ED44, 0x8003FD1C);
    g_charge(2);
    g_set_gpr(4, R32(WORD_805D70B4));
    g_call(CALL_80190170);
    g_charge(6);
    load_reg(31, f + 0xC);
    g_set_gpr(1, sp);
}
