// Implements guest/guest.h and the run loop on top of DolRecomp's generated code.
// This is the only file that knows the recompiler's CPU state and calling scheme.
#include <math.h>
#include <setjmp.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

#include "generated.h"  // DolRecomp output; includes r3_cpu.h
#include "guest/guest.h"
#include "hoststack.h"
#include "platform/gfx/gfx.h"
#include "r3_functions.h"
#include "runtime.h"

extern const uint32_t r3_fn_addr[R3_FN_COUNT];

enum { FN_TRACE = 1, FN_NATIVE = 2, FN_DUMP = 4, FN_HOOK = 8, FN_CAPTURE = 16, FN_REPLAY = 32, FN_DIFF = 64, FN_COUNT = 128 };
unsigned char r3_fn_flags[R3_FN_COUNT];
unsigned char r3_fn_all;
static GuestNative natives[R3_FN_COUNT];
static GuestNative hooks[R3_FN_COUNT];
// A native game function (src/native), as against a native platform function: one piece
// of the game's time, with whatever it calls inside it (call_guest).
static bool game_native[R3_FN_COUNT];
static unsigned game_native_depth;

static CPUState cpu;
// Main RAM. The CPU state points at it too, except while writes are being recorded.
static uint8_t *ram;
static uint32_t ram_size;
static R3Options options;
static uint64_t instructions;      // guest clock at the start of the current slice
static int64_t slice_length;       // instructions the current slice may run
static unsigned call_depth;        // nesting of g_call (on the running host stack)
static const char *stop_reason;
static bool failed;
static uint32_t native_entry;  // the function a native replacement was entered for
// The native game function that is running (the innermost one; R3_FN_COUNT: none), the
// stack pointer it was entered with, and where in its original the search for the next
// call it makes starts (g_call).
static unsigned native_running = R3_FN_COUNT;
static uint32_t native_sp, native_cursor;
// The thread of the game's OS whose calls are open on the running host stack (0 before
// the OS has threads), and, while that thread is not the one running (it sleeps, or
// another has been switched to), the depth of the call in which it left; see "Host
// stacks" below.
static uint32_t owner, owner_sp, owner_pc;
static unsigned away_depth, away_native_depth;
static unsigned detached;      // how often an owner has left: a call open across that has lost its caller's slice
static uint32_t thread_wanted;  // a thread whose open calls are on another host stack is about to be loaded
// Interrupts inside a native function (below, at call_guest_inside): the clock at which
// the machine was last asked what is due, and whether the slice was ended for it to be
// asked again.
static uint64_t last_advance;
static bool step_due;
static uint64_t steps_inside, interrupts_inside;  // for --log-threads
static uint32_t switch_passed;  // the switch point (a function's address) the game is let through once
static uint32_t bypass_addr;  // g_call_original: skip the replacement once at this address
// --long-calls: per native game function, the longest call during which no interrupt
// could be taken (its thread never left), and how many calls were longer than the limit.
static uint64_t *span_longest;
static unsigned *span_over;
static bool diffing;        // a function is being compared with its native version (--difftest)
static bool diff_hardware;  // ... and has reached hardware registers
// What a function under test writes to the graphics FIFO (0xCC008000, the pipe every
// drawing command goes through) is output like its memory writes: the original's
// writes and the native version's are kept as two lists and compared. The original's
// reach the renderer; the native version's, made from the same state a moment later,
// are only kept. Any other hardware access still makes the call not comparable.
#define GX_FIFO 0xCC008000u
#define GX_FIFO_END 0xCC008020u
typedef struct {
    uint64_t value;
    uint8_t size;
} FifoWrite;
static FifoWrite *diff_fifo[2];
static unsigned diff_fifo_count[2], diff_fifo_room[2];
static bool diffing_fifo;      // a comparison is running: FIFO writes are being kept
static bool diff_native_runs;  // its second half: the native version runs
static unsigned dump_hits_left;
static const char *dump_path;
// Frame at which --replay takes over: by default 600, after the SDK and the game have set
// up the CPU. A replay that draws wants the frame of a similar scene, so that graphics
// state set once per scene is already in place (--replay-frame).
static unsigned replay_frame = 600;
static const char *replay_picture;
// With --replay-at, the replay takes over when our own run is about to enter that function:
// the renderer is then in the state the replayed function expects (end of a frame).
static bool replay_at_function, replay_requested;
static const char *capture_dir;
static unsigned capture_left, capture_every, capture_from, capture_calls, capture_written;

// Most guest instructions run between returns to the run loop. Small enough that a guest
// busy-wait still comes back to be noticed; a slice is cut shorter when an event is due
// sooner.
#define SLICE 100000
// The time base register ticks at a quarter of the 162 MHz bus clock; the CPU runs at
// 486 MHz. Guest time advances with executed instructions (one per CPU cycle), not host
// time, so runs are repeatable. While every thread sleeps, the clock jumps to the next
// event (see run_until).
#define INSTRUCTIONS_PER_TICK 12
// Inside a call made by a native game function the machine is asked what is due each
// time the clock passes a multiple of this many instructions (about a quarter of a
// millisecond of the game's time; a frame is 8,100,000).
#define STEP_CLOCK 131072u
// Return address that marks the end of a g_call. Not a valid code address.
#define CALL_SENTINEL 0xFFFFFFF0u
// The game's OS (GRHE41 1.00): its pointer to the running thread, 0 while it waits in its
// idle loop; the function that names the context registers are saved in from now on,
// called whenever the running thread changes; and the one that loads a context.
#define OS_CURRENT_THREAD 0x800000E4u
#define OS_SET_CURRENT_CONTEXT 0x800C092Cu
#define OS_LOAD_CONTEXT 0x800C0A14u
// The handler of the float-register trap and the two routines it calls. Native code takes
// that trap at another moment than its original (need_float_registers), so nothing else
// may hang on when it runs: the machine is never asked what is due at their entries.
#define OS_SWITCH_FPU_CONTEXT 0x800C0E7Cu
#define OS_SAVE_FPU_CONTEXT 0x800C07FCu
#define OS_LOAD_FPU_CONTEXT 0x800C06D8u

// --- Logging ---------------------------------------------------------------------

uint64_t r3_instructions(void) { return instructions + (uint64_t)(slice_length - cpu.downcount); }

void r3_log(const char *fmt, ...) {
    va_list args;
    va_start(args, fmt);
    printf("[%12llu] ", (unsigned long long)r3_instructions());
    vprintf(fmt, args);
    putchar('\n');
    va_end(args);
}

void r3_stop(const char *reason) {
    if (!stop_reason)
        stop_reason = reason;
}

static void fail(const char *fmt, ...) {
    va_list args;
    va_start(args, fmt);
    printf("[%12llu] FATAL: ", (unsigned long long)r3_instructions());
    vprintf(fmt, args);
    printf("\n               pc=%08X lr=%08X r1=%08X r3=%08X r4=%08X r5=%08X msr=%08X\n", cpu.pc, cpu.lr,
           cpu.gpr[1], cpu.gpr[3], cpu.gpr[4], cpu.gpr[5], cpu.msr);
    va_end(args);
    failed = true;
    r3_stop("fatal error");
}

// --- Function table --------------------------------------------------------------

static int fn_index(uint32_t addr) {
    int lo = 0, hi = R3_FN_COUNT - 1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        if (r3_fn_addr[mid] == addr)
            return mid;
        if (r3_fn_addr[mid] < addr)
            lo = mid + 1;
        else
            hi = mid - 1;
    }
    return -1;
}

// Writes registers and main RAM in the state-file format of tools/oracle/state.py, so the
// recompiled build can be compared with Dolphin at the same moment.
static bool write_state(const char *path, CPUState *ctx, uint32_t pc) {
    char header[8192];
    int n = snprintf(header, sizeof header,
                     "{\"source\": \"rayman3 at %08X after %llu instructions\", \"pc\": %u, \"lr\": %u, "
                     "\"ctr\": %u, \"cr\": %u, \"xer\": %u, \"msr\": %u, \"fpscr\": %u, \"gpr\": [",
                     pc, (unsigned long long)r3_instructions(), pc, ctx->lr, ctx->ctr, ctx->cr, ctx->xer, ctx->msr,
                     ctx->fpscr);
    for (int i = 0; i < 32; i++)
        n += snprintf(header + n, sizeof header - (size_t)n, "%s%u", i ? ", " : "", ctx->gpr[i]);
    n += snprintf(header + n, sizeof header - (size_t)n, "], \"fpr\": [");
    for (int i = 0; i < 32; i++) {
        uint64_t bits;
        memcpy(&bits, &ctx->fpr[i], sizeof bits);
        n += snprintf(header + n, sizeof header - (size_t)n, "%s%llu", i ? ", " : "", (unsigned long long)bits);
    }
    n += snprintf(header + n, sizeof header - (size_t)n, "], \"ps1\": [");
    for (int i = 0; i < 32; i++) {
        float second = (float)ctx->ps1[i];
        uint32_t bits;
        memcpy(&bits, &second, sizeof bits);
        n += snprintf(header + n, sizeof header - (size_t)n, "%s%u", i ? ", " : "", bits);
    }
    n += snprintf(header + n, sizeof header - (size_t)n, "]}");
    FILE *f = fopen(path, "wb");
    if (!f)
        return false;
    uint8_t prefix[12] = {'R', '3', 'S', 'T', 0, 0, 0, 1,
                          (uint8_t)(n >> 24), (uint8_t)(n >> 16), (uint8_t)(n >> 8), (uint8_t)n};
    bool ok = fwrite(prefix, 1, sizeof prefix, f) == sizeof prefix && fwrite(header, 1, (size_t)n, f) == (size_t)n &&
              fwrite(ram, 1, ram_size, f) == ram_size;
    return fclose(f) == 0 && ok;
}

// Debug aid (--strings FRAME): during one frame, log every call that is handed a text
// string. With no picture yet, this shows what the game is putting on screen.
static bool strings_mode;

static const char *printable_string(uint32_t addr) {
    const char *s = g_ptr(addr, 4) ? g_cstr(addr) : "";
    size_t n = 0;
    while (s[n] && n < 200 && (unsigned char)s[n] >= 0x20 && (unsigned char)s[n] < 0x7F)
        n++;
    return n >= 3 && !s[n] ? s : NULL;
}

void r3_trace_frame(bool on, bool strings_only) {
    strings_mode = on && strings_only;
    for (int i = 0; i < R3_FN_COUNT; i++)
        r3_fn_flags[i] = on ? r3_fn_flags[i] | FN_TRACE : r3_fn_flags[i] & ~FN_TRACE;
}

// Which calls --capture takes. Half of the samples go to calls whose second and third
// arguments are a combination not seen twice yet, so that rare kinds of call (a count of
// 10 among many counts of 0) are in the test; the other half are every Kth call, spread
// over the run.
static bool capture_wanted(CPUState *ctx) {
    static uint32_t seen[64][2];
    static unsigned seen_count[64], kinds, by_kind;
    bool regular = capture_calls++ % capture_every == 0;
    unsigned k = 0;
    while (k < kinds && (seen[k][0] != ctx->gpr[4] || seen[k][1] != ctx->gpr[5]))
        k++;
    if (k == kinds && kinds < 64)
        seen[k][0] = ctx->gpr[4], seen[k][1] = ctx->gpr[5], seen_count[kinds++] = 0;
    if (k < 64 && seen_count[k] < 2 && by_kind < (capture_left + capture_written) / 2) {
        seen_count[k]++, by_kind++;
        return true;
    }
    return regular;
}

