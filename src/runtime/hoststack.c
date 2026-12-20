// Implements hoststack.h with the C library's context functions (getcontext,
// makecontext, swapcontext). macOS marks them deprecated but still has them, and they
// work on arm64 and x86-64; glibc has them everywhere. A switch costs a system call (the
// signal mask is saved with the context): fine for a few switches a frame. The Vita has
// no such functions and does not need them: it runs no recompiled code (decision 0002).
#if defined(__APPLE__)
#define _XOPEN_SOURCE 700
#define _DARWIN_C_SOURCE 1
#else
#define _GNU_SOURCE 1
#endif
#include "hoststack.h"

#include <stdlib.h>
#include <sys/mman.h>
#include <ucontext.h>
#include <unistd.h>

#if defined(__clang__)
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
#endif

// The recompiled code's frames are small (a chunk function takes 128 bytes) and it does
// not recurse on the host; what goes deep is native function over nested run loop over
// native function, a few hundred bytes a level.
#define STACK_BYTES (1u << 20)

struct HostStack {
    ucontext_t context;
    void (*entry)(void);
};

static HostStack first;
static HostStack *starting;

HostStack *hoststack_first(void) { return &first; }

static void start(void) {
    starting->entry();
    abort();  // an entry function must not return: there is nothing to return to
}

HostStack *hoststack_new(void (*entry)(void)) {
    HostStack *stack = calloc(1, sizeof *stack);
    long page = sysconf(_SC_PAGESIZE);
    size_t guard = page > 0 ? (size_t)page : 16384;
    // A page that cannot be touched below the stack: running off its end stops the
    // program instead of overwriting whatever lies there.
    void *memory = stack ? mmap(NULL, STACK_BYTES + guard, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0)
                         : MAP_FAILED;
    if (memory == MAP_FAILED || getcontext(&stack->context) != 0) {
        free(stack);
        return NULL;
    }
    mprotect(memory, guard, PROT_NONE);
    stack->entry = entry;
    stack->context.uc_stack.ss_sp = (char *)memory + guard;
    stack->context.uc_stack.ss_size = STACK_BYTES;
    stack->context.uc_link = NULL;
    makecontext(&stack->context, start, 0);
    return stack;
}

void hoststack_switch(HostStack *from, HostStack *to) {
    if (to->entry)
        starting = to;  // read by `start` if this is the stack's first run
    swapcontext(&from->context, &to->context);
}
