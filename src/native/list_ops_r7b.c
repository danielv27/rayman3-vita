// Lists and small tables of round 7 batch b: unlinking a node from a doubly linked list
// with an owner, moving it to the tail of another, a search through a singly linked
// list, a four-entry key table, and compacting an array of 0x84-byte records.
//
// The list layout, as the code uses it: a node has next at +4, prev at +8 and its owner
// at +0xC; an owner has the head at +0, the tail at +4 and a count at +8. That reading
// rests on the code; what the lists hold is not known.
//
// Time: each block as the generated code charges it; for 80091F94, its own blocks only
// (the callee passes its own time). It builds the original's stack frame (since round
// 12; docs/NATIVE.md, "The stack frame"): see its comment.
#include "guest/guest.h"
#include "native.h"

enum {
    GET_WORD4_8006C4CC = 0x8006C4CC,  // (p) -> the word at p + 4
    RECORDS_8048FB34 = 0x8048FB34,    // an array of 0x84-byte records
    COUNT_805D9014 = 0x805D9014,      // .sbss (r13 - 0x5F6C): the number of records in it
    COUNTER_805D904C = 0x805D904C,    // .sbss (r13 - 0x5F34): counts records of one kind
};

// The original's stack frame (docs/NATIVE.md, "The stack frame"), as open_frame and
// close_frame in calls_r11k.c.
typedef struct {
    uint32_t sp;        // the caller's r1
    uint32_t frame;     // sp - size
    int first;          // first saved register (r14-r31), 32 when none
    uint32_t saved[18]; // their values on entry
} Frame;

// stwu r1, -size(r1); the return address at sp + 4; registers first..31 saved at
// frame + at, upwards; r1 = the frame.
static void open_frame(Frame *f, uint32_t size, int first, uint32_t at) {
    f->sp = g_gpr(1);
    f->frame = f->sp - size;
    f->first = first;
    g_write32(f->frame, f->sp);
    g_write32(f->sp + 4, g_lr());
    for (int r = first; r < 32; r++) {
        f->saved[r - first] = g_gpr(r);
        g_write32(f->frame + at + 4 * (uint32_t)(r - first), f->saved[r - first]);
    }
    g_set_gpr(1, f->frame);
}

// The saved registers and r1 back as they came.
static void close_frame(const Frame *f) {
    for (int r = f->first; r < 32; r++) g_set_gpr(r, f->saved[r - f->first]);
    g_set_gpr(1, f->sp);
}

// The unlink both functions below start with: n's neighbours are joined, its owner's
// count goes down by one and the owner's head or tail moves off n, then n's next, prev
// and owner are cleared. Every pointer is read again where the original reads it again.
// Returns the time the original's blocks take for it, the final clearing block left to
// the caller: 9 with no neighbours and no owner (three tests of 3), +2 for a next, +2
// for a prev, +11 for an owner, +2 if n was its head, +2 if n was its tail.
static uint32_t unlink_node(uint32_t n) {
    uint32_t time = 3;
    uint32_t next = g_read32(n + 4);
    if (next != 0) {
        time += 2;
        g_write32(next + 8, g_read32(n + 8));
    }
    time += 3;
    uint32_t prev = g_read32(n + 8);
    if (prev != 0) {
        time += 2;
        g_write32(prev + 4, g_read32(n + 4));
    }
    time += 3;
    uint32_t owner = g_read32(n + 0xC);
    if (owner != 0) {
        time += 7;
        g_write32(owner + 8, g_read32(owner + 8) - 1);
        owner = g_read32(n + 0xC);
        if (g_read32(owner + 0) == n) {
            time += 2;
            g_write32(owner + 0, g_read32(n + 4));
        }
        time += 4;
        owner = g_read32(n + 0xC);
        if (g_read32(owner + 4) == n) {
            time += 2;
            g_write32(owner + 4, g_read32(n + 8));
        }
    }
    g_write32(n + 4, 0);
    g_write32(n + 8, 0);
    g_write32(n + 0xC, 0);
    return time;
}