static bool diff_wanted(CPUState *ctx, unsigned index);
static int diff_call(CPUState *ctx, unsigned index);

// --- Call counts -----------------------------------------------------------------
// How often each function is called in a run, and in which frames first and last: what
// tools/native_candidates.py chooses from, and where a test of a function has to look.
static struct {
    uint32_t calls, first, last;
} *call_counts;

void r3_count_calls(void) {
    call_counts = calloc(R3_FN_COUNT, sizeof *call_counts);
    for (int i = 0; i < R3_FN_COUNT; i++)
        r3_fn_flags[i] |= FN_COUNT;
}

bool r3_count_calls_write(const char *path) {
    FILE *f = fopen(path, "w");
    if (!f)
        return false;
    for (int i = 0; i < R3_FN_COUNT; i++)
        if (call_counts[i].calls)
            fprintf(f, "%08X %u %u %u\n", r3_fn_addr[i], call_counts[i].calls, call_counts[i].first, call_counts[i].last);
    return fclose(f) == 0;
}

static void need_float_registers(void);
static bool uses_float_registers(unsigned index);
static bool thread_switch_point(uint32_t addr);

int r3_fn_enter(CPUState *ctx, unsigned index) {
    unsigned char flags = r3_fn_flags[index];
    uint32_t addr = r3_fn_addr[index];
    if ((addr == OS_SET_CURRENT_CONTEXT || addr == OS_LOAD_CONTEXT) && thread_switch_point(addr)) {
        // The slice ends here, before the function has run; the run loop enters it again.
        ctx->pc = addr;
        return 1;
    }
    // Inside a native game function's call: at the entry of a function, once the clock
    // has passed the next round value, the slice ends for the machine to move and
    // interrupts to be taken (call_guest_inside). Not where a stand-in enters its own
    // original: the run with native functions has no such entry.
    if (r3_fn_all && bypass_addr != addr && r3_instructions() >= (last_advance / STEP_CLOCK + 1) * STEP_CLOCK &&
        addr != OS_SWITCH_FPU_CONTEXT && addr != OS_SAVE_FPU_CONTEXT && addr != OS_LOAD_FPU_CONTEXT) {
        step_due = true;
        ctx->pc = addr;
        return 1;
    }
    if (!flags)
        return 0;
    if (flags & FN_COUNT) {
        if (!call_counts[index].calls++)
            call_counts[index].first = r3_frames();
        call_counts[index].last = r3_frames();
    }
    if ((flags & FN_TRACE) && strings_mode) {
        for (int reg = 3; reg <= 6; reg++) {
            const char *s = printable_string(ctx->gpr[reg]);
            if (s)
                r3_log("text %08X(r%d) \"%s\" from %08X", addr, reg, s, ctx->lr - 4);
        }
    } else if (flags & FN_TRACE) {
        const char *name = g_name(addr);
        r3_log("call %08X %-22s r3=%08X r4=%08X r5=%08X from %08X sp=%08X", addr, name ? name : "", ctx->gpr[3],
               ctx->gpr[4], ctx->gpr[5], ctx->lr - 4, ctx->gpr[1]);
    }
    if ((flags & FN_DUMP) && dump_hits_left && --dump_hits_left == 0) {
        // The entry check runs before the generated code updates ctx->pc; the function
        // address is the pc at this moment.
        if (write_state(dump_path, ctx, addr))
            r3_log("wrote state at %08X to %s", addr, dump_path);
        else
            fail("cannot write %s", dump_path);
        r3_stop("state dumped");
    }
    if ((flags & FN_DIFF) && !diffing && diff_wanted(ctx, index))
        return diff_call(ctx, index);
    if ((flags & FN_CAPTURE) && capture_left && r3_frames() >= capture_from && capture_wanted(ctx)) {
        char path[1024];
        snprintf(path, sizeof path, "%s/%08X-%u.r3st", capture_dir, addr, capture_written++);
        if (!write_state(path, ctx, addr))
            fail("cannot write %s", path);
        if (--capture_left == 0)
            r3_stop("states captured");
    }
    if ((flags & FN_REPLAY) && !replay_requested && !call_depth && r3_frames() >= replay_frame) {
        // Leave before running anything of the function; the run loop starts the replay.
        replay_requested = true;
        ctx->pc = addr;
        return 1;
    }
    if ((flags & FN_HOOK) && hooks[index])
        hooks[index]();
    if (flags & FN_NATIVE) {
        if (bypass_addr == addr) {
            bypass_addr = 0;
            return 0;
        }
        native_entry = addr;
        game_native_depth += game_native[index];
        if (game_native[index] && uses_float_registers(index))
            need_float_registers();
        unsigned outer = native_running, left = detached;
        uint32_t outer_sp = native_sp, outer_cursor = native_cursor;
        uint64_t entered = span_longest ? r3_instructions() : 0;
        native_running = game_native[index] ? index : R3_FN_COUNT, native_sp = cpu.gpr[1], native_cursor = addr;
        natives[index]();
        native_running = outer, native_sp = outer_sp, native_cursor = outer_cursor;
        if (span_longest && game_native[index] && left == detached) {
            uint64_t span = r3_instructions() - entered;
            if (span > span_longest[index])
                span_longest[index] = span;
            span_over[index] += span > options.long_calls;
        }
        game_native_depth -= game_native[index];
        ctx->pc = ctx->lr & ~3u;
        return 1;
    }
    return 0;
}

bool r3_dump_now(const char *path) { return write_state(path, &cpu, cpu.pc); }

void r3_trace_range(uint32_t lo, uint32_t hi) {
    for (int i = 0; i < R3_FN_COUNT; i++)
        if (r3_fn_addr[i] >= lo && r3_fn_addr[i] < hi)
            r3_fn_flags[i] |= FN_TRACE;
}

bool r3_dump_at(uint32_t addr, unsigned hits, const char *path) {
    int index = fn_index(addr);
    if (index < 0 || hits == 0)
        return false;
    r3_fn_flags[index] |= FN_DUMP;
    dump_hits_left = hits;
    dump_path = path;
    return true;
}

bool r3_capture(uint32_t addr, const char *dir, unsigned count, unsigned every, unsigned from_frame) {
    int index = fn_index(addr);
    if (index < 0)
        return false;
    r3_fn_flags[index] |= FN_CAPTURE;
    capture_dir = dir, capture_left = count, capture_every = every, capture_from = from_frame;
    return true;
}

uint32_t g_sym(const char *name) { return r3_symbol_address(name); }
const char *g_name(uint32_t addr) { return r3_symbol_name(addr); }

bool g_replace_at(uint32_t addr, GuestNative fn) {
    int index = fn_index(addr);
    if (index < 0)
        return false;
    natives[index] = fn;
    r3_fn_flags[index] |= FN_NATIVE;
    return true;
}

bool r3_replace_game_at(uint32_t addr, GuestNative fn) {
    int index = fn_index(addr);
    if (index < 0 || !g_replace_at(addr, fn))
        return false;
    game_native[index] = true;
    return true;
}

bool g_replace(const char *name, GuestNative fn) {
    uint32_t addr = g_sym(name);
    return addr && g_replace_at(addr, fn);
}

bool g_hook_at(uint32_t addr, GuestNative fn) {
    int index = fn_index(addr);
    if (index < 0)
        return false;
    hooks[index] = fn;
    r3_fn_flags[index] |= FN_HOOK;
    return true;
}

// --- Registers and memory --------------------------------------------------------

uint32_t g_gpr(int n) { return cpu.gpr[n]; }
void g_set_gpr(int n, uint32_t value) { cpu.gpr[n] = value; }
// The game's OS gives the float registers to one thread at a time: a thread's first float
// instruction after another thread had them traps, and the handler swaps the registers
// in. Native code that reads or sets a float register takes that trap first, where the
// original's float instruction would have: otherwise it would read another thread's
// registers, and its result would be lost when the caller's next float instruction
// trapped and the handler put this thread's old registers back.
static void need_float_registers(void);

