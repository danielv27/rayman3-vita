// Frame player on the Vita. Draws every frame file in ux0:data/rayman3/frames/ on the
// screen, a few hundred times each, and writes the timings to
// ux0:data/rayman3/player.txt and each picture to frames/NAME.bmp. START + SELECT
// stops it. See player.c.
#include <psp2/io/dirent.h>
#include <psp2/io/fcntl.h>
#include <psp2/display.h>
#include <psp2/io/stat.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/power.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <vitaGL.h>

#include "platform/gfx/gfx.h"
#include "player.h"

int _newlib_heap_size_user = 160 * 1024 * 1024;  // a frame file is 25 MB; the renderer's buffers and textures
// The shader compiler runs on the main thread and needs far more stack than the default.
unsigned int sceUserMainThreadStackSize = 4 * 1024 * 1024;

#define FOLDER "ux0:data/rayman3/frames"
#define RESULTS "ux0:data/rayman3/player.txt"
#define LOG "ux0:data/rayman3/player-log.txt"
#define DONE "ux0:data/rayman3/player-done"
#define LIMITS "ux0:data/rayman3/draw-limits.txt"  // optional: pictures after the first N draws (tools/vita/drawdiff.py)
#define FRAMES 300

void player_finish(void) { glFinish(); }

// Files are opened, appended to and closed for every line, so that nothing is held open
// while the Mac reads them over FTP (a read of a file an app holds open hangs the Vita's
// FTP server), and so that a crash loses nothing.
static void append(const char *path, const char *text) {
    SceUID fd = sceIoOpen(path, SCE_O_WRONLY | SCE_O_CREAT | SCE_O_APPEND, 0666);
    if (fd >= 0) {
        sceIoWrite(fd, text, strlen(text));
        sceIoClose(fd);
    }
}

void player_log(const char *line) {
    append(LOG, line);
    append(LOG, "\n");
}

static void result_line(const char *format, ...) {
    char line[512];
    va_list args;
    va_start(args, format);
    vsnprintf(line, sizeof line, format, args);
    va_end(args);
    append(RESULTS, line);
}

// Writes what the screen shows (960x544) as a 24-bit BMP. Read from the display's own
// buffer, so it is what the screen shows whatever OpenGL reports (glReadPixels on the
// screen returned white while the screen was black).
static void grab_screen(const char *path) {
    SceDisplayFrameBuf fb;
    memset(&fb, 0, sizeof fb);
    fb.size = sizeof fb;
    sceDisplayWaitVblankStart();
    if (sceDisplayGetFrameBuf(&fb, SCE_DISPLAY_SETBUF_NEXTFRAME) < 0 || !fb.base) {
        player_log("could not read the screen");
        return;
    }
    const unsigned width = fb.width, height = fb.height, row = (width * 3 + 3) & ~3u, size = 54 + row * height;
    uint8_t header[54] = {'B', 'M', (uint8_t)size, (uint8_t)(size >> 8), (uint8_t)(size >> 16), (uint8_t)(size >> 24), 0, 0, 0, 0, 54, 0, 0, 0,
                          40, 0, 0, 0, (uint8_t)width, (uint8_t)(width >> 8), 0, 0, (uint8_t)height, (uint8_t)(height >> 8), 0, 0, 1, 0, 24};
    static uint8_t picture[54 + 960 * 3 * 544];
    if (size > sizeof picture)
        return;
    memcpy(picture, header, sizeof header);
    const uint8_t *pixels = fb.base;  // rows top-down, 4 bytes a pixel: red, green, blue, unused
    for (unsigned r = 0; r < height; r++) {
        const uint8_t *in = pixels + 4 * (size_t)fb.pitch * (height - 1 - r);  // BMP rows bottom-up
        uint8_t *out = picture + 54 + (size_t)row * r;
        for (unsigned c = 0; c < width; c++)
            out[3 * c] = in[4 * c + 2], out[3 * c + 1] = in[4 * c + 1], out[3 * c + 2] = in[4 * c];
    }
    sceIoRemove(path);
    SceUID fd = sceIoOpen(path, SCE_O_WRONLY | SCE_O_CREAT | SCE_O_TRUNC, 0666);
    if (fd >= 0) {
        sceIoWrite(fd, picture, size);
        sceIoClose(fd);
    }
}

