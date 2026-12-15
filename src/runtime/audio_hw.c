// The sound hardware, as far as the SDK's sound libraries wait on it.
//
// The SDK's sound code (AI, AR, ARQ, AX, MIX and the DSP task manager) is software and runs
// recompiled. It hangs without three things from the hardware, which this file gives it:
//   - audio RAM: 16 MB that the game copies sound data into and out of by DMA;
//   - the sound processor's mailbox: the handshake that loads the SDK's mixer program
//     and the "frame done" answer to each command list;
//   - the audio output DMA: the interrupt that asks for the next 5 ms of sound.
// No sound is produced. The mixer program itself is not run, so voices are not mixed
// here; native sound replaces the game's sound engine above all of this (M1 part C).
// Scaffolding for the Mac reference build only.
#include <stdlib.h>
#include <string.h>

#include "guest/guest.h"
#include "runtime.h"

#define PI_DSP (1u << 6)
#define ARAM_SIZE 0x01000000u

// Control/status register 0xCC00500A.
enum {
    CSR_RESET = 0x001, CSR_HALT = 0x004,
    CSR_AID = 0x008, CSR_AID_MASK = 0x010,     // audio output DMA block finished
    CSR_ARAM = 0x020, CSR_ARAM_MASK = 0x040,   // audio RAM DMA finished
    CSR_DSP = 0x080, CSR_DSP_MASK = 0x100,     // mail from the sound processor
    CSR_INTERRUPTS = CSR_AID | CSR_ARAM | CSR_DSP,
    CSR_STORED = CSR_HALT | CSR_AID_MASK | CSR_ARAM_MASK | CSR_DSP_MASK | 0x800,
};

static uint8_t *aram;
static uint16_t csr;
static uint16_t reg[0x40];  // 16-bit registers 0xCC005000..7E, by (address & 0x7E) / 2
static bool log_sound;

static void update_line(void) {
    bool raised = ((csr & CSR_AID) && (csr & CSR_AID_MASK)) || ((csr & CSR_ARAM) && (csr & CSR_ARAM_MASK)) ||
                  ((csr & CSR_DSP) && (csr & CSR_DSP_MASK));
    r3_interrupt_line(PI_DSP, raised);
}

static void raise(uint32_t bit) {
    csr |= (uint16_t)bit;
    update_line();
}

// --- Mail from the sound processor -----------------------------------------------

typedef struct {
    uint32_t value;
    bool interrupt;
} Mail;

static Mail outbox[16];
static unsigned outbox_count;

static void send_mail(uint32_t value, bool interrupt) {
    if (outbox_count == sizeof outbox / sizeof outbox[0]) {
        r3_log("sound: mailbox overflow, dropping %08X", value);
        return;
    }
    outbox[outbox_count++] = (Mail){value, interrupt};
    if (interrupt)
        raise(CSR_DSP);
}

static void send_mail_event(uint32_t value) { send_mail(value, true); }

// --- Mail to the sound processor -------------------------------------------------
// After reset the processor's ROM waits for a program: five (command, value) pairs,
// the last of which starts it. The SDK's mixer program then reports "initialised", and
// answers every command list with "frame done". (Mail values as in the SDK's DSP task
// manager, __DSPHandler.)

enum { MAIL_ROM_READY = 0x8071FEEDu, MAIL_INIT = 0xDCD10000u, MAIL_YIELD = 0xDCD10002u };
// Guest time the mixer program takes over a command list. Any small value works.
#define FRAME_DELAY 100000u

static bool program_running, expect_value, expect_list;
static uint32_t last_command;
static uint64_t command_lists;

static void receive_mail(uint32_t mail) {
    if (!program_running) {
        if (expect_value) {
            expect_value = false;
            if (last_command == 0x80F3D001u) {  // start address: the program boots
                program_running = true;
                r3_schedule(FRAME_DELAY, send_mail_event, MAIL_INIT);
            }
        } else {
            last_command = mail;
            expect_value = true;
        }
    } else if (expect_list) {  // address of a command list
        expect_list = false;
        command_lists++;
        r3_schedule(FRAME_DELAY, send_mail_event, MAIL_YIELD);
    } else if ((mail & 0xFFFF0000u) == 0xBABE0000u) {
        expect_list = true;
    } else if (mail == 0xCDD10003u) {
        // "continue": the SDK's answer to "frame done"; nothing to do
    } else if (log_sound) {
        r3_log("sound: unhandled mail to the sound processor: %08X", mail);
    }
}

// --- DMA -------------------------------------------------------------------------

static uint32_t pair(unsigned index) { return (uint32_t)reg[index] << 16 | reg[index + 1]; }

static void aram_done(uint32_t unused) {
    (void)unused;
    raise(CSR_ARAM);
}

