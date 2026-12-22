// Functions with a loop over a table or a pool, some calling a native function on each
// entry: the resets of the pool of 0x401 transforms and of the pool of 0x80-byte
// records beside it (slot_pool_r6a.c), a search of the record list at 8042F588, the
// clearing of the 200 records at 80475EB4 and of a field of 200 records at 804A8F5C,
// and a pass over 96-byte entries that copies a transform into two places. What the
// records are is not known unless a comment says so.
//
// Callers named are every direct `bl` site in the binary (tools/blocks.py --callers).
// The three that call others build the original's stack frame around their calls (since
// round 12; docs/NATIVE.md, "The stack frame"): the back chain and the return address on
// every path, r30/r31 saved in their slots and holding the original's values during the
// calls, r1 lowered to the frame for the calls. Time: each block as the generated code charges it;
// a block with a `bl` is charged before the call and the callee passes its own time.
// Where the generated code moves a loop into a helper (loop_XXXXXXXX), each pass is
// charged as the helper charges it.
#include "guest/guest.h"
#include "native.h"

enum {
    TRANSFORM_INIT_80075648 = 0x80075648,    // native: Transform_Init_80075648 (p)
    BYTE805D89C8_IS_SET_8006F708 = 0x8006F708,  // native: Byte805D89C8IsSet_8006F708 () -> 0/1
    GET_WORD4_8006C4CC = 0x8006C4CC,         // native: GetWord4_8006C4CC (p) -> word at p + 4
    COPY_TO_FIELD18_800EE528 = 0x800EE528,   // native: CopyRecord84ToField18_800EE528 (obj, src)
    RECORD84_COPY_800787DC = 0x800787DC,     // native: Record84_Copy (dst, src)
    TRANSFORMS_805D86DC = 0x805D86DC,        // .sbss, r13 - 0x68A4: address of the transforms
    RECORDS_805D86E8 = 0x805D86E8,           // .sbss: address of the 0x80-byte records
    SEARCH_INDEX_805D86E4 = 0x805D86E4,      // .sbss: as slot_pool_r6a.c
    TAKEN_COUNT_805D86E0 = 0x805D86E0,       // .sbss: as slot_pool_r6a.c
    POOL_SIZE = 0x401,                       // 0x400 records and the spare one
    TRANSFORM_SIZE = 0x54,                   // 84 bytes, what Transform_Init sets up
    RECORD_LIST_8042F588 = 0x8042F588,       // words: addresses of records
    RECORD_COUNT_805D89CA = 0x805D89CA,      // signed halfword: how many
    RECORDS_80475EB4 = 0x80475EB4,           // 200 records of 0x28 bytes (.bss)
    FLAG_805D74E8 = 0x805D74E8,              // a byte (.sdata, r13 - 0x7A98)
    WORD_805D8C30 = 0x805D8C30,              // a word (.sbss, r13 - 0x6350)
    RECORDS_804A8F5C = 0x804A8F5C,           // 200 records of 0x30 bytes (.bss)
    ENTRIES_804E66E8 = 0x804E66E8,           // 96-byte entries (.bss)
    ENTRY_COUNT_805D9190 = 0x805D9190,       // .sbss, r13 - 0x5DF0: how many
};

// 80056C04 (): calls Transform_Init on each of the 0x401 transforms of 84 bytes whose
// address is the word at 805D86DC (read again before each call), from the first. r3 is
// left as the last call leaves it; both callers (80056D00 in 80056CF4, 80056D2C in
// 80056D18) call 80056C84 next, which does not read r3. Time: 7, then 3 before and 4
// after each call, then 7.
// Frame 0x10 bytes: r31 saved at +0xC, r30 at +8; during call i, r31 = i * 0x54 and
// r30 = i.
void InitTransforms_80056C04(void) {
    uint32_t sp = g_gpr(1), frame = sp - 0x10;
    uint32_t saved31 = g_gpr(31), saved30 = g_gpr(30);
    g_charge(7);
    g_write32(frame, sp);
    g_write32(sp + 4, g_lr());
    g_write32(frame + 0xC, saved31);
    g_write32(frame + 8, saved30);
    g_set_gpr(1, frame);
    for (uint32_t i = 0; i < POOL_SIZE; i++) {
        g_charge(3);
        g_set_gpr(31, i * TRANSFORM_SIZE);
        g_set_gpr(30, i);
        g_set_gpr(3, g_read32(TRANSFORMS_805D86DC) + i * TRANSFORM_SIZE);
        g_call(TRANSFORM_INIT_80075648);
        g_charge(4);
    }
    g_set_gpr(31, saved31);
    g_set_gpr(30, saved30);
    g_set_gpr(1, sp);
    g_charge(7);
}

