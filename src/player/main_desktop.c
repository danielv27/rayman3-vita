// Frame player, desktop entry point. See player.c.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "platform/gfx/gfx.h"
#include "platform/gfx/gl.h"
#include "player.h"

void player_finish(void) { glFinish(); }
void player_log(const char *line) { puts(line); }

int main(int argc, char **argv) {
    const char *path = NULL, *screenshot = NULL;
    unsigned frames = 200;
    bool window = false;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--frames") && i + 1 < argc)
            frames = (unsigned)strtoul(argv[++i], NULL, 10);
        else if (!strcmp(argv[i], "--window"))
            window = true;
        else if (!strcmp(argv[i], "--screenshot") && i + 1 < argc)
            screenshot = argv[++i];
        else if (!strcmp(argv[i], "--draw-limit") && i + 1 < argc)
            r3_gfx_set_draw_limit((unsigned)strtoul(argv[++i], NULL, 10));
        else
            path = argv[i];
    }
    if (!path) {
        fprintf(stderr, "usage: %s FRAME.r3frame [--frames N] [--window] [--screenshot FILE.bmp] [--draw-limit N]\n", argv[0]);
        return 2;
    }
    PlayerResult result = {0};
    if (player_run(path, frames, window, screenshot, &result) != 0)
        return 1;
    printf("%s: %u frames; first %.1f ms; then average %.2f ms, best %.2f, worst %.2f (%.0f frames a second); "
           "without waiting after each frame %.2f ms (%.0f frames a second)\n", path,
           result.frames, result.first_ms, result.average_ms, result.best_ms, result.worst_ms,
           result.average_ms > 0 ? 1000.0 / result.average_ms : 0.0, result.flowing_ms,
           result.flowing_ms > 0 ? 1000.0 / result.flowing_ms : 0.0);
    return 0;
}
