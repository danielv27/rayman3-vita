// The signals around the CPU that the game's own operating-system code waits for.
//
// The game's OS (threads, alarms, interrupt dispatch) is software and runs recompiled.
// What it lacks is anything raising interrupts. This file raises them, at fixed points
// of guest time so that runs are repeatable:
//   - the interrupt controller's two registers (cause and mask),
//   - the video retrace, 59.94 times a guest second,
//   - "drawing finished" and "draw sync token reached", when the game asks for them,
//   - the write-gather pipe that carries graphics commands into memory,
//   - the disc drive's "command complete" (disc.c),
//   - the sound hardware's DMA and mailbox interrupts (audio_hw.c),
//   - the controller ports' transfer and polling interrupts (pad_hw.c).
// It is not a model of the video or graphics hardware: nothing is displayed or drawn
// here. The devices themselves are replaced natively, above the SDK (CLAUDE.md rule 6).
#include <string.h>

#include "guest/guest.h"
#include "platform/gfx/gfx.h"
#include "runtime.h"

// Processor-interface cause bits (register 0xCC003000).
enum { PI_PE_TOKEN = 1u << 9, PI_PE_FINISH = 1u << 10, PI_VI = 1u << 8 };
#define PI_RESET_NOT_PRESSED (1u << 16)

// 486 MHz CPU clock / 59.94 Hz, with guest time counted in instructions (guest.c).
#define RETRACE_PERIOD 8108108u
// Guest time between a draw-done or draw-sync request and its interrupt. The real delay
// depends on how much drawing is queued; any small value works.
#define DRAW_DELAY 20000u

static uint32_t pi_cause, pi_mask;
static uint16_t vi_display_interrupt[4];  // upper halves of 0xCC002030..3C; bit 15 = raised
static uint16_t pe_token;
static unsigned frames, frame_limit, trace_frame, gx_frame;
static bool trace_strings_only;
// Analysis aid (--gx-frame): every byte the game sends down the write-gather pipe during
// one frame goes to a file, for tools/gx_decode.py.
static const char *gx_prefix;
static FILE *gx_capture;
static bool recording_display_list;  // between GXBeginDisplayList and GXEndDisplayList
static int gx_state;  // 0 before the wanted frame, 1 waiting for the game's next frame, 2 in it
static long gx_frame_offset;

static void display_list_begins(void) { recording_display_list = true; }
static void display_list_ends(void) { recording_display_list = false; }

// Anything that reads the command stream must know when the game is recording a display
// list instead of sending commands.
void r3_watch_display_lists(void) {
    if (!g_sym("GXBeginDisplayList") || !g_hook_at(g_sym("GXBeginDisplayList"), display_list_begins) ||
        !g_hook_at(g_sym("GXEndDisplayList"), display_list_ends))
        r3_log("warning: the display-list functions were not found");
}

// Runs at each entry of the game's frame function (GAM_Frame).
static void game_frame_starts(void) {
    char path[1024];
    if (gx_state == 1) {
        gx_frame_offset = ftell(gx_capture);
        gx_state = 2;
    } else if (gx_state == 2) {
        // The commands are recorded from power-on, because graphics state set long ago
        // still applies; the mark says where the wanted frame starts.
        long end = ftell(gx_capture);
        fclose(gx_capture);
        gx_capture = NULL;
        gx_state = 0;
        snprintf(path, sizeof path, "%s.mark", gx_prefix);
        FILE *mark = fopen(path, "w");
        if (mark) {
            fprintf(mark, "%ld %ld\n", gx_frame_offset, end);
            fclose(mark);
        }
        snprintf(path, sizeof path, "%s.r3st", gx_prefix);
        r3_dump_now(path);  // RAM, for the display lists and vertex arrays the commands point at
        r3_stop("graphics commands captured");
    }
}

// --- Timed events ----------------------------------------------------------------

typedef struct {
    uint64_t when, order;
    void (*fn)(uint32_t);
    uint32_t arg;
} Event;

static Event events[32];
static unsigned event_count;
static uint64_t event_order;

