// Functions of 80027004-80033A48 on NUL-terminated byte strings: the last occurrence of a
// character (strrchr-like), a comparison that ignores case (stricmp-like), and a search of
// a list of named records by that comparison. The bytes are compared as signed chars, as
// the originals do.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them; the block with a call is charged before
// it, and the callee passes its own time. Callers named are every direct `bl` site
// (tools/blocks.py --callers).
#include "guest/guest.h"
#include "native.h"

enum {
    STRCPY_800186E8 = 0x800186E8,             // (dst, src) -> dst
    ASCII_TO_UPPER_IN_PLACE_800270B4 = 0x800270B4,  // native: (s)
    STRICMP_800270F0 = 0x800270F0,            // (a, b) -> -1, 0 or 1 (below)
    NAMED_LIST_803E9760 = 0x803E9760,         // 803E7C0C + 0x1B54: a list's header, or 0
};

// 80027004 (s, c) -> the address of the last byte of s equal to c (the low byte of its
// argument, as a signed char), the terminating NUL counting (c = 0 gives the NUL); 0 when
// there is none. The search goes back from the NUL and stops at s, which is tested last.
// Callers: 800EE068, 8013B8A8, 8013B8C4. Time: 1, 4 for each byte of s and its NUL; 1;
// then for each step back 3, and 4 more unless it reached s; at the end 5, and 2 when the
// byte there is not c.
void StrRChr_80027004(void) {
    uint32_t s = G_ARG(0);
    int8_t c = (int8_t)G_ARG(1);
    g_charge(1);
    uint32_t p = s;
    int8_t byte;
    do {
        g_charge(4);
        byte = (int8_t)g_read8(p);
        p++;
    } while (byte != 0);
    g_charge(1);
    for (;;) {
        g_charge(3);
        p--;
        if (p == s)
            break;
        g_charge(4);
        if ((int8_t)g_read8(p) == c)
            break;
    }
    g_charge(5);
    if ((int8_t)g_read8(p) == c) {
        G_RETURN(p);
        return;
    }
    g_charge(2);
    G_RETURN(0);
}

// 800270F0 (a, b) -> -1, 0 or 1: compares a and b without regard to case. Each is copied
// (strcpy, 800186E8) into a 512-byte buffer in the original's 0x410-byte frame (a to
// frame + 0x208, b to frame + 8) and made upper case there (AsciiToUpperInPlace,
// 800270B4); the copies are compared byte by byte as signed chars: -1 or 1 at the first
// difference, -1 when a ends first, 1 when b ends first, 0 when both end together. The
// buffers' addresses go to the callees, so they are at the original's address (the
// caller's r1 - 0x410), and r1 is set to that frame for the calls and put back at the
// end; the frame also holds the back chain, the return address and r31 at + 0x40C (b
// during the calls). Longer strings overrun the buffers, as in the original. Callers: 27 (800322D8,
// 80032810, 80032DCC, 80033A94, 80035A40, 80037464, 8003747C, 80038B78, 800397B0,
// 8003C4C8, 80040A00, 8005FEE4, 80064AB4, 8006A18C, 8006A1A4, 800701E0, 800991E0,
// 80099268, 8009F50C, 800EE268, 800F6D00, 80116B0C, 8011D55C, 8011D59C, 8012D6B0,
// 8012F73C, 801834E0). Time: 8, 3, 2 and 2 before the four calls, 3; for each pair of
// equal bytes 3, 3, 4, 1 and 2; a difference: 3, 3, 4 and 2 (below) or 1 and 2 (above);
// a's end: 3, then 3 and 2 when b goes on, 3 and 4 when it ends too; b's end: 3, 3, then
// 3 and 4; 6.
void StrICmp_800270F0(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1);
    uint32_t sp = g_gpr(1), frame = sp - 0x410;
    uint32_t buf_a = frame + 0x208, buf_b = frame + 8;
    g_charge(8);
    g_write32(frame, sp);
    g_write32(sp + 4, g_lr());
    g_write32(frame + 0x40C, g_gpr(31));
    g_set_gpr(31, b);
    g_set_gpr(1, frame);
    g_set_gpr(4, a);
    g_set_gpr(3, buf_a);
    g_call(STRCPY_800186E8);
    g_charge(3);
    g_set_gpr(4, b);
    g_set_gpr(3, buf_b);
    g_call(STRCPY_800186E8);
    g_charge(2);
    g_set_gpr(3, buf_a);
    g_call(ASCII_TO_UPPER_IN_PLACE_800270B4);
    g_charge(2);
    g_set_gpr(3, buf_b);
    g_call(ASCII_TO_UPPER_IN_PLACE_800270B4);
    g_set_gpr(31, g_read32(frame + 0x40C));
    g_set_gpr(1, sp);
    g_charge(3);
    uint32_t pa = buf_a, pb = buf_b;
    int32_t result;
    int8_t ca;
    for (;;) {
        g_charge(3);
        ca = (int8_t)g_read8(pa);
        if (ca == 0)
            break;
        g_charge(3);
        int8_t cb = (int8_t)g_read8(pb);
        if (cb == 0)
            break;
        g_charge(4);
        if (ca < cb) {
            g_charge(2);
            result = -1;
            goto done;
        }
        g_charge(1);
        if (ca > cb) {
            g_charge(2);
            result = 1;
            goto done;
        }
        g_charge(2);
        pa++, pb++;
    }
    g_charge(3);
    if ((int8_t)g_read8(pb) != 0) {
        g_charge(2);
        result = -1;
    } else {
        g_charge(4);
        result = ca != 0 ? 1 : 0;
    }
