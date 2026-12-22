// Round 14 batch a: functions of 8000FA58-80033DE0 that call other game functions, most
// of them ones that can make the thread sleep or give way to another (the OS mutex,
// semaphore and thread functions, VIWaitForRetrace, the disc reads) or call through a
// pointer (tools/g_call_check.py). Start-up code (the frame buffers, the threads at
// 803D0DB8 and 803D10D0, a mutex-guarded allocator), the table of open files at
// 80240078 (20 slots of 0x50 bytes) and its reads, lists of nodes linked by +0 next,
// +4 previous, +8 owner, a tree walk, and the set-up of an object's matrices. What the
// records are is not known unless a comment says so.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them; the block with a call is charged
// before it, the callee passes its own time; `mtlr`/`mtctr` count 2, `mulli` 3,
// `mullw` 5, `lmw`/`stmw` 11. Callers named are every direct `bl` site in the binary
// (tools/blocks.py --callers).
//
// Frames: every function builds its original's stack frame around its calls, on every
// path: the back chain at sp - size, the return address g_lr() at sp + 4, each register
// the original saves written to its slot, r1 at the frame during the calls, each
// callee-saved register holding during a call what the original has in it there,
// temporaries whose address goes to a callee written where the original writes them;
// at the end the saved registers are loaded back from their slots, as the original
// does, and r1 is put back. Each callee gets the argument registers as the original
// leaves them. A callee called from more than one place, or inside a loop, is called
// with g_call_from and the address of the bl the call stands for. Every function here
// is declared INT and leaves r3 as the original does (a value it sets, or what the last
// callee leaves).
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    FILL_80003100 = 0x80003100,         // (to, byte, size): fills memory, by its arguments
    COPY_800031EC = 0x800031EC,         // (to, from, size): copies memory, by its arguments
    THREAD_STEP_8000F980 = 0x8000F980,  // the functions the thread at 8000FA58 runs, ()
    THREAD_STEP_8000F984 = 0x8000F984,
    THREAD_STEP_8000F9D4 = 0x8000F9D4,
    THREAD_DONE_8000F9F4 = 0x8000F9F4,  // () -> byte: nonzero ends the thread's loop
    THREAD_TEST_8000FA14 = 0x8000FA14,  // () -> byte: nonzero ends the inner loop
    THREAD_STEP_8000FA38 = 0x8000FA38,
    SET_UP_80010138 = 0x80010138,       // (word at 805D9400): calls 8000FEB0, 800100E8
    ALLOC_INIT_800109BC = 0x800109BC,   // (r3, r4, 1) -> address
    ALLOC_INIT_80010A48 = 0x80010A48,   // (from, to)
    ALLOC_INIT_8001099C = 0x8001099C,   // ()
    ALLOC_80010830 = 0x80010830,        // (heap at 805D6F80, size) -> address or 0
    FREE_80010930 = 0x80010930,         // (heap at 805D6F80, address)
    ARAM_INIT_80023D9C = 0x80023D9C,    // () -> word
    AR_CALL_800260C0 = 0x800260C0,      // (0xD0, 1, &word, r6) -> byte
    AR_READY_80026A9C = 0x80026A9C,     // (args as they come) -> byte
    STRCHR_80026FD0 = 0x80026FD0,       // (string, character) -> address or 0, by its use
    TREE_TEST_80029BF4 = 0x80029BF4,    // (a, b, node, node + 0xC) -> byte
    TREE_WALK_800291CC = 0x800291CC,    // itself
    CHECK_8002C868 = 0x8002C868,        // (word) -> byte
    VERTEX_8002DB20 = 0x8002DB20,       // (a, b, a, vertex) with f1
    GROUP_8002DC80 = 0x8002DC80,        // (a, b, a, &three words) with f1, f2
    LIST_REMOVE_800318AC = 0x800318AC,  // (word)
    RELEASE_80031A10 = 0x80031A10,      // in this batch
    NUMBER_80031E3C = 0x80031E3C,       // (string) -> number
    MODE_80032C54 = 0x80032C54,         // () for mode 0
    MODE_80032C84 = 0x80032C84,         // () for mode 1
    MODE_80032CB4 = 0x80032CB4,         // () for mode 2, in this batch
    NODE_FREE_80033498 = 0x80033498,    // (node)
    LIST_FREE_80033524 = 0x80033524,    // in this batch
    CE24_8003CE24 = 0x8003CE24,         // () -> object
    CE2C_8003CE2C = 0x8003CE2C,         // ()
    DEE4_8004DEE4 = 0x8004DEE4,         // (x, object)
    E07C_8004E07C = 0x8004E07C,         // (word) -> word
    E084_8004E084 = 0x8004E084,         // (word, word)
    ED44_8004ED44 = 0x8004ED44,         // (word) -> word
    RELEASE_80056EB8 = 0x80056EB8,      // (object)
    RELEASE_800577B8 = 0x800577B8,      // (entry, object)
    F054_8005F054 = 0x8005F054,         // () -> word
    F258_8005F258 = 0x8005F258,         // (0)
    ALLOC_8006D044 = 0x8006D044,        // (size, 1) -> address
    FREE_8006D160 = 0x8006D160,         // (address of the pointer, 1)
    DC10_8006DC10 = 0x8006DC10,
    DC54_8006DC54 = 0x8006DC54,
    DC98_8006DC98 = 0x8006DC98,
    DCC0_8006DCC0 = 0x8006DCC0,
    MATRIX_80075648 = 0x80075648,       // (matrix): by the offsets, sets one up
    MATRIX_80075964 = 0x80075964,       // (matrix, word)
    MATRIX_80075F08 = 0x80075F08,       // (to, from, word)
    SCALE_8007ACF8 = 0x8007ACF8,        // (word) -> f1
    CALL_8009621C = 0x8009621C,         // (record)
    GET_ARENA_800BFFEC = 0x800BFFEC,    // () -> address: the high end of the arena, by its use
    GET_ARENA_800BFFF4 = 0x800BFFF4,    // () -> address: the low end, by its use
    SET_ARENA_800C0004 = 0x800C0004,    // (address)
    VI_WAIT_FOR_RETRACE_800A3014 = 0x800A3014,  // VIWaitForRetrace
    VI_FLUSH_800A3D04 = 0x800A3D04,             // VIFlush
    VI_SET_NEXT_FRAME_BUFFER_800A3E34 = 0x800A3E34,  // VISetNextFrameBuffer
    AR_INIT_800A4290 = 0x800A4290,      // ARInit
    ARQ_INIT_800A5D90 = 0x800A5D90,     // ARQInit
    CARD_INIT_800A9C1C = 0x800A9C1C,    // CARDInit
    DVD_READ_800A2414 = 0x800A2414,     // (file info, buffer, size, offset), by its use
    THREAD_STEP_800A2030 = 0x800A2030,
    THREAD_TEST_800A2078 = 0x800A2078,  // () -> byte
    THREAD_STEP_800A2104 = 0x800A2104,
    DVD_PATH_TO_ENTRY_800B1270 = 0x800B1270,  // DVDConvertPathToEntrynum
    DVD_FAST_OPEN_800B1564 = 0x800B1564,      // (entry, file info) -> 0 on failure
    INIT_MUTEX_800C2CE0 = 0x800C2CE0,   // OSInitMutex
    LOCK_MUTEX_800C2D18 = 0x800C2D18,   // OSLockMutex
    UNLOCK_MUTEX_800C2DF4 = 0x800C2DF4, // OSUnlockMutex
    WAIT_SEMAPHORE_800C4338 = 0x800C4338,      // OSWaitSemaphore
    TRY_WAIT_SEMAPHORE_800C43A8 = 0x800C43A8,  // OSTryWaitSemaphore
    CURRENT_THREAD_800C464C = 0x800C464C,      // () -> the running thread, by its use
    CREATE_THREAD_800C4C54 = 0x800C4C54,       // OSCreateThread
    RESUME_THREAD_800C521C = 0x800C521C,       // OSResumeThread
    EE58_8013EE58 = 0x8013EE58,
    WAIT_801698BC = 0x801698BC,         // ()
    F17C_8018F17C = 0x8018F17C,         // (r3, -1, word, &word, 0, 0)
    F790_8018F790 = 0x8018F790,         // (1)

    FB_FIRST_805D8424 = 0x805D8424,     // the first frame buffer
    FB_SECOND_805D8428 = 0x805D8428,    // the second
    FB_NEXT_805D842C = 0x805D842C,      // the one to show next
    RENDER_MODE_805D8430 = 0x805D8430,  // address of a record: +4 width, +8 height (halves)
    ALLOC_MUTEX_805D8448 = 0x805D8448,  // address of the mutex, 0 until it is set up
    WAIT_FLAG_805D844C = 0x805D844C,
    HEAP_805D6F80 = 0x805D6F80,
    AR_MUTEX_805D84B0 = 0x805D84B0,
    AR_BYTE_805D84B4 = 0x805D84B4,
    TREE_LAST_805D84CC = 0x805D84CC,
    TREE_DEPTH_805D84CE = 0x805D84CE,   // a signed half: how deep the walk is
    MODE_805D84F4 = 0x805D84F4,
    FLAG_805D877F = 0x805D877F,
    SETUP_WORD_805D9400 = 0x805D9400,
    ONE_805D9F98 = 0x805D9F98,          // the single 1.0 (.sdata2)

    FILES_80240078 = 0x80240078,        // 20 slots of 0x50 bytes; +0x10 is -1 when free
    FILES_HI_80240000 = 0x80240000,
    READ_BUFFER_803DDBC0 = 0x803DDBC0,  // 0x8000 bytes, by the reads
    NAME_803E7C0C = 0x803E7C0C,         // a name is copied to +1; a word at +0x6C8
    NAME_COPY_803E98A8 = 0x803E98A8,
    OBJECTS_801FA418 = 0x801FA418,      // +0 count, +0x10 records of 0x80, +0x18 words
};