// Audio RAM DMA: main memory address, audio RAM address, byte count with the direction
// in the top bit. It starts when the low half of the count is written.
static void aram_dma(void) {
    uint32_t main_addr = pair(0x10) & 0x03FFFFE0u, aram_addr = pair(0x12) & 0x03FFFFE0u;
    uint32_t count = pair(0x14) & 0x03FFFFE0u;
    bool to_main = (reg[0x14] & 0x8000) != 0;
    uint8_t *host = g_ptr(0x80000000u | main_addr, count);
    if (!host) {
        r3_log("sound: audio RAM transfer outside main memory (%08X +%X)", main_addr, count);
    } else {
        // Past its 16 MB the audio RAM reads as zero and ignores writes.
        uint32_t inside = aram_addr >= ARAM_SIZE ? 0 : (count < ARAM_SIZE - aram_addr ? count : ARAM_SIZE - aram_addr);
        if (to_main) {
            memset(host, 0, count);
            memcpy(host, aram + aram_addr, inside);
        } else {
            memcpy(aram + aram_addr, host, inside);
        }
    }
    if (log_sound)
        r3_log("sound: audio RAM %s main %08X, audio %08X, %X bytes", to_main ? "->" : "<-", 0x80000000u | main_addr,
               aram_addr, count);
    uint32_t main_end = main_addr + count, aram_end = aram_addr + count;
    reg[0x10] = (uint16_t)(main_end >> 16), reg[0x11] = (uint16_t)main_end;
    reg[0x12] = (uint16_t)(aram_end >> 16), reg[0x13] = (uint16_t)aram_end;
    reg[0x14] &= 0x8000, reg[0x15] = 0;
    r3_schedule(20000 + count / 4, aram_done, 0);
}

// Audio output DMA: while enabled (bit 15 of the length register), the hardware plays one
// block after another and raises an interrupt at the end of each, where the SDK supplies
// the next. A block is `length` units of 32 bytes, 4 bytes a sample pair, at 32 kHz.
static bool output_running;

static void output_block_done(uint32_t unused) {
    (void)unused;
    if (!(reg[0x1B] & 0x8000)) {
        output_running = false;
        return;
    }
    raise(CSR_AID);
    uint64_t bytes = (uint64_t)(reg[0x1B] & 0x7FFF) * 32;
    r3_schedule(bytes * 486000000u / (4 * 32000u), output_block_done, 0);
}

// --- Registers 0xCC005000..7E ----------------------------------------------------

bool r3_audio_hw_read(uint32_t ea, unsigned size, uint64_t *value) {
    if (ea < 0xCC005000u || ea >= 0xCC005080u || (ea & 1) || size != 2)
        return false;
    unsigned index = (ea & 0x7E) / 2;
    switch (ea & 0x7E) {
    case 0x00:  // mail to the processor, high half: bit 15 = not read yet. Always read.
    case 0x02:
        *value = 0;
        break;
    case 0x04:  // mail from the processor, high half: bit 15 = mail waiting
        *value = outbox_count ? (outbox[0].value >> 16) | 0x8000 : 0;
        break;
    case 0x06:  // low half; reading it takes the mail
        *value = 0;
        if (outbox_count) {
            *value = outbox[0].value & 0xFFFF;
            memmove(outbox, outbox + 1, --outbox_count * sizeof outbox[0]);
        }
        break;
    case 0x0A:
        *value = csr;
        break;
    case 0x3A:  // bytes left in the output block, in 32-byte units
        *value = 0;
        break;
    default:
        *value = reg[index];
    }
    return true;
}

bool r3_audio_hw_write(uint32_t ea, unsigned size, uint64_t value) {
    if (ea < 0xCC005000u || ea >= 0xCC005080u || (ea & 1) || size != 2)
        return false;
    unsigned index = (ea & 0x7E) / 2;
    uint16_t v = (uint16_t)value;
    reg[index] = v;
    switch (ea & 0x7E) {
    case 0x02:  // low half of a mail to the processor completes it
        receive_mail((uint32_t)reg[0] << 16 | v);
        break;
    case 0x0A:
        // Interrupt bits are cleared by writing 1; reset finishes at once.
        csr = (uint16_t)((csr & CSR_INTERRUPTS & ~v) | (v & CSR_STORED));
        if (v & CSR_RESET) {
            program_running = expect_value = expect_list = false;
            outbox_count = 0;
            send_mail(MAIL_ROM_READY, false);
        }
        update_line();
        break;
    case 0x2A:
        aram_dma();
        break;
    case 0x36:
        if ((v & 0x8000) && !output_running) {
            output_running = true;
            uint64_t bytes = (uint64_t)(v & 0x7FFF) * 32;
            r3_schedule(bytes * 486000000u / (4 * 32000u), output_block_done, 0);
        }
        break;
    }
    return true;
}

bool r3_audio_hw_init(bool log) {
    log_sound = log;
    aram = calloc(1, ARAM_SIZE);
    csr = 0;
    memset(reg, 0, sizeof reg);
    reg[0x16 / 2] = 1;     // audio RAM mode: controller initialised
    reg[0x1A / 2] = 156;   // audio RAM refresh rate
    outbox_count = 0;
    program_running = expect_value = expect_list = output_running = false;
    send_mail(MAIL_ROM_READY, false);
    return aram != NULL;
}

uint64_t r3_audio_hw_command_lists(void) { return command_lists; }
