// Seeking in, and reading the position of, an object that looks like an open file or
// memory stream: a word at +0x3C that is -1 when the object is not open (a handle?), a
// size at +0x40 and a position at +0x44, all signed words. The names below and the
// reading of the three fields as handle, size and position are guesses from the code
// (a seek with modes 0, 1, 2 like SEEK_SET, SEEK_CUR, SEEK_END, kept within 0..size).
// Their only direct callers are in 801D1318 and 801D1354.
//
// Neither calls another function. Time: each path's blocks as the generated code charges
// them (tools/blocks.py).
#include "guest/guest.h"
#include "native.h"

enum { HANDLE = 0x3C, SIZE = 0x40, POSITION = 0x44 };

// 801976B0: (s, offset, mode) -> the new position, or -1. Nothing is done and -1 comes
// back when the handle is -1. The new position is offset (mode 0), position + offset
// (mode 1) or size + offset (mode 2), added with 32-bit wrap; when it lies in 0..size
// (signed) it is stored at +0x44 and returned, otherwise -1 and nothing is written. Any
// other mode gives -1. Mode 1 reads the position before the size.
//
// Time: 3 to test the handle, 2 to return -1 there (5). Mode 0: 2 + 3 to test against
// the size; 2 to fail there (10); 2 to test below 0, 2 to fail (12), 3 to store (13).
// Mode 1: 2 + 2 + 5; 2 to fail on the size (14); 2, then 2 to fail (16) or 3 (17).
// Mode 2: 2 + 2 + 2 + 4; 2 to fail on the size (15); 2, then 2 (17) or 3 (18). Other
// modes: 2 + 2 + 2 + 2 (11).
void StreamSeek_801976B0(void) {
    uint32_t s = G_ARG(0);
    int32_t offset = (int32_t)G_ARG(1), mode = (int32_t)G_ARG(2);
    unsigned charge = 3;
    if ((int32_t)g_read32(s + HANDLE) == -1) {
        g_charge(charge + 2);
        G_RETURN(-1);
        return;
    }
    charge += 2;  // mode 0?
    int32_t position;
    if (mode == 0) {
        int32_t size = (int32_t)g_read32(s + SIZE);
        position = offset;
        charge += 3;
        if (position > size) {
            g_charge(charge + 2);
            G_RETURN(-1);
            return;
        }
    } else {
        charge += 2;  // mode 1?
        if (mode == 1) {
            int32_t current = (int32_t)g_read32(s + POSITION);
            int32_t size = (int32_t)g_read32(s + SIZE);
            position = (int32_t)((uint32_t)current + (uint32_t)offset);
            charge += 5;
            if (position > size) {
                g_charge(charge + 2);
                G_RETURN(-1);
                return;
            }
        } else {
            charge += 2;  // mode 2?
            if (mode != 2) {
                g_charge(charge + 2);
                G_RETURN(-1);
                return;
            }
            int32_t size = (int32_t)g_read32(s + SIZE);
            position = (int32_t)((uint32_t)size + (uint32_t)offset);
            charge += 4;
            if (size < position) {
                g_charge(charge + 2);
                G_RETURN(-1);
                return;
            }
        }
    }
    charge += 2;  // below 0?
    if (position < 0) {
        g_charge(charge + 2);
        G_RETURN(-1);
        return;
    }
    g_write32(s + POSITION, (uint32_t)position);
    g_charge(charge + 3);
    G_RETURN(position);
}

// 80197780: (s) -> 1 when the handle at +0x3C is -1, else the position at +0x44. Why a
// closed stream gives 1 is not known. Time: 3, then 2 on either path (5).
void StreamPositionOrOne_80197780(void) {
    uint32_t s = G_ARG(0);
    if ((int32_t)g_read32(s + HANDLE) == -1) {
        g_charge(5);
        G_RETURN(1);
        return;
    }
    g_charge(5);
    G_RETURN(g_read32(s + POSITION));
}