// 80091F10 (n): unlink_node (n). r3 is left as it came. Callers: 8004DF10 (in 8004DEE4),
// 8004E04C (in 8004E02C). Time: unlink_node's, plus 5 (the clearing block).
void ListNode_Unlink_80091F10(void) {
    uint32_t time = unlink_node(G_ARG(0));
    g_charge(time + 5);
}

// 80091F94 (list, n): unlinks n (as 80091F10; then n's next is cleared a second time)
// and appends it at the tail of the owner GetWord4 (list) gives: n's prev = that owner's
// tail, n's owner = the owner, then the owner's head = n if the head is null, else the
// old tail's next = n; the owner's tail = n; its count goes up by one. GetWord4 is
// called anew before each step, as in the original (6 calls). r3 is left as the last
// call leaves it (the owner); declared INT for that. Caller: 8004DF40 (in 8004DEE4).
// Time: 10 + unlink_node's - 3 before the first call (the clearing block here is 7
// instructions long), then 4, 3, 3, 2 and 2 (either branch), 2, 3 between the calls,
// and 10 after the last.
// Frame 0x10: r31 saved at +0xC and r30 at +8, r31 = n and r30 = list during the calls;
// each call of GetWord4 names its site (the fourth is 80092068 or 80092078).
void ListNode_MoveToTail_80091F94(void) {
    uint32_t list = G_ARG(0), n = G_ARG(1);
    Frame f;
    open_frame(&f, 0x10, 30, 8);
    g_set_gpr(31, n);
    g_set_gpr(30, list);
    uint32_t time = unlink_node(n);  // includes 3 for the first block, which is 10 here
    g_write32(n + 4, 0);
    g_charge(time + 7 + 7);
    g_set_gpr(3, list);
    g_call_from(GET_WORD4_8006C4CC, 0x80092038);
    g_charge(4);
    g_write32(n + 8, g_read32(g_gpr(3) + 4));
    g_set_gpr(3, list);
    g_call_from(GET_WORD4_8006C4CC, 0x80092048);
    g_charge(3);
    g_write32(n + 0xC, g_gpr(3));
    g_set_gpr(3, list);
    g_call_from(GET_WORD4_8006C4CC, 0x80092054);
    g_charge(3);
    if (g_read32(g_gpr(3) + 0) == 0) {
        g_charge(2);
        g_set_gpr(3, list);
        g_call_from(GET_WORD4_8006C4CC, 0x80092068);
        g_charge(2);
        g_write32(g_gpr(3) + 0, n);
    } else {
        g_charge(2);
        g_set_gpr(3, list);
        g_call_from(GET_WORD4_8006C4CC, 0x80092078);
        g_charge(2);
        g_write32(g_read32(g_gpr(3) + 4) + 4, n);
    }
    g_charge(2);
    g_set_gpr(3, list);
    g_call_from(GET_WORD4_8006C4CC, 0x80092088);
    g_charge(3);
    g_write32(g_gpr(3) + 4, n);
    g_set_gpr(3, list);
    g_call_from(GET_WORD4_8006C4CC, 0x80092094);
    close_frame(&f);
    g_charge(10);
    uint32_t owner = g_gpr(3);
    g_write32(owner + 8, g_read32(owner + 8) + 1);
}

// 8008ED50 (list, key, id) -> node or 0: walks the singly linked list whose first node
// is the word at list + 4 (next at +0) and returns the first node whose word at +4 is
// key and whose halfword at +0x10, low 10 bits, is the low halfword of id; 0 if none.
// Callers: 8008EE84 (in 8008EE40), 8008F4AC (in 8008F478).
// Time: 5 to the first test, 2 at the end; per node 6 when the key differs, 10 when
// the key matches but the id does not, 7 for the node returned.
void ListFindKeyAndId_8008ED50(void) {
    uint32_t node = g_read32(G_ARG(0) + 4);
    uint32_t key = G_ARG(1);
    uint32_t id = G_ARG(2) & 0xFFFF;
    g_charge(3);
    for (;;) {
        g_charge(2);
        if (node == 0) {
            g_charge(2);
            G_RETURN(0);
            return;
        }
        g_charge(3);
        if (g_read32(node + 4) == key) {
            g_charge(4);
            if ((g_read16(node + 0x10) & 0x3FFu) == id) {
                G_RETURN(node);
                return;
            }
        }
        g_charge(1);
        node = g_read32(node + 0);
    }
}

