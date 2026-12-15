// The controller ports, with one standard controller in port 1.
//
// The SDK's controller code (SI and PAD libraries) is software and runs recompiled. It
// talks to controllers through the serial-interface registers: single transfers (identify,
// read the stick origin) and automatic polling a few times per frame, each ending in an
// interrupt. This file answers as a standard controller would, with the buttons and sticks
// taken from an input script. Ports 2-4 are empty.
// Scaffolding for the Mac reference build only; the native game reads input through its
// own input layer.
#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#include "guest/guest.h"
#include "runtime.h"

#define PI_SI (1u << 3)

// --- Input script ----------------------------------------------------------------
// One line per change: the frame it starts at, then everything held from then on.
//   600 START
//   605
//   900 A stick 0 127
// Buttons: A B X Y Z L R START UP DOWN LEFT RIGHT. "stick X Y" and "cstick X Y" take
// -128..127, "ltrigger N" and "rtrigger N" 0..255. '#' starts a comment.

typedef struct {
    unsigned frame;
    uint16_t buttons;
    int8_t stick_x, stick_y, cstick_x, cstick_y;
    uint8_t ltrigger, rtrigger;
} PadState;

static PadState *script;
static unsigned script_count;

static const struct {
    const char *name;
    uint16_t bit;
} button_names[] = {{"LEFT", 0x0001}, {"RIGHT", 0x0002}, {"DOWN", 0x0004}, {"UP", 0x0008}, {"Z", 0x0010},
                    {"R", 0x0020},    {"L", 0x0040},     {"A", 0x0100},    {"B", 0x0200},  {"X", 0x0400},
                    {"Y", 0x0800},    {"START", 0x1000}};

bool r3_input_load(const char *path) {
    FILE *f = fopen(path, "r");
    if (!f)
        return false;
    char line[256];
    bool ok = true;
    for (unsigned number = 1; fgets(line, sizeof line, f); number++) {
        char *comment = strchr(line, '#');
        if (comment)
            *comment = 0;
        char *token = strtok(line, " \t\r\n");
        if (!token)
            continue;
        PadState state = {.frame = (unsigned)strtoul(token, NULL, 10)};
        while (ok && (token = strtok(NULL, " \t\r\n"))) {
            bool found = false;
            for (unsigned i = 0; i < sizeof button_names / sizeof button_names[0]; i++)
                if (!strcmp(token, button_names[i].name))
                    state.buttons |= button_names[i].bit, found = true;
            if (found)
                continue;
            bool stick = !strcmp(token, "stick"), cstick = !strcmp(token, "cstick");
            const char *a = strtok(NULL, " \t\r\n"), *b = (stick || cstick) ? strtok(NULL, " \t\r\n") : "";
            if (!a || !b) {
                ok = false;
            } else if (stick) {
                state.stick_x = (int8_t)atoi(a), state.stick_y = (int8_t)atoi(b);
            } else if (cstick) {
                state.cstick_x = (int8_t)atoi(a), state.cstick_y = (int8_t)atoi(b);
            } else if (!strcmp(token, "ltrigger")) {
                state.ltrigger = (uint8_t)atoi(a);
            } else if (!strcmp(token, "rtrigger")) {
                state.rtrigger = (uint8_t)atoi(a);
            } else {
                ok = false;
            }
        }
        if (!ok || (script_count && state.frame < script[script_count - 1].frame)) {
            fprintf(stderr, "%s:%u: bad input line (unknown word, or frames out of order)\n", path, number);
            ok = false;
            break;
        }
        script = realloc(script, (script_count + 1) * sizeof *script);
        script[script_count++] = state;
    }
    fclose(f);
    return ok;
}

// Live input (a window with keyboard or controller) takes the place of the script. What
// is pressed can be recorded as a script, to replay here or in Dolphin
// (tools/oracle/session.py).
static bool live;
static PadState live_state;
static FILE *record;

