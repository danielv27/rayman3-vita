// Round 11 batch l: functions of 801BAB44-801DC3B4 that call other game functions,
// none of them native yet except 8019699C (MemmoveVia800031EC_8019699C). What the
// records are is not known unless a comment says so.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them; the block with a call is charged
// before it, the callee passes its own time; `mtlr` counts 2, `stmw`/`lmw` 11. Callers
// named are every direct `bl` site in the binary (tools/blocks.py --callers); "no direct
// caller" means the function is reached through a pointer (or, for the static
// initialisers, from the start-up list of such functions).
//
// Stack frames (since round 11): every function here builds the original's frame around
// its calls: the back chain at sp - SIZE, the return address (g_lr()) at sp + 4, each
// register the original saves in its slot, r1 at the frame during the calls, and each
// callee-saved register the original changes holding during a call what the original
// has in it; r1 and those registers are put back before returning. Any other word the
// original writes into its frame is written too, at its address and in its order.
// Each callee gets the argument registers as the original sets them; registers the
// original does not set before a call are left as they are (so they hold what the
// previous callee left, as in the original).
#include <math.h>
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    STRCMP_80018504 = 0x80018504,          // (a, b) -> <0, 0, >0: a byte compare of two
                                           // strings (strcmp, by what it does)
    REGISTER_GLOBAL_8001DF18 = 0x8001DF18, // __register_global_object (object, dtor, link)
    AX_SET_8007_800A8BD8 = 0x800A8BD8,     // (voice, p): copies three halfwords from p
                                           // into the voice (interrupts off meanwhile)
    DVD_BLOCK_STATUS_800B3B40 = 0x800B3B40,// DVDGetCommandBlockStatus (block)
    VOICE_VOLUME_800BD910 = 0x800BD910,    // (voice, level 0..127)
    VOICE_PAN_800BD97C = 0x800BD97C,       // (voice, level 0..127)
    VOICE_START_800BD9E8 = 0x800BD9E8,     // (voice): sets flag bits in its entry
    VOICE_STOP_800BDA10 = 0x800BDA10,      // (voice): clears and sets flag bits
    MEMMOVE_8019699C = 0x8019699C,         // (dst, src, n) (native)
    MEMSET_801969FC = 0x801969FC,          // (dst, byte, n) (memset, by what it does)
    POP_FREE_80196A20 = 0x80196A20,        // (p) -> a word taken from a free stack
    INIT_RECORD_8019BCCC = 0x8019BCCC,     // (obj, a, size, b, c, d, e) -> obj
    READ_WORD_801B0030 = 0x801B0030,       // (stream, &word): reads a word from a stream
    READ_FLOAT_801B0700 = 0x801B0700,      // (stream, &single): the same for a single
    CALL_801D268C = 0x801D268C,            // (q, f1 = the single at q + 0x18)
    CALL_801D29CC = 0x801D29CC,            // (the word at q + 0xC)
    CALL_801D2B38 = 0x801D2B38,            // (the word at q + 0xC)
    DTOR_8019BC90 = 0x8019BC90,            // the destructor the initialisers register
    TREE_END_80238FC8 = 0x80238FC8,        // the tree's end node (all trees share it)
    KEY_NONE_805D83A8 = 0x805D83A8,        // .sbss: a key that compares as no key
    BYTE_805D9900 = 0x805D9900,
    WORD_805D99A8 = 0x805D99A8,
    MODE_805D9948 = 0x805D9948,
    K127_805DC214 = 0x805DC214,            // the single 127.0
};

// lfs: a single widened to double exactly; a NaN keeps its payload (a signalling one
// stays signalling). As load_single in small_fields_r8f.c.
static double load_single(uint32_t addr) {
    uint32_t bits = g_read32(addr);
    if (((bits >> 23) & 0xFF) != 0xFF) {
        float f;
        memcpy(&f, &bits, sizeof f);
        return (double)f;
    }
    uint64_t wide = ((uint64_t)(bits & 0x80000000u) << 32) | 0x7FF0000000000000ull |
                    ((uint64_t)(bits & 0x007FFFFFu) << 29);
    double d;
    memcpy(&d, &wide, sizeof d);
    return d;
}

// The second factor of fmuls as the CPU takes it: rounded to 25 bits (no change for a
// single). As round_to_25_bits in floats_r10f.c.
static double round_to_25_bits(double value) {
    uint64_t bits;
    memcpy(&bits, &value, sizeof bits);
    uint64_t fraction = bits & 0x000FFFFFFFFFFFFFull;
    uint64_t keep = 0xFFFFFFFFF8000000ull, round = 0x0000000008000000ull;
    if ((bits & 0x7FF0000000000000ull) == 0 && fraction != 0) {
        unsigned shift = (unsigned)__builtin_clzll(fraction) - 11;
        if (shift < 28) {
            keep = ~((1ull << (27 - shift)) - 1);
            round >>= shift;
        } else {
            keep = ~0ull;
            round = 0;
        }
    }
    bits = (bits & keep) + (bits & round);
    memcpy(&value, &bits, sizeof value);
    return value;
}

// fctiwz as the reference does it: toward zero; a NaN and values below the range give
// 0x80000000, values of 2^31 and above 0x7FFFFFFF; the register then holds that word
// under 0xFFF80000, with bit 32 set for a result of 0 from a negative value. As
// fctiwz_bits in floats_r10f.c.
static uint64_t fctiwz_bits(double value) {
    uint32_t result;
    double t = trunc(value);
    if (isnan(value))
        result = 0x80000000u;
    else if (t >= 2147483648.0)
        result = 0x7FFFFFFFu;
    else if (t < -2147483648.0)
        result = 0x80000000u;
    else
        result = (uint32_t)(int32_t)t;
    return 0xFFF8000000000000ull | result | ((result == 0 && signbit(value)) ? 0x100000000ull : 0);
}

