// Leaf functions of 8005E9AC-80085664 that read and write nothing but their result:
// one-field getters, and tests of a field or of a pointer. Which structures they serve
// is not known; only the offsets are.
//
// Time: one amount per path, as the generated code charges the blocks
// (tools/blocks.py). Callers named are the functions holding every direct `bl` site in
// the binary (tools/blocks.py --callers); calls through a pointer are not found so.
#include "guest/guest.h"
#include "native.h"

enum {
    BYTE_805D8779 = 0x805D8779,  // a byte (r13 - 0x6807)
    WORD_805D87B0 = 0x805D87B0,  // a word (r13 - 0x67D0)
    WORD_805D8850 = 0x805D8850,  // a word (r13 - 0x6730): zero or not is all that is read
    WORD_805D8864 = 0x805D8864,  // a word (r13 - 0x671C)
};

// 8005E9AC () -> the byte at 805D8779, zero-extended. Callers: 80035BD4, 8005F348
// (twice).
void GetByte805D8779_8005E9AC(void) {
    g_charge(2);
    G_RETURN(g_read8(BYTE_805D8779));
}

// 8005F434 () -> the word at 805D8864 when the word at 805D8850 is not zero, else 0.
// Both words are read on every call, 805D8850 first. Caller: 80116870.
void Word805D8864IfWord805D8850_8005F434(void) {
    g_charge(7);
    uint32_t gate = g_read32(WORD_805D8850);
    uint32_t value = g_read32(WORD_805D8864);
    G_RETURN(gate != 0 ? value : 0);
}

// 8005FB40 () -> the word at 805D87B0. Caller: 8010C110 (a jump at its end).
void GetWord805D87B0_8005FB40(void) {
    g_charge(2);
    G_RETURN(g_read32(WORD_805D87B0));
}

// 8006C4DC (p) -> the word at p + 0x14. Callers: 800EF8C8, 800F0324, 801064C0, 80113108,
// 8011DBF4, 8011DF84, 80136920, 80136B00.
void GetWord14_8006C4DC(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0) + 0x14));
}

// 8006CC60 (p) -> 0 when p is CDCDCDCD or null, else 1; nothing is read from memory.
// CDCDCDCD is tested first. (A pointer never set or cleared, by the look of it: a
// guess.) Time: 6 for CDCDCDCD, 8 for null, 9 otherwise. Callers: 8003B36C, 8007C2E4,
// 80103400, 8010A894, 8010EB40, 80134D3C.
void NotNullNotCDCDCDCD_8006CC60(void) {
    uint32_t p = G_ARG(0);
    if (p == 0xCDCDCDCDu) {
        g_charge(6);
        G_RETURN(0);
    } else if (p == 0) {
        g_charge(8);
        G_RETURN(0);
    } else {
        g_charge(9);
        G_RETURN(1);
    }
}

// 8006CC84 (p) -> the word at p. Caller: 8003D56C.
void GetWord0_8006CC84(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0)));
}

// 8006CC8C (p) -> the word at p + 4. Callers: 80027540, 80028318, 8002CC68, 8006CC94,
// 8006CCDC, 8007C2E4, 800959B4, 80103400, 8010A894, 8010EB40, 8010EFE8, 8010F0A8,
// 8010F114 (20 sites).
void GetWord4_8006CC8C(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0) + 4));
}

// 8006CE34 (p) -> the halfword at p + 2, zero-extended. Callers: 80027540, 80028318,
// 8002CC68, 8006CE54, 8006CEA4, 8007C2E4, 80089530, 80103400, 8010A894, 8010EB40,
// 8010F7A8 (18 sites).
void GetHalf2_8006CE34(void) {
    g_charge(2);
    G_RETURN(g_read16(G_ARG(0) + 2));
}

// 80071424 (p) -> 1 when p is not null and the word at p + 0x28 is -1, else 0. Nothing
// is read for a null p. Next to IsNullOrField28Negative (80071450) and the functions of
// field_accessors_8006.c on the same field. Time: 7 for null, 10 for another value, 11
// for -1. Callers: 8007371C, 80103A54.
void Word28IsMinus1_80071424(void) {
    uint32_t p = G_ARG(0);
    if (p == 0) {
        g_charge(7);
        G_RETURN(0);
    } else if (g_read32(p + 0x28) != 0xFFFFFFFFu) {
        g_charge(10);
        G_RETURN(0);
    } else {
        g_charge(11);
        G_RETURN(1);
    }
}

// 800803EC (p) -> 1 when the word at p + 0x27C is not zero, else 0. Callers: 8007E9D8,
// 80080248, 800832FC (three times), 800882A8 (twice), 8008AA6C, 8008AE44.
void Word27CNotZero_800803EC(void) {
    g_charge(5);
    G_RETURN(g_read32(G_ARG(0) + 0x27C) != 0);
}

// 80085578 (p) -> 1 when the halfword at p + 0x2E, read signed, is 7 or 8, else 0. The
// same halfword is what SetHalf2ETo99_80085634 sets and Half2EIsNot99_80085664 tests (a
// state or kind number, a guess). Time: 7 for 7, 9 for 8, 8 otherwise. Callers:
// 8008053C, 80081C74, 80082550, 80084998, 80085D14, 800867E8, 80088DB4, 80088EF0,
// 80089530, 80089BA4, 8008AA6C (18 sites).
void Half2EIs7Or8_80085578(void) {
    int32_t value = (int16_t)g_read16(G_ARG(0) + 0x2E);
    if (value == 7) {
        g_charge(7);
        G_RETURN(1);
    } else if (value == 8) {
        g_charge(9);
        G_RETURN(1);
    } else {
        g_charge(8);
        G_RETURN(0);
    }
}

// 80085600 (p, mask) -> with q the word at p + 4: 0 when q is FFFFFFFF (nothing more is
// read); else 1 when every bit of the low 16 bits of mask is set in the halfword at
// q + 2, else 0. Time: 7 for q = FFFFFFFF, 13 for 1, 12 for 0. Callers: 80081C74,
// 80082550, 80084998, 8008559C, 800856F8, 80085D14, 80089530, 8008A48C, 8008A5B4,
// 8008A9CC (32 sites).
void Half2HasAllBits_80085600(void) {
    uint32_t p = G_ARG(0), mask = G_ARG(1) & 0xFFFF;
    uint32_t q = g_read32(p + 4);
    if (q == 0xFFFFFFFFu) {
        g_charge(7);
        G_RETURN(0);
        return;
    }
    uint32_t bits = g_read16(q + 2);
    if ((mask & bits) == mask) {
        g_charge(13);
        G_RETURN(1);
    } else {
        g_charge(12);
        G_RETURN(0);
    }
}

// 80085664 (p) -> 1 when the halfword at p + 0x2E, read signed, is not 99, else 0.
// 48 direct call sites, in 8008053C-8008AC1C (the first 80080630).
void Half2EIsNot99_80085664(void) {
    g_charge(6);
    int32_t value = (int16_t)g_read16(G_ARG(0) + 0x2E);
    G_RETURN(value != 0x63);
}