void r3_input_live(uint16_t buttons, int stick_x, int stick_y, int cstick_x, int cstick_y, unsigned ltrigger, unsigned rtrigger) {
    PadState now = {.buttons = buttons, .stick_x = (int8_t)stick_x, .stick_y = (int8_t)stick_y, .cstick_x = (int8_t)cstick_x,
                    .cstick_y = (int8_t)cstick_y, .ltrigger = (uint8_t)ltrigger, .rtrigger = (uint8_t)rtrigger};
    bool changed = !live || memcmp(&now, &live_state, sizeof now);
    live = true;
    live_state = now;
    if (!record || !changed)
        return;
    fprintf(record, "%u", r3_frames());
    for (unsigned i = 0; i < sizeof button_names / sizeof button_names[0]; i++)
        if (buttons & button_names[i].bit)
            fprintf(record, " %s", button_names[i].name);
    if (stick_x || stick_y)
        fprintf(record, " stick %d %d", stick_x, stick_y);
    if (cstick_x || cstick_y)
        fprintf(record, " cstick %d %d", cstick_x, cstick_y);
    if (ltrigger)
        fprintf(record, " ltrigger %u", ltrigger);
    if (rtrigger)
        fprintf(record, " rtrigger %u", rtrigger);
    fputc('\n', record);
    fflush(record);
}

bool r3_input_record(const char *path) {
    record = fopen(path, "w");
    if (record)
        fprintf(record, "# Recorded play (build/rayman3 --record). Format: src/runtime/pad_hw.c\n");
    return record != NULL;
}

static PadState current_state(void) {
    if (live)
        return live_state;
    PadState state = {0};
    unsigned frame = r3_frames();
    for (unsigned i = 0; i < script_count && script[i].frame <= frame; i++)
        state = script[i];
    return state;
}

// The 8 bytes a standard controller reports (the SDK selects format 3): buttons, both
// sticks as 0..255 around 128, both triggers. Bit 7 of the second byte is always set.
static void report(uint32_t *high, uint32_t *low) {
    PadState s = current_state();
    *high = (uint32_t)(s.buttons | 0x0080) << 16 | (uint32_t)(uint8_t)(s.stick_x + 128) << 8 | (uint8_t)(s.stick_y + 128);
    *low = (uint32_t)(uint8_t)(s.cstick_x + 128) << 24 | (uint32_t)(uint8_t)(s.cstick_y + 128) << 16 |
           (uint32_t)s.ltrigger << 8 | s.rtrigger;
}

// --- Serial interface registers (0xCC006400) -------------------------------------

enum {
    CSR_TCINT = 1u << 31, CSR_TCINTMSK = 1u << 30, CSR_COMERR = 1u << 29, CSR_RDSTINT = 1u << 28,
    CSR_RDSTINTMSK = 1u << 27, CSR_TSTART = 1u,
};
// Status register: six bits per port, port 1 highest. RDST = new polled data to read,
// NOREP = no controller answered.
#define SR_RDST(port) (0x20000000u >> (8 * (port)))
#define SR_NOREP(port) (0x08000000u >> (8 * (port)))
#define SR_ERRORS 0x0F0F0F0Fu

#define TRANSFER_DELAY 30000u
#define RETRACE_PERIOD 8108108u

static uint32_t out_buffer[4], in_high[4], in_low[4];
static uint32_t poll, csr, status, exi_clock;
static uint8_t io[128];
static bool polling;

static void update_line(void) {
    csr = (status & (SR_RDST(0) | SR_RDST(1) | SR_RDST(2) | SR_RDST(3))) ? csr | CSR_RDSTINT : csr & ~CSR_RDSTINT;
    bool raised = ((csr & CSR_TCINT) && (csr & CSR_TCINTMSK)) || ((csr & CSR_RDSTINT) && (csr & CSR_RDSTINTMSK));
    r3_interrupt_line(PI_SI, raised);
}

// A single transfer: the command is in the I/O buffer, the answer replaces it.
static void transfer_done(uint32_t unused) {
    (void)unused;
    unsigned port = (csr >> 1) & 3;
    uint8_t command = io[0];
    csr &= ~(CSR_TSTART | CSR_COMERR);
    if (port != 0) {
        status |= SR_NOREP(port);
        csr |= CSR_COMERR;
    } else if (command == 0x00 || command == 0xFF) {  // identify: standard controller
        io[0] = 0x09, io[1] = 0x00, io[2] = 0x00;
    } else if (command == 0x41 || command == 0x42) {  // origin / recalibrate: all centred
        static const uint8_t origin[10] = {0x00, 0x80, 0x80, 0x80, 0x80, 0x80, 0x00, 0x00, 0x00, 0x00};
        memcpy(io, origin, sizeof origin);
    } else if (command == 0x40) {  // read once
        uint32_t high, low;
        report(&high, &low);
        for (int i = 0; i < 4; i++)
            io[i] = (uint8_t)(high >> (24 - 8 * i)), io[4 + i] = (uint8_t)(low >> (24 - 8 * i));
    } else {
        r3_log("controller: unknown command %02X", command);
    }
    csr |= CSR_TCINT;
    update_line();
}