static double double_from_bits(uint64_t bits) {
    double d;
    memcpy(&d, &bits, sizeof d);
    return d;
}

// The frame of a function that saves only the return address: 0x10 bytes, the back
// chain and the return address. r1 is lowered to it; returns the caller's sp.
static uint32_t enter_frame16(void) {
    uint32_t sp = g_gpr(1);
    g_write32(sp - 0x10, sp);
    g_write32(sp + 4, g_lr());
    g_set_gpr(1, sp - 0x10);
    return sp;
}

// 801BAB44 (p) -> as MEMSET_801969FC leaves r3: a record stream's "clear n bytes" step.
// cursor = the word at p + 0x10; n = the word at cursor + (the word at p + 0x24) + 4;
// the word at p + 0x10 = cursor + 8; memset (the word at p + 0x18 + the word at p + 0xC,
// 0, n); then the word at p + 0xC += n (read again after the call). That p + 0x18 is a
// buffer and p + 0xC a position in it is read from the code; what the stream is, is not
// known. No direct caller. Time: 18 before the call, 10 after.
// Frame 0x10: back chain, return address at sp + 4, r31 at sp - 4, r30 at sp - 8;
// during the call r30 = p, r31 = n.
void ClearNextChunk_801BAB44(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp = g_gpr(1), frame = sp - 0x10;
    uint32_t saved31 = g_gpr(31), saved30 = g_gpr(30);
    g_charge(18);
    g_write32(frame, sp);
    g_write32(sp + 4, g_lr());
    g_write32(sp - 4, saved31);
    g_write32(sp - 8, saved30);
    uint32_t cursor = g_read32(p + 0x10);
    uint32_t offset = g_read32(p + 0x24);
    uint32_t n = g_read32(cursor + offset + 4);
    g_write32(p + 0x10, cursor + 8);
    uint32_t buffer = g_read32(p + 0x18);
    uint32_t position = g_read32(p + 0xC);
    g_set_gpr(1, frame);
    g_set_gpr(30, p);
    g_set_gpr(31, n);
    g_set_gpr(3, buffer + position);
    g_set_gpr(4, 0);
    g_set_gpr(5, n);
    g_call(MEMSET_801969FC);
    g_charge(10);
    g_write32(p + 0xC, g_read32(p + 0xC) + n);
    g_set_gpr(31, saved31);
    g_set_gpr(30, saved30);
    g_set_gpr(1, sp);
}

// The static initialisers below run once, at start-up (frame 4): each sets up one global
// record with INIT_RECORD_8019BCCC (obj, name?, size, count, parent, link, 0) and
// registers it for destruction (__register_global_object (obj as the first callee
// returns it, 8019BC90, link record)). The arguments are addresses in .data and small
// numbers; what they mean (a class descriptor with a size, by the look of it) is a
// guess. r3 is left as the second callee leaves it. Time: 14 or 15 before the first
// call, 5 before the second, 5 after. Frame 0x10: back chain and return address only.
static void init_and_register(uint32_t before, uint32_t obj, uint32_t a, uint32_t size,
                              uint32_t count, uint32_t parent, uint32_t link8,
                              uint32_t link) {
    g_charge(before);
    uint32_t sp = enter_frame16();
    g_set_gpr(3, obj);
    g_set_gpr(4, a);
    g_set_gpr(5, size);
    g_set_gpr(6, count);
    g_set_gpr(7, parent);
    g_set_gpr(8, link8);
    g_set_gpr(9, 0);
    g_call(INIT_RECORD_8019BCCC);
    g_charge(5);
    g_set_gpr(4, DTOR_8019BC90);
    g_set_gpr(5, link);
    g_call(REGISTER_GLOBAL_8001DF18);
    g_set_gpr(1, sp);
    g_charge(5);
}

void StaticInit_801BFA74(void) {
    init_and_register(14, 0x803B5E54, 0x801F6BC8, 0x44, 3, 0x803B5C94, 0, 0x803B5E48);
}

void StaticInit_801C1144(void) {
    init_and_register(15, 0x803B5EEC, 0x801F6EE8, 0x4C, 3, 0x803B5E54, 0x801C0E6C, 0x803B5EE0);
}

void StaticInit_801C7E78(void) {
    init_and_register(15, 0x803B5F2C, 0x801F70B0, 0x38, 4, 0x803B5F6C, 0x801C7D74, 0x803B5F20);
}

void StaticInit_801CF454(void) {
    init_and_register(15, 0x803B61C4, 0x801F727C, 0x28, 1, 0x803B5C94, 0x801CF3FC, 0x803B61B8);
}

void StaticInit_801CFD6C(void) {
    init_and_register(15, 0x803B625C, 0x801F7314, 0x2C, 1, 0x803B5C94, 0x801CFD10, 0x803B6250);
}