// ---------------------------------------------------------------------------------
// Helpers

// lfs: a single widened to double exactly; a NaN keeps its payload (a signalling one
// stays signalling). As load_single in small_fields_r8f.c.
static double single_from_bits(uint32_t bits) {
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

static double load_single(uint32_t addr) { return single_from_bits(g_read32(addr)); }

// stfs of a register that holds a double: the bits are picked out, not rounded. As
// store_single_bits in float_matrix_vector.c.
static uint32_t store_single_bits(double value) {
    uint64_t bits;
    memcpy(&bits, &value, sizeof bits);
    uint32_t exponent = (uint32_t)(bits >> 52) & 0x7FF;
    uint32_t picked = (uint32_t)((bits >> 32) & 0xC0000000u) | (uint32_t)((bits >> 29) & 0x3FFFFFFFu);
    if (exponent > 896 || (bits & 0x7FFFFFFFFFFFFFFFull) == 0 || exponent < 874)
        return picked;
    uint32_t significand = 0x80000000u | (uint32_t)((bits & 0x000FFFFFFFFFFFFFull) >> 21);
    return (significand >> (905 - exponent)) | (uint32_t)((bits >> 32) & 0x80000000u);
}

// The prologue's stwu and saved return address: the back chain at sp - size, g_lr() at
// sp + 4, r1 lowered to the frame. Returns the caller's sp.
static uint32_t enter_frame(uint32_t size) {
    uint32_t sp = g_gpr(1);
    g_write32(sp - size, sp);
    g_write32(sp + 4, g_lr());
    g_set_gpr(1, sp - size);
    return sp;
}

// stw rN to its slot.
static void save_reg(int n, uint32_t slot) { g_write32(slot, g_gpr(n)); }

// lwz rN from its slot, as the epilogue does.
static void load_reg(int n, uint32_t slot) { g_set_gpr(n, g_read32(slot)); }

// stmw rFIRST..r31 at slot / lmw back.
static void save_regs_from(int first, uint32_t slot) {
    for (int n = first; n <= 31; n++)
        g_write32(slot + 4 * (uint32_t)(n - first), g_gpr(n));
}
static void load_regs_from(int first, uint32_t slot) {
    for (int n = first; n <= 31; n++)
        g_set_gpr(n, g_read32(slot + 4 * (uint32_t)(n - first)));
}

// ---------------------------------------------------------------------------------
// Start-up

// 8000FEB0 (): places the two frame buffers at the low end of the arena. lo = 800BFFF4 (),
// 800BFFEC (); size = ((width + 15) & 0xFFF0) * height * 2 from the halves at +4 and +8
// of the record at 805D8430; the first buffer (805D8424) at lo rounded up to 32, the
// second (805D8428) 32-aligned after it, 805D842C = the second; 800C0004 (the end of
// the second, rounded up to 32). Then 800109BC (800BFFF4 (), 800BFFEC (), 1) = q,
// 800C0004 (q), 80010A48 ((q + 31) & ~31, 800BFFEC's result & ~31), 8001099C (),
// 800C0004 (that same rounded-down address). That 800BFFF4/800BFFEC/800C0004 get and set
// the arena is a guess from the arithmetic. Frame 0x20: r31, r30, r29 at +0x1C, +0x18,
// +0x14. Caller: 80010160 (in 80010138). Time: 7, 2, 29 (mullw 5), 1, 2, 5, 2, 6, 1, 3,
// then 8.
void PlaceFrameBuffers_8000FEB0(void) {
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    save_reg(30, frame + 0x18);
    save_reg(29, frame + 0x14);
    g_charge(7);
    g_call_from(GET_ARENA_800BFFF4, 0x8000FEC8u);
    uint32_t base = g_gpr(3);
    g_set_gpr(31, base);
    g_charge(2);
    g_call_from(GET_ARENA_800BFFEC, 0x8000FED0u);
    g_charge(29);
    uint32_t mode_a = g_read32(RENDER_MODE_805D8430);
    uint32_t mode_b = g_read32(RENDER_MODE_805D8430);
    uint32_t width = g_read16(mode_a + 4);
    uint32_t height = g_read16(mode_b + 8);
    g_write32(FB_FIRST_805D8424, (base + 0x1F) & ~0x1Fu);
    uint32_t size = (((width + 0xF) & 0xFFF0u) * height) << 1;
    uint32_t first = g_read32(FB_FIRST_805D8424);
    g_write32(FB_SECOND_805D8428, (first + size + 0x1F) & ~0x1Fu);
    uint32_t second = g_read32(FB_SECOND_805D8428);
    uint32_t next = g_read32(FB_SECOND_805D8428);
    uint32_t end = (second + size + 0x1F) & ~0x1Fu;
    g_write32(FB_NEXT_805D842C, next);
    g_set_gpr(29, size);
    g_set_gpr(31, end);
    g_set_gpr(3, end);
    g_set_gpr(4, next);
    g_set_gpr(5, width);
    g_call_from(SET_ARENA_800C0004, 0x8000FF34u);
    g_charge(1);
    g_call_from(GET_ARENA_800BFFF4, 0x8000FF38u);
    uint32_t hi = g_gpr(3);
    g_set_gpr(31, hi);
    g_charge(2);
    g_call_from(GET_ARENA_800BFFEC, 0x8000FF40u);
    uint32_t lo = g_gpr(3);
    g_set_gpr(30, lo);
    g_charge(5);
    g_set_gpr(3, hi);
    g_set_gpr(5, 1);
    g_set_gpr(4, lo);
    g_call(ALLOC_INIT_800109BC);
    uint32_t q = g_gpr(3);
    g_set_gpr(31, q);
    g_charge(2);
    g_call_from(SET_ARENA_800C0004, 0x8000FF5Cu);
    g_charge(6);
    uint32_t to = lo & ~0x1Fu;
    uint32_t from = (q + 0x1F) & ~0x1Fu;
    g_set_gpr(30, to);
    g_set_gpr(31, from);
    g_set_gpr(3, from);
    g_set_gpr(4, to);
    g_call(ALLOC_INIT_80010A48);
    g_charge(1);
    g_call(ALLOC_INIT_8001099C);
    g_charge(3);
    g_set_gpr(31, to);
    g_set_gpr(3, to);
    g_call_from(SET_ARENA_800C0004, 0x8000FF84u);
    g_charge(8);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    load_reg(29, frame + 0x14);
    g_set_gpr(1, sp);
}

// The mutex of 800105E4/80010688: set up on first use (805D8448 = 803B8728,
// OSInitMutex (it)). Time 5 when it is set up.
static void allocator_mutex(uint32_t site) {
    g_charge(5);
    g_write32(ALLOC_MUTEX_805D8448, 0x803B8728u);
    g_set_gpr(3, g_read32(ALLOC_MUTEX_805D8448));
    g_call_from(INIT_MUTEX_800C2CE0, site);
}

// 800105E4 (size) -> address: 0 for size 0; else under the mutex at 805D8448 (set up on
// first use), 80010830 (the heap at 805D6F80, size), and when that gives 0,
// 805D844C = 300, 801698BC () (waits for memory to be freed, a guess) and 80010830 once
// more. A mutex-guarded malloc, by its use. Frame 0x10: r31 at +0xC (the result after
// the first allocation), r30 at +8 (size). 96 callers. Time: 9, [5,] 2, then size 0:
// 2; else 2, 3, 2, [3, 3, 1,] 2, 1; then 7.
void LockedAlloc_800105E4(void) {
    uint32_t size = G_ARG(0);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    save_reg(30, frame + 0x8);
    g_set_gpr(30, size);
    g_charge(9);
    if (g_read32(ALLOC_MUTEX_805D8448) == 0) allocator_mutex(0x80010618u);
    g_charge(2);
    if (size == 0) {
        g_charge(2);
        g_set_gpr(3, 0);
    } else {
        g_charge(2);
        g_set_gpr(3, g_read32(ALLOC_MUTEX_805D8448));
        g_call(LOCK_MUTEX_800C2D18);
        g_charge(3);
        g_set_gpr(3, g_read32(HEAP_805D6F80));
        g_set_gpr(4, size);
        g_call_from(ALLOC_80010830, 0x8001063Cu);
        uint32_t got = g_gpr(3);
        g_set_gpr(31, got);
        g_charge(2);
        if (got == 0) {
            g_charge(3);
            g_write32(WAIT_FLAG_805D844C, 0x12C);
            g_call(WAIT_801698BC);
            g_charge(3);
            g_set_gpr(3, g_read32(HEAP_805D6F80));
            g_set_gpr(4, size);
            g_call_from(ALLOC_80010830, 0x8001065Cu);
            g_charge(1);
            got = g_gpr(3);
            g_set_gpr(31, got);
        }
        g_charge(2);
        g_set_gpr(3, g_read32(ALLOC_MUTEX_805D8448));
        g_call(UNLOCK_MUTEX_800C2DF4);
        g_charge(1);
        g_set_gpr(3, got);
    }
    g_charge(7);
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 0x8);
    g_set_gpr(1, sp);
}

