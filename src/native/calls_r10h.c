// Functions of round 10 batch h, 8013CA3C-8015525C, that call other game functions
// and use no float register: two copies out of the table of records at 8050D040 under a
// busy flag, a wrapper that sets a word and passes its arguments on, a list emptied, the
// cached Z-buffer mode (GXSetZMode, a public GameCube SDK function: compare enable,
// compare function, update enable), a fill of 0x32 bytes, and the "current object" word
// of the big record at 805D9328. What the records are is not known unless a comment
// says so.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them; the block with a call is charged
// before it, and the callee passes its own time; the `mtlr` counts 2. Callers named are
// every direct `bl` site in the binary (tools/blocks.py --callers). Each function
// builds the original's stack frame (since round 12): the back chain, the return
// address at the caller's sp + 4, the registers the original saves in their slots, r1
// at the frame and the saved registers holding what the original has in them during
// each call, all put back before the return (open_frame/close_frame); the 0x70-byte
// temporary of 8013DE20, whose address goes to a callee, sits at the original's address
// in that frame. Each callee gets the argument registers the original sets and the
// others as they stand. A function whose r3 at the return is not
// set by itself leaves it as its callee left it (declared INT: the test compares it).
#include "guest/guest.h"
#include "native.h"

enum {
    COPY_BYTES_800031EC = 0x800031EC,         // (dst, src, n): n bytes, either direction
    FILL_BYTES_80003100 = 0x80003100,         // (dst, value, n) -> dst
    FREE_80010688 = 0x80010688,               // (element, element + 0x10000): seen from 80147E80
    GX_SET_Z_MODE_800BB62C = 0x800BB62C,      // GXSetZMode (compare, func, update)
    TABLE_8050D040_SLOT60_8013C84C = 0x8013C84C,  // (index, slot) -> word at record + 0x60 + 4 * slot
    TABLE_8050D040_GET_8013C874 = 0x8013C874, // (index) -> record, or 0
    COPY_TABLE_SLOT_8013CC18 = 0x8013CC18,    // this file
    CALL_80141C18 = 0x80141C18,
    SET_Z_UPDATE_ON_801487F4 = 0x801487F4,    // this file
    SET_Z_UPDATE_ON_8014884C = 0x8014884C,    // this file
    CALL_80154F38 = 0x80154F38,

    GXSTATE_80517F6C = 0x80517F6C,  // +0x20: the Z update enable last set, +0x24: the compare function
    BYTES_805181C8 = 0x805181C8,    // 0x32 bytes, filled by 80152744
    BYTE_805D7898 = 0x805D7898,     // .sdata, r13 - 0x76E8
    BIG_805D9328 = 0x805D9328,      // .sbss, r13 - 0x5C58: the address of a big record
    BUSY_805D9344 = 0x805D9344,     // .sbss, r13 - 0x5C3C: spun on while not 0
    BUSY_805D9348 = 0x805D9348,     // .sbss, r13 - 0x5C38: 1 while a table copy runs
    OBJECT_805D9454 = 0x805D9454,   // .sbss, r13 - 0x5B2C: the object 8015525C last saw
    WORD_805D9458 = 0x805D9458,     // .sbss, r13 - 0x5B28: that object's word at +0x68
    WORD_805D945C = 0x805D945C,     // .sbss, r13 - 0x5B24
    COUNT_805D9488 = 0x805D9488,    // .sbss, r13 - 0x5AF8
    WORD_805D94CC = 0x805D94CC,     // .sbss, r13 - 0x5AB4
};

// In the big record (the word at 805D9328): the current object.
enum { BIG_OBJECT = 0x5A64C };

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

// Spins while the word at 805D9344, read once, is not 0: the original tests the
// register it read, so it never leaves the loop then (2 a pass). The first pass is
// charged here. No code in the binary stores to 805D9344 (it is only read, by r13 or by
// address), so the loop is taken to be unreachable; if it were reached the original
// would spin forever, and the native ends the run there (g_dead_end, with the loop's
// address).
static void spin_while_busy(uint32_t busy, uint32_t loop) {
    g_charge(2);
    if (busy != 0)
        g_dead_end(loop);
}