// 80056C84 () -> r3: for each of the 0x401 records of 0x80 bytes at the address held at
// 805D86E8 (the 0x400 of the pool and the spare one after them), the word at +0x1C = 0
// and the word at +0x20 = the address of the transform of the same number (805D86DC's
// address + 84 * i); both addresses are read once, before the loop. Then the search
// index at 805D86E4 and the taken count at 805D86E0 = 0. r3 is left just past the last
// record (records + 0x20080); the callers (80056D04 in 80056CF4, 80056D30 in 80056D18)
// end with it in r3, so the function is INT with r3 as the original leaves it. Time:
// 6, 2 for the first test, 4 for each record (the loop helper's charge), 4.
void ResetRecordPool_80056C84(void) {
    uint32_t record = g_read32(RECORDS_805D86E8);
    uint32_t transform = g_read32(TRANSFORMS_805D86DC);
    uint32_t end = record + POOL_SIZE * 0x80;
    g_charge(6 + 2);
    while (record != end) {
        g_charge(4);
        g_write32(record + 0x1C, 0);
        g_write32(record + 0x20, transform);
        transform += TRANSFORM_SIZE;
        record += 0x80;
    }
    g_charge(4);
    g_write32(SEARCH_INDEX_805D86E4, 0);
    g_write32(TAKEN_COUNT_805D86E0, 0);
    G_RETURN(end);
}

// 8006F944 (record) -> 1 when record is not 0, Byte805D89C8IsSet () gives a result whose
// low halfword is not 0, and record is one of the entries of the list at 8042F588, the
// count being the signed halfword at 805D89CA (read after the call); the list is
// searched from the last entry down (the index kept as a signed halfword). Else 0. The
// callee is called with r3 = record as it comes. Callers: 8006F9E8 (in 8006F9C4),
// 8006FA48 (in 8006FA24). Time: 6, then 1 + 6 when record is 0; else 1 before the call
// and 2 after, then 1 + 6 when the flag is clear; else 8, and for each entry looked at
// 2 + 3, then 2 + 6 when it is the record or 2 to go on; 2 + 1 + 6 when the list ends.
// Frame 0x10 bytes: r31 saved at +0xC (on every path) and = record during the call.
void RecordListed_8006F944(void) {
    uint32_t record = G_ARG(0);
    uint32_t sp = g_gpr(1), frame = sp - 0x10, saved31 = g_gpr(31);
    g_charge(6);
    g_write32(frame, sp);
    g_write32(sp + 4, g_lr());
    g_write32(frame + 0xC, saved31);
    if (record == 0) {
        g_charge(1 + 6);
        G_RETURN(0);
        return;
    }
    g_charge(1);
    g_set_gpr(31, record);
    g_set_gpr(1, frame);
    g_call(BYTE805D89C8_IS_SET_8006F708);
    g_set_gpr(31, saved31);
    g_set_gpr(1, sp);
    g_charge(2);
    if ((int16_t)g_gpr(3) == 0) {
        g_charge(1 + 6);
        G_RETURN(0);
        return;
    }
    g_charge(8);
    int32_t count = (int16_t)g_read16(RECORD_COUNT_805D89CA);
    int32_t index = (int16_t)(count - 1);
    uint32_t addr = RECORD_LIST_8042F588 + ((uint32_t)index << 2);
    for (;;) {
        g_charge(2);
        if ((int16_t)index < 0)
            break;
        g_charge(3);
        if (g_read32(addr) == record) {
            g_charge(2 + 6);
            G_RETURN(1);
            return;
        }
        g_charge(2);
        index -= 1;
        addr -= 4;
    }
    g_charge(1 + 6);
    G_RETURN(0);
}