// 80010688 (address): under the mutex at 805D8448 (set up on first use), 80010930 (the
// heap at 805D6F80, address) when address is not 0. A mutex-guarded free, by its use.
// r3 as OSUnlockMutex leaves it. Frame 0x10: r31 at +0xC (= address). 89 callers.
// Time: 8, [5,] 2, 2, [3,] 2, 6.
void LockedFree_80010688(void) {
    uint32_t address = G_ARG(0);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, address);
    g_charge(8);
    if (g_read32(ALLOC_MUTEX_805D8448) == 0) allocator_mutex(0x800106B8u);
    g_charge(2);
    g_set_gpr(3, g_read32(ALLOC_MUTEX_805D8448));
    g_call(LOCK_MUTEX_800C2D18);
    g_charge(2);
    if (address != 0) {
        g_charge(3);
        g_set_gpr(3, g_read32(HEAP_805D6F80));
        g_set_gpr(4, address);
        g_call(FREE_80010930);
    }
    g_charge(2);
    g_set_gpr(3, g_read32(ALLOC_MUTEX_805D8448));
    g_call(UNLOCK_MUTEX_800C2DF4);
    g_charge(6);
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
}

// 80010B38 (lock): a lock the same thread may take again. lock +0 a semaphore's address,
// +4 the owning thread, +8 how many more times the owner took it. me = 800C464C ();
// OSTryWaitSemaphore (+0) > 0: +4 = me, +8 = 0 (r3 = its result); else when +4 is me,
// +8 += 1 (r3 = the old count); else OSWaitSemaphore (+0), +4 = me, +8 = 0 (r3 as it
// leaves). Frame 0x10: r31 at +0xC (= me), r30 at +8 (= lock). Callers: 80010D3C,
// 8006DEA0, 8008B5E0, 8008B6D4, 8008B738, 8008BACC. Time: 7, 3, 2, then 4; or 3 and 4;
// or 3, 2, 3; then 7.
void TakeLock_80010B38(void) {
    uint32_t lock = G_ARG(0);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    save_reg(30, frame + 0x8);
    g_set_gpr(30, lock);
    g_charge(7);
    g_call(CURRENT_THREAD_800C464C);
    uint32_t me = g_gpr(3);
    g_set_gpr(31, me);
    g_charge(3);
    g_set_gpr(3, g_read32(lock));
    g_call(TRY_WAIT_SEMAPHORE_800C43A8);
    g_charge(2);
    if ((int32_t)g_gpr(3) > 0) {
        g_charge(4);
        g_write32(lock + 4, me);
        g_write32(lock + 8, 0);
    } else {
        g_charge(3);
        if (me == g_read32(lock + 4)) {
            g_charge(4);
            uint32_t count = g_read32(lock + 8);
            g_set_gpr(3, count);
            g_write32(lock + 8, count + 1);
        } else {
            g_charge(2);
            g_set_gpr(3, g_read32(lock));
            g_call(WAIT_SEMAPHORE_800C4338);
            g_charge(3);
            g_write32(lock + 4, me);
            g_write32(lock + 8, 0);
        }
    }
    g_charge(7);
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 0x8);
    g_set_gpr(1, sp);
}