// 801CC84C: static initialiser. The byte at 803B5FE4 = the byte at 805D9900 (and the
// same byte into this function's frame at its sp + 8, as the original does), the words
// at 803B5FE8, 803B5FEC, 803B5FF0 = 0; then __register_global_object (803B5FE4,
// 801CC89C, 803B5FD8). r3 as the callee leaves it. No direct caller. Time: 16 before
// the call, 5 after. Frame 0x10: back chain, return address, the byte at frame + 8.
void StaticInit_801CC84C(void) {
    g_charge(16);
    uint32_t sp = enter_frame16();
    uint8_t b = g_read8(BYTE_805D9900);
    g_write8(0x803B5FE4, b);
    g_write8(sp - 0x10 + 8, b);
    g_write32(0x803B5FE8, 0);
    g_write32(0x803B5FEC, 0);
    g_write32(0x803B5FF0, 0);
    g_set_gpr(3, 0x803B5FE4);
    g_set_gpr(4, 0x801CC89C);
    g_set_gpr(5, 0x803B5FD8);
    g_set_gpr(6, b);
    g_call(REGISTER_GLOBAL_8001DF18);
    g_set_gpr(1, sp);
    g_charge(5);
}

// 801DB74C: static initialiser. The word at 805D99A8 = 0, then __register_global_object
// (805D99A8, 801DB788, 803B7800). r3 as the callee leaves it. No direct caller. Time: 11
// before the call, 5 after. Frame 0x10: back chain and return address.
void StaticInit_801DB74C(void) {
    g_charge(11);
    uint32_t sp = enter_frame16();
    g_write32(WORD_805D99A8, 0);
    g_set_gpr(3, WORD_805D99A8);
    g_set_gpr(4, 0x801DB788);
    g_set_gpr(5, 0x803B7800);
    g_call(REGISTER_GLOBAL_8001DF18);
    g_set_gpr(1, sp);
    g_charge(5);
}

// The search both tree functions below make: a red-black tree whose nodes hold
// (left +0, ?, right +8, ..., key +0x10, a string pointer), end = 80238FC8. From node
// down to the end: when the key at *keyp is KEY_NONE (the word at 805D83A8) the node's
// key is taken as not less; else when the node's key is KEY_NONE it is less; else it is
// less when strcmp (node key, *keyp) < 0. Less: go right; not less: result = node, go
// left. So result = the first node whose key is not less than *keyp (lower_bound).
// The registers reg_result and reg_node (callee-saved) hold result and node during each
// strcmp call, as in the original. Time per pass as the generated code charges it: 2 for
// the loop test, 4, then 2 (KEY_NONE key) or 3 + 2 (KEY_NONE node) or 3 + 1 + call + 1,
// then 2 and 2. r3 and r4 are set before each strcmp call: (node key, *keyp).
static uint32_t tree_lower_bound(uint32_t keyp, uint32_t result, uint32_t node,
                                 int reg_result, int reg_node) {
    for (;;) {
        g_charge(2);
        if (node == TREE_END_80238FC8)
            return result;
        g_charge(4);
        uint32_t key = g_read32(keyp);
        uint32_t none = g_read32(KEY_NONE_805D83A8);
        int less;
        if (key == none) {
            g_charge(2);
            less = 0;
        } else {
            g_charge(3);
            uint32_t node_key = g_read32(node + 0x10);
            if (node_key == none) {
                g_charge(2);
                less = 1;
            } else {
                g_charge(1);
                g_set_gpr(reg_result, result);
                g_set_gpr(reg_node, node);
                g_set_gpr(3, node_key);
                g_set_gpr(4, key);
                g_call(STRCMP_80018504);
                g_charge(1);
                less = (g_gpr(3) >> 31) != 0;
            }
        }
        g_charge(2);
        if (less) {
            g_charge(2);
            node = g_read32(node + 8);
        } else {
            g_charge(2);
            result = node;
            node = g_read32(node + 0);
        }
    }
}

// 801C6FF0 (tree, keyp) -> the first node of the tree at the word at tree whose string
// key is not less than the one at *keyp (lower_bound; the end node 80238FC8 when none):
// see tree_lower_bound. header = the word at tree; the search starts at the word at
// header + 4 with result = header. Callers: 801C62A0 (in 801C6274), 801CE5A4 (in
// 801CE550). Time: 14 at the start, the passes, 10 at the end.
// Frame 0x20: back chain, return address, r31 at sp - 4, r30 at sp - 8, r29 at
// sp - 0xC, r28 at sp - 0x10; during each call r28 = keyp, r29 = result, r30 = node,
// r31 = 80238FC8. r5 = header from the start (the original sets it; the callee does
// not read it).
void TreeLowerBound_801C6FF0(void) {
    uint32_t tree = G_ARG(0), keyp = G_ARG(1);
    uint32_t sp = g_gpr(1), frame = sp - 0x20;
    uint32_t saved31 = g_gpr(31), saved30 = g_gpr(30), saved29 = g_gpr(29), saved28 = g_gpr(28);
    g_charge(14);
    g_write32(frame, sp);
    g_write32(sp + 4, g_lr());
    g_write32(sp - 4, saved31);
    g_write32(sp - 8, saved30);
    g_write32(sp - 0xC, saved29);
    g_write32(sp - 0x10, saved28);
    uint32_t header = g_read32(tree);
    uint32_t root = g_read32(header + 4);
    g_set_gpr(1, frame);
    g_set_gpr(28, keyp);
    g_set_gpr(31, TREE_END_80238FC8);
    g_set_gpr(5, header);
    uint32_t result = tree_lower_bound(keyp, header, root, 29, 30);
    g_charge(10);
    g_set_gpr(31, saved31);
    g_set_gpr(30, saved30);
    g_set_gpr(29, saved29);
    g_set_gpr(28, saved28);
    g_set_gpr(1, sp);
    G_RETURN(result);
}