// Whether the original of a native game function has a float instruction in it (read
// from the game's code, once). Such a function traps in the original when its thread
// does not hold the float registers, also when it only moves floats between memory
// places; its native version, which may do that without touching a float register,
// takes the trap on entry. (Not exact for a path of such a function that reaches no
// float instruction, which then traps a little early: harmless, the swap is the same.)
static bool uses_float_registers(unsigned index) {
    static uint8_t known[R3_FN_COUNT];  // 1 no, 2 yes
    if (!known[index]) {
        uint32_t end = index + 1 < R3_FN_COUNT ? r3_fn_addr[index + 1] : r3_fn_addr[index] + 4;
        known[index] = 1;
        for (uint32_t at = r3_fn_addr[index]; at < end && known[index] == 1; at += 4) {
            const uint8_t *p = g_ptr(at, 4);
            if (!p)
                break;
            uint32_t word = (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
            unsigned op = word >> 26, extended = (word >> 1) & 0x3FF;
            bool indexed = op == 31 && (extended == 535 || extended == 567 || extended == 599 || extended == 631 || extended == 663 ||
                                        extended == 695 || extended == 727 || extended == 759 || extended == 983);
            if ((op >= 48 && op <= 55) || op == 59 || op == 63 || op == 4 || op == 56 || op == 57 || op == 60 || op == 61 || indexed)
                known[index] = 2;
        }
    }
    return known[index] == 2;
}

double g_fpr(int n) {
    need_float_registers();
    return cpu.fpr[n];
}
void g_set_fpr(int n, double value) {
    need_float_registers();
    cpu.fpr[n] = value;
}
void g_set_fpr_single(int n, double value) {
    need_float_registers();
    cpu.fpr[n] = cpu.ps1[n] = value;
}

// As the reference's force_single (DolRecomp, cpu.c).
float g_single(double value) {
    bool non_ieee = cpu.fpscr & 4;
    if (non_ieee) {
        uint64_t bits;
        memcpy(&bits, &value, sizeof bits);
        if ((bits & 0x7FFFFFFFFFFFFFFFull) < 0x3810000000000000ull) {  // below 2^-126, zero included
            uint32_t zero = (uint32_t)(bits >> 32) & 0x80000000u;
            float flushed;
            memcpy(&flushed, &zero, sizeof flushed);
            return flushed;
        }
    }
    float result = (float)value;
    if (non_ieee && fpclassify(result) == FP_SUBNORMAL)
        return copysignf(0.0f, result);
    return result;
}

// The fused operations. The rounded result goes through memory before its sign is
// changed, so that the compiler cannot merge the change into the operation.
float g_fmadds(float a, float c, float b) { return fmaf(a, c, b); }
float g_fmsubs(float a, float c, float b) { return fmaf(a, c, -b); }
float g_fnmadds(float a, float c, float b) {
    volatile float rounded = fmaf(a, c, b);
    return -rounded;
}
float g_fnmsubs(float a, float c, float b) {
    volatile float rounded = fmaf(a, c, -b);
    return -rounded;
}
uint32_t g_lr(void) { return cpu.lr; }

void *g_ptr(uint32_t addr, uint32_t size) {
    // Main RAM appears at 0x80000000 (cached) and 0xC0000000 (uncached).
    uint32_t offset = addr & 0x3FFFFFFFu;
    if ((addr >> 30) < 2 || offset >= ram_size || size > ram_size - offset)
        return NULL;
    return ram + offset;
}

// An address outside RAM gets the same answer from native code as from recompiled code:
// the hardware handlers below (a read of an address nothing answers gives 0, as in
// Dolphin, and is logged). The game does read through null pointers in places, and a
// native function must then go on as the original does.
static u64 hardware_read(CPUState *state, u32 ea, u8 size);
static void hardware_write(CPUState *state, u32 ea, u64 value, u8 size);

// --- Recording writes ------------------------------------------------------------
// For differential tests (tools/difftest.py) a replay can record which bytes of RAM the
// function wrote, whether or not their value changed. While recording, the recompiled
// code is told there is no RAM, so each of its memory accesses comes to the callbacks
// below; native code's writes are noted in g_write*. Slow, and only used for the length
// of one function.
static uint8_t *written;  // one flag per byte of RAM, or NULL when not recording

// The differential test inside a run (below) also keeps what each write replaced, so
// that it can take a function's writes back.
typedef struct {
    uint32_t offset;
    uint8_t size, old[8];
} Undo;
static Undo *undo;
static unsigned undo_count, undo_room;

static void note_write(uint32_t addr, unsigned size) {
    uint32_t offset = addr & 0x3FFFFFFFu;
    if (!written || (addr >> 30) < 2 || offset >= ram_size || size > ram_size - offset)
        return;
    memset(written + offset, 1, size);
    for (unsigned done = 0; diffing && done < size; done += 8) {
        if (undo_count == undo_room) {
            undo_room = undo_room ? undo_room * 2 : 4096;
            undo = realloc(undo, undo_room * sizeof *undo);
        }
        Undo *u = &undo[undo_count++];
        u->offset = offset + done, u->size = (uint8_t)(size - done < 8 ? size - done : 8);
        memcpy(u->old, ram + u->offset, u->size);
    }
}

uint8_t g_read8(uint32_t addr) {
    uint8_t *p = g_ptr(addr, 1);
    return p ? p[0] : (uint8_t)hardware_read(&cpu, addr, 1);
}
uint16_t g_read16(uint32_t addr) {
    uint8_t *p = g_ptr(addr, 2);
    return p ? (uint16_t)(p[0] << 8 | p[1]) : (uint16_t)hardware_read(&cpu, addr, 2);
}
uint32_t g_read32(uint32_t addr) {
    uint8_t *p = g_ptr(addr, 4);
    return p ? (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3] : (uint32_t)hardware_read(&cpu, addr, 4);
}
void g_write8(uint32_t addr, uint8_t value) {
    uint8_t *p = g_ptr(addr, 1);
    if (!p) {
        hardware_write(&cpu, addr, value, 1);
        return;
    }
    note_write(addr, 1);
    p[0] = value;
}
void g_write16(uint32_t addr, uint16_t value) {
    uint8_t *p = g_ptr(addr, 2);
    if (!p) {
        hardware_write(&cpu, addr, value, 2);
        return;
    }
    note_write(addr, 2);
    p[0] = (uint8_t)(value >> 8), p[1] = (uint8_t)value;
}
void g_write32(uint32_t addr, uint32_t value) {
    uint8_t *p = g_ptr(addr, 4);
    if (!p) {
        hardware_write(&cpu, addr, value, 4);
        return;
    }
    note_write(addr, 4);
    p[0] = (uint8_t)(value >> 24), p[1] = (uint8_t)(value >> 16), p[2] = (uint8_t)(value >> 8), p[3] = (uint8_t)value;
}

const char *g_cstr(uint32_t addr) {
    char *p = g_ptr(addr, 1);
    if (!p)
        return "";
    uint32_t room = ram_size - (addr & 0x3FFFFFFFu);
    return memchr(p, 0, room) ? p : "";
}

// --- Hardware registers ----------------------------------------------------------
// The game must not reach the hardware: the SDK functions that do are replaced natively
// (CLAUDE.md rule 6). machine.c answers the few registers behind the interrupts the OS
// waits for. Any other access is logged so it can be traced to the SDK function that
// needs replacing; those reads return 0.

static uint64_t hardware_accesses;

static void log_hardware(const char *what, uint32_t ea, unsigned size, uint64_t value) {
    hardware_accesses++;
    if (options.log_hardware)
        r3_log("hardware %s %08X size %u value %llX at pc %08X", what, ea, size, (unsigned long long)value, cpu.pc);
}

static u64 hardware_read(CPUState *state, u32 ea, u8 size) {
    (void)state;
    uint64_t value = 0;
    uint8_t *p = written ? g_ptr(ea, size) : NULL;
    if (p) {  // recording: RAM accesses come here
        for (unsigned i = 0; i < size; i++)
            value = value << 8 | p[i];
        return value;
    }
    diff_hardware = true;  // a function that reaches the hardware cannot be run twice
    if (!r3_hw_read(ea, size, &value))
        log_hardware("read ", ea, size, 0);
    return value;
}

static void hardware_write(CPUState *state, u32 ea, u64 value, u8 size) {
    (void)state;
    uint8_t *p = written ? g_ptr(ea, size) : NULL;
    if (p) {
        note_write(ea, size);
        for (unsigned i = 0; i < size; i++)
            p[i] = (uint8_t)(value >> (8 * (size - 1u - i)));
        return;
    }
    if (diffing_fifo && ea >= GX_FIFO && ea < GX_FIFO_END) {
        unsigned which = diff_native_runs;
        if (diff_fifo_count[which] == diff_fifo_room[which]) {
            diff_fifo_room[which] = diff_fifo_room[which] ? diff_fifo_room[which] * 2 : 4096;
            diff_fifo[which] = realloc(diff_fifo[which], diff_fifo_room[which] * sizeof **diff_fifo);
        }
        diff_fifo[which][diff_fifo_count[which]++] = (FifoWrite){value, size};
        if (which)
            return;  // the original's writes have gone to the renderer already
    } else {
        diff_hardware = true;
    }
    if (!r3_hw_write(ea, size, value))
        log_hardware("write", ea, size, value);
}

// Supervisor instructions the recompiler hands to its host instead of translating:
// moves to and from special-purpose registers (cache and MMU control, timers,
// performance counters) and cache-block operations. The game's startup code and the
// SDK use them to set up real hardware. Here the registers are plain storage, apart
// from the time base and the processor version, and the cache operations do nothing.
static uint32_t spr_storage[1024];
static uint64_t timebase_offset;  // guest writes to the time base move it relative to our clock

static uint64_t timebase_now(void) { return timebase_offset + r3_instructions() / INSTRUCTIONS_PER_TICK; }

// The decrementer counts down once per time-base tick and raises an exception when it
// passes zero. The OS's alarms are built on it. It fires once per value written, as in
// Dolphin (a real one would wrap and fire again 106 seconds later).
static bool decrementer_armed, decrementer_pending;
static uint64_t decrementer_deadline;  // on the instruction clock

static u32 spr_read(CPUState *state, u16 spr, u32 cia) {
    (void)state, (void)cia;
    if (spr == 22 && decrementer_armed)
        return (u32)((decrementer_deadline - r3_instructions()) / INSTRUCTIONS_PER_TICK);
    return spr == 287 ? PPC_GEKKO_PVR : spr_storage[spr & 1023];
}

static void spr_write(CPUState *state, u16 spr, u32 value, u32 cia) {
    (void)state, (void)cia;
    if (spr == 22) {
        decrementer_armed = !(value & 0x80000000u);
        decrementer_deadline = r3_instructions() + (uint64_t)value * INSTRUCTIONS_PER_TICK;
        spr_storage[22] = value;
    } else if (spr == 284)  // time base, low half
        timebase_offset += (uint64_t)value - (uint32_t)timebase_now();
    else if (spr == 285)  // time base, high half
        timebase_offset += ((uint64_t)value << 32) - (timebase_now() & 0xFFFFFFFF00000000ull);
    else
        spr_storage[spr & 1023] = value;
}

static void supervisor_instruction(CPUState *state, u32 raw, u32 cia) {
    unsigned primary = raw >> 26, extended = (raw >> 1) & 0x3FF, reg = (raw >> 21) & 31;
    u16 spr = (u16)(((raw >> 16) & 31) | (((raw >> 11) & 31) << 5));
    state->pc = cia + 4;
    if (primary == 31 && extended == 339)  // mfspr
        state->gpr[reg] = spr_read(state, spr, cia);
    else if (primary == 31 && extended == 467)  // mtspr
        spr_write(state, spr, state->gpr[reg], cia);
    else if (primary == 31 && (extended == 54 || extended == 86 || extended == 470 || extended == 982))
        ;  // dcbst, dcbf, dcbi, icbi: no cache to maintain
    else
        fail("unsupported instruction %08X at %08X", raw, cia);
}

// --- Host stacks -----------------------------------------------------------------
// Recompiled code keeps nothing on the host stack from one slice to the next, so the
// game's OS switches threads under the run loop and the host does not notice. A native
// function that has called into guest code does keep something there: its own C frame,
// and the loop that runs its callee (g_call). When the calling thread leaves inside such
// a call, one of two things happens.
//
// It sleeps, and no other thread is ready. The OS then waits in its idle loop, on the
// sleeper's stack, for an interrupt to wake a thread. The loop that ran the callee runs
// that too, but as the main loop does: the machine moves and interrupts are delivered.
// When the OS loads the sleeper again, the loop goes back to running the callee with no
// interrupt taken. This is the usual case by far (a wait for the retrace, the disc, the
// graphics processor: several a frame).
//
// Or the OS loads another thread. That thread must not run on top of the native
// function's frames: it may enter a native function of its own, and the two would come
// back in the wrong order. So the host changes stack: the open calls stay where they
// are, with their owner noted, and the other thread goes on on another host stack (the
// one its own open calls are on, if it left some; else one that is in a main loop).
// When the OS later loads the owner, the host goes back to its stack.
//
// Both are decided on entry of two functions of the OS: OS_SET_CURRENT_CONTEXT, which the
// OS calls first thing when the running thread changes, and OS_LOAD_CONTEXT. The slice
// ends there, so the change falls at the same instruction, and at the same moment on the
// clock, in a run with native functions as in the run of their originals that it is
// compared with (--atomic-natives): slices themselves end at other instructions in the
// two, and what the machine does depends on when it is asked.

typedef struct Host {
    HostStack *stack;
    struct Host *next;
    bool stale;  // its owner ended, or was started afresh, while away: these calls never finish
    // While another stack runs: the variables that describe the calls open on this one.
    unsigned call_depth, game_native_depth, native_running, away_depth, away_native_depth, detached;
    uint32_t owner, owner_sp, owner_pc, native_sp, native_cursor;
} Host;
static Host first_host, *host = &first_host, *hosts = &first_host;
static unsigned host_count = 1;

static void run_until(uint32_t stop_pc, bool until_back);
static void diff_thread_leaves(void);

// Inside a call from native code no interrupt is taken and the idle loop is not skipped,
// unless it is the call in which the owner left.
static bool held(void) { return call_depth && away_depth != call_depth; }

static void enter_call(void) {
    if (!call_depth++)
        owner = g_read32(OS_CURRENT_THREAD), away_depth = 0;
}

static void leave_call(void) {
    if (--call_depth < away_depth)  // only when the run is being stopped
        away_depth = 0;
}

// The stack on which `thread` left calls open, if it is still in them: its saved stack
// pointer and return address are then what they were when it left. A thread that was
// ended and made again has others, and what it left open is never gone back to.
static Host *host_of(uint32_t thread) {
    for (Host *h = hosts; h; h = h->next) {
        if (h == host || h->stale || !h->call_depth || h->owner != thread)
            continue;
        if (g_read32(thread + 4) == h->owner_sp && g_read32(thread + 0x198) == h->owner_pc)
            return h;
        h->stale = true;
        r3_log("thread %08X was started again with calls from native code open in it: they are dropped", thread);
    }
    return NULL;
}

static void change_host(Host *to) {
    Host *from = host;
    from->call_depth = call_depth, from->game_native_depth = game_native_depth, from->native_running = native_running;
    from->away_depth = away_depth, from->away_native_depth = away_native_depth, from->detached = detached;
    from->owner = owner, from->owner_sp = owner_sp, from->owner_pc = owner_pc;
    from->native_sp = native_sp, from->native_cursor = native_cursor;
    host = to;
    call_depth = to->call_depth, game_native_depth = to->game_native_depth, native_running = to->native_running;
    away_depth = to->away_depth, away_native_depth = to->away_native_depth, detached = to->detached;
    owner = to->owner, owner_sp = to->owner_sp, owner_pc = to->owner_pc;
    native_sp = to->native_sp, native_cursor = to->native_cursor;
    hoststack_switch(from->stack, to->stack);
}

// What a stack other than the first runs: a main loop, for whatever thread the game
// loads while no call is open on the stack.
static void main_loop_on_another_stack(void) {
    run_until(0xFFFFFFFFu, false);
    for (;;)  // the run has been stopped: the program ends on its first stack
        change_host(&first_host);
}

// Leaves this stack for the one the thread about to be loaded has its calls open on, or,
// if it left none open, for a stack that is in its main loop (a new one, if there is none).
// Returns when the game loads a thread that belongs on this stack.
static void change_stack(void) {
    uint32_t thread = thread_wanted;
    thread_wanted = 0;
    Host *to = host_of(thread);
    if (!to && !call_depth)
        return;  // this stack's main loop will do
    for (Host *h = hosts; h && !to; h = h->next)
        if (h != host && !h->stale && !h->call_depth)
            to = h;
    if (!to) {
        to = calloc(1, sizeof *to);
        if (!to || !(to->stack = hoststack_new(main_loop_on_another_stack))) {
            free(to);
            fail("no memory for another host stack");
            return;
        }
        to->native_running = R3_FN_COUNT;
        to->next = hosts, hosts = to;
        host_count++;
    }
    if (options.log_threads)
        r3_log("thread %08X: to %s host stack (%u in all), at %llu", thread, to->call_depth ? "its" : "a free",
               host_count, (unsigned long long)r3_instructions());
    if (to->call_depth)
        to->away_depth = 0;  // its owner is back
    change_host(to);
}

// On entry of the two functions (r3_fn_enter). True: the slice ends here, before the
// function has run; the loop sees what has changed and enters the function again, which
// is then let through.
static bool thread_switch_point(uint32_t addr) {
    if (switch_passed == addr) {
        switch_passed = 0;
        return false;
    }
    bool load = addr == OS_LOAD_CONTEXT, stop = false;
    uint32_t thread = g_read32(OS_CURRENT_THREAD);
    if (call_depth && !away_depth) {
        // The owner of the calls open on this stack is running.
        if (thread == owner)
            return false;
        if (!owner) {  // the OS has made its first thread inside the call
            owner = thread;
            return false;
        }
        // It leaves. The OS has saved its registers (no interrupt took it by surprise:
        // none is delivered while it runs in here).
        if (diffing)
            diff_thread_leaves();
        away_depth = call_depth, away_native_depth = game_native_depth, detached++;
        owner_sp = g_read32(owner + 4), owner_pc = g_read32(owner + 0x198);
        if (options.log_threads)
            r3_log("thread %08X: leaves inside a call from native code (depth %u), at %llu", owner, call_depth,
                   (unsigned long long)r3_instructions());
        stop = true;
    }
    if (load && call_depth && away_depth == call_depth) {
        if (thread == owner) {
            away_depth = 0, stop = true;
            if (options.log_threads)
                r3_log("thread %08X: back, at %llu", owner, (unsigned long long)r3_instructions());
        } else if (thread) {
            thread_wanted = thread, stop = true;
        }
    } else if (load && !call_depth && thread && host_of(thread)) {
        thread_wanted = thread, stop = true;
    }
    if (stop)
        switch_passed = addr;
    return stop;
}

// --- Exceptions ------------------------------------------------------------------

enum {
    MSR_EE = 0x8000, MSR_FP = 0x2000, MSR_RI = 0x2,
    // Bits the CPU clears when it takes an exception, and bits rfi restores from SRR1.
    MSR_EXCEPTION_CLEAR = 0x4EF37, MSR_RFI_MASK = 0x87C0FFFF,
};
enum { EXCEPTION_EXTERNAL = 4, EXCEPTION_FP_UNAVAILABLE = 7, EXCEPTION_DECREMENTER = 8 };

// What the OS's exception vector does. OSExceptionInit copies that code (the template at
// 800BF7D0) to low memory at run time, so it is not part of the recompiled program; this
// is the same sequence. The CPU has already taken the exception: SRR0, SRR1 and MSR are
// set. It saves the first registers in the current thread's context and continues in the
// handler the OS registered for this exception, which is recompiled code.
// Returns false when the OS has not installed a handler yet.
static bool enter_os_exception(unsigned number) {
    uint32_t handler = g_read32(0x80003000u + 4 * number);
    uint32_t context = g_read32(0x800000C0u);  // physical address of the current context
    if (!handler || !context)
        return false;
    if (!(cpu.srr1 & MSR_RI)) {
        fail("exception %u while the OS cannot recover (MSR[RI] clear)", number);
        return true;
    }
    context |= 0x80000000u;
    g_write32(context + 0x0C, cpu.gpr[3]);
    g_write32(context + 0x10, cpu.gpr[4]);
    g_write32(context + 0x14, cpu.gpr[5]);
    g_write16(context + 0x1A2, g_read16(context + 0x1A2) | 2);  // "saved by an exception"
    g_write32(context + 0x80, cpu.cr);
    g_write32(context + 0x84, cpu.lr);
    g_write32(context + 0x88, cpu.ctr);
    g_write32(context + 0x8C, cpu.xer);
    g_write32(context + 0x198, cpu.srr0);
    g_write32(context + 0x19C, cpu.srr1);
    spr_storage[272] = cpu.gpr[4];  // SPRG0, the vector's scratch register
    cpu.gpr[3] = number;
    cpu.gpr[4] = g_read32(0x800000D4u);
    cpu.gpr[5] = handler;
    // rfi into the handler with address translation on and interrupts still off.
    cpu.srr1 = cpu.msr | 0x30;
    cpu.srr0 = handler;
    cpu.msr = (cpu.msr & ~(uint32_t)MSR_RFI_MASK) | (cpu.srr1 & MSR_RFI_MASK);
    cpu.pc = handler;
    return true;
}

// Exceptions the recompiled code raised itself during the last slice.
static void handle_exception(void) {
    uint32_t exception = cpu.exception;
    cpu.exception = 0;
    diff_hardware = true;  // the OS ran inside the call (it saves registers as they stand): not comparable
    if (exception == PPC_EXC_FP_UNAVAILABLE) {
        // The OS gives the FPU to one thread at a time and swaps the float registers in
        // its handler. Before the OS is up there is nothing to swap: enable and retry.
        if (!enter_os_exception(EXCEPTION_FP_UNAVAILABLE)) {
            cpu.msr = cpu.srr1 | MSR_FP;
            cpu.pc = cpu.srr0;
        }
    } else if (exception == PPC_EXC_SYSTEM_CALL) {
        // The SDK's only system call is a cache-sync no-op. srr0 is the next instruction.
        cpu.msr = cpu.srr1;
        cpu.pc = cpu.srr0;
    } else {
        fail("PowerPC exception %X (program cause %X) at %08X", exception, cpu.program_exception, cpu.srr0);
    }
}

// Interrupts arrive between slices, when the guest has them enabled: first an external
// interrupt (machine.c), then the decrementer. Inside a call made by native code only
// where call_guest_inside asks for it (inside_call), or while the calling thread is away
// ("Host stacks" above).
static void deliver_interrupts(bool inside_call) {
    if (decrementer_armed && instructions >= decrementer_deadline) {
        decrementer_armed = false;
        decrementer_pending = true;
        spr_storage[22] = 0xFFFFFFFFu;
    }
    if ((held() && !inside_call) || !(cpu.msr & MSR_EE))
        return;
    unsigned number;
    if (r3_interrupt_pending())
        number = EXCEPTION_EXTERNAL;
    else if (decrementer_pending)
        number = EXCEPTION_DECREMENTER;
    else
        return;
    uint32_t pc = cpu.pc, srr0 = cpu.srr0, srr1 = cpu.srr1, msr = cpu.msr;
    cpu.srr0 = cpu.pc;
    cpu.srr1 = cpu.msr & MSR_RFI_MASK;
    cpu.msr &= ~(uint32_t)MSR_EXCEPTION_CLEAR;
    if (!enter_os_exception(number)) {  // the OS is not up yet: leave it pending
        cpu.pc = pc, cpu.srr0 = srr0, cpu.srr1 = srr1, cpu.msr = msr;
        return;
    }
    if (number == EXCEPTION_DECREMENTER)
        decrementer_pending = false;
    if (options.log_interrupts)
        r3_log("%s interrupt at %08X", number == EXCEPTION_EXTERNAL ? "external" : "decrementer", pc);
}

// --- Run loop --------------------------------------------------------------------

// Slices in a row that may end in the same state, with interrupts off, before the guest
// counts as hung.
#define HUNG_SLICES 300


static const char *replay_in, *replay_out, *replay_written;
static void replay(void);

typedef struct {
    uint32_t gpr[32], pc, lr, ctr, cr, msr;
} Fingerprint;

static void fingerprint(Fingerprint *f) {
    memcpy(f->gpr, cpu.gpr, sizeof f->gpr);
    f->pc = cpu.pc, f->lr = cpu.lr, f->ctr = cpu.ctr, f->cr = cpu.cr, f->msr = cpu.msr;
}

// Runs the game until it is about to run the instruction at stop_pc; with until_back,
// until the thread that left inside the call this loop runs is the running one again.
static void run_until(uint32_t stop_pc, bool until_back) {
    Fingerprint before, after;
    unsigned same = 0;
    unsigned char all_before = r3_fn_all;  // the caller may be in the middle of a slice of its own
    memset(&before, 0, sizeof before);
    while (cpu.pc != stop_pc && !stop_reason && !(until_back && away_depth != call_depth)) {
        if (thread_wanted) {
            change_stack();  // comes back when the game loads a thread that belongs on this stack
            continue;
        }
        bool replaying = (replay_in && call_depth) || diffing;
        if (replay_in && !call_depth && (replay_at_function ? replay_requested : r3_frames() >= replay_frame)) {
            replay();
            if (!replay_picture)
                break;
        }
        // During a replay the machine around the CPU stands still: no timed events.
        uint64_t next_event = replaying ? UINT64_MAX : r3_machine_advance(instructions);
        if (!replaying)
            last_advance = instructions;
        r3_fn_all = 0;
        if (decrementer_armed && decrementer_deadline < next_event)
            next_event = decrementer_deadline;
        if (!diffing)  // nothing interrupts a function while it is compared
            deliver_interrupts(false);
        if (stop_reason)
            break;

        slice_length = SLICE;
        if (next_event > instructions && next_event - instructions < SLICE)
            slice_length = (int64_t)(next_event - instructions);
        cpu.downcount = slice_length;
        cpu.timebase = timebase_now();
        if (!dolrecomp_call(&cpu, cpu.pc)) {
            fail("jump to %08X, which is not recompiled code", cpu.pc);
            break;
        }
        instructions += (uint64_t)(slice_length - cpu.downcount);
        cpu.downcount = slice_length = 0;
        if (cpu.exception)
            handle_exception();

        // A slice that ends exactly as the one before changed nothing: the guest is
        // spinning until an interrupt changes something (the OS idle loop does this while
        // every thread sleeps). Skip the clock ahead to the next event.
        fingerprint(&after);
        same = memcmp(&before, &after, sizeof after) ? 0 : same + 1;
        before = after;
        if (same && (cpu.msr & MSR_EE) && !held()) {
            if (next_event == UINT64_MAX)
                r3_stop("guest is idle: every thread sleeps and no event is scheduled");
            else if (next_event > instructions)
                instructions = next_event;
        } else if (same == HUNG_SLICES) {
            r3_stop("guest is hung: it loops at one address with interrupts off");
        }
        if (options.max_instructions && instructions >= options.max_instructions)
            r3_stop("instruction limit reached");
    }
    r3_fn_all = all_before;
}

// Runs a guest function from native code and returns when it returns. If it makes its
// thread sleep, or the OS switches to another thread in it, the game goes on meanwhile
// and the call returns when the thread is back and the callee has finished ("Host
// stacks" above).
// A call made by a native game function, or the recompiled original standing in for one
// (--atomic-natives): the callee runs inside the caller's slice, and its time comes off
// that slice as g_charge takes a native function's own. A short call ends before the
// machine around the CPU has to move. So a native function and its stand-in leave the
// clock, and the moment of the next event, exactly alike, and a run with native
// functions can be compared with a run of the stand-ins to the last byte
// (tools/native_run_diff.py).
//
// A long call must let the machine move: code under it may wait for an interrupt, and
// a function high in the call tree would hold every interrupt back for a frame. So the
// machine is asked what is due, and interrupts are delivered, each time the clock has
// passed a multiple of STEP_CLOCK: at the next function entry, or at the end of a slice
// aimed at that value (see the loop). Both are places the run with native functions and
// the run of their stand-ins reach in the same state at the same moment on the clock,
// which is all the comparison needs. The one thing that is not the same in the two is
// kept out of it: the stand-in's own code, where the native function takes no time
// (no entry counts where a stand-in enters its own original, and it is not asked while
// it runs its own code), and the float-register trap, which native code takes at
// another moment (OS_SWITCH_FPU_CONTEXT).
//
// Unless the calling thread leaves inside the call (it sleeps, or the OS switches to
// another): then the machine has to move, for something to wake it. From the function
// of the OS at which it leaves to the one that loads it again, the game runs as in the
// main loop, on the clock, and afterwards the callee goes on as before. The caller's
// slice is given up: the time the callee has taken, and all that passes while the thread
// is away, is on the clock when the call returns.
static void call_guest_inside(uint32_t addr, bool original) {
    uint32_t saved_lr = cpu.lr;
    int64_t slice = slice_length, downcount = cpu.downcount;
    uint64_t clock = instructions, used = 0;
    unsigned left = detached;
    unsigned char all_before = r3_fn_all;
    // A stand-in's own code: the original of the function it stands for.
    uint32_t own_code = 0, own_code_end = 0;
    if (original && fn_index(addr) >= 0) {
        own_code = addr;
        own_code_end = fn_index(addr) + 1 < R3_FN_COUNT ? r3_fn_addr[fn_index(addr) + 1] : addr + 4;
    }
    instructions += (uint64_t)(slice_length - cpu.downcount);  // the clock as the callee sees it
    cpu.lr = CALL_SENTINEL;
    cpu.pc = addr;
    bypass_addr = original ? addr : 0;
    enter_call();
    while (cpu.pc != CALL_SENTINEL && !stop_reason) {
        if (away_depth == call_depth) {  // the thread left in this call: until it is back, as the main loop
            cpu.downcount = slice_length = 0;  // the last slice is on the clock already
            run_until(0xFFFFFFFFu, true);
            continue;
        }
        // The machine is asked what is due when the clock has passed the next round value:
        // at the entry of a function (step_due, r3_fn_enter), or where a slice aimed at
        // that value ran out, which a loop that calls nothing needs (the game waits for
        // sound data to reach audio memory in three instructions that only an interrupt
        // ends). A stand-in is not asked in its own code: the native function it stands
        // for takes no time there.
        uint64_t due = (last_advance / STEP_CLOCK + 1) * STEP_CLOCK;
        if (!replay_in && (step_due || (instructions >= due + DOLRECOMP_C_LOOP_CYCLE_BUDGET &&
                                         !(cpu.pc >= own_code && cpu.pc < own_code_end)))) {
            // From here on the call's time is on the clock, as when the thread leaves.
            step_due = false;
            cpu.downcount = slice_length = 0;
            detached++;
            last_advance = instructions;
            r3_machine_advance(instructions);
            uint32_t pc = cpu.pc;
            deliver_interrupts(true);
            steps_inside++, interrupts_inside += cpu.pc != pc;
            if (stop_reason)
                break;
            due = (last_advance / STEP_CLOCK + 1) * STEP_CLOCK;
        }
        r3_fn_all = !replay_in;
        // A slice aimed at a value of the clock ends at the same instruction wherever it
        // began: the generated code stops at the first check after the clock has passed
        // it by its loop budget. So the run with native functions and the run of their
        // stand-ins, whose slices begin at different places, stop at the same one.
        slice_length = cpu.downcount = replay_in ? SLICE : (int64_t)due - (int64_t)instructions;
        cpu.timebase = timebase_now();
        if (!dolrecomp_call(&cpu, cpu.pc)) {
            fail("jump to %08X, which is not recompiled code", cpu.pc);
            break;
        }
        uint64_t ran = (uint64_t)(slice_length - cpu.downcount);
        instructions += ran, used += ran;
        if (cpu.exception)
            handle_exception();
        if (used > 2000000000ull) {
            // Most likely it waits, with interrupts on, for something only an interrupt
            // handler does: none is taken in here (docs/NATIVE.md, "Known limits").
            r3_log("native function %08X: its call of %08X has run 2,000,000,000 instructions without returning "
                   "(now at %08X, called from %08X, interrupts %s)",
                   native_running < R3_FN_COUNT ? r3_fn_addr[native_running] : 0, addr, cpu.pc, cpu.lr,
                   cpu.msr & MSR_EE ? "on" : "off");
            r3_stop("a function called from native code does not return");
        }
    }
    leave_call();
    r3_fn_all = all_before, step_due = false;
    bypass_addr = 0;
    cpu.lr = saved_lr;
    if (left == detached)
        instructions = clock, slice_length = slice, cpu.downcount = downcount - (int64_t)used;
    else
        cpu.downcount = slice_length = 0;
}

static void call_guest(uint32_t addr, bool original) {
    // Inside a native game function: one entered since the owner of this stack's calls
    // left, if it is away (an interrupt handler's doing, in the idle loop).
    if (game_native_depth > (away_depth ? away_native_depth : 0) && !written) {
        call_guest_inside(addr, original);
        return;
    }
    uint32_t saved_lr = cpu.lr;
    // Close the caller's slice so the clock keeps counting forward.
    instructions += (uint64_t)(slice_length - cpu.downcount);
    cpu.downcount = slice_length = 0;
    cpu.lr = CALL_SENTINEL;
    cpu.pc = addr;
    bypass_addr = original ? addr : 0;
    // While writes are being recorded (a differential test), the callee's go through the
    // recording callbacks too: a native function under test may call recompiled code.
    uint32_t saved_ram_size = cpu.ram_size;
    if (written)
        cpu.ram_size = 0;
    enter_call();
    run_until(CALL_SENTINEL, false);
    leave_call();
    cpu.ram_size = saved_ram_size;
    bypass_addr = 0;
    cpu.lr = saved_lr;
}

// --- Replay ----------------------------------------------------------------------
// Runs one guest function from a state captured elsewhere (Dolphin, or this build), and
// writes the state at its return. This is how recompiled functions are checked against
// Dolphin (tools/oracle/funcdiff.py) and, later, native ones against recompiled ones.

static bool json_numbers(const char *json, const char *key, uint64_t *out, int count) {
    char pattern[32];
    snprintf(pattern, sizeof pattern, "\"%s\":", key);
    const char *p = strstr(json, pattern);
    if (!p)
        return false;
    p += strlen(pattern);
    for (int i = 0; i < count; i++) {
        while (*p == ' ' || *p == '[' || *p == ',')
            p++;
        char *end;
        out[i] = strtoull(p, &end, 10);
        if (end == p)
            return false;
        p = end;
    }
    return true;
}

// Loads registers and RAM from a state file. The function to run is the state's pc.
static bool load_state(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f)
        return false;
    uint8_t prefix[12];
    char *json = NULL;
    bool ok = fread(prefix, 1, 12, f) == 12 && !memcmp(prefix, "R3ST", 4);
    uint32_t size = ok ? (uint32_t)prefix[8] << 24 | (uint32_t)prefix[9] << 16 | (uint32_t)prefix[10] << 8 | prefix[11] : 0;
    ok = ok && size < 65536 && (json = calloc(1, size + 1)) && fread(json, 1, size, f) == size &&
         fread(ram, 1, ram_size, f) == ram_size;
    fclose(f);
    uint64_t one, gpr[32], fpr[32];
    ok = ok && json_numbers(json, "gpr", gpr, 32) && json_numbers(json, "fpr", fpr, 32);
    if (ok) {
        for (int i = 0; i < 32; i++) {
            cpu.gpr[i] = (uint32_t)gpr[i];
            memcpy(&cpu.fpr[i], &fpr[i], 8);
            cpu.ps1[i] = cpu.fpr[i];
        }
        // Second halves of the paired float registers, as singles, when the file has them.
        if (json_numbers(json, "tb", &one, 1))
            timebase_offset += one - timebase_now();
        if (json_numbers(json, "fifo", fpr, 3))
            r3_set_fifo((uint32_t)fpr[0], (uint32_t)fpr[1], (uint32_t)fpr[2]);
        if (json_numbers(json, "ps1", fpr, 32))
            for (int i = 0; i < 32; i++) {
                uint32_t bits = (uint32_t)fpr[i];
                float second;
                memcpy(&second, &bits, sizeof second);
                cpu.ps1[i] = second;
            }
        ok = json_numbers(json, "pc", &one, 1), cpu.pc = (uint32_t)one;
        ok = ok && json_numbers(json, "lr", &one, 1), cpu.lr = (uint32_t)one;
        ok = ok && json_numbers(json, "ctr", &one, 1), cpu.ctr = (uint32_t)one;
        ok = ok && json_numbers(json, "cr", &one, 1), cpu.cr = (uint32_t)one;
        ok = ok && json_numbers(json, "xer", &one, 1), cpu.xer = (uint32_t)one;
        ok = ok && json_numbers(json, "msr", &one, 1), cpu.msr = (uint32_t)one;
        ok = ok && json_numbers(json, "fpscr", &one, 1), cpu.fpscr = (uint32_t)one;
    }
    free(json);
    return ok;
}