// 80010C24 (): fills the 0x10000-byte stack at 803B8740 with 0xCD, OSCreateThread
// (803D0DB8, 8000FA58, 0, its top 803C8740, 0x10000, priority 0x1A, 1), 8005F258 (0),
// OSResumeThread (803D0DB8). Frame 0x10, no saved register. Caller: 80010230 (in
// 800101F4). Time: 8, 12, 2, 3, 5.
void StartThread803D0DB8_80010C24(void) {
    uint32_t sp = enter_frame(0x10);
    g_charge(8);
    g_set_gpr(3, 0x803B8740u);
    g_set_gpr(4, 0xCD);
    g_set_gpr(5, 0x10000);
    g_call(FILL_80003100);
    g_charge(12);
    g_set_gpr(3, 0x803D0DB8u);
    g_set_gpr(4, 0x8000FA58u);
    g_set_gpr(5, 0);
    g_set_gpr(6, 0x803C8740u);
    g_set_gpr(7, 0x10000);
    g_set_gpr(8, 0x1A);
    g_set_gpr(9, 1);
    g_call(CREATE_THREAD_800C4C54);
    g_charge(2);
    g_set_gpr(3, 0);
    g_call(F258_8005F258);
    g_charge(3);
    g_set_gpr(3, 0x803D0DB8u);
    g_call(RESUME_THREAD_800C521C);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 80010F5C (): fills the 0x8000-byte stack at 803D1430 with 0xCD, OSCreateThread
// (803D10D0, 8005F348, 0, its top 803D9430, 0x8000, priority 0x1E, 1), OSResumeThread
// (803D10D0). Frame 0x10, no saved register. Caller: 8001022C (in 800101F4). Time: 9,
// 14, 3, 5.
void StartThread803D10D0_80010F5C(void) {
    uint32_t sp = enter_frame(0x10);
    g_charge(9);
    g_set_gpr(3, 0x803D1430u);
    g_set_gpr(4, 0xCD);
    g_set_gpr(5, 0x8000);
    g_call(FILL_80003100);
    g_charge(14);
    g_set_gpr(3, 0x803D10D0u);
    g_set_gpr(4, 0x8005F348u);
    g_set_gpr(5, 0);
    g_set_gpr(6, 0x803D9430u);
    g_set_gpr(7, 0x8000);
    g_set_gpr(8, 0x1E);
    g_set_gpr(9, 1);
    g_call(CREATE_THREAD_800C4C54);
    g_charge(3);
    g_set_gpr(3, 0x803D10D0u);
    g_call(RESUME_THREAD_800C521C);
    g_charge(5);
    g_set_gpr(1, sp);
}

// ---------------------------------------------------------------------------------
// Audio memory

// 80026AB8 (r3, r4, p) -> 0, 1 or 2: 1 unless 80026A9C (the arguments as they come)
// gives a nonzero byte and 80023D9C () a nonzero word; then the word at p goes into a
// temporary at frame + 8, 800260C0 (0xD0, 1, frame + 8, r4) runs, the temporary goes
// back to p, and its byte result s gives 0 for s = 0, 2 for s = 2, else 1. Frame 0x20:
// r31 at +0x1C (= p), r30 at +0x18 (= r4), the temporary at +8. Caller: 8001A234 (in
// 8001A198). Time: 8, 2, then 2; or 1, 2, then 2; or 7, 5 and s = 0: 1 + 2 + 2,
// s = 1: 1, s = 2: 1 + 2 + 1 + 2, s >= 3: 1 + 2 + 1; then 7.
// NOT LISTED in natives.def: in the recorded runs every call returns 1 and writes
// nothing but its own frame (the byte 80026A9C loads is always 0), and its one caller
// drops the result (round 14; the other paths read against the original).
void AudioCall_80026AB8(void) {
    uint32_t r4 = G_ARG(1), p = G_ARG(2);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    g_set_gpr(31, p);
    save_reg(30, frame + 0x18);
    g_set_gpr(30, r4);
    g_charge(8);
    g_call(AR_READY_80026A9C);
    g_charge(2);
    if ((g_gpr(3) & 0xFF) == 0) {
        g_charge(2);
        g_set_gpr(3, 1);
    } else {
        g_charge(1);
        g_call(ARAM_INIT_80023D9C);
        g_charge(2);
        if (g_gpr(3) == 0) {
            g_charge(2);
            g_set_gpr(3, 1);
        } else {
            g_charge(7);
            uint32_t word = g_read32(p);
            g_set_gpr(6, r4);
            g_set_gpr(5, frame + 8);
            g_set_gpr(3, 0xD0);
            g_write32(frame + 8, word);
            g_set_gpr(4, 1);
            g_call(AR_CALL_800260C0);
            g_charge(5);
            uint32_t s = g_gpr(3) & 0xFF;
            g_write32(p, g_read32(frame + 8));
            uint32_t result = 1;
            if (s == 1) {
                g_charge(1);
            } else if (s > 1) {
                g_charge(1 + 2);
                if (s >= 3) {
                    g_charge(1);
                } else {
                    g_charge(1 + 2);
                    result = 2;
                }
            } else {
                g_charge(1 + 2 + 2);
                result = 0;
            }
            g_set_gpr(3, result);
        }
    }
    g_charge(7);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    g_set_gpr(1, sp);
}

// ---------------------------------------------------------------------------------
// A tree walk

// One child call of 800291CC: the k-th word of the node's child table (re-read from
// node + 0x18), with a, b, c, d.
static void walk_child(uint32_t node, uint32_t k, uint32_t a, uint32_t b, uint32_t c,
                       uint32_t d, uint32_t site) {
    g_set_gpr(3, g_read32(g_read32(node + 0x18) + 4 * k));
    g_set_gpr(4, a);
    g_set_gpr(5, b);
    g_set_gpr(6, c);
    g_set_gpr(7, d);
    g_call_from(TREE_WALK_800291CC, site);
}

// 800291CC (node, a, b, list, count) -> the depth on leaving: the signed half at
// 805D84CE goes up by one for the walk below. When 80029BF4 (a, b, node, node + 0xC)
// gives a nonzero byte: with a child table at node + 0x18, itself on each of its 8
// words; without, when the word at node + 0x1C is set and the signed half at count is
// below 100, list[count] = node, count += 1 and 805D84CC = the depth. A walk of an
// octree that collects the leaves a test accepts, by its shape (a guess). The depth goes
// down again at the end; r3 is its value before that, sign-extended. Frame 0x20: r27-r31
// at +0xC (stmw) = node, a, b, list, count. Callers: itself (8 sites) and 80029380 (in
// 80029358). Time: 27, 2, then 3 and 6 + 7 * 7 + 1, or 3, 3, 3, 7 (as far as each
// test goes); 19 at the end.
void WalkTree_800291CC(void) {
    uint32_t node = G_ARG(0), a = G_ARG(1), b = G_ARG(2), c = G_ARG(3), d = G_ARG(4);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_regs_from(27, frame + 0xC);
    g_charge(27);
    g_set_gpr(27, node);
    g_set_gpr(28, a);
    g_set_gpr(29, b);
    g_set_gpr(30, c);
    g_set_gpr(31, d);
    g_set_gpr(3, a);
    g_set_gpr(4, b);
    g_set_gpr(5, node);
    g_set_gpr(6, node + 0xC);
    int32_t depth = (int16_t)g_read16(TREE_DEPTH_805D84CE);
    g_set_gpr(8, (uint32_t)depth);
    g_write16(TREE_DEPTH_805D84CE, (uint16_t)(depth + 1));
    g_call(TREE_TEST_80029BF4);
    g_charge(2);
    if ((g_gpr(3) & 0xFF) != 0) {
        g_charge(3);
        uint32_t children = g_read32(node + 0x18);
        g_set_gpr(3, children);
        if (children != 0) {
            g_charge(6);
            walk_child(node, 0, a, b, c, d, 0x80029238u);
            g_charge(7);
            walk_child(node, 1, a, b, c, d, 0x80029254u);
            g_charge(7);
            walk_child(node, 2, a, b, c, d, 0x80029270u);
            g_charge(7);
            walk_child(node, 3, a, b, c, d, 0x8002928Cu);
            g_charge(7);
            walk_child(node, 4, a, b, c, d, 0x800292A8u);
            g_charge(7);
            walk_child(node, 5, a, b, c, d, 0x800292C4u);
            g_charge(7);
            walk_child(node, 6, a, b, c, d, 0x800292E0u);
            g_charge(7);
            walk_child(node, 7, a, b, c, d, 0x800292FCu);
            g_charge(1);
        } else {
            g_charge(3);
            if (g_read32(node + 0x1C) != 0) {
                g_charge(3);
                int32_t count = (int16_t)g_read16(d);
                if (count < 100) {
                    g_charge(7);
                    g_write32(c + ((uint32_t)count << 2), node);
                    int32_t again = (int16_t)g_read16(d);
                    g_set_gpr(3, (uint32_t)again);
                    g_write16(d, (uint16_t)(again + 1));
                    g_write16(TREE_LAST_805D84CC, g_read16(TREE_DEPTH_805D84CE));
                }
            }
        }
    }
    g_charge(19);
    int32_t now = (int16_t)g_read16(TREE_DEPTH_805D84CE);
    g_set_gpr(3, (uint32_t)now);
    g_write16(TREE_DEPTH_805D84CE, (uint16_t)(now - 1));
    load_regs_from(27, frame + 0xC);
    g_set_gpr(1, sp);
}

// ---------------------------------------------------------------------------------
// An object's matrices and a model's vertices

// 8002C8C0 (p): 80075648 on the five 0x54-byte blocks at p + 0x78, 0xCC, 0x120, 0x174,
// 0x1C8; 80075964 (p + 0x78, the word at +0x24); 80075F08 (p + 0xCC, p + 0x78, the word
// at +0x70) and (p + 0x120, p + 0x78, the word at +0x74); when 8002C868 (the word at
// +0x6C) gives a zero byte, bits 0x01FFFFF0 of the word at +0x58 are cleared, in five
// steps (each a read and a write); +0x64 = the word at +0x14 of the record at +0x50;
// the single at +0x21C = 1.0 when the byte at +0x68 is set, else the f1 that 8007ACF8
// (the word at +0x24) leaves. That the blocks are matrices is a guess from the callees.
// Float registers: f0 = 1.0 (both halves) on the first path; on the other, as the
// callee leaves them. r3: the word at +0x50, or as 8007ACF8 leaves it. Frame 0x10: r31
// at +0xC (= p). Caller: 8002C9D8 (in 8002C9B8). Time: 7, 2, 2, 2, 2, 3, 4, 4, 2, 2,
// [15,] 6, then 3, or 2 and 1; 6.
void SetUpMatrices_8002C8C0(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, p);
    g_charge(7);
    g_set_gpr(3, p + 0x78);
    g_call_from(MATRIX_80075648, 0x8002C8D8u);
    g_charge(2);
    g_set_gpr(3, p + 0xCC);
    g_call_from(MATRIX_80075648, 0x8002C8E0u);
    g_charge(2);
    g_set_gpr(3, p + 0x120);
    g_call_from(MATRIX_80075648, 0x8002C8E8u);
    g_charge(2);
    g_set_gpr(3, p + 0x174);
    g_call_from(MATRIX_80075648, 0x8002C8F0u);
    g_charge(2);
    g_set_gpr(3, p + 0x1C8);
    g_call_from(MATRIX_80075648, 0x8002C8F8u);
    g_charge(3);
    g_set_gpr(4, g_read32(p + 0x24));
    g_set_gpr(3, p + 0x78);
    g_call(MATRIX_80075964);
    g_charge(4);
    g_set_gpr(5, g_read32(p + 0x70));
    g_set_gpr(3, p + 0xCC);
    g_set_gpr(4, p + 0x78);
    g_call_from(MATRIX_80075F08, 0x8002C914u);
    g_charge(4);
    g_set_gpr(5, g_read32(p + 0x74));
    g_set_gpr(3, p + 0x120);
    g_set_gpr(4, p + 0x78);
    g_call_from(MATRIX_80075F08, 0x8002C924u);
    g_charge(2);
    g_set_gpr(3, g_read32(p + 0x6C));
    g_call(CHECK_8002C868);
    g_charge(2);
    if ((g_gpr(3) & 0xFF) == 0) {
        g_charge(15);
        static const uint32_t cleared[5] = {0x000000F0u, 0x00000100u, 0x00000600u,
                                            0x00001800u, 0x01FFE000u};
        for (int i = 0; i < 5; i++) g_write32(p + 0x58, g_read32(p + 0x58) & ~cleared[i]);
    }
    g_charge(6);
    uint32_t record = g_read32(p + 0x50);
    g_set_gpr(3, record);
    g_write32(p + 0x64, g_read32(record + 0x14));
    if (g_read8(p + 0x68) != 0) {
        g_charge(3);
        uint32_t one = g_read32(ONE_805D9F98);
        g_set_fpr_single(0, single_from_bits(one));
        g_write32(p + 0x21C, one);
    } else {
        g_charge(2);
        g_set_gpr(3, g_read32(p + 0x24));
        g_call(SCALE_8007ACF8);
        g_charge(1);
        g_write32(p + 0x21C, store_single_bits(g_fpr(1)));
    }
    g_charge(6);
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
}