// 801C7B24 (out, tree, keyp): the word at out = the node of the tree at the word at
// tree whose key equals the one at *keyp, or the tree's header (its end) when there is
// none: it = lower_bound (as 801C6FF0); when it is the header, or *keyp is less than
// its key (the same three-way rule: KEY_NONE node key: not less; KEY_NONE *keyp: less;
// else strcmp (*keyp, node key) < 0), the result is the header (std::map::find, by what
// it does). The original goes through two words of its frame: it at frame + 8 always,
// the header at frame + 0xC when that is the result, and r3 is left as the address of
// the word it took (frame + 8 or frame + 0xC; declared INT). Callers: 801C5944,
// 801C5C10 (in 801C56A4), 801C81BC (in 801C7EFC).
// Time: 22 at the start (stmw 11), the passes (tree_lower_bound), 7; then: it is the
// header: 2 + 4; KEY_NONE node key: 4 + 2 + 2 + 1; KEY_NONE *keyp: 4 + 3 + 2 + 2 + 4;
// else 4 + 3 + 1 + call + 1 + 2, then 4 (less) or 1 (not less); 18 at the end (lmw 11,
// mtlr 2).
// Frame 0x30: back chain, return address, r26-r31 at frame + 0x18 .. + 0x2C (stmw);
// during each call r26 = the result so far, r27 = node (80238FC8 at the last call),
// r28 = 80238FC8, r29 = out, r30 = tree, r31 = keyp.
void TreeFind_801C7B24(void) {
    uint32_t out = G_ARG(0), tree = G_ARG(1), keyp = G_ARG(2);
    uint32_t sp = g_gpr(1), frame = sp - 0x30;
    uint32_t saved[6];
    for (int i = 0; i < 6; i++)
        saved[i] = g_gpr(26 + i);
    g_charge(22);
    g_write32(frame, sp);
    g_write32(sp + 4, g_lr());
    for (int i = 0; i < 6; i++)
        g_write32(frame + 0x18 + 4 * i, saved[i]);
    uint32_t header = g_read32(tree);
    uint32_t root = g_read32(header + 4);
    g_set_gpr(1, frame);
    g_set_gpr(28, TREE_END_80238FC8);
    g_set_gpr(29, out);
    g_set_gpr(30, tree);
    g_set_gpr(31, keyp);
    uint32_t it = tree_lower_bound(keyp, header, root, 26, 27);
    g_charge(7);
    g_write32(frame + 8, it);
    int end;
    if (g_read32(tree) == it) {
        g_charge(2);
        end = 1;
    } else {
        g_charge(4);
        uint32_t it_key = g_read32(it + 0x10);
        uint32_t none = g_read32(KEY_NONE_805D83A8);
        if (it_key == none) {
            g_charge(2 + 2);
            end = 0;
        } else {
            g_charge(3);
            uint32_t key = g_read32(keyp);
            if (key == none) {
                g_charge(2 + 2);
                end = 1;
            } else {
                g_charge(1);
                g_set_gpr(26, it);
                g_set_gpr(27, TREE_END_80238FC8);
                g_set_gpr(3, key);
                g_set_gpr(4, it_key);
                g_call(STRCMP_80018504);
                g_charge(1 + 2);
                end = (g_gpr(3) >> 31) != 0;
            }
        }
    }
    uint32_t taken;
    if (end) {
        g_charge(4);
        taken = frame + 0xC;
        g_write32(taken, g_read32(tree));
    } else {
        g_charge(1);
        taken = frame + 8;
    }
    g_charge(18);
    g_write32(out, g_read32(taken));
    for (int i = 0; i < 6; i++)
        g_set_gpr(26 + i, saved[i]);
    g_set_gpr(1, sp);
    G_RETURN(taken);
}

// 801D0420 (stream) -> the word at stream + 0xC before it grows: the word at
// stream + 0x10 += 4; READ_WORD_801B0030 (stream, &w) with w = 0 first (a temporary at
// frame + 8); then the word at (the word at stream + 0x18) + (the word at stream + 0xC)
// = w, and the word at stream + 0xC += 4 (each read again). Reads a word from one
// stream into an output buffer, by the look of it. r5 = the old word at stream + 0x10
// at the call (as the original leaves it). No direct caller. Time: 12 before the call,
// 13 after.
// Frame 0x20: back chain, return address, r31 at sp - 4 (= stream during the call),
// the temporary w at frame + 8.
void CopyStreamWord_801D0420(void) {
    uint32_t s = G_ARG(0);
    uint32_t sp = g_gpr(1), frame = sp - 0x20, saved31 = g_gpr(31);
    g_charge(12);
    g_write32(frame, sp);
    g_write32(sp + 4, g_lr());
    g_write32(sp - 4, saved31);
    g_write32(frame + 8, 0);
    uint32_t count = g_read32(s + 0x10);
    g_write32(s + 0x10, count + 4);
    g_set_gpr(1, frame);
    g_set_gpr(31, s);
    g_set_gpr(3, s);
    g_set_gpr(4, frame + 8);
    g_set_gpr(5, count);
    g_call(READ_WORD_801B0030);
    g_charge(13);
    uint32_t w = g_read32(frame + 8);
    uint32_t buffer = g_read32(s + 0x18);
    uint32_t position = g_read32(s + 0xC);
    g_write32(buffer + position, w);
    uint32_t again = g_read32(s + 0xC);
    g_write32(s + 0xC, again + 4);
    g_set_gpr(31, saved31);
    g_set_gpr(1, sp);
    G_RETURN(again);
}

