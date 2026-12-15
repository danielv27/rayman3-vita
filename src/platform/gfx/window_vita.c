// The renderer's surface on the Vita: vitaGL on the 960x544 screen, the Vita's own controls.
#include <psp2/ctrl.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>
#include <stdlib.h>
#include <vitaGL.h>

#include "runtime/runtime.h"
#include "window.h"

bool gfx_window_open(bool visible, int width, int height) {
    (void)visible, (void)width, (void)height;
    // Shaders are GLSL, translated and compiled on the console at first use.
    vglSetSemanticBindingMode(VGL_MODE_POSTPONED);
    // Fast maths in the translated shaders (no IEEE corner cases); full float precision.
    vglSetupRuntimeShaderCompiler(SHARK_OPT_UNSAFE, GL_TRUE, GL_FALSE, GL_TRUE);
    vglInitExtended(0, 960, 544, 16 * 1024 * 1024, SCE_GXM_MULTISAMPLE_NONE);
    // Frames are shown as they finish, not held for the screen's next refresh: the game
    // paces itself to 60 a second (gx_draw_pump), and measurements must not be capped.
    vglWaitVblankStart(GL_FALSE);
    sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG);
    return true;
}

void gfx_window_size(int *width, int *height) { *width = 960, *height = 544; }
void gfx_window_swap(void) { vglSwapBuffers(GL_FALSE); }
uint64_t gfx_window_ticks_ns(void) { return sceKernelGetProcessTimeWide() * 1000ull; }
void gfx_window_sleep_ns(uint64_t ns) { sceKernelDelayThread((SceUInt)(ns / 1000)); }

// The Vita's controls as the GameCube controller: sticks as sticks, cross A, square B,
// circle X, triangle Y, R Z; L and R shoulder buttons also act as the triggers' clicks.
void gfx_window_events(bool input) {
    SceCtrlData pad;
    sceCtrlPeekBufferPositive(0, &pad, 1);
    if ((pad.buttons & SCE_CTRL_START) && (pad.buttons & SCE_CTRL_SELECT))
        r3_stop("START and SELECT pressed");
    if (!input)
        return;
    unsigned buttons = 0;
    buttons |= (pad.buttons & SCE_CTRL_START) ? 0x1000 : 0;
    buttons |= (pad.buttons & SCE_CTRL_CROSS) ? 0x0100 : 0;
    buttons |= (pad.buttons & SCE_CTRL_SQUARE) ? 0x0200 : 0;
    buttons |= (pad.buttons & SCE_CTRL_CIRCLE) ? 0x0400 : 0;
    buttons |= (pad.buttons & SCE_CTRL_TRIANGLE) ? 0x0800 : 0;
    buttons |= (pad.buttons & SCE_CTRL_RTRIGGER) ? 0x0020 : 0;
    buttons |= (pad.buttons & SCE_CTRL_LTRIGGER) ? 0x0040 : 0;
    buttons |= (pad.buttons & SCE_CTRL_UP) ? 0x0008 : 0;
    buttons |= (pad.buttons & SCE_CTRL_DOWN) ? 0x0004 : 0;
    buttons |= (pad.buttons & SCE_CTRL_LEFT) ? 0x0001 : 0;
    buttons |= (pad.buttons & SCE_CTRL_RIGHT) ? 0x0002 : 0;
    int sx = (int)pad.lx - 128, sy = 127 - (int)pad.ly, cx = (int)pad.rx - 128, cy = 127 - (int)pad.ry;
    r3_input_live((uint16_t)buttons, abs(sx) > 20 ? sx : 0, abs(sy) > 20 ? sy : 0, abs(cx) > 20 ? cx : 0, abs(cy) > 20 ? cy : 0,
                  (pad.buttons & SCE_CTRL_LTRIGGER) ? 255 : 0, (pad.buttons & SCE_CTRL_RTRIGGER) ? 255 : 0);
}