// Automatic polling: the poll register asks for Y polls per frame of the enabled ports.
static void poll_ports(uint32_t unused) {
    (void)unused;
    unsigned per_frame = (poll >> 8) & 0xFF;
    if (!per_frame || !(poll & 0xF0)) {
        polling = false;
        return;
    }
    if (poll & 0x80) {  // port 1 enabled
        report(&in_high[0], &in_low[0]);
        status |= SR_RDST(0);
    }
    for (unsigned port = 1; port < 4; port++)
        if (poll & (0x80u >> port))
            status |= SR_NOREP(port);
    update_line();
    r3_schedule(RETRACE_PERIOD / per_frame, poll_ports, 0);
}

bool r3_pad_hw_read(uint32_t ea, unsigned size, uint64_t *value) {
    if (ea < 0xCC006400u || ea >= 0xCC006500u)
        return false;
    uint32_t offset = ea - 0xCC006400u;
    if (offset >= 0x80) {  // I/O buffer, any access size
        uint64_t v = 0;
        for (unsigned i = 0; i < size && offset - 0x80 + i < sizeof io; i++)
            v = v << 8 | io[offset - 0x80 + i];
        *value = v;
        return true;
    }
    if (size != 4 || (offset & 3))
        return false;
    if (offset < 0x30) {
        unsigned port = offset / 12, which = offset % 12 / 4;
        *value = which == 0 ? out_buffer[port] : which == 1 ? in_high[port] : in_low[port];
        if (which != 0) {  // reading the polled data marks it read
            status &= ~SR_RDST(port);
            update_line();
        }
    } else if (offset == 0x30) {
        *value = poll;
    } else if (offset == 0x34) {
        *value = csr;
    } else if (offset == 0x38) {
        *value = status;
    } else if (offset == 0x3C) {
        *value = exi_clock;
    } else {
        return false;
    }
    return true;
}

bool r3_pad_hw_write(uint32_t ea, unsigned size, uint64_t value) {
    if (ea < 0xCC006400u || ea >= 0xCC006500u)
        return false;
    uint32_t offset = ea - 0xCC006400u, v = (uint32_t)value;
    if (offset >= 0x80) {
        for (unsigned i = 0; i < size && offset - 0x80 + i < sizeof io; i++)
            io[offset - 0x80 + i] = (uint8_t)(value >> (8 * (size - 1 - i)));
        return true;
    }
    if (size != 4 || (offset & 3))
        return false;
    if (offset < 0x30) {
        if (offset % 12 == 0)
            out_buffer[offset / 12] = v;
    } else if (offset == 0x30) {
        poll = v;
        if (!polling && (poll & 0xF0) && ((poll >> 8) & 0xFF)) {
            polling = true;
            r3_schedule(RETRACE_PERIOD / ((poll >> 8) & 0xFF), poll_ports, 0);
        }
    } else if (offset == 0x34) {
        // TCINT is cleared by writing 1; RDSTINT follows the status register.
        uint32_t keep = csr & (CSR_TCINT | CSR_RDSTINT | CSR_COMERR);
        if (v & CSR_TCINT)
            keep &= ~(CSR_TCINT | CSR_COMERR);
        csr = keep | (v & ~(CSR_TCINT | CSR_RDSTINT | CSR_COMERR));
        if (v & CSR_TSTART)
            r3_schedule(TRANSFER_DELAY, transfer_done, 0);
        update_line();
    } else if (offset == 0x38) {
        status &= ~(v & SR_ERRORS);  // error bits are cleared by writing 1; bit 31 sends the out buffers
    } else if (offset == 0x3C) {
        exi_clock = v;
    } else {
        return false;
    }
    return true;
}