void r3_schedule(uint64_t delay, void (*fn)(uint32_t), uint32_t arg) {
    if (event_count == sizeof events / sizeof events[0]) {
        r3_log("FATAL: too many scheduled events");
        r3_stop("fatal error");
        return;
    }
    events[event_count++] = (Event){r3_instructions() + delay, event_order++, fn, arg};
}

uint64_t r3_machine_advance(uint64_t now) {
    for (;;) {
        int due = -1;
        uint64_t next = UINT64_MAX;
        for (unsigned i = 0; i < event_count; i++) {
            Event *e = &events[i];
            if (e->when <= now && (due < 0 || e->when < events[due].when ||
                                   (e->when == events[due].when && e->order < events[due].order)))
                due = (int)i;
            if (e->when > now && e->when < next)
                next = e->when;
        }
        if (due < 0)
            return next;
        Event e = events[due];
        events[due] = events[--event_count];
        e.fn(e.arg);
    }
}

// --- Interrupt lines -------------------------------------------------------------

bool r3_interrupt_pending(void) { return (pi_cause & pi_mask) != 0; }

void r3_interrupt_line(uint32_t cause, bool raised) {
    pi_cause = raised ? pi_cause | cause : pi_cause & ~cause;
}

static void retrace(uint32_t unused) {
    (void)unused;
    r3_schedule(RETRACE_PERIOD, retrace, 0);
    // Display interrupt 0 fires once per field when the VI library has enabled it (bit 12).
    if (!(vi_display_interrupt[0] & 0x1000))
        return;
    vi_display_interrupt[0] |= 0x8000;
    pi_cause |= PI_VI;
    frames++;
    if (frames <= 3 || frames % 600 == 0)
        r3_log("retrace %u", frames);
    if (gx_frame && frames == gx_frame)
        gx_state = 1;  // the capture starts at the game's next frame, not at this retrace
    if (trace_frame && (frames == trace_frame || frames == trace_frame + 1))
        r3_trace_frame(frames == trace_frame, trace_strings_only);
    if (frame_limit && frames > frame_limit)
        r3_stop("frame limit reached");
    r3_gfx_retrace();
}

static void draw_done(uint32_t unused) {
    (void)unused;
    pi_cause |= PI_PE_FINISH;
}

static void draw_sync(uint32_t token) {
    pe_token = (uint16_t)token;
    pi_cause |= PI_PE_TOKEN;
}

void r3_signal_draw_done(void) { r3_schedule(DRAW_DELAY, draw_done, 0); }
void r3_signal_draw_sync(uint16_t token) { r3_schedule(DRAW_DELAY, draw_sync, token); }

unsigned r3_frames(void) { return frames; }
void r3_set_frame_limit(unsigned limit) { frame_limit = limit; }
void r3_set_gx_frame(unsigned frame, const char *prefix) {
    char path[1024];
    gx_frame = frame, gx_prefix = prefix;
    snprintf(path, sizeof path, "%s.fifo", prefix);
    gx_capture = fopen(path, "wb");
    r3_watch_display_lists();
    if (!g_sym("GAM_Frame") || !g_hook_at(g_sym("GAM_Frame"), game_frame_starts))
        r3_log("warning: --gx-frame could not hook the game's frame function");
}
void r3_set_trace_frame(unsigned frame, bool strings_only) { trace_frame = frame, trace_strings_only = strings_only; }

void r3_machine_init(void) {
    pi_cause = pi_mask = 0;
    memset(vi_display_interrupt, 0, sizeof vi_display_interrupt);
    event_count = 0;
    r3_schedule(RETRACE_PERIOD, retrace, 0);
}

// --- Write-gather pipe ------------------------------------------------------------
// Graphics commands are written one value at a time to 0xCC008000. The CPU gathers them
// and stores them, 32 bytes at a time, in a memory buffer that three registers describe
// (base, end, write pointer; the pointer wraps from end to base). The game points those
// registers at its command FIFO, and at a display-list buffer while it records one; it
// reads the write pointer back to learn how long a display list came out. Nothing reads
// the commands here: this only puts the bytes where the game expects them.

static uint32_t fifo_base, fifo_end, fifo_write;
static uint8_t gather[64];
static unsigned gathered;