void r3_set_replay(const char *in, const char *out, const char *written_out) {
    replay_in = in, replay_out = out, replay_written = written_out;
}

bool r3_set_replay_picture(unsigned frame, const char *picture, uint32_t at_function) {
    if (frame)
        replay_frame = frame;
    replay_picture = picture;
    if (at_function) {
        int index = fn_index(at_function);
        if (index < 0)
            return false;
        r3_fn_flags[index] |= FN_REPLAY;
        replay_at_function = true;
    }
    return true;
}

// The recorded bytes, as "START END" lines (hex guest addresses, END exclusive).
static bool write_written(const char *path) {
    FILE *f = fopen(path, "w");
    if (!f)
        return false;
    for (uint32_t i = 0; i < ram_size;) {
        if (!written[i]) {
            i++;
            continue;
        }
        uint32_t start = i;
        while (i < ram_size && written[i])
            i++;
        fprintf(f, "%08X %08X\n", 0x80000000u + start, 0x80000000u + i);
    }
    return fclose(f) == 0;
}

// Called from the run loop once the game has started up, so the registers a state file
// does not carry (quantization registers, cache and timer setup) are the game's own.
static void replay(void) {
    if (!load_state(replay_in)) {
        fail("cannot read state %s", replay_in);
        return;
    }
    uint32_t function = cpu.pc, caller = cpu.lr, sp = cpu.gpr[1];
    cpu.exception = 0;
    if (replay_picture) {
        // A replay for a picture does not stop at the function's return: the game carries
        // on from the loaded state, with interrupts and the machine running as usual,
        // through everything else it draws in the frame, until it shows the frame. The
        // renderer then writes the picture and stops the run.
        cpu.msr |= MSR_EE;
        r3_gfx_restart();
        r3_gfx_shoot_next(replay_picture);
        replay_in = NULL;
        return;
    }
    cpu.lr = CALL_SENTINEL;
    CPUState entered = cpu;
    uint32_t slot_before = g_ptr(sp + 4, 4) ? g_read32(sp + 4) : 0;
    instructions += (uint64_t)(slice_length - cpu.downcount);
    cpu.downcount = slice_length = 0;
    uint64_t start = instructions, limit = options.max_instructions;
    options.max_instructions = start + 2000000000ull;  // a function that never returns must not hang us
    if (replay_written) {
        written = calloc(1, ram_size);
        cpu.ram_size = 0;  // every memory access of the recompiled code now goes through our callbacks
    }
    enter_call();
    run_until(CALL_SENTINEL, false);
    leave_call();
    cpu.ram_size = ram_size;
    options.max_instructions = limit;
    if (cpu.pc != CALL_SENTINEL) {
        fail("replay of %08X did not return (%s)", function, stop_reason ? stop_reason : "?");
        return;
    }
    // The call ran with a marker as its return address. Put the real one back where the
    // function left copies: the link register, the register it was reloaded through, and
    // its save slot in the caller's frame. Only where the call put it: the marker is also
    // a number the game can hold.
    cpu.lr = caller;
    if (g_ptr(sp + 4, 4) && g_read32(sp + 4) == CALL_SENTINEL && slot_before != CALL_SENTINEL)
        g_write32(sp + 4, caller);
    for (int i = 0; i < 32; i++)
        if (cpu.gpr[i] == CALL_SENTINEL && entered.gpr[i] != CALL_SENTINEL)
            cpu.gpr[i] = caller;
    r3_log("replayed %08X: %llu instructions", function, (unsigned long long)(instructions - start));
    if (!write_state(replay_out, &cpu, caller))
        fail("cannot write %s", replay_out);
    if (replay_written && !write_written(replay_written))
        fail("cannot write %s", replay_written);

    r3_stop("replay done");
}