// 801D0480 (stream) -> the word at stream + 0xC before it grows: as 801D0420 with
// READ_FLOAT_801B0700 and no clearing of the temporary first; the single at frame + 8 is
// copied (lfs, stfsx: its 32 bits) to (the word at stream + 0x18) + (the word at
// stream + 0xC). Float registers: f0 = that single (both halves, lfs); no other (the
// callee's are as it leaves them). No direct caller. Time: 10 before the call, 13 after.
// Frame 0x20: back chain, return address, r31 at sp - 4 (= stream during the call).
void CopyStreamSingle_801D0480(void) {
    uint32_t s = G_ARG(0);
    uint32_t sp = g_gpr(1), frame = sp - 0x20, saved31 = g_gpr(31);
    g_charge(10);
    g_write32(frame, sp);
    g_write32(sp + 4, g_lr());
    g_write32(sp - 4, saved31);
    uint32_t count = g_read32(s + 0x10);
    g_write32(s + 0x10, count + 4);
    g_set_gpr(1, frame);
    g_set_gpr(31, s);
    g_set_gpr(3, s);
    g_set_gpr(4, frame + 8);
    g_set_gpr(5, count);
    g_call(READ_FLOAT_801B0700);
    g_charge(13);
    uint32_t bits = g_read32(frame + 8);
    double f0 = load_single(frame + 8);
    uint32_t buffer = g_read32(s + 0x18);
    uint32_t position = g_read32(s + 0xC);
    g_write32(buffer + position, bits);
    uint32_t again = g_read32(s + 0xC);
    g_write32(s + 0xC, again + 4);
    g_set_fpr_single(0, f0);
    g_set_gpr(31, saved31);
    g_set_gpr(1, sp);
    G_RETURN(again);
}

// The end of 801D2958 and 801D2AD0: the byte at q + 0x2D goes up by one (stored), the
// word at q + 0x28 = state, the byte is read again and stored less one. r3 = the byte as
// read the second time (before the decrement).
static uint32_t bump_and_set_state(uint32_t q, uint32_t state) {
    uint8_t b = g_read8(q + 0x2D);
    g_write8(q + 0x2D, (uint8_t)(b + 1));
    g_write32(q + 0x28, state);
    uint8_t again = g_read8(q + 0x2D);
    g_write8(q + 0x2D, (uint8_t)(again - 1));
    return again;
}

// 801D2958 (?, q) -> the byte at q + 0x2D as read the second time: when the word at
// q + 4 (a sound voice) is not 0, VOICE_STOP_800BDA10 (it) and then 801D268C (q, f1 =
// the single at q + 0x18); when the word at q + 0xC is not 0, 801D29CC (it); then state
// 1 (bump_and_set_state). r3 on entry is not read. Float registers: f1 = the single at
// q + 0x18 (both halves) before the second call, as the callee then leaves it; none
// otherwise. No direct caller. Time: 8; 1 + call, 3 + call when the voice is set; 3;
// 1 + call when q + 0xC is set; 14 at the end.
// Frame 0x10: back chain, return address, r31 at sp - 4 (= q during the calls).
void StopAndSetState1_801D2958(void) {
    uint32_t q = G_ARG(1);
    uint32_t sp = g_gpr(1), frame = sp - 0x10, saved31 = g_gpr(31);
    g_charge(8);
    g_write32(frame, sp);
    g_write32(sp + 4, g_lr());
    g_write32(sp - 4, saved31);
    g_set_gpr(1, frame);
    g_set_gpr(31, q);
    uint32_t voice = g_read32(q + 4);
    if (voice != 0) {
        g_charge(1);
        g_set_gpr(3, voice);
        g_call(VOICE_STOP_800BDA10);
        g_charge(3);
        g_set_fpr_single(1, load_single(q + 0x18));
        g_set_gpr(3, q);
        g_call(CALL_801D268C);
    }
    g_charge(3);
    uint32_t other = g_read32(q + 0xC);
    if (other != 0) {
        g_charge(1);
        g_set_gpr(3, other);
        g_call(CALL_801D29CC);
    }
    g_charge(14);
    uint32_t r3 = bump_and_set_state(q, 1);
    g_set_gpr(31, saved31);
    g_set_gpr(1, sp);
    G_RETURN(r3);
}

// 801D2AD0 (?, q) -> as 801D2958 with VOICE_START_800BD9E8 (it) alone for the voice,
// 801D2B38 (the word at q + 0xC), and state 3. No float instruction. No direct caller.
// Time: 8; 1 + call when the voice is set; 3; 1 + call when q + 0xC is set; 14.
// Frame 0x10: back chain, return address, r31 at sp - 4 (= q during the calls).
void StartAndSetState3_801D2AD0(void) {
    uint32_t q = G_ARG(1);
    uint32_t sp = g_gpr(1), frame = sp - 0x10, saved31 = g_gpr(31);
    g_charge(8);
    g_write32(frame, sp);
    g_write32(sp + 4, g_lr());
    g_write32(sp - 4, saved31);
    g_set_gpr(1, frame);
    g_set_gpr(31, q);
    uint32_t voice = g_read32(q + 4);
    if (voice != 0) {
        g_charge(1);
        g_set_gpr(3, voice);
        g_call(VOICE_START_800BD9E8);
    }
    g_charge(3);
    uint32_t other = g_read32(q + 0xC);
    if (other != 0) {
        g_charge(1);
        g_set_gpr(3, other);
        g_call(CALL_801D2B38);
    }
    g_charge(14);
    uint32_t r3 = bump_and_set_state(q, 3);
    g_set_gpr(31, saved31);
    g_set_gpr(1, sp);
    G_RETURN(r3);
}

