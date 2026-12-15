// The renderer's window on the Mac: SDL3 with an OpenGL 2.1 context, keyboard and controller.
#include <SDL3/SDL.h>
#include <stdlib.h>

#include "runtime/runtime.h"
#include "window.h"

static SDL_Window *window;

bool gfx_window_open(bool visible, int width, int height) {
    if (!SDL_Init(SDL_INIT_VIDEO | (visible ? SDL_INIT_GAMEPAD : 0))) {
        r3_log("gfx: SDL could not start: %s", SDL_GetError());
        return false;
    }
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 1);
    window = SDL_CreateWindow("Rayman 3", width, height, SDL_WINDOW_OPENGL | (visible ? 0 : SDL_WINDOW_HIDDEN));
    if (!window || !SDL_GL_CreateContext(window)) {
        r3_log("gfx: no OpenGL window: %s", SDL_GetError());
        return false;
    }
    SDL_GL_SetSwapInterval(0);  // pacing is done against the game's clock, by the renderer
    return true;
}

void gfx_window_size(int *width, int *height) { SDL_GetWindowSizeInPixels(window, width, height); }
void gfx_window_swap(void) { SDL_GL_SwapWindow(window); }
uint64_t gfx_window_ticks_ns(void) { return SDL_GetTicksNS(); }
void gfx_window_sleep_ns(uint64_t ns) { SDL_DelayNS(ns); }

// Keyboard and, if one is connected, a controller, as the GameCube controller in port 1.
static SDL_Gamepad *gamepad;

static void read_input(void) {
    enum { LEFT = 1, RIGHT = 2, DOWN = 4, UP = 8, Z = 0x10, R = 0x20, L = 0x40, A = 0x100, B = 0x200, X = 0x400, Y = 0x800, START = 0x1000 };
    const bool *key = SDL_GetKeyboardState(NULL);
    unsigned buttons = 0, ltrigger = 0, rtrigger = 0;
    int sx = (key[SDL_SCANCODE_RIGHT] ? 127 : 0) - (key[SDL_SCANCODE_LEFT] ? 127 : 0);
    int sy = (key[SDL_SCANCODE_UP] ? 127 : 0) - (key[SDL_SCANCODE_DOWN] ? 127 : 0);
    int cx = (key[SDL_SCANCODE_L] ? 127 : 0) - (key[SDL_SCANCODE_J] ? 127 : 0);
    int cy = (key[SDL_SCANCODE_I] ? 127 : 0) - (key[SDL_SCANCODE_K] ? 127 : 0);
    buttons |= key[SDL_SCANCODE_RETURN] ? START : 0;
    buttons |= key[SDL_SCANCODE_SPACE] ? A : 0;
    buttons |= key[SDL_SCANCODE_X] ? B : 0;
    buttons |= key[SDL_SCANCODE_C] ? X : 0;
    buttons |= key[SDL_SCANCODE_V] ? Y : 0;
    buttons |= key[SDL_SCANCODE_Z] ? Z : 0;
    buttons |= key[SDL_SCANCODE_Q] ? L : 0;
    buttons |= key[SDL_SCANCODE_E] ? R : 0;
    buttons |= key[SDL_SCANCODE_W] ? UP : 0;
    buttons |= key[SDL_SCANCODE_S] ? DOWN : 0;
    buttons |= key[SDL_SCANCODE_A] ? LEFT : 0;
    buttons |= key[SDL_SCANCODE_D] ? RIGHT : 0;
    if (gamepad) {
        // Positions as on the GameCube pad: the big button is A, the one to its left B.
        buttons |= SDL_GetGamepadButton(gamepad, SDL_GAMEPAD_BUTTON_START) ? START : 0;
        buttons |= SDL_GetGamepadButton(gamepad, SDL_GAMEPAD_BUTTON_SOUTH) ? A : 0;
        buttons |= SDL_GetGamepadButton(gamepad, SDL_GAMEPAD_BUTTON_WEST) ? B : 0;
        buttons |= SDL_GetGamepadButton(gamepad, SDL_GAMEPAD_BUTTON_EAST) ? X : 0;
        buttons |= SDL_GetGamepadButton(gamepad, SDL_GAMEPAD_BUTTON_NORTH) ? Y : 0;
        buttons |= SDL_GetGamepadButton(gamepad, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER) ? Z : 0;
        buttons |= SDL_GetGamepadButton(gamepad, SDL_GAMEPAD_BUTTON_DPAD_UP) ? UP : 0;
        buttons |= SDL_GetGamepadButton(gamepad, SDL_GAMEPAD_BUTTON_DPAD_DOWN) ? DOWN : 0;
        buttons |= SDL_GetGamepadButton(gamepad, SDL_GAMEPAD_BUTTON_DPAD_LEFT) ? LEFT : 0;
        buttons |= SDL_GetGamepadButton(gamepad, SDL_GAMEPAD_BUTTON_DPAD_RIGHT) ? RIGHT : 0;
        int axis[6];
        for (int i = 0; i < 6; i++)
            axis[i] = SDL_GetGamepadAxis(gamepad, (SDL_GamepadAxis)i) / 256;  // -128..127
        if (abs(axis[0]) > 16 || abs(axis[1]) > 16)
            sx = axis[0], sy = -axis[1] > 127 ? 127 : -axis[1];
        if (abs(axis[2]) > 16 || abs(axis[3]) > 16)
            cx = axis[2], cy = -axis[3] > 127 ? 127 : -axis[3];
        ltrigger = (unsigned)axis[4] * 2, rtrigger = (unsigned)axis[5] * 2;
        buttons |= ltrigger > 200 ? L : 0;
        buttons |= rtrigger > 200 ? R : 0;
    }
    r3_input_live((uint16_t)buttons, sx, sy, cx, cy, ltrigger, rtrigger);
}

void gfx_window_events(bool input) {
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        if (event.type == SDL_EVENT_QUIT)
            r3_stop("window closed");
        else if (event.type == SDL_EVENT_GAMEPAD_ADDED && !gamepad)
            gamepad = SDL_OpenGamepad(event.gdevice.which);
        else if (event.type == SDL_EVENT_GAMEPAD_REMOVED && gamepad && SDL_GetGamepadID(gamepad) == event.gdevice.which) {
            SDL_CloseGamepad(gamepad);
            gamepad = NULL;
        }
    }
    if (input)
        read_input();
}
