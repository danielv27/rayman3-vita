// Vita smoke test (M0 task 9): proves the Mac -> Vita build and deploy loop works.
// Shows a spinning triangle on a background that changes colour every second.
// Press START to quit.
#include <math.h>
#include <psp2/ctrl.h>
#include <psp2/kernel/processmgr.h>
#include <vitaGL.h>

int main(void) {
    vglInit(0x100000);
    sceCtrlSetSamplingMode(SCE_CTRL_MODE_DIGITAL);

    static const float colours[][3] = {{0.8f, 0.1f, 0.1f}, {0.1f, 0.6f, 0.1f}, {0.1f, 0.2f, 0.8f}};
    const float vertices[] = {0.0f, 0.6f, 0.0f, -0.5f, -0.4f, 0.0f, 0.5f, -0.4f, 0.0f};
    const float vertex_colours[] = {1, 1, 0, 1, 0, 1, 1, 1, 0, 1, 1, 1};

    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glScalef(544.0f / 960.0f, 1.0f, 1.0f);  // keep the triangle's shape on the 16:9 screen
    glMatrixMode(GL_MODELVIEW);
    glEnableClientState(GL_VERTEX_ARRAY);
    glEnableClientState(GL_COLOR_ARRAY);
    glVertexPointer(3, GL_FLOAT, 0, vertices);
    glColorPointer(4, GL_FLOAT, 0, vertex_colours);

    for (unsigned frame = 0;; frame++) {
        SceCtrlData pad;
        sceCtrlPeekBufferPositive(0, &pad, 1);
        if (pad.buttons & SCE_CTRL_START)
            break;
        const float *c = colours[(frame / 60) % 3];
        glClearColor(c[0], c[1], c[2], 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        glLoadIdentity();
        glRotatef((float)(frame * 2 % 360), 0.0f, 0.0f, 1.0f);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        vglSwapBuffers(GL_FALSE);
    }
    sceKernelExitProcess(0);
    return 0;
}
