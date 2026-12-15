// Field setters and the unlink of one kind of structure, most of them called only from
// 800966AC, which resets one (it clears +0x14, +0x18 and +0x1C itself, then calls
// 80096148, 800937A0, 80093798, 80096C64 and 800965F4 on it). The layout known from
// the code: a pair of words at +0 and +4, words at +0x28, +0x34 and +0x38, flags at
// +0x30 (bit 0x20000 set and cleared here), and at +0x14/+0x18 the next and previous
// structures of a doubly linked list whose owner is at +0x1C (the owner keeps a count
// at +0x10 and the list's ends at +8 and +0xC). What the structure is, and what the
// fields mean, is not known. Two address getters (80094FB0, 80094FB8) from 80093EE4
// are here too: they return addresses of fields of another structure.
//
// None of these calls another function. Callers named are every direct call in the
// binary.
#include "guest/guest.h"
#include "native.h"

// 80093798 (p, value): stores value at p + 0x38. Caller: 80096740. Time: 2.
void SetField38_80093798(void) {
    g_charge(2);
    g_write32(G_ARG(0) + 0x38, G_ARG(1));
}

// 800937A0 (p, value): stores value at p + 0x34. Caller: 80096734. Time: 2.
void SetField34_800937A0(void) {
    g_charge(2);
    g_write32(G_ARG(0) + 0x34, G_ARG(1));
}

// 80096C64 (p, value): stores value at p + 0x28. Caller: 80096774. Time: 2.
void SetField28_80096C64(void) {
    g_charge(2);
    g_write32(G_ARG(0) + 0x28, G_ARG(1));
}

// 80094FB0 (p) -> p + 0x178. Caller: 80094324. Time: 2.
void AddressPlus178_80094FB0(void) {
    g_charge(2);
    G_RETURN(G_ARG(0) + 0x178);
}

// 80094FB8 (p) -> p + 0x15C. Caller: 80094314. Time: 2.
void AddressPlus15C_80094FB8(void) {
    g_charge(2);
    G_RETURN(G_ARG(0) + 0x15C);
}

// 80096148 (p, value, r5): stores at p + 0 the word 1 when value is 0, and otherwise
// whatever r5 holds (the original never sets r5 on that path: the caller's register),
// then value at p + 4. Caller: 80096728. Time: 6 when value is 0, 5 otherwise.
void SetPairWord_80096148(void) {
    uint32_t p = G_ARG(0), value = G_ARG(1);
    uint32_t first = G_ARG(2);
    if (value == 0) {
        g_charge(6);
        first = 1;
    } else {
        g_charge(5);
    }
    g_write32(p + 0, first);
    g_write32(p + 4, value);
}

// 800965F4 (p, on): sets bit 0x20000 of the word at p + 0x30 when the low byte of on is
// not 0, clears it otherwise. Caller: 80096798. Time: 7 to set, 8 to clear.
void SetFlag20000At30_800965F4(void) {
    uint32_t p = G_ARG(0);
    if ((G_ARG(1) & 0xFF) != 0) {
        g_charge(7);
        g_write32(p + 0x30, g_read32(p + 0x30) | 0x00020000u);
    } else {
        g_charge(8);
        g_write32(p + 0x30, g_read32(p + 0x30) & 0xFFFDFFFFu);
    }
}

// 80096628 (p): takes p out of its owner's doubly linked list. With next = p->+0x14 and
// prev = p->+0x18: next->prev = p->prev when next is not null; then (prev read again)
// prev->next = p->next when prev is not null. Then, when the owner (p->+0x1C) is not
// null: owner->+0x10 is decremented, and (owner read again each time) the owner's ends
// at +8 and +0xC are moved off p (to p->next and p->prev) where they are p. Last, p's
// +0x14, +0x18 and +0x1C are set to 0. Each field is read where the original reads
// it, again after a write that could change it.
// Callers: 80031988, 800377C0, 800380A0, 8003C758, 8003F114, 8003F530, 8004E310.
// Time, by blocks: 3 [+2 next] + 3 [+2 prev] + 3, and with an owner 7 [+2] + 4 [+2],
// then 5.
void UnlinkFromOwner_80096628(void) {
    uint32_t p = G_ARG(0);
    unsigned charge = 3;
    uint32_t next = g_read32(p + 0x14);
    if (next != 0) {
        charge += 2;
        g_write32(next + 0x18, g_read32(p + 0x18));
    }
    charge += 3;
    uint32_t prev = g_read32(p + 0x18);
    if (prev != 0) {
        charge += 2;
        g_write32(prev + 0x14, g_read32(p + 0x14));
    }
    charge += 3;
    uint32_t owner = g_read32(p + 0x1C);
    if (owner != 0) {
        charge += 7;
        g_write32(owner + 0x10, g_read32(owner + 0x10) - 1);
        owner = g_read32(p + 0x1C);
        if (g_read32(owner + 8) == p) {
            charge += 2;
            g_write32(owner + 8, g_read32(p + 0x14));
        }
        charge += 4;
        owner = g_read32(p + 0x1C);
        if (g_read32(owner + 0xC) == p) {
            charge += 2;
            g_write32(owner + 0xC, g_read32(p + 0x18));
        }
    }
    g_charge(charge + 5);
    g_write32(p + 0x14, 0);
    g_write32(p + 0x18, 0);
    g_write32(p + 0x1C, 0);
}