// 8002DE28 (s, a, b): for each of the signed half at s of 12-byte entries at the word
// s + 8, 8002DB20 (a, b, a, the entry) with f1 = the single at b; then for each i below
// the signed half at s + 2 whose signed half in the table at the word s + 0xC is 7, for
// each of the signed half at +4 of 12-byte items of the group (the i-th word of the
// table at s + 0x10, whose first word is the items), the entry its signed half at +8
// indexes is copied to a temporary at frame + 8 and 8002DC80 (a, b, a, frame + 8) runs
// with f1 = the single at b and f2 = the item's first single. A model's vertices and
// groups of them, a guess. Float registers: f1 and f2 as loaded before each call, then
// as the callee leaves them. r3 as the original last sets it (the table words, or a
// callee). Frame 0x40: r23-r31 at +0x1C (stmw); the temporary at +8..+0x13. Caller:
// 8002D910 (in 8002D8C8). Time: 20; per entry 3 + 6 + 2, then 3; 4; per i 3 + 4, and
// for a group 5, per item 3 + 21 + 2, then 3; then 3 more per i; 3 at the end of that
// loop; 16.
void ForEachVertexAndGroup_8002DE28(void) {
    uint32_t s = G_ARG(0), a = G_ARG(1), b = G_ARG(2);
    uint32_t sp = enter_frame(0x40), frame = sp - 0x40;
    save_regs_from(23, frame + 0x1C);
    g_charge(20);
    g_set_gpr(23, s);
    g_set_gpr(24, a);
    g_set_gpr(25, b);
    int32_t i = 0;
    g_set_gpr(27, 0);
    uint32_t entry = g_read32(s + 8);
    g_set_gpr(26, entry);
    for (;;) {
        g_charge(3);
        if (!(i < (int32_t)(int16_t)g_read16(s))) break;
        g_charge(6);
        g_set_fpr_single(1, load_single(b));
        g_set_gpr(3, a);
        g_set_gpr(4, b);
        g_set_gpr(5, a);
        g_set_gpr(6, entry);
        g_call_from(VERTEX_8002DB20, 0x8002DE64u);
        g_charge(2);
        i++;
        entry += 0xC;
        g_set_gpr(27, (uint32_t)i);
        g_set_gpr(26, entry);
    }
    g_charge(4);
    uint32_t off2 = 0, off4 = 0;
    i = 0;
    g_set_gpr(30, 0);
    g_set_gpr(27, 0);
    g_set_gpr(29, 0);
    for (;;) {
        g_charge(3);
        if (!(i < (int32_t)(int16_t)g_read16(s + 2))) break;
        g_charge(4);
        uint32_t kinds = g_read32(s + 0xC);
        g_set_gpr(3, kinds);
        if ((int16_t)g_read16(kinds + off2) == 7) {
            g_charge(5);
            uint32_t groups = g_read32(s + 0x10);
            g_set_gpr(3, groups);
            int32_t j = 0;
            uint32_t off12 = 0;
            g_set_gpr(28, 0);
            g_set_gpr(31, 0);
            uint32_t group = g_read32(groups + off4);
            g_set_gpr(26, group);
            for (;;) {
                g_charge(3);
                if (!(j < (int32_t)(int16_t)g_read16(group + 4))) break;
                g_charge(21);
                uint32_t items = g_read32(group);
                uint32_t entries = g_read32(s + 8);
                int32_t index = (int16_t)g_read16(items + off12 + 8);
                uint32_t e = entries + (uint32_t)index * 0xC;
                uint32_t w0 = g_read32(e);
                uint32_t w1 = g_read32(e + 4);
                g_write32(frame + 8, w0);
                g_write32(frame + 0xC, w1);
                uint32_t w2 = g_read32(e + 8);
                g_write32(frame + 0x10, w2);
                double f1 = load_single(b);
                double f2 = load_single(items + off12);
                g_set_gpr(9, items);
                g_set_gpr(8, e);
                g_set_gpr(7, w0);
                g_set_gpr(3, a);
                g_set_gpr(4, b);
                g_set_gpr(5, a);
                g_set_gpr(6, frame + 8);
                g_set_fpr_single(1, f1);
                g_set_fpr_single(2, f2);
                g_call_from(GROUP_8002DC80, 0x8002DEF8u);
                g_charge(2);
                off12 += 0xC;
                j++;
                g_set_gpr(31, off12);
                g_set_gpr(28, (uint32_t)j);
            }
        }
        g_charge(3);
        off2 += 2;
        off4 += 4;
        i++;
        g_set_gpr(30, off2);
        g_set_gpr(29, off4);
        g_set_gpr(27, (uint32_t)i);
    }
    g_charge(16);
    load_regs_from(23, frame + 0x1C);
    g_set_gpr(1, sp);
}

// ---------------------------------------------------------------------------------
// Files read through a buffer (the table at 80240078: 20 slots of 0x50 bytes, +0 the
// size, +4 the position, +0x10 the entry number or -1 when free, +0x14 the file info
// the disc functions take, +0x48 its length)

