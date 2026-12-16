// Round 8 batch b: the three functions around a table of 32 slots with a word of
// in-use bits, the setter of a flag bit that also copies 21 words, and an indexed read
// from a singly linked list.
//
// The slot table, as the code uses it: 16-byte entries at 80421A18, and at 805D873C a
// word with bit i set while slot i is taken. What the entries hold is not known.
//
// Time: each block as the generated code charges it (given per function).
#include "guest/guest.h"
#include "native.h"

enum {
    SLOTS_80421A18 = 0x80421A18,       // 16-byte entries (.bss)
    SLOTS_USED_805D873C = 0x805D873C,  // a word of in-use bits (.sbss, r13 - 0x6844)
};

// slw of 1: the count's low six bits are used, and 32 to 63 give 0.
static uint32_t one_shifted_left(uint32_t count) {
    return (count & 0x20) ? 0 : 1u << (count & 0x1F);
}

// 80047410 (p, bit, set, src): the counterpart of Byte155BitAndCopy21_800473C0. Sets
// (set not 0) or clears (set 0) the bit (1 << bit) of the byte at p + 0x155, where bit
// is the low byte of r4 and the mask is cut to a byte (a bit of 8 or more changes
// nothing; the byte is read and stored all the same). Then, when src is not null,
// copies the 21 words at src to p + 0x100, two words a pass (both read, then both
// written), the last alone. r3 is left as the original leaves it, which is not a result
// as far as is known: p without src, else the nineteenth word copied (src + 0x48). The
// only direct caller, 8005A690, returns right after the call without setting r3, so
// its own callers could read it. Time: 6, then 4 to set or 3 to clear, then 2; with
// src 5 + 10 passes of 5 + 3 more.
void SetByte155BitAndCopy21_80047410(void) {
    uint32_t p = G_ARG(0), set = G_ARG(2), src = G_ARG(3);
    uint32_t mask = one_shifted_left(G_ARG(1) & 0xFF) & 0xFF;
    g_charge(6);
    uint32_t flags = g_read8(p + 0x155);
    if (set != 0) {
        g_charge(4);
        g_write8(p + 0x155, (uint8_t)(flags | mask));
    } else {
        g_charge(3);
        g_write8(p + 0x155, (uint8_t)(flags & ~mask));
    }
    g_charge(2);
    if (src == 0)
        return;
    uint32_t a = 0;
    for (uint32_t i = 0; i < 10; i++) {
        a = g_read32(src + 8 * i);
        uint32_t b = g_read32(src + 4 + 8 * i);
        g_write32(p + 0x100 + 8 * i, a);
        g_write32(p + 0x104 + 8 * i, b);
    }
    g_write32(p + 0x150, g_read32(src + 0x50));
    g_charge(5 + 10 * 5 + 3);
    G_RETURN(a);
}