// --- Differential test inside a run (--difftest) -----------------------------------
// The test of CLAUDE.md rule 4 without leaving the game: at a sampled call of a function
// under test the recompiled original runs, with its writes recorded; they are taken back
// and the native version runs from the same state; the two are compared; then the
// original's outcome is put back and the game goes on as if only the original had run.
// One run of the game tests every listed function, on as many calls as wanted.
// (tools/difftest.py --slow does the same from state files, a process per call; it is
// kept as the check of this.)
//
// Compared: the return value (r3, or both halves of f1), the registers a function must
// preserve, which bytes of RAM were written and what they were left with, and the game
// time taken. Not compared: the 64 KB below the caller's stack pointer (dead once the
// function has returned), down to the end of the stack it is in and no further (below
// that lie data: at start-up the first stack sits on the DOL's .bss), and the
// link-register slot of the caller's frame (sp+4, which a function with a frame of its
// own may write and a native one does not). A call during
// which the original reaches hardware registers is run once and not compared. Nor is a
// call in which the thread sleeps or gives way to another (diff_thread_leaves): other
// threads run inside it, and the machine has to move for it to end.

enum { PATH_LENGTHS = 64 };  // how many different path lengths a result line can show

// The lowest offset of the stack that holds sp_offset: the end of the stack of the SDK
// thread it belongs to (the thread records are linked from 800000DC, a thread's stack
// starts at +0x304 and ends at +0x308, as in tools/native_run_diff.py); otherwise the end
// of the DOL's .bss, which the first stack sits on before the OS makes it a thread's.
static uint32_t stack_floor(uint32_t sp_offset) {
    uint32_t thread = g_read32(0x800000DCu);
    for (int n = 0; n < 400 && thread >= 0x80000000u && thread < 0x81800000u - 0x310; n++) {
        uint32_t base = g_read32(thread + 0x304) & 0x3FFFFFFFu, end = g_read32(thread + 0x308) & 0x3FFFFFFFu;
        if (end <= sp_offset && sp_offset < base)
            return end;
        thread = g_read32(thread + 0x2FC);
    }
    uint32_t bss_end = r3_dol_bss_end & 0x3FFFFFFFu;
    return bss_end <= sp_offset ? bss_end : 0;
}