static void gather_write(unsigned size, uint64_t value) {
    for (unsigned i = 0; i < size; i++)
        gather[gathered++] = (uint8_t)(value >> (8 * (size - 1 - i)));
    // Not while the game records a display list: then the pipe points at the list's buffer,
    // and the bytes are not commands being sent to the graphics processor.
    if (!recording_display_list) {
        if (gx_capture)
            fwrite(gather + gathered - size, 1, size, gx_capture);
        r3_gfx_write(gather + gathered - size, size);
    }
    while (gathered >= 32) {
        uint8_t *dest = g_ptr(0x80000000u | (fifo_write & 0x03FFFFE0u), 32);
        if (dest)
            memcpy(dest, gather, 32);
        gathered -= 32;
        memmove(gather, gather + 32, gathered);
        fifo_write = fifo_write == fifo_end ? fifo_base : fifo_write + 32;
    }
}

void r3_set_fifo(uint32_t base, uint32_t end, uint32_t write) {
    fifo_base = base & 0x03FFFFE0u, fifo_end = end & 0x03FFFFE0u, fifo_write = write & 0x03FFFFE0u;
    gathered = 0;
}

// --- Hardware registers ----------------------------------------------------------
// Registers not listed here are not modelled: reads give 0, writes go nowhere, and
// guest.c counts them (--log-hardware lists them).

bool r3_hw_read(uint32_t ea, unsigned size, uint64_t *value) {
    if (ea == 0xCC003000u && size == 4)
        *value = pi_cause | PI_RESET_NOT_PRESSED;
    else if (ea == 0xCC003004u && size == 4)
        *value = pi_mask;
    else if (ea == 0xCC00300Cu && size == 4)
        *value = fifo_base;
    else if (ea == 0xCC003010u && size == 4)
        *value = fifo_end;
    else if (ea == 0xCC003014u && size == 4)
        *value = fifo_write;
    else if (ea >= 0xCC002030u && ea <= 0xCC00203Cu && !(ea & 3) && size == 2)
        *value = vi_display_interrupt[(ea - 0xCC002030u) / 4];
    else if (ea == 0xCC00100Eu && size == 2)
        *value = pe_token;
    else
        return r3_audio_hw_read(ea, size, value) || r3_pad_hw_read(ea, size, value) || r3_disc_hw_read(ea, size, value);
    return true;
}

bool r3_hw_write(uint32_t ea, unsigned size, uint64_t value) {
    if (ea >= 0xCC008000u && ea < 0xCC008020u && size <= 8) {
        gather_write(size, value);
    } else if (ea == 0xCC003004u && size == 4) {
        pi_mask = (uint32_t)value;
    } else if (ea == 0xCC00300Cu && size == 4) {
        fifo_base = (uint32_t)value & 0x03FFFFE0u;
    } else if (ea == 0xCC003010u && size == 4) {
        fifo_end = (uint32_t)value & 0x03FFFFE0u;
    } else if (ea == 0xCC003014u && size == 4) {
        fifo_write = (uint32_t)value & 0x03FFFFE0u;
        gathered = 0;
    } else if (ea >= 0xCC002030u && ea <= 0xCC00203Cu && !(ea & 3) && size == 2) {
        // Writing the register back with bit 15 clear acknowledges the interrupt.
        vi_display_interrupt[(ea - 0xCC002030u) / 4] = (uint16_t)value;
        bool raised = false;
        for (int i = 0; i < 4; i++)
            raised |= (vi_display_interrupt[i] & 0x8000) != 0;
        if (!raised)
            pi_cause &= ~PI_VI;
    } else if (ea == 0xCC00100Au && size == 2) {
        if (value & 0x4)  // acknowledge token
            pi_cause &= ~PI_PE_TOKEN;
        if (value & 0x8)  // acknowledge finish
            pi_cause &= ~PI_PE_FINISH;
    } else {
        return r3_audio_hw_write(ea, size, value) || r3_pad_hw_write(ea, size, value) ||
               r3_disc_hw_write(ea, size, value);
    }
    return true;
}