// 8004D670 (list, index) -> the word at + 0xC of the list's entry number index, or 0.
// As the code uses it: h, the word at list + 0, has a node at h + 0 and a count at
// h + 8 (signed); a node has the next node at + 0. The entry is reached from the node
// at h + 0 by count - index - 1 steps, so that node is entry count - 1 and the chain
// runs towards entry 0. The byte at list + 8 (signed) chooses what an index outside
// 0 .. count - 1 does: when it is 0 the result is 0; otherwise the index is taken
// modulo the count (signed division, a negative remainder made positive by adding the
// count), and a count of 0 gives 0. A null list or a null h gives 0. The division is
// as the reference has it for its one overflow (0x80000000 by -1: quotient -1). What
// the entries are is not known. 17 direct callers, the first 8004D7A8.
// Time: 4 for a null list, 7 for a null h. Otherwise 9, then without the modulo 2 or 4
// for an index refused (+ 2: 13 below 0, 15 at or above the count) and 4 for one
// taken; with it 2 (+ 2 for a count of 0), 47 for the division (`divw` 40, `mullw` 5)
// and 2 more for a negative remainder. Then 5, the walk, and 2. The walk of n steps
// (n above 0): 4, then for n of 8 or more 9 for every 8 steps and 2, then for the n & 7
// left over, if any, 2 and 2 a step.
void ListEntryWordC_8004D670(void) {
    uint32_t list = G_ARG(0), index = G_ARG(1);
    if (list == 0) {
        g_charge(4);
        G_RETURN(0);
        return;
    }
    uint32_t h = g_read32(list);
    if (h == 0) {
        g_charge(7);
        G_RETURN(0);
        return;
    }
    int32_t wraps = (int8_t)g_read8(list + 8);
    uint32_t count = g_read32(h + 8);
    uint32_t time = 9;
    if (wraps != 0) {
        time += 2;
        if (count == 0) {
            g_charge(time + 2);
            G_RETURN(0);
            return;
        }
        time += 47;
        int32_t dividend = (int32_t)index, divisor = (int32_t)count;
        uint32_t quotient = (index == 0x80000000u && divisor == -1)
                                ? 0xFFFFFFFFu
                                : (uint32_t)(dividend / divisor);
        index -= quotient * count;
        if ((int32_t)index < 0) {
            time += 2;
            index += count;
        }
    } else {
        time += 2;
        if ((int32_t)index < 0) {
            g_charge(time + 2);
            G_RETURN(0);
            return;
        }
        time += 2;
        if ((int32_t)index >= (int32_t)count) {
            g_charge(time + 2);
            G_RETURN(0);
            return;
        }
    }
    time += 5;
    uint32_t steps = count - index - 1;
    uint32_t node = g_read32(h);
    if ((int32_t)steps > 0) {
        time += 4;
        uint32_t eights = steps >> 3, rest = steps;
        if (eights != 0) {
            for (uint32_t i = 0; i < eights * 8; i++)
                node = g_read32(node);
            time += 9 * eights + 2;
            rest = steps & 7;
        }
        if (rest != 0) {
            for (uint32_t i = 0; i < rest; i++)
                node = g_read32(node);
            time += 2 + 2 * rest;
        }
    }
    g_charge(time + 2);
    G_RETURN(g_read32(node + 0xC));
}

// 8005E910 (out) -> the address of the first free slot's entry, or 0 when all 32 are
// taken. Looks for the lowest clear bit of the word at 805D873C; when there is one,
// reads the word again, stores it with that bit set, stores the slot's number as a
// halfword at out, and returns 80421A18 + 16 * the number. With no free slot nothing is
// stored. Caller (the only direct one): 8005D330. Time: 4, then 6 for every taken slot
// passed over and 2 for the test that ends the search, then 2, then 9 for a slot found
// or 2 for none: 17 + 6 * the number, or 202 for none. (The search has a second exit,
// 2 more, for a number that reaches 32 with the bit still set; the bit is 0 by then, so
// it is never taken. It is kept as the code has it.)
void Slot_Take_8005E910(void) {
    uint32_t out = G_ARG(0);
    uint32_t used = g_read32(SLOTS_USED_805D873C);
    uint32_t bit = 1, slot = 0, time = 4;
    for (;;) {
        time += 2;
        if ((bit & used) == 0)
            break;
        time += 2;
        if (slot >= 0x20)
            break;
        time += 2;
        bit <<= 1;
        slot++;
    }
    time += 2;
    if (slot >= 0x20) {
        g_charge(time + 2);
        G_RETURN(0);
        return;
    }
    g_charge(time + 9);
    uint32_t now = g_read32(SLOTS_USED_805D873C);
    g_write32(SLOTS_USED_805D873C, now | bit);
    g_write16(out, (uint16_t)slot);
    G_RETURN(SLOTS_80421A18 + (slot << 4));
}

// 8005E96C (slot): clears the bit (1 << slot) of the word at 805D873C, where slot is
// the low 16 bits of r3 (a number of 32 or more whose bit 0x20 is set clears nothing;
// the word is stored all the same). r3 is left as the original leaves it, the slot cut
// to 16 bits; not a result as far as is known (the only direct caller, 8005D39C, loads
// r3 again at once). Time: 7.
void Slot_Release_8005E96C(void) {
    uint32_t slot = G_ARG(0) & 0xFFFF;
    g_charge(7);
    uint32_t used = g_read32(SLOTS_USED_805D873C);
    g_write32(SLOTS_USED_805D873C, used & ~one_shifted_left(slot));
    G_RETURN(slot);
}

// 8005E988 (slot) -> 80421A18 + 16 * slot, the address of the slot's entry; slot is
// the low 16 bits of r3. 8 direct callers, the first 80054B90. Time: 5.
void Slot_Entry_8005E988(void) {
    g_charge(5);
    G_RETURN(SLOTS_80421A18 + ((G_ARG(0) & 0xFFFF) << 4));
}