// 8013CA3C (index, dst) -> 1 or 0. Reads the word at 805D9344, sets the word at
// 805D9348 to 1 and spins while the first was not 0. Then record =
// Table8050D040_Get (index) (r4 = dst, r5 = the word read, 0); when it is 0 the result
// is 0 and 805D9348 stays 1. Otherwise the 0x60 bytes at record are copied to dst
// (CopyBytes_800031EC), 805D9348 = 0 and the result is 1. Callers: 8003EE74 (in
// 8003ECEC), 80090860 (in 80090658), 80092778 (in 800926C0), 800E5650 (in 800E561C),
// 8013DF60 (in 8013DF38). Time: 8 + 2, 1 before the call, 2 after; null record 2 + 6;
// else 3 before the copy, 3 + 6 after. Frame: 0x10 bytes, r31 at +0xC holding dst
// during the calls.
void CopyTableRecord_8013CA3C(void) {
    uint32_t dst = G_ARG(1);
    Frame f;
    g_charge(8);
    open_frame(&f, 0x10, 31, 0xC);
    g_set_gpr(31, dst);
    uint32_t busy = g_read32(BUSY_805D9344);
    g_write32(BUSY_805D9348, 1);
    spin_while_busy(busy, 0x8013CA5C);
    g_charge(1);
    g_set_gpr(5, busy);
    g_call(TABLE_8050D040_GET_8013C874);
    g_charge(2);
    uint32_t record = g_gpr(3);
    if (record == 0) {
        g_charge(2 + 6);
        G_RETURN(0);
        close_frame(&f);
        return;
    }
    g_charge(3);
    g_set_gpr(3, dst);
    g_set_gpr(4, record);
    g_set_gpr(5, 0x60);
    g_call(COPY_BYTES_800031EC);
    g_charge(3 + 6);
    g_write32(BUSY_805D9348, 0);
    G_RETURN(1);
    close_frame(&f);
}

// 8013CC18 (unused, id, dst) -> 1. As 8013CA3C, with the busy flag: id is read as a
// signed halfword and split into index = id / 16 and slot = id % 16 (towards zero, as
// C's / and %). Table8050D040_Get (index) is called (r4 and r5 as they came) and its
// result not used; then p = Table8050D040_GetSlot60 (index, slot) (r5 as the first call
// left it), the word at p + 0x64 = -1 and the word at p + 0x60 = 0, and the 0x70 bytes
// at p are copied to dst (CopyBytes_800031EC); 805D9348 = 0. Callers: 8003E6E8,
// 8003E6FC, 8003E760, 8003E774 (in 8003E614), 8003E8F4 (in 8003E7EC), 8003EA84 (in
// 8003E964), 8003EDA4, 8003EDC8 (in 8003ECEC), 80139634 (in 801395DC), 8013DDD4 (in
// 8013DDAC), 8013DE38 (in 8013DE20), 8013DF78 (in 8013DF38). Time: 10 + 2, then 6, 8
// and 8 before the three calls, 11 after. Frame: 0x20 bytes, r29-r31 at +0x14, +0x18,
// +0x1C holding dst, index and id during the calls.
void CopyTableSlot_8013CC18(void) {
    uint32_t dst = G_ARG(2);
    Frame f;
    g_charge(10);
    open_frame(&f, 0x20, 29, 0x14);
    g_set_gpr(29, dst);
    uint32_t busy = g_read32(BUSY_805D9344);
    g_write32(BUSY_805D9348, 1);
    spin_while_busy(busy, 0x8013CC40);
    int32_t id = (int16_t)G_ARG(1);
    int32_t index = (int16_t)(id / 16);
    g_set_gpr(31, (uint32_t)id);
    g_set_gpr(30, (uint32_t)index);
    g_charge(6);
    g_set_gpr(3, (uint32_t)index);
    g_call(TABLE_8050D040_GET_8013C874);
    g_charge(8);
    int32_t slot = (int16_t)(id % 16);
    g_set_gpr(3, (uint32_t)index);
    g_set_gpr(4, (uint32_t)slot);
    g_call(TABLE_8050D040_SLOT60_8013C84C);
    g_charge(8);
    uint32_t p = g_gpr(3);
    g_write32(p + 0x64, 0xFFFFFFFFu);
    g_write32(p + 0x60, 0);
    g_set_gpr(3, dst);
    g_set_gpr(4, p);
    g_set_gpr(5, 0x70);
    g_call(COPY_BYTES_800031EC);
    g_charge(11);
    g_write32(BUSY_805D9348, 0);
    G_RETURN(1);
    close_frame(&f);
}