// VOICE_STOP_800BDA10 (stop != 0) or VOICE_START_800BD9E8 (stop == 0), with r3 as set.
static void call_stop_or_start(int stop) {
    if (stop)
        g_call(VOICE_STOP_800BDA10);
    else
        g_call(VOICE_START_800BD9E8);
}

// One object of 801D4E88 / 801D4F38: when the word at obj + 4 (a voice) is not 0,
// VOICE_STOP_800BDA10 or VOICE_START_800BD9E8 (it); then the byte at obj + 0x2D up by one, the word at obj + 0x28 = state,
// the byte read again and stored less one, the byte at obj + 0x48 = flag. Returns the
// byte as read again, less one, in 32 bits (r3 as the original leaves it); *r4 = the
// first byte plus one (r4 as the original leaves it).
static uint32_t voice_and_state(uint32_t obj, int stop, uint32_t state, uint8_t flag,
                                uint32_t *r4) {
    uint32_t voice = g_read32(obj + 4);
    if (voice != 0) {
        g_charge(1);
        g_set_gpr(3, voice);
        call_stop_or_start(stop);
    }
    uint32_t b = g_read8(obj + 0x2D) + 1u;
    g_write8(obj + 0x2D, (uint8_t)b);
    g_write32(obj + 0x28, state);
    uint32_t again = g_read8(obj + 0x2D) - 1u;
    g_write8(obj + 0x2D, (uint8_t)again);
    g_write8(obj + 0x48, flag);
    *r4 = b;
    return again;
}

// 801D4E88 / 801D4F38 (p): voice_and_state for the object at the word at p + 0x30, and
// for the one at p + 0x34 when that is not 0. r3 = the last object's byte less one (in
// 32 bits; declared INT). Time: 10; 1 + call when the first voice is set; 13; when the
// second object is there: 3, 1 + call when its voice is set, 10; 7 at the end.
// Frame 0x10: back chain, return address, r31 at sp - 4, r30 at sp - 8; during the
// calls r30 = p, r31 = the object. Before the second object's call r4 = the first
// object's byte plus one, as the original leaves it.
static void two_voices_state(int stop, uint32_t state, uint8_t flag) {
    uint32_t p = G_ARG(0);
    uint32_t sp = g_gpr(1), frame = sp - 0x10;
    uint32_t saved31 = g_gpr(31), saved30 = g_gpr(30);
    g_charge(10);
    g_write32(frame, sp);
    g_write32(sp + 4, g_lr());
    g_write32(sp - 4, saved31);
    g_write32(sp - 8, saved30);
    g_set_gpr(1, frame);
    g_set_gpr(30, p);
    uint32_t obj = g_read32(p + 0x30);
    g_set_gpr(31, obj);
    uint32_t r4;
    uint32_t r3 = voice_and_state(obj, stop, state, flag, &r4);
    g_charge(13);
    g_set_gpr(4, r4);
    uint32_t second = g_read32(p + 0x34);
    if (second != 0) {
        g_charge(3);
        g_set_gpr(31, second);
        r3 = voice_and_state(second, stop, state, flag, &r4);
        g_charge(10);
        g_set_gpr(4, r4);
    }
    g_charge(7);
    g_set_gpr(31, saved31);
    g_set_gpr(30, saved30);
    g_set_gpr(1, sp);
    G_RETURN(r3);
}

// 801D4E88 (p): VOICE_STOP_800BDA10 for the voices, state 1, the byte at +0x48 = 0.
// No direct caller.
void StopTwoVoices_801D4E88(void) { two_voices_state(1, 1, 0); }

// 801D4F38 (p): VOICE_START_800BD9E8 for the voices, state 3, the byte at +0x48 = 1.
// No direct caller.
void StartTwoVoices_801D4F38(void) { two_voices_state(0, 3, 1); }

// 127 * the single at addr (fmuls, 127.0 first), truncated (fctiwz) and stored as the
// original does through frame + 8 (both words); f1 = 127.0 and f0 = the fctiwz result
// in its first half and the product in its second; returns the integer.
static uint32_t scale127(uint32_t addr, uint32_t frame) {
    double k = load_single(K127_805DC214);
    double x = load_single(addr);
    double product = g_single(k * round_to_25_bits(x));
    uint64_t bits = fctiwz_bits(product);
    g_write32(frame + 8, (uint32_t)(bits >> 32));
    g_write32(frame + 0xC, (uint32_t)bits);
    g_set_fpr_single(1, k);
    g_set_fpr_single(0, product);
    g_set_fpr(0, double_from_bits(bits));
    return g_read32(frame + 0xC);
}