// 8011F914 (p, key, value): a table of up to four keys at p + 0x19C (words) with a
// halfword value each at p + 0x1B0, the number in use at p + 0x1AC. If key is among
// the first count entries, its value is replaced; otherwise, unless count is 4, key and
// value are appended and count goes up by one (read again before it is increased). A
// count above 4 is not checked: the search then reads past the table, and the append
// writes past it, as in the original. r3 is left as p, or as p + 2 * index when a key
// is found (the original's address arithmetic); declared INT for that.
// Callers: 800513DC (in 8005132C), 80051488 (in 800513E4), 8011FA0C, 8011FA48 (in
// 8011F984). Time: 7, then 6 per entry passed over; 7 more for the entry found; or 2
// after the search, and 10 more when it appends.
void KeyTable4_Set_8011F914(void) {
    uint32_t p = G_ARG(0), key = G_ARG(1), value = G_ARG(2);
    uint32_t count = g_read32(p + 0x1AC);
    uint32_t i = 0;
    g_charge(7);
    if (count != 0) {
        for (;;) {
            g_charge(3);
            if (g_read32(p + 0x19C + 4 * i) == key) {
                g_charge(4);
                g_write16(p + 2 * i + 0x1B0, (uint16_t)value);
                G_RETURN(p + 2 * i);
                return;
            }
            g_charge(3);
            i++;
            if (--count == 0)
                break;
        }
    }
    g_charge(2);
    if (i == 4)
        return;
    g_charge(10);
    g_write32(p + 4 * i + 0x19C, key);
    g_write16(p + 2 * i + 0x1B0, (uint16_t)value);
    g_write32(p + 0x1AC, g_read32(p + 0x1AC) + 1);
}

// 800C88DC (): compacts the array of 0x84-byte records at 8048FB34, of which the word at
// 805D9014 says how many are in use (read once at the start). A record whose first word
// has bit 0x01000000 set is dropped (and if it also has 0x00080000, the counter at
// 805D904C goes down by one); the others are moved down over the gaps, word by word
// (two words read, then both written; a record already in place is not copied). The
// number dropped is then taken from 805D9014 (read again). r3 is left as the original
// leaves it (the last word it loaded into r3); declared INT for that, as the callers
// were not all read. Callers: 800C9850 (in 800C9360), 800D47C4 (in 800D476C).
// Time: 8 + 2 per test + 4; per record 12 dropped with 0x00080000, 9 dropped without,
// 8 kept in place, 95 moved (its copy loop charged 5 a pass, 16 passes).
void CompactRecords84_800C88DC(void) {
    uint32_t count = g_read32(COUNT_805D9014);
    uint32_t r3 = 0x80490000u;  // the high half of the array's address
    uint32_t dst = RECORDS_8048FB34, src = RECORDS_8048FB34;
    uint32_t dropped = 0;
    g_charge(8);
    for (uint32_t i = 0;; i++) {
        g_charge(2);
        if (i >= count)
            break;
        uint32_t first = g_read32(src);
        r3 = first;
        g_charge(3);
        if (first & 0x01000000u) {
            g_charge(2);
            if (first & 0x00080000u) {
                r3 = g_read32(COUNTER_805D904C);
                g_write32(COUNTER_805D904C, r3 - 1);
                g_charge(3);
            }
            g_charge(2);
            dropped++;
        } else {
            g_charge(2);
            if (src != dst) {
                g_charge(5);
                for (uint32_t k = 0; k < 16; k++) {
                    g_charge(5);
                    uint32_t a = g_read32(src + 8 * k);
                    uint32_t b = g_read32(src + 8 * k + 4);
                    r3 = a;
                    g_write32(dst + 8 * k, a);
                    g_write32(dst + 8 * k + 4, b);
                }
                g_charge(2);
                g_write32(dst + 0x80, g_read32(src + 0x80));
            }
            g_charge(1);
            dst += 0x84;
        }
        g_charge(2);
        src += 0x84;
    }
    g_charge(4);
    g_write32(COUNT_805D9014, g_read32(COUNT_805D9014) - dropped);
    G_RETURN(r3);
}
