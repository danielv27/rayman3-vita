// The native renderer (docs/RENDERER.md, decision 0003): draws the GX command stream the
// game's graphics code produces.
#ifndef R3_GFX_H
#define R3_GFX_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    bool window;                  // show a window; otherwise draw off-screen only
    unsigned screenshot_frame;    // write the picture of this presented frame (counted from 1), 0 = none
    const char *screenshot_path;  // BMP file
    bool stop_after_screenshot;
} R3GfxOptions;

// False if no drawing surface could be made (the game then runs without a picture).
bool r3_gfx_init(const R3GfxOptions *options);
bool r3_gfx_active(void);
// Command bytes, in the order the game sent them.
void r3_gfx_write(const uint8_t *bytes, unsigned count);
// Once per video frame (retrace): window events, and pacing to 60 Hz when a window is shown.
void r3_gfx_retrace(void);
unsigned r3_gfx_frames_presented(void);
// For replays (tools/oracle/framediff.py): forget any half-read command and clear the
// picture; later, write the picture as it stands to a BMP file.
void r3_gfx_restart(void);
bool r3_gfx_snapshot(const char *path);
// Write the next frame the game shows to a BMP file, and stop the run.
void r3_gfx_shoot_next(const char *path);
// Write the next frame shown to a BMP file, and carry on.
void r3_gfx_shoot(const char *path);
// Draw only the first `draws` draws of each frame (0: all). For finding where two
// renderers' pictures part (tools/vita/drawdiff.py).
void r3_gfx_set_draw_limit(unsigned draws);
// Record the first whole frame after video frame `frame` to a frame file, and stop the run.
void r3_gfx_record_frame(unsigned frame, const char *path);
// For the frame player: the renderer's state as one block, and a way to feed it commands
// with no game running.
unsigned r3_gfx_state_size(void);
// Where the renderer's time went over the last `frames` frames; then starts counting again.
void r3_gfx_profile(char *out, unsigned size, unsigned frames);
void gx_profile_add_finish(uint64_t ns);
void gx_profile_add_cpu(uint64_t ns);
void r3_gfx_set_state(const void *state);

#endif