// 801D744C (p): sets the volume and pan of the sound voice at the word at p + 4 (when
// not 0). Mode = the word at 805D9948 (signed). Mode 1: VOICE_VOLUME_800BD910 (voice,
// 0x40) and VOICE_PAN_800BD97C (the voice read again, 0x7F). Otherwise:
// VOICE_VOLUME_800BD910 (voice, 127 * the single at p + 0x1C, truncated); then, the mode
// read again, mode 2: VOICE_PAN_800BD97C (the voice read again, 127 * the single at
// p + 0x24, truncated), any other: VOICE_PAN_800BD97C (the voice read again, 0x7F). That
// the two callees set volume and pan is a guess from their range (0..127). Float
// registers: f1 = 127.0 (both halves), f0 = the last fctiwz (first half) and its product
// (second half), set before each call that follows a conversion, then as the callees
// leave them; none on mode 1. Callers: 801D8DF0, 801D8E48 (in 801D8D7C).
// Time: 8; mode 1: 3, then 2 + call, 3 + call (voice set), 6; other: 3 (6 more when
// the voice is 0), 7 + call, 3, then mode 2: 8 + call, 1; else 3 + call, 1; 6.
// Frame 0x20: back chain, return address, r31 at sp - 4 (= p during the calls), the
// conversions' two words at frame + 8 and frame + 0xC. Both callees are called from
// more than one place: each call names its bl (g_call_from).
void SetVoiceLevels_801D744C(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp = g_gpr(1), frame = sp - 0x20, saved31 = g_gpr(31);
    g_charge(8);
    g_write32(frame, sp);
    g_write32(sp + 4, g_lr());
    g_write32(sp - 4, saved31);
    g_set_gpr(1, frame);
    g_set_gpr(31, p);
    if ((int32_t)g_read32(MODE_805D9948) == 1) {
        g_charge(3);
        uint32_t voice = g_read32(p + 4);
        if (voice != 0) {
            g_charge(2);
            g_set_gpr(3, voice);
            g_set_gpr(4, 0x40);
            g_call_from(VOICE_VOLUME_800BD910, 0x801D74E4);
            g_charge(3);
            g_set_gpr(3, g_read32(p + 4));
            g_set_gpr(4, 0x7F);
            g_call_from(VOICE_PAN_800BD97C, 0x801D74F0);
        }
    } else {
        g_charge(3);
        uint32_t voice = g_read32(p + 4);
        if (voice != 0) {
            g_charge(7);
            uint32_t level = scale127(p + 0x1C, frame);
            g_set_gpr(3, voice);
            g_set_gpr(4, level);
            g_call_from(VOICE_VOLUME_800BD910, 0x801D7490);
            g_charge(3);
            if ((int32_t)g_read32(MODE_805D9948) == 2) {
                g_charge(8);
                double k = load_single(K127_805DC214);
                double x = load_single(p + 0x24);
                uint32_t v = g_read32(p + 4);
                double product = g_single(k * round_to_25_bits(x));
                uint64_t bits = fctiwz_bits(product);
                g_write32(frame + 8, (uint32_t)(bits >> 32));
                g_write32(frame + 0xC, (uint32_t)bits);
                g_set_fpr_single(1, k);
                g_set_fpr_single(0, product);
                g_set_fpr(0, double_from_bits(bits));
                g_set_gpr(3, v);
                g_set_gpr(4, g_read32(frame + 0xC));
                g_call_from(VOICE_PAN_800BD97C, 0x801D74BC);
            } else {
                g_charge(3);
                g_set_gpr(3, g_read32(p + 4));
                g_set_gpr(4, 0x7F);
                g_call_from(VOICE_PAN_800BD97C, 0x801D74CC);
            }
            g_charge(1);
        }
    }
    g_charge(6);
    g_set_gpr(31, saved31);
    g_set_gpr(1, sp);
}

// 801D94C4 (p) -> 0 when the word at p + 4 is 0, else VOICE_STOP_800BDA10 (it) as it
// leaves r3. Callers: 801D6C6C, 801D6C7C (in 801D6280). Time: 6; 1 + call; 5.
// Frame 0x10: back chain and return address.
static void voice_call(int stop) {
    uint32_t p = G_ARG(0);
    g_charge(6);
    uint32_t sp = enter_frame16();
    uint32_t voice = g_read32(p + 4);
    g_set_gpr(3, voice);
    if (voice != 0) {
        g_charge(1);
        call_stop_or_start(stop);
    }
    g_set_gpr(1, sp);
    g_charge(5);
}

void StopVoiceOf_801D94C4(void) { voice_call(1); }

// 801D94F0 (p): as 801D94C4 with VOICE_START_800BD9E8. Callers: 801D50E4, 801D50FC (in
// 801D50C4).
void StartVoiceOf_801D94F0(void) { voice_call(0); }

// 801D951C (p, v): rec = the word at (the word at p + 8) + 0x10, read again before each
// store: the halfwords at rec + 0x28 = v, + 0x2A = 0, + 0x2C = 0; then when the word at
// p + 4 (a voice) is not 0, AX_SET_8007_800A8BD8 (it, rec + 0x28, rec read again). r3:
// p when the voice is 0, else as the callee leaves it (declared INT). r5 = the first rec
// at the call, as the original leaves it. Callers: 801D6330, 801D63E8, 801D63F8,
// 801D6D00, 801D6E3C, 801D6E4C (in 801D6280). Time: 16; 5 + call; 5.
// Frame 0x10: back chain and return address.
void SetVoiceTriple_801D951C(void) {
    uint32_t p = G_ARG(0), v = G_ARG(1);
    g_charge(16);
    uint32_t sp = enter_frame16();
    uint32_t rec = g_read32(g_read32(p + 8) + 0x10);
    g_write16(rec + 0x28, (uint16_t)v);
    g_write16(g_read32(g_read32(p + 8) + 0x10) + 0x2A, 0);
    g_write16(g_read32(g_read32(p + 8) + 0x10) + 0x2C, 0);
    uint32_t voice = g_read32(p + 4);
    if (voice != 0) {
        g_charge(5);
        uint32_t again = g_read32(g_read32(p + 8) + 0x10);
        g_set_gpr(3, voice);
        g_set_gpr(4, again + 0x28);
        g_set_gpr(5, rec);
        g_call(AX_SET_8007_800A8BD8);
    }
    g_set_gpr(1, sp);
    g_charge(5);
}