// 80030B58 (path) -> slot or -1: the first free slot (its +0x10 is -1; -1 when all 20
// are taken), DVDConvertPathToEntrynum (path) (-1 when not found), 800B1564 (the entry,
// slot + 0x14) (-1 when it gives 0); then slot +0 = its +0x48, +0x10 = the entry,
// +4 = 0. Opens a file, by its use. Frame 0x20: r31, r30, r29 at +0x1C, +0x18, +0x14
// (= entry, slot index, slot). Callers: 800503F4, 8008C254, 8008C438, 800EC1A0,
// 800EC434, 8011170C, 80111A0C, 801526CC. Time: 10; per taken slot 2 + 3 + 2, then
// 2 (all taken) or 2 + 3; 2, then 2 (all taken); or 7, 3, then 2 (not found); or 2,
// 2, then 2 or 6; 8 at the end.
void OpenFile_80030B58(void) {
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    save_reg(30, frame + 0x18);
    save_reg(29, frame + 0x14);
    g_charge(10);
    uint32_t at = FILES_80240078;
    int32_t i = 0;
    for (;;) {
        g_charge(2);
        if (i >= 20) break;
        g_charge(3);
        if ((int32_t)g_read32(at + 0x10) == -1) break;
        g_charge(2);
        at += 0x50;
        i++;
    }
    g_set_gpr(30, (uint32_t)i);
    g_set_gpr(4, at);
    g_charge(2);
    if (i == 20) {
        g_charge(2);
        g_set_gpr(3, (uint32_t)-1);
    } else {
        g_charge(7);
        uint32_t offset = (uint32_t)i * 0x50;
        uint32_t slot = FILES_80240078 + offset;
        g_set_gpr(5, offset);
        g_set_gpr(4, FILES_HI_80240000);
        g_set_gpr(29, slot);
        g_call(DVD_PATH_TO_ENTRY_800B1270);
        g_charge(3);
        uint32_t entry = g_gpr(3);
        g_set_gpr(31, entry);
        if ((int32_t)entry == -1) {
            g_charge(2);
            g_set_gpr(3, (uint32_t)-1);
        } else {
            g_charge(2);
            g_set_gpr(4, slot + 0x14);
            g_call(DVD_FAST_OPEN_800B1564);
            g_charge(2);
            if (g_gpr(3) == 0) {
                g_charge(2);
                g_set_gpr(3, (uint32_t)-1);
            } else {
                g_charge(6);
                uint32_t length = g_read32(slot + 0x48);
                g_set_gpr(4, length);
                g_set_gpr(3, (uint32_t)i);
                g_write32(slot, length);
                g_write32(slot + 0x10, entry);
                g_write32(slot + 4, 0);
            }
        }
    }
    g_charge(8);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    load_reg(29, frame + 0x14);
    g_set_gpr(1, sp);
}

// ---------------------------------------------------------------------------------
// Objects of the table at 801FA418 (+0 count, +0x10 records of 0x80 bytes, +0x18 a word
// per record)

// 80031A10 (k): the record k - 0x10000 of the table: its object (the word at +4) gets
// 0x10000 at +8 of the word at its +4; 800577B8 (the record, the object);
// 80033524 (the object's first word + 0xC4); 80056EB8 (the object); and the object's
// 0x2C bytes cleared by 80003100 (object, 0, 0x2C). Releases an object, a guess.
// Frame 0x10: r31 at +0xC (= the object). Caller: 80031B40 (in 80031A88). Time: 16, 3,
// 2, 4, 6.
void ReleaseObject_80031A10(void) {
    uint32_t k = G_ARG(0);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_charge(16);
    uint32_t record = g_read32(OBJECTS_801FA418 + 0x10) + ((k + 0xFFFF0000u) << 7);
    uint32_t object = g_read32(record + 4);
    g_set_gpr(31, object);
    g_write32(g_read32(object + 4) + 8, 0x10000);
    g_set_gpr(3, record);
    g_set_gpr(4, g_read32(record + 4));
    g_call(RELEASE_800577B8);
    g_charge(3);
    g_set_gpr(3, g_read32(object) + 0xC4);
    g_call(LIST_FREE_80033524);
    g_charge(2);
    g_set_gpr(3, object);
    g_call(RELEASE_80056EB8);
    g_charge(4);
    g_set_gpr(3, object);
    g_set_gpr(4, 0);
    g_set_gpr(5, 0x2C);
    g_call(FILL_80003100);
    g_charge(6);
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
}

// 80031A88 (): for each record of the table at 801FA418: when bit 0x20 of its word +0x30
// is set, 8009621C (record), 8003CE2C (), 8003CE24 () = x, then 8004E084 (the word +0x20
// of the record's object, 8004E07C (the word +0x20 of x's word +4)) and 8004DEE4
// (8004E07C (the word +0x20 of the record's object), record); then, when the object's
// word +4 is set, 800318AC (its word +8) if the record's word in the table at +0x18 or
// the record's word +0x14 is set, and 80031A10 (the word +8 of the object's word +4).
// Frame 0x20: r26-r31 at +8 (stmw). Callers: 800310D4, 8003BA1C, 8003BA9C. Time: 20;
// per record 3 + 5, [2, 1, 1, 4, 3, 3, 2,] 4, [4, [3,] [2,] 3,] 3; then 3, 16.
void ReleaseAllObjects_80031A88(void) {
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_regs_from(26, frame + 8);
    g_charge(20);
    uint32_t off128 = 0, off4 = 0, i = 0;
    g_set_gpr(30, 0);
    g_set_gpr(26, 0);
    g_set_gpr(31, 0);
    g_set_gpr(3, 0x80200000u);  // the high half of 801FA418, left in r3
    g_set_gpr(29, OBJECTS_801FA418);
    for (;;) {
        g_charge(3);
        if (!(i < g_read32(OBJECTS_801FA418))) break;
        g_charge(5);
        uint32_t record = g_read32(OBJECTS_801FA418 + 0x10) + off128;
        g_set_gpr(28, record);
        if ((g_read32(record + 0x30) & 0x20) != 0) {
            g_charge(2);
            g_set_gpr(3, record);
            g_call_from(CALL_8009621C, 0x80031AC8u);
            g_charge(1);
            g_call_from(CE2C_8003CE2C, 0x80031ACCu);
            g_charge(1);
            g_call_from(CE24_8003CE24, 0x80031AD0u);
            g_charge(4);
            uint32_t x = g_read32(g_gpr(3) + 4);
            uint32_t object = g_read32(record + 4);
            g_set_gpr(27, object);
            g_set_gpr(3, g_read32(x + 0x20));
            g_call_from(E07C_8004E07C, 0x80031AE0u);
            g_charge(3);
            g_set_gpr(4, g_gpr(3));
            g_set_gpr(3, g_read32(object + 0x20));
            g_call_from(E084_8004E084, 0x80031AECu);
            g_charge(3);
            g_set_gpr(3, g_read32(g_read32(record + 4) + 0x20));
            g_call_from(E07C_8004E07C, 0x80031AF8u);
            g_charge(2);
            g_set_gpr(4, record);
            g_call_from(DEE4_8004DEE4, 0x80031B00u);
        }
        g_charge(4);
        uint32_t object = g_read32(record + 4);
        g_set_gpr(27, object);
        uint32_t inner = g_read32(object + 4);
        g_set_gpr(4, inner);
        if (inner != 0) {
            g_charge(4);
            uint32_t words = g_read32(OBJECTS_801FA418 + 0x18);
            g_set_gpr(3, words);
            bool release = g_read32(words + off4) != 0;
            if (!release) {
                g_charge(3);
                release = g_read32(record + 0x14) != 0;
            }
            if (release) {
                g_charge(2);
                g_set_gpr(3, g_read32(inner + 8));
                g_call_from(LIST_REMOVE_800318AC, 0x80031B34u);
            }
            g_charge(3);
            g_set_gpr(3, g_read32(g_read32(object + 4) + 8));
            g_call_from(RELEASE_80031A10, 0x80031B40u);
        }
        g_charge(3);
        off4 += 4;
        i++;
        off128 += 0x80;
        g_set_gpr(26, off4);
        g_set_gpr(31, i);
        g_set_gpr(30, off128);
    }
    g_charge(16);
    load_regs_from(26, frame + 8);
    g_set_gpr(1, sp);
}

