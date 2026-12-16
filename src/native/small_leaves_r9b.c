// Small functions of 8004A518-80088934 that call nothing: two constants, setters and
// clearers of a field or a global, reads through chains of pointers, a position that
// steps through a range (wrapping or clamped), a record cleared and reset, and a node
// moved to the end of a doubly linked list. What the records and globals are is not
// known unless a comment says so; the names say what is read and written.
//
// Callers named are all the direct `bl` sites in the binary (tools/blocks.py
// --callers). Time: each block as the generated code charges it (tools/blocks.py).
#include "guest/guest.h"
#include "native.h"

enum {
    BYTE_805D8950 = 0x805D8950,  // .sbss, r13 - 0x6630
    FLAG_805D89B0 = 0x805D89B0,  // a word (.sbss, r13 - 0x65D0) set to 1 and 0
};

// 8004A518 () -> 0xC. Caller: 8004A5E4 (in 8004A5D4). Time: 2.
void Return0C_8004A518(void) {
    g_charge(2);
    G_RETURN(0xC);
}

// 8004AC64 (p, value): the word at p + 4 = value. r3 is left as it came. Caller:
// 8004A60C (in 8004A5D4). Time: 2.
void SetWord4_8004AC64(void) {
    g_charge(2);
    g_write32(G_ARG(0) + 4, G_ARG(1));
}

// 8004D4B4 (p) -> the word at p + 4, or -1 when p is null or the word at p is 0.
// Callers: 800F7AF0 (in 800F7930), 801143F8 (in 801143F4), 801157A8 (in 80115704).
// Time: 4 for a null p; 7 otherwise.
void Word4IfWord0_8004D4B4(void) {
    uint32_t p = G_ARG(0);
    if (p == 0) {
        g_charge(4);
        G_RETURN(0xFFFFFFFFu);
        return;
    }
    g_charge(7);
    if (g_read32(p) == 0) {
        G_RETURN(0xFFFFFFFFu);
        return;
    }
    G_RETURN(g_read32(p + 4));
}

// divw as the reference does it: a quotient that does not exist (a divisor of 0, or
// -2^31 by -1) comes out -1 for a negative dividend and 0 otherwise.
static uint32_t divw(int32_t dividend, int32_t divisor) {
    if (divisor == 0 || (dividend == INT32_MIN && divisor == -1))
        return dividend < 0 ? 0xFFFFFFFFu : 0;
    return (uint32_t)(dividend / divisor);
}

// 8004D5DC (p, delta) -> the new position, or -1. p is a record of a pointer q (+0), a
// position (+4) and a signed byte (+8); the word at q + 8 is the size of the range.
// -1 when p or q is null (nothing written). With the byte not 0 the position wraps:
// position += delta is stored, read back, made the remainder of a signed division by
// the size (divw, mullw, subf) and stored, read back, and when negative the size is
// added and it is stored again; the position read back is returned. With the byte 0 it
// is clamped: when position + delta is negative or not below the size (signed), -1 and
// nothing written; else the sum is stored and read back. The byte is read before the
// size. Callers: 800F7BF0, 800F7C20, 800F7DD8, 800F7E50 (in 800F7930), 80114498 (in
// 8011447C), 801144D0 (in 801144B0). A cursor in a list of q's size, by the look of it
// (a guess).
// Time: 4 for a null p, 7 for a null q; wrapping 65, 67 when the remainder was
// negative; clamped 14 for a negative sum, 16 for one not below the size, 18 stored.
void StepPositionInRange_8004D5DC(void) {
    uint32_t p = G_ARG(0), delta = G_ARG(1);
    if (p == 0) {
        g_charge(4);
        G_RETURN(0xFFFFFFFFu);
        return;
    }
    uint32_t q = g_read32(p);
    if (q == 0) {
        g_charge(7);
        G_RETURN(0xFFFFFFFFu);
        return;
    }
    int8_t wraps = (int8_t)g_read8(p + 8);
    uint32_t size = g_read32(q + 8);
    if (wraps != 0) {
        g_charge(65);
        g_write32(p + 4, g_read32(p + 4) + delta);
        uint32_t position = g_read32(p + 4);
        uint32_t quotient = divw((int32_t)position, (int32_t)size);
        g_write32(p + 4, position - quotient * size);
        uint32_t rest = g_read32(p + 4);
        if ((int32_t)rest < 0) {
            g_charge(2);
            g_write32(p + 4, rest + size);
        }
        G_RETURN(g_read32(p + 4));
        return;
    }
    uint32_t position = g_read32(p + 4);
    int32_t next = (int32_t)(position + delta);
    if (next < 0) {
        g_charge(14);
        G_RETURN(0xFFFFFFFFu);
        return;
    }
    if (next >= (int32_t)size) {
        g_charge(16);
        G_RETURN(0xFFFFFFFFu);
        return;
    }
    g_charge(18);
    g_write32(p + 4, position + delta);
    G_RETURN(g_read32(p + 4));
}

// 8004DA6C () -> 0x18. Caller: 8004DB1C (in 8004DB0C). Time: 2.
void Return18_8004DA6C(void) {
    g_charge(2);
    G_RETURN(0x18);
}