// 801D9BDC (p) -> 0 when the word at p + 0x3C is -1; else 1 when
// DVDGetCommandBlockStatus (p) is not 0, 0 when it is (p is a DVD command block, then).
// Callers: 801DA4BC, 801DA52C (in 801DA494), 801DC66C (in 801DC640). Time: 6; then 2,
// or 1 + call + 3; 5.
// Frame 0x10: back chain and return address.
void DvdBlockBusy_801D9BDC(void) {
    uint32_t p = G_ARG(0);
    g_charge(6);
    uint32_t sp = enter_frame16();
    uint32_t result;
    if ((int32_t)g_read32(p + 0x3C) == -1) {
        g_charge(2);
        result = 0;
    } else {
        g_charge(1);
        g_set_gpr(3, p);
        g_call(DVD_BLOCK_STATUS_800B3B40);
        g_charge(3);
        result = g_gpr(3) != 0;
    }
    g_set_gpr(1, sp);
    g_charge(5);
    G_RETURN(result);
}

// 801D9FE4 (s, dst, n) -> the number of bytes copied: a read from a ring or file
// buffer. left = the word at s + 0x1C - the word at s + 0x5C; src = the word at s + 0x40
// + the word at s + 0x30; when left <= n (unsigned): n = left and the word at s + 0x4C
// = 0. Then room = the word at s + 0x2C - the word at s + 0x40 (read again); when
// room <= n: count = room, the word at s + 0x4C = 0, the word at s + 0x40 = the word at
// s + 0x2C (read again); else count = n, the word at s + 0x40 += n. When count is not
// 0, MEMMOVE_8019699C (dst, src, count) (r6 = room, r7 = src as the original leaves
// them). Then the word at s + 0x5C += count (read after the call). Which words are file
// size, position and buffer end is a guess from the arithmetic. Callers: 801DA288,
// 801DA2FC (in 801DA164). Time: 14; 3 when left <= n; 5; 6 when room <= n, else 3; 2;
// 4 + call when count is not 0; 11.
// Frame 0x10: back chain, return address, r31 at sp - 4 (= s during the call), r30 at
// sp - 8 (= count).
void ReadFromBuffer_801D9FE4(void) {
    uint32_t s = G_ARG(0), dst = G_ARG(1), n = G_ARG(2);
    uint32_t sp = g_gpr(1), frame = sp - 0x10;
    uint32_t saved31 = g_gpr(31), saved30 = g_gpr(30);
    g_charge(14);
    g_write32(frame, sp);
    g_write32(sp + 4, g_lr());
    g_write32(sp - 4, saved31);
    g_write32(sp - 8, saved30);
    uint32_t done = g_read32(s + 0x5C);
    uint32_t size = g_read32(s + 0x1C);
    uint32_t pos = g_read32(s + 0x40);
    uint32_t left = size - done;
    uint32_t base = g_read32(s + 0x30);
    uint32_t src = pos + base;
    if (left <= n) {
        g_charge(3);
        n = left;
        g_write32(s + 0x4C, 0);
    }
    g_charge(5);
    uint32_t pos2 = g_read32(s + 0x40);
    uint32_t end = g_read32(s + 0x2C);
    uint32_t room = end - pos2;
    uint32_t count;
    if (room <= n) {
        g_charge(6);
        count = room;
        g_write32(s + 0x4C, 0);
        g_write32(s + 0x40, g_read32(s + 0x2C));
    } else {
        g_charge(3);
        count = n;
        g_write32(s + 0x40, pos2 + n);
    }
    g_charge(2);
    if (count != 0) {
        g_charge(4);
        g_set_gpr(1, frame);
        g_set_gpr(31, s);
        g_set_gpr(30, count);
        g_set_gpr(3, dst);
        g_set_gpr(4, src);
        g_set_gpr(5, count);
        g_set_gpr(6, room);
        g_set_gpr(7, src);
        g_call(MEMMOVE_8019699C);
    }
    g_charge(11);
    g_write32(s + 0x5C, g_read32(s + 0x5C) + count);
    g_set_gpr(31, saved31);
    g_set_gpr(30, saved30);
    g_set_gpr(1, sp);
    G_RETURN(count);
}

// 801DC3B4 (p) -> p: the word at p = POP_FREE_80196A20 (p). Callers: 801AAF60 (in
// 801AAEAC), 801BBB30 (in 801BBB08), 801BCC00 (in 801BCB68), 801C4DF4 (in 801C4D90),
// 801D8FD4 (in 801D8F8C), 801D976C (in 801D9670), 801D9B04 (in 801D9AE4). Time: 6
// before the call, 8 after.
// Frame 0x10: back chain, return address, r31 at sp - 4 (= p during the call).
void StoreFreeWord_801DC3B4(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp = g_gpr(1), frame = sp - 0x10, saved31 = g_gpr(31);
    g_charge(6);
    g_write32(frame, sp);
    g_write32(sp + 4, g_lr());
    g_write32(sp - 4, saved31);
    g_set_gpr(1, frame);
    g_set_gpr(31, p);
    g_call(POP_FREE_80196A20);
    g_charge(8);
    g_write32(p, g_gpr(3));
    g_set_gpr(31, saved31);
    g_set_gpr(1, sp);
    G_RETURN(p);
}