// 8013CCC8 (...) -> SetZUpdateOn_8014884C with the registers as they came (1). Caller:
// 80036598 (in 80036574). Time: 4, call, 5. Frame: 0x10 bytes, no saved register.
void CallSetZUpdateOn_8013CCC8(void) {
    Frame f;
    g_charge(4);
    open_frame(&f, 0x10, 32, 0);
    g_call(SET_Z_UPDATE_ON_8014884C);
    close_frame(&f);
    g_charge(5);
}

// 8013DE20 (a, b, out) -> r3: CopyTableSlot_8013CC18 (a, b, temp) into a 0x70-byte
// temporary at r1 - 0x80 + 8 (in this function's frame, as the original has it); when
// it gives 1 (it always does), the word at out = the word at (the temporary's word at
// +0x68), and r3 is that address; otherwise r3 stays 0. Callers: 8003C290 (in 8003C160),
// 8003E658, 8003E66C, 8003E690, 8003E6A4 (in 8003E614), 8003ED4C, 8003ED70 (in
// 8003ECEC), 8003EF78, 8003EFC0 (in 8003EF38), 8003F048, 8003F070 (in 8003F004),
// 8009099C, 80090B5C (in 80090658). Time: 7, call, 2; 3 when it gave 1; 6. Frame: 0x80
// bytes, r31 at +0x7C holding out during the call, the temporary at +8.
void CopyTableSlotWord68_8013DE20(void) {
    uint32_t out = G_ARG(2);
    Frame f;
    g_charge(7);
    open_frame(&f, 0x80, 31, 0x7C);
    uint32_t temp = f.frame + 8;
    g_set_gpr(31, out);
    g_set_gpr(5, temp);
    g_call(COPY_TABLE_SLOT_8013CC18);
    g_charge(2);
    if (g_gpr(3) == 0) {
        g_charge(6);
        close_frame(&f);
        return;
    }
    g_charge(3);
    uint32_t q = g_read32(temp + 0x68);
    g_write32(out, g_read32(q));
    g_charge(6);
    G_RETURN(q);
    close_frame(&f);
}

// 80141D68 (a, b, c) -> the word at 805D94CC = c, then Call_80141C18 with the registers
// as they came; r3 as it leaves it. Caller: 80142638 (in 801425AC). Time: 5, call, 5.
// Frame: 0x10 bytes, no saved register. 80141C18 can switch threads
// (tools/g_call_check.py).
void SetWord805D94CCAndCall_80141D68(void) {
    Frame f;
    g_charge(5);
    open_frame(&f, 0x10, 32, 0);
    g_write32(WORD_805D94CC, G_ARG(2));
    g_call(CALL_80141C18);
    close_frame(&f);
    g_charge(5);
}

// 80147E80 () -> 0. With q = (the word at (the word at 805D9328) + 0x5A66C) + 0x49830:
// the word at q + 0x9004 = the word at q + 0x9000 (a list's head; the elements are
// linked through their own word at +0x9000), then while the word at q + 0x9004 is not
// 0, it is taken: the word at q + 0x9004 = its next, and Free_80010688 (element,
// element + 0x10000) is called. Then q + 0x900C = 0, q + 0x9018 = 0x80, q + 0x9010 = 0,
// q + 0x9014 = 0, q + 0x9004 = q and q + 0x9008 = q, in that order. What q is (a
// record whose list ends in itself?) is not known. Caller: 801466DC (in 80146618).
// Time: 14; per element 3 for the test and 4 before the call; 3 for the last test and
// 15. Frame: 0x10 bytes, r31 at +0xC and r30 at +8 holding q + 0x10000 and q (on
// every path). 80010688 can switch threads (tools/g_call_check.py).
void EmptyList9000_80147E80(void) {
    Frame f;
    g_charge(14);
    open_frame(&f, 0x10, 30, 8);
    uint32_t big = g_read32(BIG_805D9328);
    uint32_t q = g_read32(big + 0x5A66C) + 0x49830u;
    g_set_gpr(30, q);
    g_set_gpr(31, q + 0x10000u);
    g_write32(q + 0x9004, g_read32(q + 0x9000));
    for (;;) {
        g_charge(3);
        uint32_t element = g_read32(q + 0x9004);
        if (element == 0)
            break;
        g_charge(4);
        g_write32(q + 0x9004, g_read32(element + 0x9000));
        g_set_gpr(3, element);
        g_set_gpr(4, element + 0x10000);
        g_call(FREE_80010688);
    }
    g_charge(15);
    g_write32(q + 0x900C, 0);
    g_write32(q + 0x9018, 0x80);
    g_write32(q + 0x9010, 0);
    g_write32(q + 0x9014, 0);
    g_write32(q + 0x9004, q);
    g_write32(q + 0x9008, q);
    G_RETURN(0);
    close_frame(&f);
}