done:
    g_charge(6);
    G_RETURN((uint32_t)result);
}

// 80033A48 (name) -> the first record of the list at 803E9760 whose name (at record +
// 0x20) equals name by StrICmp_800270F0, or 0. The word at 803E9760 is the list's header
// (0: no list), whose first word is the first record; records are linked through the
// word at +0xC. 0 for a null name. Callers: 801056C4, 80115FB4, 801228D0, 801228FC.
// Time: 11; 2 and 7 without a list; 2, then 2 and 7 for a null name; 2; for each record
// 2 (the test), 3 before the call and 2 after, then 1 when the name differs or 2 when it
// matches; 1 at the end of the list; 7. Frame: 0x10 bytes, r31 at + 0xC (the record
// during its call), r30 at + 8 (name); written on every path.
void FindNamedRecord_80033A48(void) {
    uint32_t name = G_ARG(0);
    uint32_t sp = g_gpr(1), frame = sp - 0x10;
    uint32_t saved31 = g_gpr(31), saved30 = g_gpr(30);
    g_write32(frame, sp);
    g_write32(sp + 4, g_lr());
    g_write32(frame + 0xC, saved31);
    g_write32(frame + 8, saved30);
    g_charge(11);
    uint32_t header = g_read32(NAMED_LIST_803E9760);
    if (header == 0) {
        g_charge(2 + 7);
        G_RETURN(0);
        return;
    }
    g_charge(2);
    if (name == 0) {
        g_charge(2 + 7);
        G_RETURN(0);
        return;
    }
    g_set_gpr(1, frame);
    g_set_gpr(30, name);
    g_charge(2);
    uint32_t record = g_read32(header);
    for (;;) {
        g_charge(2);
        if (record == 0)
            break;
        g_charge(3);
        g_set_gpr(3, name);
        g_set_gpr(4, record + 0x20);
        g_set_gpr(31, record);
        g_call(STRICMP_800270F0);
        g_charge(2);
        if (g_gpr(3) == 0) {
            g_set_gpr(31, g_read32(frame + 0xC));
            g_set_gpr(30, g_read32(frame + 8));
            g_set_gpr(1, sp);
            g_charge(2 + 7);
            G_RETURN(record);
            return;
        }
        g_charge(1);
        record = g_read32(record + 0xC);
    }
    g_set_gpr(31, g_read32(frame + 0xC));
    g_set_gpr(30, g_read32(frame + 8));
    g_set_gpr(1, sp);
    g_charge(1 + 7);
    G_RETURN(0);
}
