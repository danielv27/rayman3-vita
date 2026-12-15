// Frame player: draws a recorded frame (build/rayman3 --record-frame) through the native
// renderer, over and over, and times it. No game code runs: the file carries the
// renderer's state at the start of the frame, the frame's graphics commands, and the
// guest RAM they point into. This is how the renderer is measured on the Vita, where
// recompiled code does not run (decision 0002).
//
// Usage: r3_player FRAME.r3frame [--frames N] [--window] [--screenshot FILE.bmp]
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "platform/gfx/gfx.h"
#include "platform/gfx/gx.h"
#include "platform/gfx/window.h"
#include "player.h"

// --- What the renderer expects from the game side --------------------------------

static uint8_t *ram;
static uint32_t ram_size;
static bool stopped;

void *g_ptr(uint32_t addr, uint32_t size) {
    uint32_t offset = addr & 0x3FFFFFFFu;
    if ((addr >> 30) < 2 || offset >= ram_size || size > ram_size - offset)
        return NULL;
    return ram + offset;
}

void r3_log(const char *format, ...) {
    char line[2048];
    va_list args;
    va_start(args, format);
    vsnprintf(line, sizeof line, format, args);
    va_end(args);
    player_log(line);
}

void r3_stop(const char *reason) {
    (void)reason;
    stopped = true;
}

unsigned r3_frames(void) { return 0; }
void r3_input_live(uint16_t buttons, int sx, int sy, int cx, int cy, unsigned l, unsigned r) {
    (void)buttons, (void)sx, (void)sy, (void)cx, (void)cy, (void)l, (void)r;
}

// --- The frame file --------------------------------------------------------------

static bool read_block(FILE *f, uint8_t **data, uint32_t *size) {
    if (fread(size, 4, 1, f) != 1 || !(*data = malloc(*size ? *size : 1)))
        return false;
    return fread(*data, 1, *size, f) == *size;
}

int player_run(const char *path, unsigned frames, bool window, const char *screenshot, PlayerResult *result) {
    FILE *f = fopen(path, "rb");
    char magic[4];
    uint32_t version, state_size, command_size;
    uint8_t *state, *commands;
    if (!f || fread(magic, 1, 4, f) != 4 || memcmp(magic, "R3FR", 4) || fread(&version, 4, 1, f) != 1 || version != 1 ||
        !read_block(f, &state, &state_size) || !read_block(f, &commands, &command_size) || !read_block(f, &ram, &ram_size)) {
        r3_log("cannot read frame file %s", path);
        return 1;
    }
    fclose(f);
    static bool started;
    R3GfxOptions options = {.window = window};
    if (!started && !r3_gfx_init(&options))
        return 1;
    started = true;
    if (state_size != r3_gfx_state_size()) {
        r3_log("%s was recorded by a different renderer version (state %u bytes, expected %u)", path, state_size, r3_gfx_state_size());
        return 1;
    }
    uint64_t total = 0, worst = 0, best = UINT64_MAX;
    unsigned compiled = gx_shaders_compiled, loaded = gx_shaders_loaded;
    unsigned done = 0;
    for (; done < frames && !stopped; done++) {
        if (screenshot && done == 0)  // the first frame's picture: that frame is left out of the timings
            r3_gfx_shoot(screenshot);
        uint64_t start = gfx_window_ticks_ns();
        r3_gfx_set_state(state);
        r3_gfx_write(commands, command_size);  // ends with the command that shows the frame
        uint64_t waiting = gfx_window_ticks_ns();
        gx_profile_add_cpu(waiting - start);
        player_finish();
        gx_profile_add_finish(gfx_window_ticks_ns() - waiting);
        uint64_t took = gfx_window_ticks_ns() - start;
        if (done) {  // the first frame also decodes textures and builds shaders
            total += took;
            worst = took > worst ? took : worst;
            best = took < best ? took : best;
        } else {
            result->first_ms = took / 1e6;
            r3_log("first frame %.1f ms: %u programs compiled, %u loaded as kept", took / 1e6, gx_shaders_compiled - compiled,
                   gx_shaders_loaded - loaded);
        }
        gfx_window_events(false);
        if (done == 0) {  // leave the first frame out of the profile
            char ignored[8];
            r3_gfx_profile(ignored, sizeof ignored, 1);
        }
    }
    result->frames = done;
    char profile[768];
    r3_gfx_profile(profile, sizeof profile, done);
    r3_log("%s", profile);
    // The same frames again without waiting for the graphics chip after each one, as a
    // game runs: the CPU prepares the next frame while the chip draws this one. The time
    // per frame is then the slower of the two, not their sum.
    result->flowing_ms = 0;
    if (done > 1 && !stopped) {
        player_finish();
        uint64_t start = gfx_window_ticks_ns();
        unsigned flowing = 0;
        for (; flowing < done && !stopped; flowing++) {
            r3_gfx_set_state(state);
            r3_gfx_write(commands, command_size);
            gfx_window_events(false);
        }
        player_finish();
        if (flowing)
            result->flowing_ms = (gfx_window_ticks_ns() - start) / 1e6 / flowing;
        r3_gfx_profile(profile, sizeof profile, flowing ? flowing : 1);  // not reported: it would count the wait as zero
    }
    result->average_ms = done > 1 ? total / 1e6 / (done - 1) : 0;
    result->best_ms = done > 1 ? best / 1e6 : 0;
    result->worst_ms = worst / 1e6;
    free(state), free(commands), free(ram);
    ram = NULL, ram_size = 0;
    return 0;
}