// GXSetZMode (1, the word at 80517F6C + 0x24, update), and 80517F6C + 0x20 = update.
// Leaves r3 as GXSetZMode does. Time: 4 before the call; `after` after it. `site` is
// the original's bl (80149758 has two, on different paths). The caller has built its
// frame, with r31 = 80517F6C as the original has it.
static void set_z_mode(uint32_t update, unsigned after, uint32_t site) {
    g_charge(4);
    g_set_gpr(3, 1);
    g_set_gpr(4, g_read32(GXSTATE_80517F6C + 0x24));
    g_set_gpr(5, update);
    g_call_from(GX_SET_Z_MODE_800BB62C, site);
    g_charge(after);
    g_write32(GXSTATE_80517F6C + 0x20, update);
}

// 801487F4 () -> r3: when the Z update enable last set (80517F6C + 0x20) is not 1, sets
// the Z mode with it on (set_z_mode); then the byte at 805D7898 = 0xFF. r3 is left as
// GXSetZMode leaves it, or 0x80510000 when it is not called. Caller: 80148858 (in
// 8014884C). Time: 9; 4, call, 2 when it is called; 8. Frame: 0x10 bytes, r31 at +0xC
// holding 80517F6C (on every path).
void SetZUpdateOn_801487F4(void) {
    Frame f;
    g_charge(9);
    open_frame(&f, 0x10, 31, 0xC);
    g_set_gpr(31, GXSTATE_80517F6C);
    uint32_t r3 = 0x80510000u;
    if (g_read32(GXSTATE_80517F6C + 0x20) != 1) {
        set_z_mode(1, 2, 0x80148824);
        r3 = g_gpr(3);
    }
    g_charge(8);
    g_write8(BYTE_805D7898, 0xFF);
    G_RETURN(r3);
    close_frame(&f);
}

// 8014884C (...) -> 1: SetZUpdateOn_801487F4 with the registers as they came. Caller:
// 8013CCD4 (in 8013CCC8). Time: 4, call, 6. Frame: 0x10 bytes, no saved register.
void SetZUpdateOn_8014884C(void) {
    Frame f;
    g_charge(4);
    open_frame(&f, 0x10, 32, 0);
    g_call(SET_Z_UPDATE_ON_801487F4);
    close_frame(&f);
    g_charge(6);
    G_RETURN(1);
}

// 80149758 () -> r3: with bit 0x08000000 of the word at (the word at 805D9328) + 0x10
// set, the Z update is turned off (set_z_mode (0)) unless 80517F6C + 0x20 is 0 already;
// with it clear, turned on unless that word is 1 already. r3 is left as GXSetZMode
// leaves it, or 0x80510000 when it is not called. Callers: 801431A8 (in 80143140),
// 80143390 (in 80143328), 80155F90 (in 80155DB4), 8015683C (in 80156424), 80156C0C (in
// 80156B2C), 80157664 (in 801574D8), 80157CFC (in 80157B98), 8015819C (in 80157FF8),
// 80159F24 (in 80159CC0), 8015AAC4 (in 8015AA54), 8015AD80 (in 8015AD00), 8015B098 (in
// 8015AFE8), 8015B44C (in 8015B374), 8015BAAC (in 8015B9C4). Time: 8, 5; off: 4, call, 3;
// on: 4, call, 2; 6. Frame: 0x10 bytes, r31 at +0xC holding 80517F6C (set on both
// branches; on every path).
void SetZUpdateByFlag_80149758(void) {
    Frame f;
    g_charge(8);
    open_frame(&f, 0x10, 31, 0xC);
    uint32_t big = g_read32(BIG_805D9328);
    uint32_t r3 = 0x80510000u;
    g_charge(5);
    g_set_gpr(31, GXSTATE_80517F6C);
    if (g_read32(big + 0x10) & 0x08000000u) {
        if (g_read32(GXSTATE_80517F6C + 0x20) != 0) {
            set_z_mode(0, 3, 0x80149798);
            r3 = g_gpr(3);
        }
    } else if (g_read32(GXSTATE_80517F6C + 0x20) != 1) {
        set_z_mode(1, 2, 0x801497C8);
        r3 = g_gpr(3);
    }
    g_charge(6);
    G_RETURN(r3);
    close_frame(&f);
}