// The Vita dims and sleeps when nothing is touched; tell it once a second the app is busy.
static int keep_awake(SceSize args, void *argp) {
    (void)args, (void)argp;
    for (;;) {
        sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DEFAULT);
        sceKernelDelayThread(1000 * 1000);
    }
    return 0;
}

int main(void) {
    SceUID thread = sceKernelCreateThread("keep_awake", keep_awake, 0x10000100, 0x4000, 0, 0, NULL);
    if (thread >= 0)
        sceKernelStartThread(thread, 0, NULL);
    scePowerSetArmClockFrequency(444);
    scePowerSetGpuClockFrequency(222);
    sceIoMkdir("ux0:data/rayman3", 0777);
    sceIoRemove(RESULTS), sceIoRemove(LOG), sceIoRemove(DONE);
    result_line("rayman3 frame player on the Vita, %d draws per frame file\n", FRAMES);

    unsigned limits[64], limit_count = 0;
    FILE *lf = fopen(LIMITS, "r");
    if (lf) {
        while (limit_count < 64 && fscanf(lf, "%u", &limits[limit_count]) == 1)
            limit_count++;
        fclose(lf);
    }

    SceUID dir = sceIoDopen(FOLDER);
    SceIoDirent entry;
    int found = 0;
    while (dir >= 0 && sceIoDread(dir, &entry) > 0) {
        size_t length = strlen(entry.d_name);
        // Names starting with a dot are not frames (a Mac leaves "._name" files when it
        // copies onto the memory card over USB).
        if (length < 9 || entry.d_name[0] == '.' || strcmp(entry.d_name + length - 8, ".r3frame"))
            continue;
        char path[512];
        snprintf(path, sizeof path, FOLDER "/%s", entry.d_name);
        PlayerResult result = {0};
        found++;
        player_log(path);
        if (limit_count) {  // the picture and the time after the first N draws only
            for (unsigned k = 0; k < limit_count; k++) {
                r3_gfx_set_draw_limit(limits[k]);
                if (player_run(path, 40, true, NULL, &result) != 0)
                    break;
                char picture[512];
                snprintf(picture, sizeof picture, FOLDER "/%.*s-%u.bmp", (int)(length - 8), entry.d_name, limits[k]);
                grab_screen(picture);
                result_line("%s, first %u draws: average %.2f ms\n", entry.d_name, limits[k], result.average_ms);
            }
            r3_gfx_set_draw_limit(0);
            continue;
        }
        if (player_run(path, FRAMES, true, NULL, &result) != 0) {
            result_line("%s: could not be played (see player-log.txt)\n", entry.d_name);
            continue;
        }
        char picture[512];  // the last frame as shown, next to the frame file: NAME.bmp
        snprintf(picture, sizeof picture, FOLDER "/%.*s.bmp", (int)(length - 8), entry.d_name);
        grab_screen(picture);
        result_line("%s: %u frames; first %.1f ms; then average %.2f ms, best %.2f, worst %.2f (%.1f frames a second); "
                    "without waiting after each frame %.2f ms (%.1f frames a second)\n",
                    entry.d_name, result.frames, result.first_ms, result.average_ms, result.best_ms, result.worst_ms,
                    result.average_ms > 0 ? 1000.0 / result.average_ms : 0.0, result.flowing_ms,
                    result.flowing_ms > 0 ? 1000.0 / result.flowing_ms : 0.0);
    }
    if (dir >= 0)
        sceIoDclose(dir);
    result_line(found ? "done\n" : "no .r3frame files in " FOLDER "\n");
    append(DONE, "done\n");
    sceKernelExitProcess(0);
    return 0;
}