// 8009FCF0 () -> -1: clears, in each of the 200 records of 0x28 bytes at 80475EB4, the
// word at +0, the bytes at +0x18, +0x19 and +0x1A, the word at +0x1C and the bytes at
// +0x22 and +0x23, record by record, five records to a pass. When the byte at 805D74E8
// is not 0 the bytes at +0x22 and +0x23 are each stored twice (the original's two
// loops differ only in that). Then the word at 805D8C30 = -1 and the byte at 805D74E8 =
// 0. r3 is left -1 (INT); of the callers, 8003C600 (in 8003C160) and 800A1FFC (in
// 800A1FD4), the second ends with it in r3. The byte as a "set up already" mark is a
// guess. Time: 6; then, the byte not 0, 3, 47 for each of 40 passes and 1; the byte 0,
// 3 and 37 for each pass (the loop helpers' charges); then 5.
void ClearRecords80475EB4_8009FCF0(void) {
    g_charge(6);
    int twice = g_read8(FLAG_805D74E8) != 0;
    g_charge(3);
    uint32_t r = RECORDS_80475EB4;
    for (int pass = 0; pass < 40; pass++) {
        g_charge(twice ? 47 : 37);
        for (int k = 0; k < 5; k++, r += 0x28) {
            g_write32(r + 0x00, 0);
            g_write8(r + 0x18, 0);
            g_write8(r + 0x19, 0);
            g_write8(r + 0x1A, 0);
            g_write32(r + 0x1C, 0);
            g_write8(r + 0x22, 0);
            g_write8(r + 0x23, 0);
            if (twice) {
                g_write8(r + 0x22, 0);
                g_write8(r + 0x23, 0);
            }
        }
    }
    if (twice)
        g_charge(1);
    g_charge(5);
    g_write32(WORD_805D8C30, 0xFFFFFFFFu);
    g_write8(FLAG_805D74E8, 0);
    G_RETURN(0xFFFFFFFFu);
}

// 800C89E0 () -> 0: the word at +0x18 of each of the 200 records of 0x30 bytes at
// 804A8F5C = 0, forty to a pass. r3 is left 0 (INT); the caller, 800C808C in 800C8038,
// calls 800C8AA0 next. Time: 6, 42 for each of 5 passes (the loop helper's charge), 1.
void ClearField18Of804A8F5C_800C89E0(void) {
    g_charge(6);
    uint32_t r = RECORDS_804A8F5C;
    for (int pass = 0; pass < 5; pass++) {
        g_charge(42);
        for (int k = 0; k < 40; k++, r += 0x30)
            g_write32(r + 0x18, 0);
    }
    g_charge(1);
    G_RETURN(0);
}

// 800EE49C () -> r3: for each 96-byte entry e of the table at 804E66E8, as many as the
// word at 805D9190 says (read again before each entry, unsigned): with obj = the word
// at e, calls GetWord4 (obj) and CopyRecord84ToField18 (the word at its result, e + 4),
// which copies the 84 bytes at e + 4 to that + 0x18; then Record84_Copy (the word at
// obj + 0x24 (obj read again), e + 4). The first call gets r4 as it stands. r3 is left
// as the last call leaves it, or 804E0000 (the high half of the table's address) when
// there is no entry: INT, as the original leaves it. Caller: 8003C394 (in 8003C160).
// That e + 4 is a transform like Transform_Init's is a guess from the 84 bytes. Time:
// 9; for each entry 3 for the test, 2 before the first call, 3 before the second, 4
// before the third, 2 after it; 3 for the last test, 7.
// Frame 0x10 bytes: r31 saved at +0xC, r30 at +8; during the calls for entry i,
// r31 = its address and r30 = i.
void CopyEntryTransforms_800EE49C(void) {
    uint32_t sp = g_gpr(1), frame = sp - 0x10;
    uint32_t saved31 = g_gpr(31), saved30 = g_gpr(30);
    g_charge(9);
    g_write32(frame, sp);
    g_write32(sp + 4, g_lr());
    g_write32(frame + 0xC, saved31);
    g_write32(frame + 8, saved30);
    g_set_gpr(1, frame);
    g_set_gpr(3, 0x804E0000u);
    uint32_t e = ENTRIES_804E66E8;
    for (uint32_t i = 0;; i++, e += 0x60) {
        g_charge(3);
        if (!(i < g_read32(ENTRY_COUNT_805D9190)))
            break;
        g_charge(2);
        g_set_gpr(31, e);
        g_set_gpr(30, i);
        g_set_gpr(3, g_read32(e));
        g_call(GET_WORD4_8006C4CC);
        g_charge(3);
        g_set_gpr(3, g_read32(g_gpr(3)));
        g_set_gpr(4, e + 4);
        g_call(COPY_TO_FIELD18_800EE528);
        g_charge(4);
        uint32_t obj = g_read32(e);
        g_set_gpr(4, e + 4);
        g_set_gpr(3, g_read32(obj + 0x24));
        g_call(RECORD84_COPY_800787DC);
        g_charge(2);
    }
    g_set_gpr(31, saved31);
    g_set_gpr(30, saved30);
    g_set_gpr(1, sp);
    g_charge(7);
}
