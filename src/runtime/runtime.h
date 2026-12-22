// Runtime internals shared by main.c and the SDK layer. Game-facing code uses
// guest/guest.h instead.
#ifndef R3_RUNTIME_H
#define R3_RUNTIME_H

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

typedef struct {
    const char *disc_root;    // extracted disc: sys/main.dol, sys/boot.bin, files/
    const char *symbols_path; // config/GRHE41.sym
    uint64_t max_instructions; // stop after this many guest instructions (0 = no limit)
    bool trace_sdk;           // log every call into the SDK address ranges
    bool trace_all;           // log every guest function call
    bool log_hardware;        // log each access to a hardware register
    bool log_interrupts;      // log each interrupt delivered to the guest
    bool log_threads;         // log each thread that leaves inside a call from native code, and each change of host stack
    uint64_t long_calls;      // list the native game functions with a call longer than this many instructions with no interrupt taken
    bool log_disc;            // log each disc read
    bool log_sound;           // log audio RAM transfers and unknown sound-processor mail
} R3Options;

bool r3_init(const R3Options *options);
// Runs the game from its entry point until it stops. Returns the process exit code.
int r3_run(void);
void r3_stop(const char *reason);  // ask the run loop to end

// Run the function a state file stops at (its pc) from that state, write the state at its
// return to `out`, and stop. Takes effect once the game has started up.
// With `written_out`, also records which bytes of RAM the function wrote, as lines of
// "START END" (hex, END exclusive).
void r3_set_replay(const char *in, const char *out, const char *written_out);
// The replay starts at video frame `frame` (0 = default), and the picture the renderer has
// drawn by the end of it is written to `picture` (BMP). With `at_function`, it starts when
// our own run next enters that function from that frame on.
bool r3_set_replay_picture(unsigned frame, const char *picture, uint32_t at_function);

// Log line prefixed with the guest instruction count, so two runs can be compared.
void r3_log(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
uint64_t r3_instructions(void);
// Log every call to a function whose start lies in [lo, hi).
void r3_trace_range(uint32_t lo, uint32_t hi);
// Debug aids: during frame `frame`, log every guest call (--trace-frame), or only the
// calls that are handed a text string (--strings).
void r3_trace_frame(bool on, bool strings_only);
void r3_set_trace_frame(unsigned frame, bool strings_only);
// Record the graphics command bytes from power-on to the end of the first whole game frame
// after video frame `frame` in PREFIX.fifo, where that frame starts in PREFIX.mark, and
// the state at its end in PREFIX.r3st; then stop.
void r3_set_gx_frame(unsigned frame, const char *prefix);
bool r3_dump_now(const char *path);  // write the current state
void r3_watch_display_lists(void);   // needed by anything that reads the graphics command stream
// Write registers and RAM to `path` (tools/oracle/state.py format) when the function at
// `addr` is entered for the `hits`-th time, then stop. False if addr is not a function.
bool r3_dump_at(uint32_t addr, unsigned hits, const char *path);
// From frame `from_frame` on, write the state at every `every`-th entry of the function at
// `addr` to DIR/<address>-<n>.r3st, `count` times, then stop.
bool r3_capture(uint32_t addr, const char *dir, unsigned count, unsigned every, unsigned from_frame);
// Differential test inside a run (guest.c): compare `fn` with the recompiled function at
// `addr` on sampled calls. kind: 'V' no result, 'I' result in r3, 'F' result in f1.
bool r3_difftest_add(uint32_t addr, void (*fn)(void), const char *name, char kind);
void r3_difftest_options(unsigned every, unsigned samples, unsigned from_frame);
void r3_difftest_stack(void);  // also compare the stack below a function that calls others (its frame)
int r3_difftest_report(void);
// Counts the calls of every function during the run; the write gives a line a function
// that was called: address, calls, first frame, last frame.
bool r3_replace_game_at(uint32_t addr, void (*fn)(void));  // g_replace_at for a native game function
void r3_atomic_original(void);  // a stand-in for a native function: the original, uninterrupted
void r3_count_calls(void);
bool r3_count_calls_write(const char *path);

// machine.c: the interrupts the game's OS waits for (retrace, draw done).
void r3_machine_init(void);
// Runs the events due at `now` (instruction clock); returns when the next one is due,
// or UINT64_MAX.
uint64_t r3_machine_advance(uint64_t now);
// Calls fn(arg) from the run loop `delay` guest instructions from now.
void r3_schedule(uint64_t delay, void (*fn)(uint32_t), uint32_t arg);
bool r3_interrupt_pending(void);
// Raise or lower a line of the interrupt controller (a cause bit of register 0xCC003000).
void r3_interrupt_line(uint32_t cause, bool raised);
// False if the register is not one machine.c answers.
bool r3_hw_read(uint32_t ea, unsigned size, uint64_t *value);
bool r3_hw_write(uint32_t ea, unsigned size, uint64_t value);
// Point the write-gather pipe at a memory buffer, with nothing gathered (for --replay).
void r3_set_fifo(uint32_t base, uint32_t end, uint32_t write);
void r3_signal_draw_done(void);
void r3_signal_draw_sync(uint16_t token);
unsigned r3_frames(void);                // retrace interrupts raised so far
void r3_set_frame_limit(unsigned limit);  // stop the run after this many

// disc.c: the disc drive, answering the DVD library's commands from the extracted disc.
bool r3_disc_init(const char *disc_root);
bool r3_disc_hw_read(uint32_t ea, unsigned size, uint64_t *value);
bool r3_disc_hw_write(uint32_t ea, unsigned size, uint64_t value);
void r3_disc_log_reads(bool on);
// Bytes of the files and system areas that differ from a full disc image; -1 on error.
long long r3_disc_verify(const char *image_path, unsigned long long *compared);
uint64_t r3_disc_bytes_read(void);

// audio_hw.c: audio RAM, the sound processor's mailbox and the audio output DMA.
bool r3_audio_hw_init(bool log);
bool r3_audio_hw_read(uint32_t ea, unsigned size, uint64_t *value);
bool r3_audio_hw_write(uint32_t ea, unsigned size, uint64_t value);
uint64_t r3_audio_hw_command_lists(void);

// pad_hw.c: the controller ports, with a scripted standard controller in port 1.
bool r3_input_load(const char *path);  // input script; see pad_hw.c for the format
// What the player holds right now (buttons as in the SDK's PADStatus; sticks -128..127).
// Once called, this replaces the script.
void r3_input_live(uint16_t buttons, int stick_x, int stick_y, int cstick_x, int cstick_y, unsigned ltrigger, unsigned rtrigger);
bool r3_input_record(const char *path);  // write live input as a script
bool r3_pad_hw_read(uint32_t ea, unsigned size, uint64_t *value);
bool r3_pad_hw_write(uint32_t ea, unsigned size, uint64_t value);

// loader.c
bool r3_load_dol(const char *path);
extern uint32_t r3_dol_bss_end;  // guest address where the DOL's .bss ends (the first stack sits on it)
bool r3_setup_boot_info(const char *disc_root);

// symbols.c
bool r3_symbols_load(const char *path);
uint32_t r3_symbol_address(const char *name);
const char *r3_symbol_name(uint32_t addr);
// Calls `visit` for each named function.
void r3_symbols_each(void (*visit)(uint32_t addr, const char *name));

// sdk/sdk.c: installs the native SDK layer.
void r3_sdk_install(void);

#endif