// 8004ED8C (p, value) -> r: with q the word at p + 4 and r the word at q + 4, the word
// at r + 0x20 = value. r3 is left holding r, as the original leaves it (both direct
// callers, 8005A660 and 8005A674 in 8005A474, load r3 anew straight after; declared INT
// so the test compares it all the same). Time: 4.
void SetWord20Through4_4_8004ED8C(void) {
    uint32_t p = G_ARG(0), value = G_ARG(1);
    g_charge(4);
    uint32_t q = g_read32(p + 4);
    uint32_t r = g_read32(q + 4);
    g_write32(r + 0x20, value);
    G_RETURN(r);
}

// 8004EEF8 (p, i, src): nothing when i (signed) is not 0 or 1, or src is null. Else,
// with r the word at (the word at p + 4) + 4, the three words at src are copied to
// r + 0x4C + 12 * i, each read just before it is written; reads in the original's
// order: p + 4, src, then r's address. r3 is left holding r on that path, as it came
// on the others (the only direct caller, 80123F54 in 80123E1C, loads r3 anew; declared
// INT so the test compares it). Time: 2 for i of 2 and up, 4 for a negative i, 6 for a
// null src, 20 for the copy.
void SetTriple4CThrough4_4_8004EEF8(void) {
    uint32_t p = G_ARG(0), src = G_ARG(2);
    int32_t i = (int32_t)G_ARG(1);
    if (i >= 2) {
        g_charge(2);
        return;
    }
    if (i < 0) {
        g_charge(4);
        return;
    }
    if (src == 0) {
        g_charge(6);
        return;
    }
    g_charge(20);
    uint32_t q = g_read32(p + 4);
    uint32_t first = g_read32(src);
    uint32_t r = g_read32(q + 4);
    uint32_t dst = r + ((uint32_t)i * 12 + 0x4C);
    g_write32(dst, first);
    g_write32(dst + 4, g_read32(src + 4));
    g_write32(dst + 8, g_read32(src + 8));
    G_RETURN(r);
}

// 80058388 (p) -> the halfword (zero-extended) at s + 0x50, where s is reached from p
// through the words at +4, +0, +4 and +0x5C in turn. Caller: 80115BB4 (in 80115B68).
// Time: 6.
void Half50Through4_0_4_5C_80058388(void) {
    uint32_t p = G_ARG(0);
    g_charge(6);
    uint32_t a = g_read32(p + 4);
    uint32_t b = g_read32(a);
    uint32_t c = g_read32(b + 4);
    uint32_t s = g_read32(c + 0x5C);
    G_RETURN(g_read16(s + 0x50));
}

// 8005F8E8 (value): the byte at 805D8950 = the low byte of value. Caller: 8011CB1C (in
// 8011CB18). Time: 2.
void SetByte805D8950_8005F8E8(void) {
    g_charge(2);
    g_write8(BYTE_805D8950, (uint8_t)G_ARG(0));
}

// 8006BF3C (obj, unused, n): the first n (the low 16 bits of r5, signed) halfwords of
// the array whose address is the word at obj + 0x10 are set to 0, that word read again
// before every store; then the halfword at obj + 0x2A = 0, the words at obj + 0x1C,
// + 0x20 and + 8 = 0, and those at obj + 0x78 and + 0x7C = 1. For n above 8 the stores
// go eight to a pass while the count is below n - 8, then one at a time up to n; the
// count is compared as a signed halfword. r3 is left as it came. Caller: 8006C08C (in
// 8006C04C). What obj is, is not known.
// Time: 7, then 13 at the end; for n of 1 and up 4 more; for n above 8, 3 + 3 and 26 a
// pass of eight; then 5 + 3 and 4 a halfword (generated loop helpers: the test that
// ends a pass is not charged again).
void ClearHalves10AndReset_8006BF3C(void) {
    uint32_t obj = G_ARG(0), n_bits = G_ARG(2);
    int32_t n = (int16_t)n_bits;
    uint32_t count = 0;
    g_charge(7);
    if (n > 0) {
        g_charge(4);
        if (n > 8) {
            int32_t limit = (int16_t)(n_bits - 8);
            uint32_t offset = 0;
            g_charge(3 + 3);
            while ((int16_t)count < limit) {
                g_charge(26);
                for (uint32_t k = 0; k < 8; k++)
                    g_write16(g_read32(obj + 0x10) + offset + 2 * k, 0);
                count += 8;
                offset += 16;
            }
        }
        g_charge(5 + 3);
        uint32_t offset = (uint32_t)(int32_t)(int16_t)count << 1;
        while ((int16_t)count < n) {
            g_charge(4);
            g_write16(g_read32(obj + 0x10) + offset, 0);
            count++;
            offset += 2;
        }
    }
    g_charge(13);
    g_write16(obj + 0x2A, 0);
    g_write32(obj + 0x1C, 0);
    g_write32(obj + 0x20, 0);
    g_write32(obj + 8, 0);
    g_write32(obj + 0x78, 1);
    g_write32(obj + 0x7C, 1);
}