typedef struct {
    GuestNative fn;
    const char *name;
    uint32_t addr;
    char kind;  // 'V' void, 'I' result in r3, 'F' result in f1
    bool calls_others;  // the original has a call in it (it then has a frame that matters)
    unsigned calls, compared, worked, with_hardware, with_switch, with_fifo, most_written, problems, kinds;
    uint32_t seen[32][2];
    uint8_t seen_count[32];
    uint64_t length[PATH_LENGTHS], low, high;
    unsigned length_calls[PATH_LENGTHS], lengths;
    char problem[4][220];
} DiffTest;

static DiffTest *diff_tests[R3_FN_COUNT];
static unsigned diff_every = 211, diff_samples = 400, diff_from;
static bool diff_stack;  // --difftest-stack: for functions that call others, compare the stack below as well
static uint8_t *diff_flags_a, *diff_flags_b, *diff_value_a;

// Whether the function's original calls anything: a branch that sets the link register,
// or a jump out of the function at its end.
static bool original_calls(unsigned index) {
    uint32_t start = r3_fn_addr[index], end = index + 1 < R3_FN_COUNT ? r3_fn_addr[index + 1] : start + 4;
    for (uint32_t at = start; at < end; at += 4) {
        const uint8_t *p = g_ptr(at, 4);
        if (!p)
            break;
        uint32_t word = (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
        unsigned primary = word >> 26;
        if ((primary == 18 || primary == 16 || primary == 19) && (word & 1))
            return true;  // bl, bcl, blrl, bctrl
        if (primary == 18 && !(word & 2)) {
            uint32_t offset = word & 0x03FFFFFCu;
            if (offset & 0x02000000u)
                offset |= 0xFC000000u;
            if (at + offset < start || at + offset >= end)
                return true;
        }
    }
    return false;
}

bool r3_difftest_add(uint32_t addr, GuestNative fn, const char *name, char kind) {
    int index = fn_index(addr);
    if (index < 0)
        return false;
    DiffTest *t = calloc(1, sizeof *t);
    t->fn = fn, t->name = name, t->addr = addr, t->kind = kind, t->low = UINT64_MAX;
    t->calls_others = original_calls((unsigned)index);
    diff_tests[index] = t;
    r3_fn_flags[index] |= FN_DIFF;
    return true;
}

void r3_difftest_options(unsigned every, unsigned samples, unsigned from_frame) {
    diff_every = every ? every : 1, diff_samples = samples, diff_from = from_frame;
}
void r3_difftest_stack(void) { diff_stack = true; }

// The first calls, then calls whose second and third arguments are a combination seen
// less than twice (so rare kinds of call are in), then every Kth.
// For the case that the thread leaves inside a call being compared (thread_switch_point).
static bool *diff_left;
static uint64_t diff_limit;
static jmp_buf diff_escape;

// The thread running a call under comparison is about to sleep, or to give way to another.
// What follows is not one function's doing any more: other threads run, the machine has to
// move. In the original's run, which is the game's real one, recording stops here and the
// game goes on; the call is counted as not compared. In the native version's run, which
// must be taken back, there is no going on: back to diff_call.
static void diff_thread_leaves(void) {
    if (diff_native_runs)
        longjmp(diff_escape, 1);
    for (unsigned i = 0; i < undo_count; i++)
        memset(diff_flags_a + undo[i].offset, 0, undo[i].size);
    written = NULL, diffing = false, undo_count = 0;
    cpu.ram_size = ram_size;
    options.max_instructions = diff_limit;
    *diff_left = true;
}

static bool diff_wanted(CPUState *ctx, unsigned index) {
    DiffTest *t = diff_tests[index];
    if (!t || r3_frames() < diff_from || call_depth || t->compared + t->with_hardware + t->with_switch >= diff_samples)
        return false;
    t->calls++;
    unsigned k = 0;
    while (k < t->kinds && (t->seen[k][0] != ctx->gpr[4] || t->seen[k][1] != ctx->gpr[5]))
        k++;
    if (k == t->kinds && t->kinds < 32)
        t->seen[k][0] = ctx->gpr[4], t->seen[k][1] = ctx->gpr[5], t->seen_count[t->kinds++] = 0;
    if (k < 32 && t->seen_count[k] < 2) {
        t->seen_count[k]++;
        return true;
    }
    return t->calls <= 32 || t->calls % diff_every == 0;
}

static void diff_problem(DiffTest *t, const char *format, ...) {
    if (t->problems < 4) {
        va_list args;
        va_start(args, format);
        int n = snprintf(t->problem[t->problems], sizeof t->problem[0], "call %u: ", t->calls);
        vsnprintf(t->problem[t->problems] + n, sizeof t->problem[0] - (size_t)n, format, args);
        va_end(args);
    }
    t->problems++;
}

static int diff_call(CPUState *ctx, unsigned index) {
    DiffTest *t = diff_tests[index];
    uint32_t caller = cpu.lr, sp = cpu.gpr[1];
    if (!diff_flags_a) {
        diff_flags_a = calloc(1, ram_size), diff_flags_b = calloc(1, ram_size), diff_value_a = calloc(1, ram_size);
    }
    // Close the caller's slice, as for any nested call.
    instructions += (uint64_t)(slice_length - cpu.downcount);
    cpu.downcount = slice_length = 0;
    CPUState before = cpu;
    uint64_t clock = instructions, limit = options.max_instructions;
    options.max_instructions = clock + 200000000ull;  // a function that never returns must not hang the run

    // The original, with every memory access through the callbacks.
    bool left = false;
    diffing = true, diff_hardware = false, undo_count = 0;
    diff_left = &left, diff_limit = limit, diff_native_runs = false;
    diffing_fifo = true, diff_fifo_count[0] = diff_fifo_count[1] = 0;
    written = diff_flags_a;
    cpu.ram_size = 0;
    cpu.lr = CALL_SENTINEL, cpu.pc = t->addr;
    enter_call();
    run_until(CALL_SENTINEL, false);
    leave_call();
    if (left) {
        // The thread left inside the call (diff_thread_leaves): the game has run on since,
        // other threads and all, and there is nothing to run a second time.
        if (cpu.pc != CALL_SENTINEL && !stop_reason)
            diff_problem(t, "the original did not return");
        t->with_switch++;
        diffing_fifo = false;
        cpu.lr = caller;
        if (g_ptr(sp + 4, 4) && g_read32(sp + 4) == CALL_SENTINEL)
            g_write32(sp + 4, caller);
        for (int i = 0; i < 32; i++)
            if (cpu.gpr[i] == CALL_SENTINEL && before.gpr[i] != CALL_SENTINEL)
                cpu.gpr[i] = caller;
        ctx->pc = caller & ~3u;
        return 1;
    }
    cpu.ram_size = ram_size;
    options.max_instructions = limit;
    bool returned = cpu.pc == CALL_SENTINEL;
    uint64_t took_a = instructions + (uint64_t)(slice_length - cpu.downcount) - clock;
    // The call ran with a marker as its return address: put the real one back where the
    // function left copies (not through the write log: these are ours, not its writes).
    // Only where the function put it: the marker is also a number the game can hold (a
    // register with a sign-extended 0xF0 in it was once taken for a copy and overwritten).
    cpu.lr = caller;
    uint8_t *slot = g_ptr(sp + 4, 4);
    uint32_t slot_offset = (sp + 4) & 0x3FFFFFFFu;
    if (slot && g_read32(sp + 4) == CALL_SENTINEL && diff_flags_a[slot_offset] && diff_flags_a[slot_offset + 3])
        slot[0] = (uint8_t)(caller >> 24), slot[1] = (uint8_t)(caller >> 16), slot[2] = (uint8_t)(caller >> 8), slot[3] = (uint8_t)caller;
    for (int i = 0; i < 32; i++)
        if (cpu.gpr[i] == CALL_SENTINEL && before.gpr[i] != CALL_SENTINEL)
            cpu.gpr[i] = caller;
    CPUState after_a = cpu;
    unsigned count_a = undo_count;
    uint32_t sp_offset = sp & 0x3FFFFFFFu, dead_low = sp_offset > 0x10000 ? sp_offset - 0x10000 : 0;
    uint32_t floor_offset = stack_floor(sp_offset);
    if (dead_low < floor_offset)
        dead_low = floor_offset;
    // With --difftest-stack nothing is left out for a function that calls others: its
    // frame, and its callees' frames below, must be where and what the original's are.
    bool whole_stack = diff_stack && t->calls_others;
#define DIFF_SKIPPED(o) \
    (!whole_stack && (((o) >= dead_low && (o) < sp_offset) || ((o) >= sp_offset + 4 && (o) < sp_offset + 8)))

    if (!returned || diff_hardware) {
        // Not comparable: keep what the original did and go on.
        if (!returned && !stop_reason)
            diff_problem(t, "the original did not return");
        t->with_hardware += diff_hardware;
        for (unsigned i = 0; i < count_a; i++)
            memset(diff_flags_a + undo[i].offset, 0, undo[i].size);
        written = NULL, diffing = false, diffing_fifo = false, undo_count = 0;
        ctx->pc = caller & ~3u;
        return 1;
    }
    for (unsigned i = 0; i < count_a; i++)
        memcpy(diff_value_a + undo[i].offset, ram + undo[i].offset, undo[i].size);
    for (unsigned i = count_a; i-- > 0;)
        memcpy(ram + undo[i].offset, undo[i].old, undo[i].size);

    // The native version, from the same state and at the same moment.
    cpu = before;
    instructions = clock;
    written = diff_flags_b;
    unsigned outer = native_running, depth = call_depth, native_depth = game_native_depth;
    uint32_t outer_sp = native_sp, outer_cursor = native_cursor;
    native_running = index, native_sp = cpu.gpr[1], native_cursor = t->addr;
    // If a callee of the native version makes its thread leave, where the original's did
    // not, the run cannot go on (it is to be taken back): diff_thread_leaves jumps here.
    diff_native_runs = true;
    volatile bool native_left = false;
    if (setjmp(diff_escape))
        native_left = true;
    else
        t->fn();
    diff_native_runs = false;
    native_running = outer, native_sp = outer_sp, native_cursor = outer_cursor;
    call_depth = depth, game_native_depth = native_depth, bypass_addr = 0;
    uint64_t took_b = instructions + (uint64_t)(slice_length - cpu.downcount) - clock;
    CPUState after_b = native_left ? after_a : cpu;
    if (native_left) {
        took_b = took_a;
        diff_problem(t, "the native version makes the thread sleep or yield, the original did not");
    }

    t->compared++;
    if (t->kind == 'I' && after_a.gpr[3] != after_b.gpr[3])
        diff_problem(t, "returns %08X, original %08X", after_b.gpr[3], after_a.gpr[3]);
    if (t->kind == 'F' && (memcmp(&after_a.fpr[1], &after_b.fpr[1], 8) || memcmp(&after_a.ps1[1], &after_b.ps1[1], 8))) {
        uint64_t a, b;
        memcpy(&a, &after_a.fpr[1], 8), memcpy(&b, &after_b.fpr[1], 8);
        diff_problem(t, "returns float bits %016llX, original %016llX, or the second half of f1 differs (g_set_fpr_single)",
                     (unsigned long long)b, (unsigned long long)a);
    }
    for (int i = 1; i < 32; i = i == 2 ? 13 : i + 1)
        if (after_a.gpr[i] != after_b.gpr[i])
            diff_problem(t, "r%d is %08X, original %08X", i, after_b.gpr[i], after_a.gpr[i]);
    for (int i = 14; i < 32; i++)
        if (memcmp(&after_a.fpr[i], &after_b.fpr[i], 8) || memcmp(&after_a.ps1[i], &after_b.ps1[i], 8))
            diff_problem(t, "f%d differs", i);
    if (took_a != took_b)
        diff_problem(t, "takes %llu instructions of game time, original %llu (g_charge)", (unsigned long long)took_b,
                     (unsigned long long)took_a);
    // Written bytes: flags are 1 where written, 2 once counted.
    unsigned wrote_a = 0, a_only = 0, b_only = 0, wrong = 0;
    uint32_t first_a_only = 0, first_b_only = 0, first_wrong = 0;
    for (unsigned i = 0; i < count_a; i++)
        for (uint32_t o = undo[i].offset; o < undo[i].offset + undo[i].size; o++) {
            if (diff_flags_a[o] != 1 || DIFF_SKIPPED(o))
                continue;
            diff_flags_a[o] = 2, wrote_a++;
            if (!diff_flags_b[o]) {
                if (!a_only++)
                    first_a_only = o;
            } else if (ram[o] != diff_value_a[o]) {
                if (!wrong++)
                    first_wrong = o;
            }
        }
    for (unsigned i = count_a; i < undo_count; i++)
        for (uint32_t o = undo[i].offset; o < undo[i].offset + undo[i].size; o++) {
            if (diff_flags_b[o] != 1 || DIFF_SKIPPED(o))
                continue;
            diff_flags_b[o] = 2;
            if (!diff_flags_a[o] && !b_only++)
                first_b_only = o;
            else if (!diff_flags_a[o])
                b_only++;
        }
    if (native_left)
        a_only = b_only = wrong = 0;  // it did not get to its end: said above
    if (a_only)
        diff_problem(t, "%u bytes the original wrote, native did not, first at %08X", a_only, 0x80000000u + first_a_only);
    if (b_only)
        diff_problem(t, "%u bytes the native wrote, original did not, first at %08X", b_only, 0x80000000u + first_b_only);
    if (wrong)
        diff_problem(t, "%u written bytes differ in value, first at %08X: native left %02X, original %02X", wrong,
                     0x80000000u + first_wrong, ram[first_wrong], diff_value_a[first_wrong]);
#undef DIFF_SKIPPED
    // The graphics FIFO: the same values, of the same sizes, in the same order.
    unsigned fifo_a = diff_fifo_count[0], fifo_b = diff_fifo_count[1], fifo_same = 0;
    while (fifo_same < fifo_a && fifo_same < fifo_b && diff_fifo[0][fifo_same].size == diff_fifo[1][fifo_same].size &&
           diff_fifo[0][fifo_same].value == diff_fifo[1][fifo_same].value)
        fifo_same++;
    if (!native_left && (fifo_same < fifo_a || fifo_same < fifo_b)) {
        if (fifo_same < fifo_a && fifo_same < fifo_b)
            diff_problem(t, "write %u to the graphics FIFO is %0*llX (%u bytes), original %0*llX (%u bytes); the original makes %u writes, native %u",
                         fifo_same + 1, 2 * diff_fifo[1][fifo_same].size, (unsigned long long)diff_fifo[1][fifo_same].value,
                         diff_fifo[1][fifo_same].size, 2 * diff_fifo[0][fifo_same].size,
                         (unsigned long long)diff_fifo[0][fifo_same].value, diff_fifo[0][fifo_same].size, fifo_a, fifo_b);
        else
            diff_problem(t, "the original makes %u writes to the graphics FIFO, native %u (the first %u agree)", fifo_a, fifo_b, fifo_same);
    }
    t->with_fifo += fifo_a > 0;
    t->worked += wrote_a > 0 || fifo_a > 0 || t->kind != 'V';
    if (wrote_a > t->most_written)
        t->most_written = wrote_a;
    t->low = took_a < t->low ? took_a : t->low, t->high = took_a > t->high ? took_a : t->high;
    unsigned k = 0;
    while (k < t->lengths && t->length[k] != took_a)
        k++;
    if (k == t->lengths && t->lengths < PATH_LENGTHS)
        t->length[t->lengths++] = took_a;
    if (k < PATH_LENGTHS)
        t->length_calls[k]++;

    // Back to the original's outcome: take the native writes back, put the original's in.
    for (unsigned i = undo_count; i-- > count_a;)
        memcpy(ram + undo[i].offset, undo[i].old, undo[i].size);
    for (unsigned i = 0; i < count_a; i++)
        memcpy(ram + undo[i].offset, diff_value_a + undo[i].offset, undo[i].size);
    for (unsigned i = 0; i < undo_count; i++)
        memset((i < count_a ? diff_flags_a : diff_flags_b) + undo[i].offset, 0, undo[i].size);
    cpu = after_a;
    instructions = clock + took_a;
    cpu.downcount = slice_length = 0;
    written = NULL, diffing = false, diffing_fifo = false, undo_count = 0;
    ctx->pc = caller & ~3u;
    return 1;
}

// Prints one line per function under test, as tools/difftest.py reads them. Returns the
// number that failed.
int r3_difftest_report(void) {
    int failed = 0;
    for (int index = 0; index < R3_FN_COUNT; index++) {
        DiffTest *t = diff_tests[index];
        if (!t)
            continue;
        if (!t->problems && !t->compared)
            diff_problem(t, t->with_hardware  ? "every sampled call reaches hardware registers: not comparable in a run"
                            : t->with_switch ? "in every sampled call the thread sleeps or gives way to another: not comparable in a run"
                                             : "never called in this run: nothing compared");
        // A function that only returns has nothing to show, and that is all of it: its
        // one instruction is read here, and the calls were compared like any others.
        bool bare_return = g_read32(t->addr) == 0x4E800020u;
        if (!t->problems && t->compared && !t->worked && !bare_return)
            diff_problem(t, "no compared call wrote memory or returned a value: the test shows nothing");
        if (t->problems) {
            failed++;
            printf("FAIL %08X %s\n", t->addr, t->name);
            for (unsigned i = 0; i < t->problems && i < 4; i++)
                printf("    %s\n", t->problem[i]);
            if (t->problems > 4)
                printf("    ... %u problems in all\n", t->problems);
            continue;
        }
        printf("ok   %08X %s: %u calls, %u that write or return something (up to %u bytes), %llu-%llu instructions in the original; "
               "path lengths (calls):", t->addr, t->name, t->compared, t->worked, t->most_written, (unsigned long long)t->low,
               (unsigned long long)t->high);
        for (unsigned i = 0; i < t->lengths; i++)
            printf("%s %llu (%u)", i ? "," : "", (unsigned long long)t->length[i], t->length_calls[i]);
        printf("%s", t->lengths == PATH_LENGTHS ? ", ..." : "");
        if (t->with_fifo)
            printf("; in %u calls what it wrote to the graphics FIFO was compared too", t->with_fifo);
        if (t->with_hardware)
            printf("; %u more calls reached hardware or an exception handler and were not compared", t->with_hardware);
        if (t->with_switch)
            printf("; in %u more calls the thread slept or gave way to another, and they were not compared", t->with_switch);
        printf("%s\n", bare_return ? "; the original is a bare return" : "");
    }
    return failed;
}

// The return address the original of the running native function has in its link
// register when it calls `target`: the instruction after its `bl target`, or, for a jump
// to it at the end (`b target`), the function's own return address. The original is
// searched from the last call found onwards and then from its start, so that two calls
// of one function, one after the other, get their own addresses; where a branch decides
// between two calls of one function, the first in the code is taken. 0: no such call.
static uint32_t original_return_address(uint32_t target, uint32_t own_lr) {
    if (native_running >= R3_FN_COUNT)
        return 0;
    uint32_t start = r3_fn_addr[native_running];
    uint32_t end = native_running + 1 < R3_FN_COUNT ? r3_fn_addr[native_running + 1] : start + 4;
    if (native_cursor < start || native_cursor >= end)
        native_cursor = start;
    uint32_t at = native_cursor;
    do {
        const uint8_t *p = g_ptr(at, 4);
        if (!p)
            return 0;
        uint32_t word = (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
        uint32_t offset = word & 0x03FFFFFCu;
        if (offset & 0x02000000u)
            offset |= 0xFC000000u;
        if (word >> 26 == 18 && !(word & 2) && at + offset == target) {  // b or bl, relative
            native_cursor = at + 4 < end ? at + 4 : start;
            return word & 1 ? at + 4 : own_lr;
        }
        at = at + 4 < end ? at + 4 : start;
    } while (at != native_cursor);
    return 0;
}

// The callee runs with call_guest's end marker as its return address, and one that saves
// its link register leaves the marker in its caller's frame (sp + 4); so may a register
// (r0, from the callee's epilogue). The original has there the address after its `bl`
// when it has a frame of its own, and its own return address (saved by its prologue, or
// passed on by a jump at its end) when the native function has not lowered the stack
// pointer. Game code reads such words out of dead stack (docs/NATIVE.md, "Reading the
// whole-run comparison": round 11, a byte at 803B5FB5), so what the original has there is
// put back, not through the write log: it is not a write of the function's.
void g_call(uint32_t addr) {
    uint32_t sp = cpu.gpr[1], lr = cpu.lr;
    uint8_t *slot = g_ptr(sp + 4, 4);
    bool marked = slot && g_read32(sp + 4) == CALL_SENTINEL;
    uint32_t gpr[32];
    memcpy(gpr, cpu.gpr, sizeof gpr);
    call_guest(addr, false);
    if (native_running >= R3_FN_COUNT)
        return;
    bool slot_left = slot && !marked && g_read32(sp + 4) == CALL_SENTINEL, register_left = false;
    for (int i = 0; i < 32; i++)
        register_left |= cpu.gpr[i] == CALL_SENTINEL && gpr[i] != CALL_SENTINEL;
    if (!slot_left && !register_left)
        return;
    uint32_t after_call = original_return_address(addr, lr);
    uint32_t saved = sp == native_sp ? lr : after_call;
    if (slot_left && saved)
        slot[0] = (uint8_t)(saved >> 24), slot[1] = (uint8_t)(saved >> 16), slot[2] = (uint8_t)(saved >> 8), slot[3] = (uint8_t)saved;
    for (int i = 0; i < 32 && after_call; i++)
        if (cpu.gpr[i] == CALL_SENTINEL && gpr[i] != CALL_SENTINEL)
            cpu.gpr[i] = after_call;
}

// g_call for a native function whose original calls `addr` from more than one place: the
// search for the call's return address (above) starts at `site`, the address of the bl
// (or b) this call stands for.
void g_call_from(uint32_t addr, uint32_t site) {
    native_cursor = site;
    g_call(addr);
}

void g_set_cr_bit(int bit, bool on) {
    uint32_t mask = 0x80000000u >> (bit & 31);
    cpu.cr = on ? cpu.cr | mask : cpu.cr & ~mask;
}

void g_dead_end(uint32_t pc) {
    r3_log("native function %08X: the original loops for ever at %08X; the run ends here",
           native_running < R3_FN_COUNT ? r3_fn_addr[native_running] : 0, pc);
    r3_stop("the game has reached a dead end");
}

static void need_float_registers(void) {
    if (cpu.msr & MSR_FP)
        return;
    uint32_t pc = cpu.pc, lr = cpu.lr;
    cpu.srr0 = CALL_SENTINEL, cpu.srr1 = cpu.msr;
    if (!enter_os_exception(EXCEPTION_FP_UNAVAILABLE)) {  // before the OS is up there is nothing to swap
        cpu.msr |= MSR_FP;
        return;
    }
    diff_hardware = true;
    // The handler ends by loading the thread's context and returning to srr0: the marker.
    // Its time goes on the clock, with what the slice has run so far. A call from native
    // code that is open here took its time off its caller's slice until now and would
    // put the clock back to where it began when it returns, losing the handler's time
    // (and, in a stand-in, its own code's before the trap): from here on such a call's
    // time is on the clock too, as when its thread leaves (call_guest_inside).
    instructions += (uint64_t)(slice_length - cpu.downcount);
    cpu.downcount = slice_length = 0;
    detached++;
    uint32_t saved_ram_size = cpu.ram_size;
    if (written)
        cpu.ram_size = 0;
    enter_call();
    run_until(CALL_SENTINEL, false);
    leave_call();
    cpu.ram_size = saved_ram_size;
    cpu.pc = pc, cpu.lr = lr;
}

// Stands in for a native function in a reference run (--atomic-natives): runs the
// recompiled original, but as a native function runs, in one piece, with no interrupt
// taken until it returns. A run with native functions is compared with such a run
// (tools/native_run_diff.py): then the two take every interrupt at the same moment, and
// what differs is the functions' doing, not the timing.
// The original saves its link register in its caller's frame (sp + 4); run from here
// it saves call_guest's end marker, so the return address it would have saved, the one
// the plain game has there, is put back (as the differential test does for its own run).
void r3_atomic_original(void) {
    uint32_t sp = cpu.gpr[1], lr = cpu.lr;
    call_guest(native_entry, true);
    if (g_read32(sp + 4) == CALL_SENTINEL)
        g_write32(sp + 4, lr);
}
void g_charge(unsigned n) { cpu.downcount -= n; }
void g_call_original(uint32_t addr) { call_guest(addr, true); }

bool r3_init(const R3Options *opts) {
    options = *opts;
    if (!cpu_init(&cpu))
        return false;
    ram = cpu.ram, ram_size = cpu.ram_size;
    first_host.stack = hoststack_first();
    if (options.long_calls)
        span_longest = calloc(R3_FN_COUNT, sizeof *span_longest), span_over = calloc(R3_FN_COUNT, sizeof *span_over);
    if (fn_index(OS_SET_CURRENT_CONTEXT) < 0 || fn_index(OS_LOAD_CONTEXT) < 0) {
        fprintf(stderr, "the OS's context functions are not where this program expects them\n");
        return false;
    }
    // Any flag makes the recompiled code ask r3_fn_enter on entry (thread_switch_point).
    r3_fn_flags[fn_index(OS_SET_CURRENT_CONTEXT)] |= FN_HOOK;
    r3_fn_flags[fn_index(OS_LOAD_CONTEXT)] |= FN_HOOK;
    cpu.external_read = hardware_read;
    cpu.external_write = hardware_write;
    cpu.spr_read = spr_read;
    cpu.spr_write = spr_write;
    cpu.instruction_fallback = supervisor_instruction;
    r3_machine_init();
    if (!r3_audio_hw_init(options.log_sound))
        return false;
    // The boot ROM hands over with the FPU, address translation and recoverable-interrupt
    // bits set (as Dolphin's emulated boot does). Translation itself is not modelled: guest
    // addresses map to RAM directly.
    cpu.msr = 0x00002032u;

    if (options.symbols_path && !r3_symbols_load(options.symbols_path)) {
        fprintf(stderr, "cannot read symbols from %s\n", options.symbols_path);
        return false;
    }
    char path[1024];
    snprintf(path, sizeof path, "%s/sys/main.dol", options.disc_root);
    r3_disc_log_reads(options.log_disc);
    if (!r3_load_dol(path) || !r3_setup_boot_info(options.disc_root) || !r3_disc_init(options.disc_root)) {
        fprintf(stderr, "cannot load the game from %s (is the disc extracted? see docs/BINARY.md)\n",
                options.disc_root);
        return false;
    }
    if (options.trace_all)
        r3_trace_range(0, 0xFFFFFFFFu);
    return true;
}

int r3_run(void) {
    // Registers as Dolphin's emulated boot leaves them when it jumps to the game (read with
    // tools/oracle/dolphin.py at the entry point). The game sets r1, r2 and r13 itself; the
    // rest are the boot ROM's and apploader's leftovers, matched so that values the game
    // saves on its stack compare equal.
    static const uint32_t handoff[32] = {[1] = 0x81566550u, [2] = 0x81465CC0u, [3] = R3_ENTRY_POINT,
                                         [4] = 0x81200000u, [5] = 0x00100000u, [6] = 0x81300000u,
                                         [7] = 0x00008000u, [12] = 0x81300000u, [13] = 0x81465320u};
    memcpy(cpu.gpr, handoff, sizeof handoff);
    cpu.cr = 0x20000000u;
    cpu.pc = R3_ENTRY_POINT;
    cpu.lr = 0;
    r3_log("start at %08X", cpu.pc);
    run_until(0xFFFFFFFFu, false);
    r3_log("stopped: %s (pc=%08X lr=%08X)", stop_reason ? stop_reason : "?", cpu.pc, cpu.lr);
    if (options.log_threads)
        r3_log("inside calls made by native functions the machine was asked what is due %llu times, and %llu interrupts were taken",
               (unsigned long long)steps_inside, (unsigned long long)interrupts_inside);
    for (int i = 0; span_longest && i < R3_FN_COUNT; i++)
        if (span_over[i]) {
            const char *name = g_name(r3_fn_addr[i]);
            printf("long %08X %s: %u calls over %llu instructions with no interrupt taken, the longest %llu\n", r3_fn_addr[i],
                   name ? name : "", span_over[i], (unsigned long long)options.long_calls, (unsigned long long)span_longest[i]);
        }
    r3_log("%u frames, %llu bytes read from the disc, %llu sound frames", r3_frames(),
           (unsigned long long)r3_disc_bytes_read(), (unsigned long long)r3_audio_hw_command_lists());
    if (hardware_accesses && !options.log_hardware)
        r3_log("%llu hardware register accesses went nowhere; list them with --log-hardware",
               (unsigned long long)hardware_accesses);
    return failed ? 1 : 0;
}
