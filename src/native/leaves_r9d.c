// Small functions of round 9 batch d, 801206D4-8018984C, that call no other function:
// two walks of a table of 12-byte entries, one-field setters and getters, a value passed
// through, and a copy of 15 words. What the records are is not known unless a comment
// says so; the names say what is read and written.
//
// Callers named are all the direct `bl` sites in the binary (tools/blocks.py
// --callers). Time: each block as the generated code charges it (tools/blocks.py);
// none of these has a loop helper. None has a float instruction.
#include "guest/guest.h"
#include "native.h"

// 801206D4 (entry) -> an entry further on. entry is a 12-byte entry of a table (as for
// EntryAfterSubtreeCached_80116DF8). When its halfword at +8 (unsigned) is not 0 the
// result is entry + 12 * that halfword and nothing is written. Otherwise the entries
// from entry itself on are walked with a count that starts at 0: an entry whose word at
// +4 is 8 ends the walk there; one whose word at +4 is 4 and word at +0 is 0x59 adds
// one; one whose word at +4 is 4 and word at +0 is 0x5A takes one off, and when the
// count is then not above 0 (signed) the walk ends at the entry after it. The result is
// where the walk ended, and (result - entry) / 12, a signed division that rounds
// towards zero, is stored in the halfword at entry + 8 (its low 16 bits), so the next
// call takes the first path. 0x59 and 0x5A look like the opening and closing marks of
// a block and 8 like an end marker, so this finds the entry after the block that entry
// opens; a guess. There is no other stop: a table without either mark is walked past
// its end, as in the original. Callers: 801207B8 (in 80120760), 8012089C (in
// 80120848). Time: 5 at entry, then 5 for a set halfword; else per entry looked at 3
// for the end test (8 ends it), then 2, then 1 to step on when the word at +4 is not 4;
// else 3, then 2 + 1 for 0x59; else 2, then 1 for neither mark; else 2, then 1 to step
// on when the count is still above 0, or 2 to end after it; 13 at the end.
void EntryAfterBlockCached_801206D4(void) {
    uint32_t entry = G_ARG(0);
    uint32_t skip = g_read16(entry + 8);
    g_charge(5);
    if (skip != 0) {
        g_charge(5);
        G_RETURN(entry + skip * 12);
        return;
    }
    int32_t count = 0;
    uint32_t p = entry;
    for (;;) {
        g_charge(3);
        int32_t kind = (int32_t)g_read32(p + 4);
        if (kind == 8)
            break;
        g_charge(2);
        if (kind == 4) {
            g_charge(3);
            int32_t mark = (int32_t)g_read32(p + 0);
            if (mark == 0x59) {
                g_charge(2);
                count += 1;
            } else {
                g_charge(2);
                if (mark == 0x5A) {
                    g_charge(2);
                    count -= 1;
                    if (count <= 0) {
                        g_charge(2);
                        p += 12;
                        break;
                    }
                }
            }
        }
        g_charge(1);
        p += 12;
    }
    g_charge(13);
    // (p - entry) / 12 as the original does it: the high word of the product with
    // 0x2AAAAAAB, shifted right by one (signed), plus 1 when that is negative.
    int32_t distance = (int32_t)(p - entry);
    int32_t quotient = (int32_t)(((int64_t)0x2AAAAAAB * (int64_t)distance) >> 32) >> 1;
    quotient += (int32_t)((uint32_t)quotient >> 31);
    g_write16(entry + 8, (uint16_t)quotient);
    G_RETURN(p);
}

// 80123C4C (p, value): the byte at p + 0x1C = the low byte of value. r3 is left as it
// came. Caller: 8012EC30 (in 8012EBA4, the only direct one). Time: 2.
void SetByte1C_80123C4C(void) {
    g_charge(2);
    g_write8(G_ARG(0) + 0x1C, (uint8_t)G_ARG(1));
}

// 80135F98 (p) -> q: p is a 12-byte entry of a table, and the byte at p - 2 is the byte
// at +0xA of the entry before it (its depth, by NextShallowerEntry_80135F6C). Walks the
// entries from p itself on and returns the first whose byte at +0xA is not above that
// depth (unsigned), or else whose word at +4 is 8 (an end marker, a guess). So with p
// the entry after a parent, the result is the entry after the parent's subtree; a
// guess, as for 80135F6C, of which this is the variant that starts one entry earlier
// and stops at an equal depth too. There is no other stop: a table without either is
// walked past its end, as in the original. Callers: 8011EA7C (in 8011EA08), 8011FD08
// (in 8011FCB8), 8013614C (in 801360C4). Time: 2 at entry; per entry looked at 3 for
// the byte test, which ends it there, or 3 more for the word test, then 1 when it is 8
// (the return) or 1 to step on.
void NextNotDeeperEntry_80135F98(void) {
    uint32_t p = G_ARG(0);
    uint32_t depth = g_read8(p - 2);
    g_charge(2);
    for (;;) {
        g_charge(3);
        if (g_read8(p + 0xA) <= depth)
            break;
        g_charge(3 + 1);
        if ((int32_t)g_read32(p + 4) == 8)
            break;
        p += 12;
    }
    G_RETURN(p);
}

// 80187698 (p, value): the byte at p + 4 = the low byte of value. r3 is left as it
// came. 11 direct callers, the first 80186E2C. Time: 2.
void SetByte4_80187698(void) {
    g_charge(2);
    g_write8(G_ARG(0) + 4, (uint8_t)G_ARG(1));
}

// 801877F4 (unused, value) -> value. Callers: 80186F9C, 80187084 (in 80186F40), 801871C8
// (in 80187130), 8018732C (in 80187314). Time: 2.
void ReturnSecondArg_801877F4(void) {
    g_charge(2);
    G_RETURN(G_ARG(1));
}

// 80187DC4 (dst, src): copies the 15 words at src to dst, each read just before it is
// written, from the first to the last (so an overlapping copy behaves as the
// original's). r3 is left as it came. Caller: 80187AFC (in 80187AB4, the only direct
// one). Time: 31.
void CopyWords15_80187DC4(void) {
    uint32_t dst = G_ARG(0), src = G_ARG(1);
    g_charge(31);
    for (uint32_t k = 0; k < 15; k++)
        g_write32(dst + 4 * k, g_read32(src + 4 * k));
}

// 801892AC (p) -> the word at p + 8. Callers: 80188F1C (in 80188EEC), 801C957C (in
// 801C9550). Time: 2.
void GetWord8_801892AC(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0) + 8));
}

// 8018984C (p) -> the word at p + 8; the same code as 801892AC. Callers: 801894BC (in
// 8018948C), 801C93FC (in 801C93D0). Time: 2.
void GetWord8_8018984C(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0) + 8));
}