// 80152744 (c) -> FillBytes_80003100 (805181C8, c as a signed byte, 0x32): 0x32 bytes
// at 805181C8 set to c; r3 as the fill leaves it (805181C8). Callers: 8008FD04 (in
// 8008FCA4), 800945F0 (in 80093EE4). Time: 9, call, 5. Frame: 0x10 bytes, no saved
// register.
void Fill805181C8_80152744(void) {
    uint32_t c = G_ARG(0);
    Frame f;
    g_charge(9);
    open_frame(&f, 0x10, 32, 0);
    g_set_gpr(3, BYTES_805181C8);
    g_set_gpr(4, (uint32_t)(int32_t)(int8_t)c);
    g_set_gpr(5, 0x32);
    g_call(FILL_BYTES_80003100);
    close_frame(&f);
    g_charge(5);
}

// 8015525C (n) -> r3. When ((the word at 805D9488) + n) >> 2 (unsigned) is 1000 or more:
// Call_80154F38 with the registers as they came, then the words at 805D9488 and
// 805D945C = 0 (r3 as the callee leaves it). Otherwise, when the word at 805D9454 is
// the big record's current object (+0x5A64C) already, nothing (r3 = big + 0x60000);
// else Call_80154F38 (big + 0x60000, the word at 805D9454), then 805D9454 = the current
// object and 805D9458 = its word at +0x68, both read again after the call (r3 = the
// object). The sum is not stored. Callers: 80155384 (in 801552FC), 80155B8C (in
// 80155A08), 8015A808 (in 8015A6DC), 8015C734 (in 8015C6AC). Time: 8; at 1000 or more
// 1, call, 3 + 5; else 6, then 5 when it is the same object, or 1, call, 8 + 5. Frame:
// 0x10 bytes, no saved register (on every path). 80154F38 is called from two places
// (80155294 and 801552B8). It can switch threads (tools/g_call_check.py).
void CheckCurrentObject_8015525C(void) {
    uint32_t n = G_ARG(0);
    Frame f;
    g_charge(8);
    open_frame(&f, 0x10, 32, 0);
    uint32_t sum = g_read32(COUNT_805D9488) + n;
    if ((sum >> 2) >= 1000) {
        g_charge(1);
        g_call_from(CALL_80154F38, 0x801552B8);
        g_charge(3 + 5);
        g_write32(COUNT_805D9488, 0);
        g_write32(WORD_805D945C, 0);
        close_frame(&f);
        return;
    }
    g_charge(6);
    uint32_t big = g_read32(BIG_805D9328);
    uint32_t seen = g_read32(OBJECT_805D9454);
    uint32_t object = g_read32(big + BIG_OBJECT);
    if (seen == object) {
        g_charge(5);
        G_RETURN(big + 0x60000);
        close_frame(&f);
        return;
    }
    g_charge(1);
    g_set_gpr(3, big + 0x60000);
    g_set_gpr(4, seen);
    g_call_from(CALL_80154F38, 0x80155294);
    g_charge(8 + 5);
    big = g_read32(BIG_805D9328);
    g_write32(OBJECT_805D9454, g_read32(big + BIG_OBJECT));
    object = g_read32(big + BIG_OBJECT);
    g_write32(WORD_805D9458, g_read32(object + 0x68));
    G_RETURN(object);
    close_frame(&f);
}

