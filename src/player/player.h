#ifndef R3_PLAYER_H
#define R3_PLAYER_H

#include <stdbool.h>

typedef struct {
    unsigned frames;
    double first_ms;    // the first frame: includes decoding textures and building shaders
    double average_ms, best_ms, worst_ms;  // the frames after it, each followed by a wait for the graphics chip
    double flowing_ms;  // per frame without that wait (CPU and graphics chip side by side), 0 if not measured
} PlayerResult;

// Draws the frame in `path` `frames` times, and writes the picture to `screenshot` (a BMP
// file) if given. Returns 0 on success.
int player_run(const char *path, unsigned frames, bool window, const char *screenshot, PlayerResult *result);
// Waits until the graphics chip has finished what was sent to it (platform-specific).
void player_finish(void);
// One line of the renderer's log (platform-specific).
void player_log(const char *line);

#endif