// 80031EF0 (name): copies name to 803E7C0D (strcpy); with a '$' in it (80026FD0, by its
// use a strchr), the '$' becomes the end of the name and the word at 803E82D4
// (803E7C0C + 0x6C8) = (80031E3C (what follows) when that word was set, else 0) << 16
// plus the low half of 80031E3C (what follows a second '$', or 0 without one);
// without a '$' that word = 0. Then 803E98A8 gets a copy of the name (strcpy). Two
// numbers taken from a name, a guess. Frame 0x20: r31-r28 at +0x1C, +0x18, +0x14,
// +0x10. Callers: 80032658, 80032B90, 80035B78, 8003B6F8, 8003B708. Time: 13, 3, 2,
// then 5; or 8, [1 or 2 + 1], 3, 2, [2 or 2], 4; then 4, 9.
void SplitName_80031EF0(void) {
    uint32_t name = G_ARG(0);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    save_reg(30, frame + 0x18);
    save_reg(29, frame + 0x14);
    const uint32_t copy = NAME_803E7C0C + 1;
    g_set_gpr(29, copy);
    g_set_gpr(4, name);
    save_reg(28, frame + 0x10);
    g_set_gpr(3, copy);
    g_charge(13);
    g_call_from(0x800186E8u, 0x80031F20u);  // strcpy
    g_charge(3);
    g_set_gpr(3, copy);
    g_set_gpr(4, 0x24);
    g_call_from(STRCHR_80026FD0, 0x80031F2Cu);
    g_charge(2);
    uint32_t mark = g_gpr(3);
    if (mark == 0) {
        g_charge(5);
        g_set_gpr(3, NAME_803E7C0C);
        g_write32(NAME_803E7C0C + 0x6C8, 0);
    } else {
        g_charge(8);
        g_set_gpr(30, 0);
        g_set_gpr(4, 0x803E0000u);
        g_write8(mark, 0);
        g_set_gpr(31, NAME_803E7C0C);
        uint32_t rest = mark + 1;
        g_set_gpr(28, rest);
        uint32_t high = 0;
        if ((int32_t)g_read32(NAME_803E7C0C + 0x6C8) != 0) {
            g_charge(2);
            g_set_gpr(3, rest);
            g_call_from(NUMBER_80031E3C, 0x80031F74u);
            g_charge(1);
            high = g_gpr(3);
            g_set_gpr(30, high);
        } else {
            g_charge(1);
        }
        g_charge(3);
        g_set_gpr(3, rest);
        g_set_gpr(4, 0x24);
        g_call_from(STRCHR_80026FD0, 0x80031F84u);
        g_charge(2);
        uint32_t second = g_gpr(3);
        if (second == 0) {
            g_charge(2);
            g_set_gpr(3, 0);
        } else {
            g_charge(2);
            g_set_gpr(3, second + 1);
            g_call_from(NUMBER_80031E3C, 0x80031F9Cu);
        }
        g_charge(4);
        uint32_t low = g_gpr(3) & 0xFFFF;
        g_set_gpr(4, high << 16);
        g_write32(NAME_803E7C0C + 0x6C8, (high << 16) + low);
    }
    g_charge(4);
    g_set_gpr(3, NAME_COPY_803E98A8);
    g_set_gpr(4, copy);
    g_call_from(0x800186E8u, 0x80031FBCu);  // strcpy
    g_charge(9);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    load_reg(29, frame + 0x14);
    load_reg(28, frame + 0x10);
    g_set_gpr(1, sp);
}

// ---------------------------------------------------------------------------------
// Modes

// 80032BCC (mode): with mode the low half of r3 and not the word at 805D84F4 already,
// mode 0: 80032C54 (), 1: 80032C84 (), 2: 80032CB4 (); others nothing. r3 = the low half
// when nothing is called. Frame 0x10, no saved register. Callers: 80032D3C (in
// 80032D0C), 80032D7C (in 80032D50). Time: 7; then the same mode: nothing; 1: 2 + 1, 1;
// 0: 2 + 1 + 2 + 1, 1; 2: 2 + 1 + 2 + 1 + 1; 3 and above: 2 + 1 + 2; 5 at the end.
void SetMode_80032BCC(void) {
    uint32_t mode = G_ARG(0) & 0xFFFF;
    g_set_gpr(3, mode);
    uint32_t sp = enter_frame(0x10);
    g_charge(7);
    if ((int32_t)g_read32(MODE_805D84F4) != (int32_t)mode) {
        g_charge(2);
        if (mode == 1) {
            g_charge(1);
            g_call(MODE_80032C84);
            g_charge(1);
        } else if ((int32_t)mode >= 1) {
            g_charge(1 + 2);
            if (mode < 3) {
                g_charge(1 + 1);
                g_call(MODE_80032CB4);
            }
        } else {
            // mode 0 (the half is never negative)
            g_charge(1 + 2 + 1);
            g_call(MODE_80032C54);
            g_charge(1);
        }
    }
    g_charge(5);
    g_set_gpr(1, sp);
}

// 80032CB4 (): when the byte at 805D877F is set: 805D84F4 = 2, then by 8005F054 ()
// being 1 or not, 8006DC54 (), 8006DCC0 () or 8006DC10 (), 8006DC98 (), and 8013EE58 ().
// Frame 0x10, no saved register. Callers: 80032C1C (in 80032BCC), 801549AC (in
// 80154954). Time: 6; then 3, 2, and 1, 1, 1 or 1, 1, 1, 1; 5.
void EnterMode2_80032CB4(void) {
    uint32_t sp = enter_frame(0x10);
    g_charge(6);
    if (g_read8(FLAG_805D877F) != 0) {
        g_charge(3);
        g_write32(MODE_805D84F4, 2);
        g_call(F054_8005F054);
        g_charge(2);
        if ((int32_t)g_gpr(3) == 1) {
            g_charge(1);
            g_call(DC54_8006DC54);
            g_charge(1);
            g_call(DCC0_8006DCC0);
            g_charge(1);
            g_call_from(EE58_8013EE58, 0x80032CF8u);
        } else {
            g_charge(1);
            g_call(DC10_8006DC10);
            g_charge(1);
            g_call(DC98_8006DC98);
            g_charge(1);
            g_call_from(EE58_8013EE58, 0x80032CE8u);
            g_charge(1);
        }
    }
    g_charge(5);
    g_set_gpr(1, sp);
}

// ---------------------------------------------------------------------------------
// Lists of nodes: +0 next, +4 previous, +8 the owning list; a list's header has +0 the
// first node, +8 how many there are

// One 0x8C-byte entry of 80033064's array cleared, the array's address read again before
// each store as the original does: +0, +4 (twice), +8, +0xC = 0, the byte +0x8B = 1,
// the bytes +0x89, +0x8A = 0.
static void clear_entry(uint32_t p, uint32_t off) {
    g_write32(g_read32(p) + off, 0);
    g_write32(g_read32(p) + off + 4, 0);
    g_write32(g_read32(p) + off + 4, 0);
    g_write32(g_read32(p) + off + 8, 0);
    g_write32(g_read32(p) + off + 0xC, 0);
    g_write8(g_read32(p) + off + 0x8B, 1);
    g_write8(g_read32(p) + off + 0x89, 0);
    g_write8(g_read32(p) + off + 0x8A, 0);
}

// 80033064 (p, n): the word at p = 8006D044 (n * 0x8C, 1), an array of n entries of
// 0x8C bytes, each cleared (see clear_entry). r3 = n & 1 at the end. Frame 0x10: r31 at
// +0xC (= p), r30 at +8 (= n). Callers: 800432E0, 80056FEC. Time: 12 (mulli 3), 5, then
// for n > 0: 4, per pair 49, [2,] and for an odd n 2 + 26; 7.
void MakeArray_80033064(void) {
    uint32_t p = G_ARG(0), n = G_ARG(1);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, p);
    save_reg(30, frame + 0x8);
    g_set_gpr(30, n);
    g_charge(12);
    g_set_gpr(3, n * 0x8C);
    g_set_gpr(4, 1);
    g_call(ALLOC_8006D044);
    g_charge(5);
    g_write32(p, g_gpr(3));
    g_set_gpr(3, n);
    if (n != 0) {
        g_charge(4);
        uint32_t off = 0;
        uint32_t rest = n;
        if ((n >> 1) != 0) {
            for (uint32_t pair = 0; pair < (n >> 1); pair++) {
                g_charge(49);
                clear_entry(p, off);
                off += 0x8C;
                clear_entry(p, off);
                off += 0x8C;
            }
            g_charge(2);
            rest = n & 1;
            g_set_gpr(3, rest);
        }
        if (rest != 0) {
            g_charge(2 + 26);
            clear_entry(p, off);
        }
    }
    g_charge(7);
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 0x8);
    g_set_gpr(1, sp);
}

