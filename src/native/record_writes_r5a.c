// Writes into tables of small records (12-byte and 8-byte entries), a pass over a list
// of records calling Kind10SetFlagBit_8006FC44 on each, and the clearing of a block of
// globals at 802593F8. 8006C0B8 and 8006C644 are both called only from 80092AAC, which
// calls them in pairs; 8006FD74 belongs with record_tables_8006F_r4b.c, 80092838 with
// module_8009_r4c.c. What the records hold is not known.
//
// Time: each path's blocks as the generated code charges them (`mulli` counts 3); the
// block with a call is charged before it and the callee passes its own time. Callers
// named are all the direct calls in the binary; none of them reads r3 after the call,
// where the originals leave a scratch value, so all four are VOID.
#include "guest/guest.h"
#include "native.h"

enum {
    KIND10_SET_FLAG_BIT = 0x8006FC44,   // (record)
    CLEAR_HALF_805D8A9C = 0x8009288C,   // ()
    RECORD_LIST = 0x8042F588,           // words: addresses of records
    RECORD_COUNT = 0x805D89CA,          // signed halfword: how many
    BLOCK_802593F8 = 0x802593F8,
    WORD_805D8A8C = 0x805D8A8C,
};

// 8006C0B8 (p, src, i): copies three words from src to entry i (signed low half) of the
// 12-byte entries whose address is the word at p. Reads the first two words of src
// before writing either, then the third. Time: 13. Callers: 80093244, 800932B4,
// 80093318, 80093370.
void Table12_SetEntry_8006C0B8(void) {
    uint32_t p = G_ARG(0), src = G_ARG(1);
    int32_t i = (int16_t)G_ARG(2);
    uint32_t entry = g_read32(p) + (uint32_t)(i * 12);
    uint32_t a = g_read32(src + 0), b = g_read32(src + 4);
    g_write32(entry + 0, a);
    g_write32(entry + 4, b);
    g_write32(entry + 8, g_read32(src + 8));
    g_charge(13);
}

// 8006C644 (p, i, j, src): copies two words from src to entry j (signed low half) of the
// 8-byte entries whose address is the word at +0x1C of record i (signed low half) of
// the table of record addresses whose address is the word at p + 0x14. Time: 13.
// Callers: 80093264, 800932D4, 8009333C, 80093394.
void Table8_SetSubEntry_8006C644(void) {
    uint32_t p = G_ARG(0), src = G_ARG(3);
    int32_t i = (int16_t)G_ARG(1), j = (int16_t)G_ARG(2);
    uint32_t record = g_read32(g_read32(p + 0x14) + ((uint32_t)i << 2));
    uint32_t a = g_read32(src + 0);
    uint32_t base = g_read32(record + 0x1C);
    uint32_t b = g_read32(src + 4);
    uint32_t entry = base + ((uint32_t)j << 3);
    g_write32(entry + 0, a);
    g_write32(entry + 4, b);
    g_charge(13);
}

// 8006FD74 (): calls Kind10SetFlagBit_8006FC44 on each record of the list at 8042F588,
// from the last to the first; the count is the signed halfword at 805D89CA (read once).
// The index runs as the original's does: from count - 1, taken as a signed halfword,
// down to 0, its low half tested; the address it walks is computed once from that and
// stepped by -4. Time: 13 + 2 to enter and test, then 2 before each call and 4 after it
// (the second being the next test), then 7. Caller: 8006FAB8.
// The original's frame (docs/NATIVE.md, "The stack frame"): 0x10 bytes, the back chain,
// the return address, r31 and r30 saved at sp - 4 and sp - 8 and holding the index and
// the address during each call.
void Records_SetFlagBitAll_8006FD74(void) {
    uint32_t sp = g_gpr(1), saved30 = g_gpr(30), saved31 = g_gpr(31);
    g_write32(sp - 0x10, sp);
    g_write32(sp + 4, g_lr());
    g_write32(sp - 4, saved31);
    g_write32(sp - 8, saved30);
    g_set_gpr(1, sp - 0x10);
    int32_t i = (int16_t)((int16_t)g_read16(RECORD_COUNT) - 1);
    uint32_t at = RECORD_LIST + ((uint32_t)i << 2);
    unsigned charge = 13 + 2;
    while ((int16_t)i >= 0) {
        g_charge(charge + 2);
        g_set_gpr(31, (uint32_t)i);
        g_set_gpr(30, at);
        g_set_gpr(3, g_read32(at));
        g_call(KIND10_SET_FLAG_BIT);
        charge = 4;
        i -= 1;
        at -= 4;
    }
    g_set_gpr(31, saved31);
    g_set_gpr(30, saved30);
    g_set_gpr(1, sp);
    g_charge(charge + 7);
}

// 80092838 (): sets the ten words at 802593F8 to 0, and the word at 805D8A8C, in the
// original's order (the global between the ninth and the tenth), then calls
// ClearHalf805D8A9C_8009288C with r3 = 802593F8 as the original leaves it. What the block
// holds is not known. Time: 17 before the call, 5 after. Caller: 80035D50.
// Frame 0x10: the back chain and the return address, no saved register.
void ClearBlock802593F8_80092838(void) {
    uint32_t sp = g_gpr(1);
    g_write32(sp - 0x10, sp);
    g_write32(sp + 4, g_lr());
    g_set_gpr(1, sp - 0x10);
    for (uint32_t k = 0; k < 9; k++)
        g_write32(BLOCK_802593F8 + 4 * k, 0);
    g_write32(WORD_805D8A8C, 0);
    g_write32(BLOCK_802593F8 + 0x24, 0);
    g_charge(17);
    g_set_gpr(3, BLOCK_802593F8);
    g_call(CLEAR_HALF_805D8A9C);
    g_set_gpr(1, sp);
    g_charge(5);
}
