// The surface the renderer draws to, and the player's input: the only part of the renderer
// that differs between the Mac (SDL3) and the Vita.
#ifndef R3_GFX_WINDOW_H
#define R3_GFX_WINDOW_H

#include <stdbool.h>
#include <stdint.h>

// An OpenGL context with a default framebuffer of about width x height. Not visible when
// `visible` is false (pictures are then read back from the renderer's own buffer).
bool gfx_window_open(bool visible, int width, int height);
void gfx_window_size(int *width, int *height);  // in pixels
void gfx_window_swap(void);
// Handles window events; with `input`, also reads keyboard and controller into the game's
// controller port (r3_input_live). Stops the run when the window is closed.
void gfx_window_events(bool input);
uint64_t gfx_window_ticks_ns(void);
void gfx_window_sleep_ns(uint64_t ns);

#endif
