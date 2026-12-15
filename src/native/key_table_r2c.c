// A lookup in a table of 16-byte entries at 802788C0, and a pick between two words at
// 805D76A0.
//
// 800DD124: (key) -> searches the first N entries of the table at 802788C0 for one whose
// first word equals key (unsigned compare), N being the word at 805D90E0. Returns the
// word at +0x08 of the first such entry plus 0x20, or 0 when none matches. Words +0x04
// and +0x0C of the entries are not read. What the entries are is not established; in the
// scripted run the keys looked up are 1 and 2, from 800DD7E8, 800DD860, 800DD904,
// 800E554C and 800EABB0.
//
// 800E556C: (i) -> the word at 805D76A0 + 4 * i when i is 0 or 1, else the word at
// 805D76A0 (as if i were 0). In the scripted run it is called with 0 and 1 from
// 800E5540, 800EAAE8 and 800EABAC, and twice its result goes straight to 800DD124 as
// the key.
//
// Originals: 800DD124 (29 instructions, a stack frame to keep one register), 800E556C
// (9). Neither calls another function.
#include "guest/guest.h"
#include "native.h"

enum {
    TABLE = 0x802788C0,  // 16-byte entries
    COUNT = 0x805D90E0,  // u32: entries in use
    PAIR = 0x805D76A0,   // two words
};

// The original takes 4 instructions to start and 11 for each entry that does not match.
// A search without a match then takes 3 for the loop test that ends it and 8 to return
// 0; a match takes 10 for the matching entry and 12 to return the entry's word. That is
// 15 + 11 * N when nothing matches, 26 + 11 * i when entry i does. The count is re-read on each step in
// the original; nothing here writes memory, so reading it once is the same.
void KeyTable802788C0_Find(void) {
    uint32_t key = G_ARG(0), count = g_read32(COUNT);
    for (uint32_t i = 0; i < count; i++) {
        uint32_t entry = TABLE + (i << 4);
        if (g_read32(entry) == key) {
            g_charge(26 + 11 * i);
            G_RETURN(g_read32(entry + 8) + 0x20);
            return;
        }
    }
    g_charge(15 + 11 * count);
    G_RETURN(0);
}

void GetWord805D76A0_Clamped(void) {
    uint32_t i = G_ARG(0);
    g_charge(9);
    G_RETURN(g_read32(PAIR + 4 * (i < 2 ? i : 0)));
}