// The unlinking of node from its neighbours and its owning list, shared by 80033524 and
// 80033860 (the same code but for the registers and one charge): next's +4 = node's
// +4, previous's +0 = node's +0, the owner's count (+8) less one, and the owner's first
// (+0) and last (+4) node moved on when they are node. reg_link and reg_owner are the
// registers each original loads the neighbours and the owner into, reg_o the one it
// loads the count and the owner again into (80033524: r4, r5, r4; 80033860: r3, r4, r3);
// first: the charge of the block that loads next. mid_block: 80033860's generated
// code charges the second owner test (4 instructions) only together with the store
// before it, when the first test held (its branch lands mid-block, where a chunk of
// the generated code starts); 80033524's charges it on its own (4).
static void unlink_node(uint32_t node, unsigned first, int reg_link, int reg_owner,
                        int reg_o, bool mid_block) {
    g_charge(first);
    uint32_t next = g_read32(node);
    g_set_gpr(reg_link, next);
    if (next != 0) {
        g_charge(2);
        g_write32(next + 4, g_read32(node + 4));
    }
    g_charge(3);
    uint32_t prev = g_read32(node + 4);
    g_set_gpr(reg_link, prev);
    if (prev != 0) {
        g_charge(2);
        g_write32(prev, g_read32(node));
    }
    g_charge(3);
    uint32_t owner = g_read32(node + 8);
    g_set_gpr(reg_owner, owner);
    if (owner != 0) {
        g_charge(7);
        uint32_t count = g_read32(owner + 8);
        g_set_gpr(reg_o, count);
        g_write32(owner + 8, count - 1);
        uint32_t o = g_read32(node + 8);
        g_set_gpr(reg_o, o);
        if (g_read32(o) == node) {
            g_charge(mid_block ? 1 + 5 : 2 + 4);
            g_write32(o, g_read32(node));
        } else if (!mid_block) {
            g_charge(4);
        }
        o = g_read32(node + 8);
        g_set_gpr(reg_o, o);
        if (g_read32(o + 4) == node) {
            g_charge(2);
            g_write32(o + 4, g_read32(node + 4));
        }
    }
}

// 80033524 (list): while the list's header (the word at list) counts more than 0 nodes,
// its first node is unlinked (unlink_node), its three words cleared and 80033498 (node)
// called (frees it, a guess); then 8006D160 (list, 1) and the word at list = 0. Nothing
// when the word at list is 0. Frame 0x10: r31 at +0xC (= list). Callers: 80031424,
// 80031A58, 800469B0, 80046FA0, 80046FB0. Time: 8, then 1 (no header); or per node 4 +
// 4, [2,] 3, [2,] 3, [7, [2,] 4, [2,]] 5, then 4, 3, 2; 6 at the end.
void FreeList_80033524(void) {
    uint32_t list = G_ARG(0);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, list);
    g_charge(8);
    if (g_read32(list) == 0) {
        g_charge(1);
    } else {
        for (;;) {
            g_charge(4);
            uint32_t header = g_read32(list);
            g_set_gpr(3, header);
            if (!((int32_t)g_read32(header + 8) > 0)) break;
            uint32_t node = g_read32(header);
            g_set_gpr(3, node);
            unlink_node(node, 4, 4, 5, 4, false);
            g_charge(5);
            g_write32(node, 0);
            g_write32(node + 4, 0);
            g_write32(node + 8, 0);
            g_call_from(NODE_FREE_80033498, 0x800335D0u);
        }
        g_charge(3);
        g_set_gpr(3, list);
        g_set_gpr(4, 1);
        g_call(FREE_8006D160);
        g_charge(2);
        g_write32(list, 0);
    }
    g_charge(6);
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
}

// 80033860 (list, key): the first node from the list's first (the word at list) whose
// half at +0xC is the low half of key is unlinked (unlink_node), its three words cleared
// and 80033498 (node) called, unless the list's count (+8) is 0. Nothing for list 0.
// Frame 0x10, no saved register. Callers: 8008CF78, 8008DF78, 8008E338, 8008E4F4.
// Time: 5, then 3, 2 or 1, 2; per node passed 2 + 3 + 3, 2 or 1; then 2 (none), or
// 2 + 3 + 3 and nothing more for a count of 0, or the unlinking, 6, 1; 5 at the end.
// The generated code charges the second owner test (4 instructions) together with the
// store before it, so only when the first test held: an address the original jumps to
// mid-block (it starts a new chunk of the generated code).
void RemoveKey_80033860(void) {
    uint32_t list = G_ARG(0), key = G_ARG(1);
    uint32_t sp = enter_frame(0x10);
    g_charge(5);
    if (list != 0) {
        g_charge(3);
        uint32_t node = g_read32(list);
        g_set_gpr(5, node);
        uint32_t next;
        if (node != 0) {
            g_charge(2);
            next = g_read32(node);
        } else {
            g_charge(1);
            next = 0;
        }
        g_set_gpr(6, next);
        g_charge(2);
        uint32_t k = key & 0xFFFF;
        for (;;) {
            g_charge(2);
            if (node == 0) break;
            g_charge(3);
            uint32_t h = g_read16(node + 0xC);
            g_set_gpr(4, h);
            if (h == k) {
                g_charge(3);
                if (g_read32(list + 8) == 0) break;
                unlink_node(node, 3, 3, 4, 3, true);
                g_charge(6);
                g_set_gpr(3, node);
                g_write32(node, 0);
                g_write32(node + 4, 0);
                g_write32(node + 8, 0);
                g_call(NODE_FREE_80033498);
                g_charge(1);
                break;
            }
            g_charge(3);
            node = next;
            g_set_gpr(5, node);
            if (next == 0) {
                g_charge(1);
            } else {
                g_charge(2);
                next = g_read32(next);
            }
            g_set_gpr(6, next);
        }
    }
    g_charge(5);
    g_set_gpr(1, sp);
}

// ---------------------------------------------------------------------------------
// Sounds of an object

// One of 80033DE0's four sound calls: when the byte at p + flag is set and the word at
// p + word is set, that word goes to frame + first and frame + second (r6 points at
// the second), and 8018F17C (r3, -1, the word at `which`, frame + second, 0, 0).
static void play_one(uint32_t p, uint32_t frame, uint32_t flag, uint32_t word,
                     uint32_t first, uint32_t second, uint32_t which, uint32_t r3,
                     uint32_t site) {
    g_charge(3);
    if (g_read8(p + flag) == 0) return;
    g_charge(3);
    uint32_t w = g_read32(p + word);
    if (w == 0) return;
    g_charge(9);
    g_write32(frame + first, w);
    g_set_gpr(3, r3);
    g_set_gpr(5, g_read32(which));
    g_set_gpr(6, frame + second);
    g_write32(frame + second, w);
    g_set_gpr(4, (uint32_t)-1);
    g_set_gpr(7, 0);
    g_set_gpr(8, 0);
    g_call_from(F17C_8018F17C, site);
}

// 80033DE0 (p): x = 8004ED44 (the word +4 of the record at p + 0x114); 8018F790 (1);
// then for the bytes at p + 0x168, 0x16A, 0x169, 0x16B, when set and the word at
// p + 0x16C, 0x174, 0x170, 0x178 is set: 8018F17C (x or -1, -1, the word at 805D70B4,
// 805D70C0, 805D70B8, 805D70C4, the address of a copy of the word in the frame, 0, 0).
// What the calls are is not known (sound, a guess from nothing more than the shape).
// Frame 0x30: r31 at +0x2C (= x), r30 at +0x28 (= p); each word written twice into the
// frame (+0x24 and +0x20; +8 and +0x1C; +0xC and +0x18; +0x10 and +0x14), the second
// copy passed. Callers: 80033D8C (in 80033AE4), 800346AC (in 80034444). Time: 9, 4,
// then for each of the four 3, 3, 9 as far as the tests go; 7.
void PlayObjectSounds_80033DE0(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp = enter_frame(0x30), frame = sp - 0x30;
    save_reg(31, frame + 0x2C);
    save_reg(30, frame + 0x28);
    g_set_gpr(30, p);
    g_charge(9);
    g_set_gpr(3, g_read32(g_read32(p + 0x114) + 4));
    g_call(ED44_8004ED44);
    g_charge(4);
    uint32_t x = g_gpr(3);
    g_set_gpr(3, 1);
    g_set_gpr(31, x);
    g_call(F790_8018F790);
    play_one(p, frame, 0x168, 0x16C, 0x24, 0x20, 0x805D70B4u, x, 0x80033E4Cu);
    play_one(p, frame, 0x16A, 0x174, 0x08, 0x1C, 0x805D70C0u, (uint32_t)-1, 0x80033E88u);
    play_one(p, frame, 0x169, 0x170, 0x0C, 0x18, 0x805D70B8u, x, 0x80033EC4u);
    play_one(p, frame, 0x16B, 0x178, 0x10, 0x14, 0x805D70C4u, (uint32_t)-1, 0x80033F00u);
    g_charge(7);
    load_reg(31, frame + 0x2C);
    load_reg(30, frame + 0x28);
    g_set_gpr(1, sp);
}