// 8006DF68 (p): zeroes the words at p + 0, + 4, + 0xC, + 0x14, + 0x1C and the bytes at
// p + 8, + 0x10, + 0x18, in address order. r3 is left as it came. Callers: 8006E074,
// 8006E2C4, 8006E314, 8006E380, 8006E574, 8006EC20 (in 8006DF90-8006EADC). Time: 10.
void ClearRecord20_8006DF68(void) {
    uint32_t p = G_ARG(0);
    g_charge(10);
    g_write32(p + 0, 0);
    g_write32(p + 4, 0);
    g_write8(p + 8, 0);
    g_write32(p + 0xC, 0);
    g_write8(p + 0x10, 0);
    g_write32(p + 0x14, 0);
    g_write8(p + 0x18, 0);
    g_write32(p + 0x1C, 0);
}

// 8006ED6C (): the word at 805D89B0 = 1. Caller: 8007463C (in 80074630). Time: 3.
void SetFlag805D89B0_8006ED6C(void) {
    g_charge(3);
    g_write32(FLAG_805D89B0, 1);
}

// 8006ED78 (): the word at 805D89B0 = 0. Caller: 8007465C (in 80074650). Time: 3.
void ClearFlag805D89B0_8006ED78(void) {
    g_charge(3);
    g_write32(FLAG_805D89B0, 0);
}

// 8007DF98 (p): the word at p = 0. Callers: 8007D9F8 (in 8007D8F8), 80088508 (in
// 800884E4). Time: 3.
void ClearWord0_8007DF98(void) {
    g_charge(3);
    g_write32(G_ARG(0), 0);
}

// 80086F30 (p) -> 1 when the halfword at p + 0x2E, read signed, is 7, else 0. Caller:
// 80086B24 (in 800867E8). Time: 5.
void Half2EIs7_80086F30(void) {
    g_charge(5);
    G_RETURN((int16_t)g_read16(G_ARG(0) + 0x2E) == 7 ? 1 : 0);
}

// 80086F44 (p) -> 1 when the halfword at p + 0x2E, read signed, is 8, else 0. Caller:
// 80086A3C (in 800867E8). Time: 5.
void Half2EIs8_80086F44(void) {
    g_charge(5);
    G_RETURN((int16_t)g_read16(G_ARG(0) + 0x2E) == 8 ? 1 : 0);
}

// 80088934 (list, node): node is taken out of the list it is in and put at the end of
// list. A node has next (+0x14), previous (+0x18) and its list (+0x1C); a list has its
// first node (+8), its last (+0xC) and a count (+0x10). Unlinking: the next node's
// previous = node's previous, when there is a next; the previous node's next = node's
// next (read again), when there is a previous; when node has a list, that list's count
// is lowered by one, and its first (or last) node, when it is node, becomes node's next
// (or previous); node's list is read again before each of the two. Then node's next,
// previous and list = 0 and its next = 0 once more (as the original stores them);
// node's previous = list's last, node's list = list; list's first = node when it was 0,
// else the last node's next = node; list's last = node, and its count goes up by one.
// The names are by what is done; what the lists hold is not known. r3 is left as it
// came. Callers: 800884D0 (in 80088430), 80096B50 (in 80096A9C), 800EDCE8 (in
// 800ED3D0).
// Time: 27, 2 more for a next, 2 for a previous, 11 for a list of node's, and 2 more
// each when its first or its last node is node.
void List_MoveNodeToEnd_80088934(void) {
    uint32_t list = G_ARG(0), node = G_ARG(1);
    g_charge(3);
    uint32_t next = g_read32(node + 0x14);
    if (next != 0) {
        g_charge(2);
        g_write32(next + 0x18, g_read32(node + 0x18));
    }
    g_charge(3);
    uint32_t previous = g_read32(node + 0x18);
    if (previous != 0) {
        g_charge(2);
        g_write32(previous + 0x14, g_read32(node + 0x14));
    }
    g_charge(3);
    uint32_t owner = g_read32(node + 0x1C);
    if (owner != 0) {
        g_charge(7);
        g_write32(owner + 0x10, g_read32(owner + 0x10) - 1);
        owner = g_read32(node + 0x1C);
        if (g_read32(owner + 8) == node) {
            g_charge(2);
            g_write32(owner + 8, g_read32(node + 0x14));
        }
        g_charge(4);
        owner = g_read32(node + 0x1C);
        if (g_read32(owner + 0xC) == node) {
            g_charge(2);
            g_write32(owner + 0xC, g_read32(node + 0x18));
        }
    }
    g_charge(11);
    g_write32(node + 0x14, 0);
    g_write32(node + 0x18, 0);
    g_write32(node + 0x1C, 0);
    g_write32(node + 0x14, 0);
    g_write32(node + 0x18, g_read32(list + 0xC));
    g_write32(node + 0x1C, list);
    g_charge(2);
    if (g_read32(list + 8) == 0)
        g_write32(list + 8, node);
    else
        g_write32(g_read32(list + 0xC) + 0x14, node);
    g_charge(5);
    g_write32(list + 0xC, node);
    g_write32(list + 0x10, g_read32(list + 0x10) + 1);
}
